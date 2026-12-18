#!/usr/bin/env python3
"""
Make the grabbing version of the gripper from models/gripper.xml:

  gripper_free.xml  the gripper with no limits on the finger joints. Only
                    collisions stop the fingers: with the object, the floor and
                    each other. It also gets a vertical slide ("lift") so it
                    can go down to the object and back up.
  scene_ball.xml    floor + a ball under the gripper.
  scene_rock.xml    floor + an irregular rock under the gripper, resting in a
                    settled pose.
  scene_dumbbell.xml  floor + a 3 kg dumbbell standing on end, to grab by its
                    top head.
  scene_dumbbell_lying.xml  the same dumbbell lying down, handle square to
                    one finger.

Run after build_model.py (export_gripper.py does both).
"""
import math
import os
import xml.etree.ElementTree as ET

import mujoco
import numpy as np

import build_model as bm

# The motor's own range is kept, so the linkage can never be driven into its
# dead point: even if a finger's base is blocked right away, the four-bar's
# transmission angle stays above this.
MIN_TRANSMISSION_DEG = 25.0
DISTAL_STIFFNESS = 0.3  # N.m/rad, spring that keeps the fingertip straight
# The gripper starts this much higher than in gripper.xml, so its open
# fingers clear a dumbbell standing on end (220 mm tall).
START_RAISE = 0.1  # m
LIFT_RANGE = (-0.35, 0.05)  # m, travel of the slide from the start height
LIFT_KP = 3000.0  # N/m
LIFT_FORCE = 60.0  # N
NOSLIP_ITERATIONS = 10  # MuJoCo solver passes that stop contacts creeping
BALL_RADIUS = 0.04  # m
BALL_MASS = 0.06  # kg

# The rock: overlapping faceted lumps (each the convex hull of random points
# inside an ellipsoid), so the whole is irregular and non-convex and rests on
# a facet. (semi-axes m, points, position m, rotation xyz deg, random seed)
ROCK = [
    ((0.044, 0.032, 0.027), 36, (0.000, 0.000, 0.000), (0, 0, 0), 1),
    ((0.026, 0.021, 0.019), 18, (0.031, 0.012, 0.004), (10, 20, 35), 2),
    ((0.023, 0.019, 0.021), 18, (-0.026, -0.016, -0.002), (-15, 10, -25), 3),
    ((0.018, 0.016, 0.014), 14, (0.004, 0.025, 0.012), (20, -10, 60), 4),
    ((0.015, 0.012, 0.011), 12, (-0.010, 0.006, 0.020), (25, 15, 40), 5),
]
ROCK_DENSITY = 800  # kg/m^3
ROCK_TILT_DEG = (8, -12, 30)  # how it is dropped before it settles
ROCK_OFFSET = (0.004, -0.006)  # m, its centre of mass is a little off the gripper axis

# The dumbbell (3 kg): hexagonal heads joined by a round handle. Two scenes:
# standing on end, a flat of each head facing each finger, so the top head can
# go deep into the hand and the fingertips hook under it; and lying on the
# floor with its handle square to one finger, so that finger wraps it from one
# side and the other two from the other side.
DUMBBELL_MASS = 3.0  # kg
HANDLE_RADIUS = 0.015  # m (30 mm grip)
HANDLE_LENGTH = 0.13  # m, between the heads
HEAD_RADIUS = 0.05  # m, hexagon corner radius (87 mm across flats)
HEAD_THICKNESS = 0.045  # m
HANDLE_SHARE = 0.1  # share of the mass in the handle

# collision groups (bit masks): world 1, palm/drive 16, one bit per finger.
# Each finger hits the world and the other fingers, never itself or the palm
# (its parts overlap at the hinges).
WORLD, PALM = 1, 16
FINGER_BIT = {1: 2, 2: 4, 3: 8}
CONTACT = 'condim="4" friction="1 0.01 0.001"'

SCENE = """<mujoco model="gripper and {name}">
  <include file="gripper_free.xml"/>

  <statistic center="0 0 0.22" extent="0.45"/>

  <visual>
    <headlight diffuse="0.6 0.6 0.6" ambient="0.3 0.3 0.3" specular="0 0 0"/>
    <rgba haze="0.15 0.25 0.35 1"/>
    <global azimuth="150" elevation="-15"/>
  </visual>

  <asset>
    <texture type="skybox" builtin="gradient" rgb1="0.3 0.5 0.7" rgb2="0 0 0" width="512" height="3072"/>
    <texture type="2d" name="groundplane" builtin="checker" mark="edge" rgb1="0.2 0.3 0.4"
      rgb2="0.1 0.2 0.3" markrgb="0.8 0.8 0.8" width="300" height="300"/>
    <material name="groundplane" texture="groundplane" texuniform="true" texrepeat="5 5" reflectance="0.2"/>
{assets}
  </asset>

  <worldbody>
    <light pos="0 0 1.5" dir="0 0 -1" directional="true"/>
    <geom name="floor" size="0 0 0.05" type="plane" material="groundplane"/>
{body}
  </worldbody>
</mujoco>
"""

BALL = """    <body name="object" pos="0 0 {r:g}">
      <freejoint name="object"/>
      <!-- the model takes masses from group-3 (collision) geoms only -->
      <geom name="ball" type="sphere" size="{r:g}" mass="{m:g}" group="3" {contact}/>
      <geom name="ball_visual" type="sphere" size="{r:g}" group="2"
        contype="0" conaffinity="0" rgba="0.85 0.75 0.1 1"/>
    </body>"""


def quat_xyz(deg):
    """Quaternion for rotations about x, then y, then z (degrees)."""
    q = np.array([1.0, 0, 0, 0])
    for axis, a in zip(np.eye(3), np.radians(deg)):
        q = bm.quat_mul(q, [math.cos(a / 2), *(math.sin(a / 2) * axis)])
    return q


def rock_meshes():
    """<mesh> assets: random points in each lump's ellipsoid (MuJoCo uses
    their convex hull)."""
    lines = []
    for i, (axes, n, _, _, seed) in enumerate(ROCK):
        rng = np.random.default_rng(seed)
        dirs = rng.normal(size=(n, 3))
        dirs /= np.linalg.norm(dirs, axis=1, keepdims=True)
        points = dirs * rng.uniform(0.8, 1.0, (n, 1)) * np.array(axes)
        lines.append(f'    <mesh name="rock_{i}" vertex="{bm.fmt(points.ravel())}"/>')
    return "\n".join(lines)


def rock_body(pos, quat):
    lines = [f'    <body name="object" pos="{bm.fmt(pos)}" quat="{bm.fmt(quat)}">',
             '      <freejoint name="object"/>',
             "      <!-- masses come from the group-3 (collision) geoms; group 2 is what you see -->"]
    for i, (_, _, p, rot, _) in enumerate(ROCK):
        shape = f'type="mesh" mesh="rock_{i}" pos="{bm.fmt(p)}" quat="{bm.fmt(quat_xyz(rot))}"'
        lines.append(f'      <geom name="rock_{i}" {shape} density="{ROCK_DENSITY}" group="3" {CONTACT}/>')
        lines.append(f'      <geom name="rock_{i}_visual" {shape} group="2" contype="0" conaffinity="0" '
                     'rgba="0.55 0.47 0.4 1"/>')
    lines.append("    </body>")
    return "\n".join(lines)


def dumbbell(yaw, upright=False):
    """Mesh asset and body for the dumbbell: lying with its handle along `yaw`
    (rad), or standing on end with the flats of its heads facing `yaw` + k*60 deg."""
    angles = np.radians(np.arange(0, 360, 60))
    hexagon = [(x, HEAD_RADIUS * math.cos(a), HEAD_RADIUS * math.sin(a))
               for x in (-HEAD_THICKNESS / 2, HEAD_THICKNESS / 2) for a in angles]
    asset = f'    <mesh name="dumbbell_head" vertex="{bm.fmt(np.ravel(hexagon))}"/>'
    head_mass = DUMBBELL_MASS * (1 - HANDLE_SHARE) / 2
    x_head = (HANDLE_LENGTH + HEAD_THICKNESS) / 2
    along_x = bm.fmt(quat_xyz((0, 90, 0)))  # cylinders run along z; turn onto x
    if upright:
        z = HANDLE_LENGTH / 2 + HEAD_THICKNESS  # on the face of the lower head
        quat = np.zeros(4)  # handle (x) turned upright, then turned about the vertical
        mujoco.mju_mulQuat(quat, quat_xyz((0, 0, math.degrees(yaw))), quat_xyz((0, -90, 0)))
    else:
        z = HEAD_RADIUS * math.cos(math.radians(30))  # resting on a flat of the hexagon
        quat = quat_xyz((0, 0, math.degrees(yaw)))
    parts = [
        (f'type="cylinder" size="{HANDLE_RADIUS:g} {(HANDLE_LENGTH / 2 + HEAD_THICKNESS):g}" '
         f'quat="{along_x}"', DUMBBELL_MASS * HANDLE_SHARE, "0.6 0.6 0.62 1"),
        (f'type="mesh" mesh="dumbbell_head" pos="{-x_head:g} 0 0"', head_mass, "0.15 0.15 0.17 1"),
        (f'type="mesh" mesh="dumbbell_head" pos="{x_head:g} 0 0"', head_mass, "0.15 0.15 0.17 1"),
    ]
    lines = [f'    <body name="object" pos="0 0 {z:.6g}" quat="{bm.fmt(quat)}">',
             '      <freejoint name="object"/>',
             "      <!-- masses come from the group-3 (collision) geoms; group 2 is what you see -->"]
    for i, (shape, mass, rgba) in enumerate(parts):
        lines.append(f'      <geom name="dumbbell_{i}" {shape} mass="{mass:g}" group="3" {CONTACT}/>')
        lines.append(f'      <geom name="dumbbell_{i}_visual" {shape} group="2" contype="0" '
                     f'conaffinity="0" rgba="{rgba}"/>')
    lines.append("    </body>")
    return asset, "\n".join(lines)


def finger_azimuth():
    """Direction (rad) of finger 1's plane, from the gripper axis outward."""
    m = mujoco.MjModel.from_xml_path(os.path.join(bm.MODELS, "gripper_free.xml"))
    d = mujoco.MjData(m)
    mujoco.mj_forward(m, d)
    j = m.joint("f1_proximal").id
    radial = np.cross([0, 0, 1], d.xaxis[j])  # square to the hinge axis
    radial *= np.sign(radial[:2] @ d.xanchor[j][:2])
    return math.atan2(radial[1], radial[0])


def settled_rock():
    """Drop the rock on the floor and return the pose it comes to rest in,
    moved so its centre of mass sits at ROCK_OFFSET."""
    xml = f"""<mujoco>
  <compiler angle="radian" inertiafromgeom="true" inertiagrouprange="3 3"/>
  <option integrator="implicitfast" timestep="0.002" cone="elliptic" impratio="10"/>
  <asset>
{rock_meshes()}
  </asset>
  <worldbody>
    <geom name="floor" size="0 0 0.05" type="plane"/>
{rock_body((0, 0, 0.08), quat_xyz(ROCK_TILT_DEG))}
  </worldbody>
</mujoco>"""
    m = mujoco.MjModel.from_xml_string(xml)
    d = mujoco.MjData(m)
    while d.time < 4:
        mujoco.mj_step(m, d)
    assert np.abs(d.qvel).max() < 1e-3, "rock did not settle"
    b = m.body("object").id
    pos = d.xpos[b].copy()
    pos[:2] += np.array(ROCK_OFFSET) - d.xipos[b][:2]
    return pos, d.xquat[b].copy(), m.body_mass[b]


def motor_max():
    """Worm angle that turns the crank as far as the linkage safely allows."""
    fingers, bar, _, _ = bm.measure(os.path.join(bm.CAD, "gripper_raw.xml"))
    theta = float(np.mean([fingers[f]["theta"] for f in bm.FINGERS]))
    lo = hi = float(np.mean([fingers[f]["alpha"] - fingers[f]["theta"] for f in bm.FINGERS]))
    while bar.solve(theta, lo - 1e-3) is not None:
        lo -= 1e-3
    while bar.solve(theta, hi + 1e-3) is not None:
        hi += 1e-3
    psi_open = bar.find_psi(theta, "bend", math.radians(bm.OPEN_BEND_DEG), lo, hi)
    psi_cap = bar.find_psi(theta, "transmission", math.radians(MIN_TRANSMISSION_DEG), psi_open, hi)
    return psi_open, psi_cap, bar, theta


def build():
    src = os.path.join(bm.MODELS, "gripper.xml")
    parser = ET.XMLParser(target=ET.TreeBuilder(insert_comments=True))
    tree = ET.parse(src, parser)
    root = tree.getroot()
    equality = root.find("equality")

    # worm turns per radian of crank, from the gear ratios in the model
    worm_ratio = abs(float(equality.find("joint").get("polycoef").split()[1]))
    crank_ratio = max(abs(float(j.get("coef"))) for j in root.find("tendon").iter("joint"))
    psi_open, psi_cap, bar, theta = motor_max()
    worm_max = (psi_cap - psi_open) / (worm_ratio * crank_ratio)

    # --- joints: no finger limits, the worm keeps its range ------------------
    for j in root.iter("joint"):
        name = j.get("name", "")
        if name == "worm":
            j.set("range", bm.fmt((0, worm_max)))
        elif name.startswith(("gear", "f")):
            j.attrib.pop("range", None)
        if name.endswith("_distal"):
            # no straight stop to preload against, so the spring rests at straight
            j.set("springref", "0")
            j.set("stiffness", f"{DISTAL_STIFFNESS:g}")
    for a in root.find("actuator"):
        if a.get("name") == "motor":
            a.set("ctrlrange", bm.fmt((0, worm_max)))

    # --- collisions ------------------------------------------------------------
    for default in root.iter("default"):
        if default.get("class") == "collision":
            default.find("geom").attrib.update({"contype": str(PALM), "conaffinity": str(WORLD)})
    parent = {c: p for p in root.iter() for c in p}
    for j in root.iter("joint"):
        name = j.get("name", "")
        if not name.endswith("_proximal"):
            continue
        f = int(name[1])
        others = sum(b for k, b in FINGER_BIT.items() if k != f)
        for g in parent[j].iter("geom"):
            if g.get("class") == "collision":
                g.set("contype", str(FINGER_BIT[f]))
                g.set("conaffinity", str(WORLD | others))

    # --- grasping-friendly contact settings ---------------------------------------
    option = root.find("option")
    option.set("cone", "elliptic")
    option.set("impratio", "10")
    # without this, soft contacts creep under a steady load: a held 3 kg
    # dumbbell slowly slides off the fingertips
    option.set("noslip_iterations", str(NOSLIP_ITERATIONS))

    # --- a vertical slide so the gripper can go down and up -------------------
    palm = root.find("worldbody").find("body")
    pos = [float(v) for v in palm.get("pos").split()]
    palm.set("pos", bm.fmt(pos[:2] + [pos[2] + START_RAISE]))
    rot = np.zeros(9)
    mujoco.mju_quat2Mat(rot, np.array([float(v) for v in palm.get("quat").split()]))
    axis = rot.reshape(3, 3).T @ np.array([0.0, 0.0, 1.0])  # world z in the palm frame
    lift = ET.Element(
        "joint", name="lift", type="slide", axis=bm.fmt(axis), range=bm.fmt(LIFT_RANGE),
        damping="5", armature="0", frictionloss="0",
    )
    palm.insert(0, lift)
    ET.SubElement(
        root.find("actuator"), "position", name="lift", joint="lift", kp=f"{LIFT_KP:g}",
        dampratio="1", ctrlrange=bm.fmt(LIFT_RANGE), forcerange=bm.fmt((-LIFT_FORCE, LIFT_FORCE)),
    )

    # keyframes would not match the scenes' extra object joint; the default
    # pose (all zeros) is the open gripper at the top
    keyframe = root.find("keyframe")
    if keyframe is not None:
        root.remove(keyframe)

    out = os.path.join(bm.MODELS, "gripper_free.xml")
    ET.indent(tree, "  ")
    tree.write(out, encoding="unicode", xml_declaration=False)
    with open(out) as fp:
        text = fp.read()
    with open(out, "w") as fp:
        fp.write('<?xml version="1.0" ?>\n' + text + "\n")

    with open(os.path.join(bm.MODELS, "scene_ball.xml"), "w") as fp:
        body = BALL.format(r=BALL_RADIUS, m=BALL_MASS, contact=CONTACT)
        fp.write(SCENE.format(name="ball", body=body, assets=""))
    pos, quat, rock_mass = settled_rock()
    with open(os.path.join(bm.MODELS, "scene_rock.xml"), "w") as fp:
        fp.write(SCENE.format(name="rock", body=rock_body(pos, quat), assets=rock_meshes()))

    a = finger_azimuth()
    asset, body = dumbbell(a, upright=True)
    with open(os.path.join(bm.MODELS, "scene_dumbbell.xml"), "w") as fp:
        fp.write(SCENE.format(name="dumbbell", body=body, assets=asset))
    asset, body = dumbbell(a + math.pi / 2)
    with open(os.path.join(bm.MODELS, "scene_dumbbell_lying.xml"), "w") as fp:
        fp.write(SCENE.format(name="dumbbell lying down", body=body, assets=asset))

    return {
        "motor_max": worm_max,
        "max_curl_deg": math.degrees(bar.solve(theta, psi_cap)["bend"]),
        "rock_mass": rock_mass,
    }


if __name__ == "__main__":
    info = build()
    print(f"motor range 0..{info['motor_max']:.3f} rad ({math.degrees(info['motor_max']):.0f} deg); "
          f"tip can curl up to {info['max_curl_deg']:.0f} deg if the base is blocked at once; "
          f"rock {info['rock_mass'] * 1000:.0f} g")

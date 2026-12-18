#!/usr/bin/env python3
"""
Make the ball-grabbing version of the gripper from gripper.xml:

  gripper_free.xml  the gripper with no limits on the finger joints. Only
                    collisions stop the fingers: with the ball, the floor and
                    each other. It also gets a vertical slide ("lift") so it
                    can go down to the ball and back up.
  scene_ball.xml    floor + a ball under the gripper.

Run after build_model.py (export_gripper.py does both).
"""
import math
import os
import xml.etree.ElementTree as ET

import mujoco
import numpy as np

import build_model as bm

HERE = os.path.dirname(os.path.abspath(__file__))

# The motor's own range is kept, so the linkage can never be driven into its
# dead point: even if a finger's base is blocked right away, the four-bar's
# transmission angle stays above this.
MIN_TRANSMISSION_DEG = 25.0
DISTAL_STIFFNESS = 0.3  # N.m/rad, spring that keeps the fingertip straight
LIFT_RANGE = (-0.25, 0.05)  # m, travel of the slide from the start height
LIFT_KP = 3000.0  # N/m
LIFT_FORCE = 60.0  # N
BALL_RADIUS = 0.04  # m
BALL_MASS = 0.06  # kg

# collision groups (bit masks): world 1, palm/drive 16, one bit per finger.
# Each finger hits the world and the other fingers, never itself or the palm
# (its parts overlap at the hinges).
WORLD, PALM = 1, 16
FINGER_BIT = {1: 2, 2: 4, 3: 8}

SCENE = """<mujoco model="gripper and ball">
  <include file="gripper_free.xml"/>

  <statistic center="0 0 0.14" extent="0.35"/>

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
  </asset>

  <worldbody>
    <light pos="0 0 1.5" dir="0 0 -1" directional="true"/>
    <geom name="floor" size="0 0 0.05" type="plane" material="groundplane"/>
    <body name="ball" pos="0 0 {r:g}">
      <freejoint name="ball"/>
      <!-- the model takes masses from group-3 (collision) geoms only -->
      <geom name="ball" type="sphere" size="{r:g}" mass="{m:g}" group="3"
        condim="4" friction="1 0.01 0.001"/>
      <geom name="ball_visual" type="sphere" size="{r:g}" mass="0" group="2"
        contype="0" conaffinity="0" rgba="0.85 0.75 0.1 1"/>
    </body>
  </worldbody>
</mujoco>
"""


def motor_max():
    """Worm angle that turns the crank as far as the linkage safely allows."""
    fingers, bar, _, _ = bm.measure(os.path.join(HERE, "gripper_raw.xml"))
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
    src = os.path.join(HERE, "gripper.xml")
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

    # --- a vertical slide so the gripper can go down and up -------------------
    palm = root.find("worldbody").find("body")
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

    # keyframes would not match the scene's extra ball joint; the default
    # pose (all zeros) is the open gripper at the top
    keyframe = root.find("keyframe")
    if keyframe is not None:
        root.remove(keyframe)

    out = os.path.join(HERE, "gripper_free.xml")
    ET.indent(tree, "  ")
    tree.write(out, encoding="unicode", xml_declaration=False)
    with open(out) as fp:
        text = fp.read()
    with open(out, "w") as fp:
        fp.write('<?xml version="1.0" ?>\n' + text + "\n")
    with open(os.path.join(HERE, "scene_ball.xml"), "w") as fp:
        fp.write(SCENE.format(r=BALL_RADIUS, m=BALL_MASS))

    return {
        "motor_max": worm_max,
        "max_curl_deg": math.degrees(bar.solve(theta, psi_cap)["bend"]),
    }


if __name__ == "__main__":
    info = build()
    print(f"motor range 0..{info['motor_max']:.3f} rad ({math.degrees(info['motor_max']):.0f} deg); "
          f"tip can curl up to {info['max_curl_deg']:.0f} deg if the base is blocked at once")

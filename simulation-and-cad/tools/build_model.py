#!/usr/bin/env python3
"""
Turn onshape-to-robot's gripper_raw.xml into the simulation model:
gripper.xml (the gripper) and scene.xml (gripper + floor + lights).

What it changes:
  * One control: the worm motor. Worm -> 3 gears -> 3 finger cranks, then each
    finger's four-bar moves the fingertip. Every other joint is passive.
  * Gear 1 / Gear 3 in the CAD turn their crank the same way as the gear,
    which meshing gears cannot do (and the opposite of Gear 2). Here every
    gear meshes like a real spur pair: crank and gear turn opposite ways.
  * The three fingers sit in different poses in the CAD. They are all put in
    the same "open" pose (fingertip straight), so they move in step.
  * The gear drives link_1 (the crank, which carries the pinion), not
    phalanx_1: each finger is underactuated. A light spring holds the
    fingertip straight against a stop, so the whole finger swings in at its
    base until the base reaches its stop (or touches an object); then the
    tip curls. This is how this kind of linkage finger behaves.
  * Limits: motor 0 = open (fingers straight); the base stops after
    PROXIMAL_TRAVEL_DEG; motor max = closed, tips curled until the fingers
    are CLOSED_GAP_MM apart (never past the four-bar's dead point).
  * Masses from the meshes (no material in Onshape) at PLA density.
  * Gripper parts do not collide with each other (their convex hulls overlap
    at every joint) but do collide with the floor and other objects.
"""
import math
import os
import xml.etree.ElementTree as ET

import mujoco
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)  # simulation-and-cad/
CAD = os.path.join(ROOT, "cad")  # Onshape export: config, raw model, meshes
MODELS = os.path.join(ROOT, "models")  # built MuJoCo models and URDF
MESH_DIR = os.path.relpath(os.path.join(CAD, "assets"), MODELS)  # from models/

FINGERS = (1, 2, 3)
PLA_DENSITY = 1240  # kg/m^3
OPEN_BEND_DEG = 0.0  # fingertip in line with phalanx_1
MIN_TRANSMISSION_DEG = 35.0  # never curl past this four-bar transmission angle
PROXIMAL_TRAVEL_DEG = 25.0  # finger base swings in this far, then hits its stop
CLOSED_GAP_MM = 3.0  # fully closed: fingers this far apart
DISTAL_STIFFNESS = 0.05  # N.m/rad, spring holding the fingertip straight
DISTAL_PRELOAD_DEG = 30.0  # spring rest angle, this far past the straight stop
PROXIMAL_DAMPING = 0.005  # N.m.s/rad
MOTOR_KP = 10.0  # N.m/rad
MOTOR_ARMATURE = 0.002  # kg.m^2, servo gearbox inertia seen at the output
MOTOR_TORQUE = 0.9  # N.m, about an MG995 at stall
HEIGHT_ABOVE_FLOOR = 0.15  # m, lowest point of the open gripper


def wrap(a):
    return (a + math.pi) % (2 * math.pi) - math.pi


def angle(v):
    return math.atan2(v[1], v[0])


def quat_mul(a, b):
    w1, x1, y1, z1 = a
    w2, x2, y2, z2 = b
    return np.array(
        [
            w1 * w2 - x1 * x2 - y1 * y2 - z1 * z2,
            w1 * x2 + x1 * w2 + y1 * z2 - z1 * y2,
            w1 * y2 - x1 * z2 + y1 * w2 + z1 * x2,
            w1 * z2 + x1 * y2 - y1 * x2 + z1 * w2,
        ]
    )


def fmt(values):
    return " ".join(f"{v:.6g}" for v in values)


class FourBar:
    """Finger linkage in its own plane, A (palm hinge) at the origin.
    A-D phalanx_1, A-B link_1 (crank), B-C link_2, D-C phalanx_2 lever."""

    def __init__(self, AD, AB, BC, DC, branch, tip_offset):
        self.AD, self.AB, self.BC, self.DC = AD, AB, BC, DC
        self.branch = branch
        self.tip_offset = tip_offset  # fingertip direction minus lever angle

    def solve(self, theta, psi):
        D = self.AD * np.array([math.cos(theta), math.sin(theta)])
        a = theta + psi
        B = self.AB * np.array([math.cos(a), math.sin(a)])
        v = D - B
        dist = np.linalg.norm(v)
        if not self.BC - self.DC < dist < self.BC + self.DC:
            return None
        x = (self.BC**2 - self.DC**2 + dist**2) / (2 * dist)
        h = math.sqrt(self.BC**2 - x**2)
        u = v / dist
        C = B + x * u + self.branch * h * np.array([-u[1], u[0]])
        return {
            "theta": theta,
            "alpha": a,
            "lambda": angle(C - B),
            "mu": angle(C - D),
            "bend": wrap(angle(C - D) + self.tip_offset - theta),
            "transmission": math.acos(
                np.dot(B - C, D - C) / np.linalg.norm(B - C) / np.linalg.norm(D - C)
            ),
        }

    def find_psi(self, theta, key, target, lo, hi):
        """Bisection on psi so that solve(theta, psi)[key] == target."""
        f = lambda p: self.solve(theta, p)[key] - target
        flo = f(lo)
        for _ in range(100):
            mid = 0.5 * (lo + hi)
            if (f(mid) > 0) == (flo > 0):
                lo, flo = mid, f(mid)
            else:
                hi = mid
        return 0.5 * (lo + hi)


def measure(model_path):
    """Read the finger geometry and poses from the raw export."""
    m = mujoco.MjModel.from_xml_path(model_path)
    d = mujoco.MjData(m)
    mujoco.mj_forward(m, d)
    jid = lambda n: mujoco.mj_name2id(m, mujoco.mjtObj.mjOBJ_JOINT, n)
    sid = lambda n: mujoco.mj_name2id(m, mujoco.mjtObj.mjOBJ_SITE, n)

    worm = jid("worm")
    worm_point = d.xanchor[worm].copy()
    up = d.xaxis[worm].copy()  # worm axis, oriented toward the fingertips
    tip_side = np.mean([d.xanchor[jid(f"f{f}_distal")] for f in FINGERS], 0)
    if np.dot(tip_side - worm_point, up) < 0:
        up = -up

    fingers = {}
    for f in FINGERS:
        A = d.xanchor[jid(f"f{f}_proximal")]
        radial = A - worm_point
        radial -= np.dot(radial, up) * up
        n = d.xaxis[jid(f"f{f}_proximal")].copy()
        n *= np.sign(np.dot(n, np.cross(radial, up)))
        e1 = np.cross(up, n)
        e1 /= np.linalg.norm(e1)
        to2d = lambda p: np.array([np.dot(p - A, e1), np.dot(p - A, up)])

        B = to2d(d.xanchor[jid(f"f{f}_coupler")])
        D = to2d(d.xanchor[jid(f"f{f}_distal")])
        C = to2d(d.site_xpos[sid(f"closing_f{f}_loop_1")])
        distal_body = m.jnt_bodyid[jid(f"f{f}_distal")]
        geom = next(g for g in range(m.ngeom) if m.geom_bodyid[g] == distal_body)
        tip_dir = angle(to2d(d.geom_xpos[geom]) - D)

        signs = {
            j: float(np.sign(np.dot(d.xaxis[jid(f"{j}")], n)))
            for j in (
                f"f{f}_proximal",
                f"f{f}_crank",
                f"f{f}_coupler",
                f"f{f}_distal",
                f"gear{f}",
            )
        }
        fingers[f] = {
            "lengths": (
                np.linalg.norm(D),
                np.linalg.norm(B),
                np.linalg.norm(C - B),
                np.linalg.norm(C - D),
            ),
            "theta": angle(D),
            "alpha": angle(B),
            "lambda": angle(C - B),
            "mu": angle(C - D),
            "tip_offset": tip_dir - angle(C - D),
            # which of the two assembly modes the CAD is in
            "branch": float(np.sign((D - B)[0] * (C - B)[1] - (D - B)[1] * (C - B)[0])),
            "signs": signs,
        }

    lengths = np.array([fingers[f]["lengths"] for f in FINGERS])
    assert np.ptp(lengths, axis=0).max() < 2e-4, f"fingers differ: {lengths}"
    branches = {fingers[f]["branch"] for f in FINGERS}
    assert len(branches) == 1, "fingers are in different assembly modes"
    bar = FourBar(
        *lengths.mean(0),
        branch=branches.pop(),
        tip_offset=np.mean([fingers[f]["tip_offset"] for f in FINGERS]),
    )
    # check the branch reproduces the CAD
    for f in FINGERS:
        s = bar.solve(fingers[f]["theta"], fingers[f]["alpha"] - fingers[f]["theta"])
        assert abs(wrap(s["mu"] - fingers[f]["mu"])) < 1e-3, "four-bar branch mismatch"

    return fingers, bar, up, worm_point


def ratio(eq, joint1, joint2):
    for e in eq.findall("joint"):
        if e.get("joint1") == joint1 and e.get("joint2") == joint2:
            return float(e.get("polycoef").split()[1])
    raise KeyError(f"no relation {joint1} <- {joint2}")


def finger_bodies(m, f):
    names = (f"f{f}_proximal", f"f{f}_crank", f"f{f}_coupler", f"f{f}_distal")
    return [m.jnt_bodyid[mujoco.mj_name2id(m, mujoco.mjtObj.mjOBJ_JOINT, n)] for n in names]


def body_vertices(m, d, body, stride=3):
    out = []
    for g in range(m.ngeom):
        if m.geom_bodyid[g] == body and m.geom_group[g] == 2 and m.geom_dataid[g] >= 0:
            mesh = m.geom_dataid[g]
            start = m.mesh_vertadr[mesh]
            v = m.mesh_vert[start : start + m.mesh_vertnum[mesh]][::stride]
            out.append(v @ d.geom_xmat[g].reshape(3, 3).T + d.geom_xpos[g])
    return np.concatenate(out)


def finger_gap(m, d):
    """Smallest distance between parts of different fingers (m)."""
    from scipy.spatial import cKDTree

    pts = {
        f: np.concatenate([body_vertices(m, d, b) for b in finger_bodies(m, f)])
        for f in FINGERS
    }
    return min(
        cKDTree(pts[a]).query(pts[b], k=1)[0].min() for a, b in ((1, 2), (2, 3), (1, 3))
    )


def build(raw_path=os.path.join(CAD, "gripper_raw.xml")):
    fingers, bar, up, worm_point = measure(raw_path)

    # Reference (open) pose, shared by the three fingers
    theta_ref = float(np.mean([fingers[f]["theta"] for f in FINGERS]))
    psi_cad = [fingers[f]["alpha"] - fingers[f]["theta"] for f in FINGERS]
    # feasible psi interval around the CAD values
    lo = hi = float(np.mean(psi_cad))
    while bar.solve(theta_ref, lo - 1e-3) is not None:
        lo -= 1e-3
    while bar.solve(theta_ref, hi + 1e-3) is not None:
        hi += 1e-3
    psi_open = bar.find_psi(theta_ref, "bend", math.radians(OPEN_BEND_DEG), lo, hi)
    psi_cap = bar.find_psi(
        theta_ref, "transmission", math.radians(MIN_TRANSMISSION_DEG), psi_open, hi
    )
    ref = bar.solve(theta_ref, psi_open)
    theta_stop = math.radians(PROXIMAL_TRAVEL_DEG)

    parser = ET.XMLParser(target=ET.TreeBuilder(insert_comments=True))
    tree = ET.parse(raw_path, parser)
    root = tree.getroot()
    parent = {c: p for p in root.iter() for c in p}
    joint_el = {j.get("name"): j for j in root.iter("joint") if j.get("name")}
    body_of = {name: parent[el] for name, el in joint_el.items()}
    equality = root.find("equality")

    # --- put every finger in the shared open pose -------------------------
    for f in FINGERS:
        cad, s = fingers[f], fingers[f]["signs"]
        delta = {
            f"f{f}_proximal": ref["theta"] - cad["theta"],
            f"f{f}_crank": (ref["alpha"] - ref["theta"]) - (cad["alpha"] - cad["theta"]),
            f"f{f}_coupler": (ref["lambda"] - ref["alpha"]) - (cad["lambda"] - cad["alpha"]),
            f"f{f}_distal": (ref["mu"] - ref["theta"]) - (cad["mu"] - cad["theta"]),
        }
        for joint, angle_n in delta.items():
            q = s[joint] * wrap(angle_n)
            body = body_of[joint]
            quat = np.array([float(v) for v in body.get("quat").split()])
            body.set("quat", fmt(quat_mul(quat, [math.cos(q / 2), 0, 0, math.sin(q / 2)])))

    # --- gear couplings ----------------------------------------------------
    worm_ratio = ratio(equality, "gear1", "worm")  # gear = worm_ratio * worm
    crank_ratio = abs(ratio(equality, "f1_crank", "gear1"))  # 2.3
    for e in list(equality.findall("joint")):
        if e.get("joint1").endswith("_crank"):
            equality.remove(e)
    tendon = ET.SubElement(root, "tendon")
    for f in FINGERS:
        s = fingers[f]["signs"]
        # The gear meshes with link_1's pinion, so link_1's rotation relative
        # to the palm (not to phalanx_1) is -crank_ratio * gear rotation,
        # measured about the finger axis n:
        #   s_prox*q_prox + s_crank*q_crank + crank_ratio*s_gear*q_gear = 0
        fixed = ET.SubElement(tendon, "fixed", name=f"f{f}_gear_mesh")
        for joint, coef in (
            (f"f{f}_crank", 1.0),
            (f"f{f}_proximal", s[f"f{f}_proximal"] * s[f"f{f}_crank"]),
            (f"gear{f}", crank_ratio * s[f"gear{f}"] * s[f"f{f}_crank"]),
        ):
            ET.SubElement(fixed, "joint", joint=joint, coef=f"{coef:g}")
        ET.SubElement(equality, "tendon", name=f"f{f}_gear_mesh", tendon1=f"f{f}_gear_mesh")
    # stiff equalities: the parts weigh grams, so default (soft) constraints
    # sag visibly under gravity
    for e in equality:
        if e.tag is not ET.Comment:
            e.set("solref", "0.004 1")
            e.set("solimp", "0.99 0.999 0.0001")
    for e in equality.findall("joint"):
        e.set("name", f"{e.get('joint2')}_{e.get('joint1')}")

    # all gears must turn the same way about their finger axis for one worm
    assert len({fingers[f]["signs"][f"gear{f}"] for f in FINGERS}) == 1
    # worm turn per turn of link_1 relative to the palm (closing = positive)
    worm_per_alpha = -fingers[1]["signs"]["gear1"] / crank_ratio / worm_ratio
    if worm_per_alpha < 0:  # flip the worm joint so that closing is positive
        axis = [float(v) for v in joint_el["worm"].get("axis").split()]
        joint_el["worm"].set("axis", fmt(-np.array(axis)))
        for e in equality.findall("joint"):
            if e.get("joint2") == "worm":
                coefs = [float(v) for v in e.get("polycoef").split()]
                coefs[1] = -coefs[1]
                e.set("polycoef", fmt(coefs))
        worm_ratio, worm_per_alpha = -worm_ratio, -worm_per_alpha

    def pose(dtheta, psi):
        """qpos by joint name: phalanx_1 turned dtheta from open, crank at psi."""
        sol = bar.solve(theta_ref + dtheta, psi)
        q = {"worm": (dtheta + psi - psi_open) * worm_per_alpha}
        for f in FINGERS:
            s = fingers[f]["signs"]
            q[f"gear{f}"] = worm_ratio * q["worm"]
            q[f"f{f}_proximal"] = s[f"f{f}_proximal"] * dtheta
            q[f"f{f}_crank"] = s[f"f{f}_crank"] * (psi - psi_open)
            q[f"f{f}_coupler"] = s[f"f{f}_coupler"] * wrap(
                (sol["lambda"] - sol["alpha"]) - (ref["lambda"] - ref["alpha"])
            )
            q[f"f{f}_distal"] = s[f"f{f}_distal"] * wrap(
                (sol["mu"] - sol["theta"]) - (ref["mu"] - ref["theta"])
            )
        return q

    # --- mass, contacts, joint defaults --------------------------------------
    for body in root.iter("body"):
        for inertial in body.findall("inertial"):
            body.remove(inertial)
    compiler = root.find("compiler")
    compiler.set("meshdir", MESH_DIR)  # the model lives in models/
    compiler.set("inertiafromgeom", "true")
    compiler.set("inertiagrouprange", "3 3")  # collision geoms only
    option = ET.Element("option", integrator="implicitfast", timestep="0.002")
    root.insert(list(root).index(compiler) + 1, option)
    for default in root.iter("default"):
        if default.get("class") == "collision":
            default.find("geom").attrib.update(
                {"density": f"{PLA_DENSITY}", "contype": "2", "conaffinity": "1"}
            )
        if default.get("class") == "gripper":
            j = default.find("joint")
            j.attrib.update(
                {
                    "frictionloss": "0.001",
                    "armature": "1e-5",
                    "damping": "0.002",
                    # hard stops: the base and fingertip stops carry the spring load
                    "solreflimit": "0.004 1",
                    "solimplimit": "0.99 0.999 0.0001",
                }
            )
    actuator = root.find("actuator")
    for a in list(actuator):
        actuator.remove(a)

    # --- place it: fingers pointing down, worm axis on the world z axis ------
    palm = root.find("worldbody").find("body")
    target = np.array([0, 0, -1.0])  # `up` (toward the fingertips) goes to -z
    axis = np.cross(up, target)
    if np.linalg.norm(axis) < 1e-9:
        axis = np.array([1.0, 0, 0])
    axis /= np.linalg.norm(axis)
    ang = math.acos(np.clip(np.dot(up, target), -1, 1))
    q_root = np.array([math.cos(ang / 2), *(math.sin(ang / 2) * axis)])
    rot = np.zeros(9)
    mujoco.mju_quat2Mat(rot, q_root)
    rot = rot.reshape(3, 3)
    palm.set("quat", fmt(q_root))
    palm.set("pos", fmt(-rot @ worm_point))  # provisional, height fixed below

    out = os.path.join(MODELS, "gripper.xml")
    ET.indent(tree, "  ")
    tree.write(out, encoding="unicode", xml_declaration=False)

    m = mujoco.MjModel.from_xml_path(out)
    d = mujoco.MjData(m)
    mujoco.mj_forward(m, d)
    # height: lowest point of the open gripper at HEIGHT_ABOVE_FLOOR
    zmin = min(body_vertices(m, d, b, 25)[:, 2].min() for b in range(1, m.nbody))
    pos = -rot @ worm_point + np.array([0, 0, HEIGHT_ABOVE_FLOOR - zmin])
    palm.set("pos", fmt(pos))

    # --- closed pose: base at its stop, tips curled until they nearly touch --
    def gap(psi):
        q = pose(theta_stop, psi)
        for name, value in q.items():
            d.qpos[m.jnt_qposadr[mujoco.mj_name2id(m, mujoco.mjtObj.mjOBJ_JOINT, name)]] = value
        mujoco.mj_kinematics(m, d)
        return finger_gap(m, d) - CLOSED_GAP_MM / 1000

    grid = np.linspace(psi_open, psi_cap, 25)
    psi_closed = psi_cap
    for a, b in zip(grid[:-1], grid[1:]):
        if gap(b) < 0:
            for _ in range(30):
                mid = 0.5 * (a + b)
                a, b = (mid, b) if gap(mid) > 0 else (a, mid)
            psi_closed = a
            break
    motor_max = (theta_stop + psi_closed - psi_open) * worm_per_alpha
    q_open, q_closed = pose(0.0, psi_open), pose(theta_stop, psi_closed)

    # --- limits, springs, motor ------------------------------------------------
    margin = math.radians(3)
    sweep = [pose(0.0, p) for p in np.linspace(psi_open, psi_closed, 200)]
    for name, el in joint_el.items():
        if name == "worm":
            el.set("range", fmt((0, motor_max)))
            el.set("armature", f"{MOTOR_ARMATURE:g}")
        elif name.startswith("gear"):
            el.set("range", fmt(sorted((-margin * np.sign(q_closed[name]), q_closed[name] * 1.02))))
        elif name.endswith("_proximal"):
            s = np.sign(q_closed[name])  # base: open stop .. closing stop
            el.set("range", fmt(sorted((-s * margin, q_closed[name]))))
            el.set("damping", f"{PROXIMAL_DAMPING:g}")
        elif name.endswith("_distal"):
            s = np.sign(q_closed[name])  # tip: straight stop .. curled
            el.set("range", fmt(sorted((0.0, q_closed[name] + s * margin))))
            el.set("stiffness", f"{DISTAL_STIFFNESS:g}")
            el.set("springref", f"{-s * math.radians(DISTAL_PRELOAD_DEG):.6g}")
        elif name in q_open:
            values = [q[name] for q in sweep]
            el.set("range", fmt((min(values) - margin, max(values) + margin)))
    ET.SubElement(
        actuator,
        "position",
        name="motor",
        joint="worm",
        kp=f"{MOTOR_KP:g}",
        dampratio="1",
        ctrlrange=fmt((0, motor_max)),
        forcerange=fmt((-MOTOR_TORQUE, MOTOR_TORQUE)),
    )

    # --- keyframes -------------------------------------------------------------
    order = sorted(range(m.njnt), key=lambda j: m.jnt_qposadr[j])
    names = [mujoco.mj_id2name(m, mujoco.mjtObj.mjOBJ_JOINT, j) for j in order]
    keyframe = ET.SubElement(root, "keyframe")
    for name, q in (("open", q_open), ("closed", q_closed)):
        ET.SubElement(
            keyframe, "key", name=name, qpos=fmt([q[n] for n in names]), ctrl=fmt([q["worm"]])
        )

    ET.indent(tree, "  ")
    tree.write(out, encoding="unicode", xml_declaration=False)
    with open(out) as fp:
        text = fp.read()
    with open(out, "w") as fp:
        fp.write('<?xml version="1.0" ?>\n' + text + "\n")
    with open(os.path.join(MODELS, "scene.xml"), "w") as fp:
        fp.write(SCENE)

    return {
        "motor_range_deg": math.degrees(motor_max),
        "base_travel_deg": PROXIMAL_TRAVEL_DEG,
        "motor_at_base_stop_deg": math.degrees(theta_stop * worm_per_alpha),
        "tip_curl_closed_deg": math.degrees(bar.solve(theta_ref + theta_stop, psi_closed)["bend"]),
        "transmission_closed_deg": math.degrees(
            bar.solve(theta_ref + theta_stop, psi_closed)["transmission"]
        ),
        "q_closed": q_closed,
        "motor_max": motor_max,
    }


SCENE = """<mujoco model="gripper scene">
  <include file="gripper.xml"/>

  <statistic center="0 0 0.22" extent="0.35"/>

  <visual>
    <headlight diffuse="0.6 0.6 0.6" ambient="0.3 0.3 0.3" specular="0 0 0"/>
    <rgba haze="0.15 0.25 0.35 1"/>
    <global azimuth="150" elevation="-20"/>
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
  </worldbody>
</mujoco>
"""


if __name__ == "__main__":
    for key, value in build().items():
        print(f"{key}: {value}")

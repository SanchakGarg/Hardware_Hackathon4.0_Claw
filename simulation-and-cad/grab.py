#!/usr/bin/env python3
"""
Watch the gripper go down, grab an object and lift it (MuJoCo viewer).

    pip install mujoco
    python grab.py                          # 80 mm ball
    python grab.py --object rock            # irregular rock
    python grab.py --object dumbbell        # 3 kg dumbbell standing on end
    python grab.py --object dumbbell_lying  # the same dumbbell lying down
    python grab.py --ball-diameter 50       # another ball size (mm)
    python grab.py --object rock --rotate 90      # rock turned 90 degrees
    python grab.py --object dumbbell --mass 1     # lighter dumbbell (kg)
    python grab.py --manual                 # drive the "lift" and "motor" sliders yourself
    python grab.py --no-viewer              # run without a window, print the result

The scenes use models/gripper_free.xml: the finger joints have no limits, so
only collisions (object, floor, the other fingers) stop the fingers. Press
Backspace in the viewer to reset and watch the grab again.
"""
import argparse
import math
import os

import mujoco
import mujoco.viewer
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
MODELS = os.path.join(HERE, "models")

# How each object is grabbed:
#   clearance  fingertips stop this far above the floor (m)
#   depth      or: go down until the top of the object is this far below the
#              finger hinges (m), deep in the hand (the palm is 17 mm below them)
#   preshape   motor position before going down, as a share of fully closed
#              (the lying dumbbell needs the fingers upright to fit between its heads)
OBJECTS = {
    "ball": {"clearance": 0.015, "preshape": 0.0},
    "rock": {"clearance": 0.015, "preshape": 0.0},
    "dumbbell": {"depth": 0.04, "preshape": 0.0},
    "dumbbell_lying": {"clearance": 0.008, "preshape": 0.6},
}

# (start, end) seconds of each step of the automatic grab
PRESHAPE = (0.3, 1.0)
DESCEND = (1.0, 3.0)
CLOSE = (3.0, 5.0)
LIFT = (5.5, 7.5)
LOWER = (13.5, 15.5)
OPEN = (16.0, 17.0)
RISE = (17.0, 19.0)
FULLY_OPEN = (19.0, 20.0)
END = 21.0


def ease(t, span, a, b):
    """Smooth move from a to b during span."""
    u = min(max((t - span[0]) / (span[1] - span[0]), 0.0), 1.0)
    return a + (b - a) * 0.5 * (1 - math.cos(math.pi * u))


def load(name, ball_diameter_mm=80.0, rotate_deg=0.0, mass_kg=None):
    spec = mujoco.MjSpec.from_file(os.path.join(MODELS, f"scene_{name}.xml"))
    body = spec.body("object")
    if name == "ball":
        r = ball_diameter_mm / 2000
        for g in ("ball", "ball_visual"):
            spec.geom(g).size = [r, 0, 0]
        body.pos = [0, 0, r]
    if rotate_deg:
        # turn the object about the vertical line through its centre of mass
        m = spec.compile()
        d = mujoco.MjData(m)
        mujoco.mj_forward(m, d)
        com = d.xipos[m.body("object").id]
        a = math.radians(rotate_deg)
        turn = np.array([math.cos(a / 2), 0, 0, math.sin(a / 2)])
        rz = np.array([[math.cos(a), -math.sin(a)], [math.sin(a), math.cos(a)]])
        pos = np.array(body.pos, float)
        pos[:2] = com[:2] + rz @ (pos[:2] - com[:2])
        body.pos = pos
        quat = np.zeros(4)
        mujoco.mju_mulQuat(quat, turn, np.array(body.quat, float))
        body.quat = quat
    if mass_kg:
        geoms = [g for g in body.geoms if g.group == 3]  # these carry the mass
        m = spec.compile()
        scale = mass_kg / m.body_mass[m.body("object").id]
        for g in geoms:
            if g.mass:
                g.mass *= scale
            else:
                g.density *= scale
    model = spec.compile()
    return model, mujoco.MjData(model)


def height_range(model, data, geoms):
    """Lowest and highest point of these geoms (mesh vertices, else bounding boxes)."""
    mujoco.mj_forward(model, data)
    corners = np.array([[x, y, z] for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)])
    low, high = np.inf, -np.inf
    for g in geoms:
        if model.geom_type[g] == mujoco.mjtGeom.mjGEOM_MESH:
            mesh = model.geom_dataid[g]
            start, count = model.mesh_vertadr[mesh], model.mesh_vertnum[mesh]
            points = model.mesh_vert[start : start + count]
        else:
            points = model.geom_aabb[g, :3] + corners * model.geom_aabb[g, 3:]
        z = points @ data.geom_xmat[g].reshape(3, 3)[2] + data.geom_xpos[g][2]
        low, high = min(low, z.min()), max(high, z.max())
    return low, high


def collision_geoms(model, gripper):
    """Collision geoms (group 3) of the gripper, or else of the object."""
    obj = model.body("object").id
    return [g for g in range(model.ngeom) if model.geom_group[g] == 3
            and (model.geom_bodyid[g] not in (0, obj) if gripper else model.geom_bodyid[g] == obj)]


def make_controller(model, data, name):
    motor, lift = model.actuator("motor").id, model.actuator("lift").id
    closed = model.actuator_ctrlrange[motor, 1]
    pre = OBJECTS[name]["preshape"] * closed
    # how far to go down: measured with the fingers in their pre-shape
    mujoco.mj_resetData(model, data)
    worm = model.jnt_qposadr[model.joint("worm").id]
    data.ctrl[motor] = pre
    for _ in range(int(1.0 / model.opt.timestep)):
        mujoco.mj_step(model, data)
    if "depth" in OBJECTS[name]:
        hinge = data.xanchor[model.joint("f1_proximal").id][2]
        top = height_range(model, data, collision_geoms(model, gripper=False))[1]
        down = top + OBJECTS[name]["depth"] - hinge
    else:
        low = height_range(model, data, collision_geoms(model, gripper=True))[0]
        down = -(low - OBJECTS[name]["clearance"])
    mujoco.mj_resetData(model, data)

    def control(m, d):
        t = d.time
        if t < LOWER[0]:
            height = ease(t, DESCEND, 0, down) if t < LIFT[0] else ease(t, LIFT, down, 0)
        elif t < RISE[0]:
            height = ease(t, LOWER, 0, down)
        else:
            height = ease(t, RISE, down, 0)
        if t < CLOSE[0]:
            grip = ease(t, PRESHAPE, 0, pre)
        elif t < OPEN[0]:
            grip = ease(t, CLOSE, pre, closed)
        elif t < FULLY_OPEN[0]:
            grip = ease(t, OPEN, closed, pre)
        else:
            grip = ease(t, FULLY_OPEN, pre, 0)
        d.ctrl[lift] = height
        d.ctrl[motor] = grip

    return control, down


def main():
    parser = argparse.ArgumentParser(description="Grab an object with the gripper in MuJoCo.")
    parser.add_argument("--object", choices=sorted(OBJECTS), default="ball")
    parser.add_argument("--ball-diameter", type=float, default=80.0, help="mm (ball only)")
    parser.add_argument("--rotate", type=float, default=0.0, help="turn the object (degrees)")
    parser.add_argument("--mass", type=float, help="object mass in kg (default: as in the scene)")
    parser.add_argument("--manual", action="store_true", help="drive the sliders yourself")
    parser.add_argument("--no-viewer", action="store_true", help="run without a window")
    args = parser.parse_args()

    model, data = load(args.object, args.ball_diameter, args.rotate, args.mass)
    obj = model.body("object").id
    print(f"{args.object}: {model.body_mass[obj] * 1000:.0f} g")

    if args.manual:
        print('Use the "lift" slider (negative = down) and the "motor" slider '
              "(0 = open) in the Control panel on the right.")
    else:
        control, down = make_controller(model, data, args.object)
        mujoco.set_mjcb_control(control)
        print(f"Automatic grab: down {-down * 1000:.0f} mm, close, lift, hold, put it back, open.")

    if args.no_viewer:
        if args.manual:
            parser.error("--manual needs the viewer")
        mujoco.mj_resetData(model, data)
        mujoco.mj_forward(model, data)
        start = data.xipos[obj][2]
        held = None
        while data.time < END:
            mujoco.mj_step(model, data)
            if held is None and data.time >= LOWER[0]:
                held = data.xipos[obj][2] - start
        print(f"Lifted {max(held, 0) * 1000:.0f} mm off the floor while held "
              f"({'grabbed' if held > 0.05 else 'NOT grabbed'}).")
        return

    mujoco.viewer.launch(model, data)


if __name__ == "__main__":
    main()

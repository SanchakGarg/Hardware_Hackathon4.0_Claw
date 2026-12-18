#!/usr/bin/env python3
"""
Watch the gripper go down, grab a ball and lift it (MuJoCo viewer).

    pip install mujoco
    python grab_ball.py                      # automatic grab, 80 mm ball
    python grab_ball.py --ball-diameter 50   # try another ball size (mm)
    python grab_ball.py --manual             # drive the "lift" and "motor" sliders yourself
    python grab_ball.py --no-viewer          # run the grab without a window, print the result

This uses scene_ball.xml / gripper_free.xml: the finger joints have no limits,
so only collisions (ball, floor, the other fingers) stop the fingers. Press
Backspace in the viewer to reset and watch the grab again.
"""
import argparse
import math
import os

import mujoco
import mujoco.viewer
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
CLEARANCE = 0.015  # m, fingertips stop this far above the floor

# (start, end) seconds of each step of the automatic grab
DESCEND = (0.5, 2.5)
CLOSE = (2.5, 4.5)
LIFT = (5.0, 7.0)
LOWER = (13.0, 15.0)
OPEN = (15.5, 17.0)
RISE = (17.5, 19.5)
END = 21.0


def ease(t, span, a, b):
    """Smooth move from a to b during span."""
    u = min(max((t - span[0]) / (span[1] - span[0]), 0.0), 1.0)
    return a + (b - a) * 0.5 * (1 - math.cos(math.pi * u))


def load(ball_diameter_mm):
    spec = mujoco.MjSpec.from_file(os.path.join(HERE, "scene_ball.xml"))
    r = ball_diameter_mm / 2000
    for name in ("ball", "ball_visual"):
        spec.geom(name).size = [r, 0, 0]
    spec.body("ball").pos = [0, 0, r]
    model = spec.compile()
    return model, mujoco.MjData(model)


def lowest_gripper_point(model, data):
    """Height of the gripper's lowest point (collision meshes)."""
    mujoco.mj_forward(model, data)
    ball = model.body("ball").id
    zmin = np.inf
    for g in range(model.ngeom):
        if model.geom_type[g] != mujoco.mjtGeom.mjGEOM_MESH or model.geom_bodyid[g] == ball:
            continue
        mesh = model.geom_dataid[g]
        start, count = model.mesh_vertadr[mesh], model.mesh_vertnum[mesh]
        v = model.mesh_vert[start : start + count] @ data.geom_xmat[g].reshape(3, 3).T
        zmin = min(zmin, (v[:, 2] + data.geom_xpos[g][2]).min())
    return zmin


def make_controller(model, data):
    motor, lift = model.actuator("motor").id, model.actuator("lift").id
    closed = model.actuator_ctrlrange[motor, 1]
    down = -(lowest_gripper_point(model, data) - CLEARANCE)

    def control(m, d):
        t = d.time
        if t < LOWER[0]:
            height = ease(t, DESCEND, 0, down) if t < LIFT[0] else ease(t, LIFT, down, 0)
        elif t < RISE[0]:
            height = ease(t, LOWER, 0, down)
        else:
            height = ease(t, RISE, down, 0)
        grip = ease(t, CLOSE, 0, closed) if t < OPEN[0] else ease(t, OPEN, closed, 0)
        d.ctrl[lift] = height
        d.ctrl[motor] = grip

    return control, down


def main():
    parser = argparse.ArgumentParser(description="Grab a ball with the gripper in MuJoCo.")
    parser.add_argument("--ball-diameter", type=float, default=80.0, help="mm (default 80)")
    parser.add_argument("--manual", action="store_true", help="drive the sliders yourself")
    parser.add_argument("--no-viewer", action="store_true", help="run without a window")
    args = parser.parse_args()

    model, data = load(args.ball_diameter)
    ball = model.body("ball").id
    print(f"Ball: {args.ball_diameter:.0f} mm, {model.body_mass[ball] * 1000:.0f} g")

    if args.manual:
        print('Use the "lift" slider (negative = down) and the "motor" slider '
              "(0 = open) in the Control panel on the right.")
    else:
        control, down = make_controller(model, data)
        mujoco.set_mjcb_control(control)
        print(f"Automatic grab: down {-down * 1000:.0f} mm, close, lift, hold, put it back, open.")

    if args.no_viewer:
        if args.manual:
            parser.error("--manual needs the viewer")
        mujoco.mj_resetData(model, data)
        held = None
        while data.time < END:
            mujoco.mj_step(model, data)
            if held is None and data.time >= LOWER[0]:
                held = data.xpos[ball][2] - args.ball_diameter / 2000
        print(f"Ball lifted {held * 1000:.0f} mm off the floor while held "
              f"({'grabbed' if held > 0.05 else 'NOT grabbed'}).")
        return

    mujoco.viewer.launch(model, data)


if __name__ == "__main__":
    main()

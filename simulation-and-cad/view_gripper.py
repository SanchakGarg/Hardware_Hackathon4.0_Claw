#!/usr/bin/env python3
"""
Open the gripper in the MuJoCo viewer.

    pip install mujoco
    python view_gripper.py          # drive it yourself with the "motor" slider
    python view_gripper.py --demo   # the motor opens and closes on its own

The only control is the worm motor (right panel > Control > motor):
0 = open. Turning it up first swings the fingers in at their base until the
base stops, then curls the fingertips; the maximum is fully closed.
"""
import argparse
import math
import os

import mujoco
import mujoco.viewer

HERE = os.path.dirname(os.path.abspath(__file__))


def main():
    parser = argparse.ArgumentParser(description="View the gripper in MuJoCo.")
    parser.add_argument(
        "--demo", action="store_true", help="open and close the gripper automatically"
    )
    parser.add_argument(
        "--period", type=float, default=4.0, help="seconds per open/close cycle (--demo)"
    )
    args = parser.parse_args()

    model = mujoco.MjModel.from_xml_path(os.path.join(HERE, "models", "scene.xml"))
    data = mujoco.MjData(model)
    mujoco.mj_resetDataKeyframe(model, data, model.key("open").id)

    motor = model.actuator("motor").id
    low, high = model.actuator_ctrlrange[motor]
    print(f"Motor range: {low:.2f} to {high:.2f} rad (0 = open, {high:.2f} = closed)")

    if args.demo:

        def control(m, d):
            phase = 2 * math.pi * d.time / args.period
            d.ctrl[motor] = low + (high - low) * 0.5 * (1 - math.cos(phase))

        mujoco.set_mjcb_control(control)
    else:
        print('Drag the "motor" slider in the Control panel (right side) to move the gripper.')

    mujoco.viewer.launch(model, data)


if __name__ == "__main__":
    main()

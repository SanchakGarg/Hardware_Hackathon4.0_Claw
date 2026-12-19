"""Payload test: pick up the object with increasing mass, find the heaviest that doesn't slip.
Usage: .venv/bin/python weight_test.py [ball|box] [friction] [motor_torque_Nm]
Defaults: ball, friction 1.0 (rubbery), torque 1.0 N.m (MG995 stall).
The ball gets caged (friction barely matters); the box is held by friction alone."""
import sys
import numpy as np
import mujoco
from objects import load

OBJECT = sys.argv[1] if len(sys.argv) > 1 else "ball"
FRICTION = float(sys.argv[2]) if len(sys.argv) > 2 else 1.0
TORQUE = float(sys.argv[3]) if len(sys.argv) > 3 else 1.0
UP, OPEN, CLOSED = 0.08, -10.0, 7.0
SLIP_MM = 15  # object dropping more than this relative to the gripper = fail

m, d0, GRASP_LIFT = load(OBJECT)
qpos0 = d0.qpos.copy()
obj = m.geom(OBJECT).id
body = m.body(OBJECT).id
m.geom_friction[obj, 0] = FRICTION
m.actuator_forcerange[m.actuator("worm").id] = [-TORQUE, TORQUE]
W, L = m.actuator("worm").id, m.actuator("lift").id
lift_q = m.jnt_qposadr[m.joint("lift").id]
obj_z = m.jnt_qposadr[m.joint(OBJECT).id] + 2


def holds(mass):
    """Pick up the object at this mass; True if it is still in the grip after a 3 s hold."""
    m.body_inertia[body] *= mass / m.body_mass[body]
    m.body_mass[body] = mass
    d = mujoco.MjData(m)
    d.qpos[:] = qpos0

    def go(worm, lift, secs):
        w0, l0, n = d.ctrl[W], d.ctrl[L], int(secs / m.opt.timestep)
        for k in range(n):
            a = min(1, (k + 1) / (0.6 * n))
            d.ctrl[W], d.ctrl[L] = w0 + (worm - w0) * a, l0 + (lift - l0) * a
            mujoco.mj_step(m, d)

    go(OPEN, 0.05, 1.5)
    go(OPEN, GRASP_LIFT, 1.5)
    go(CLOSED, GRASP_LIFT, 2.5)
    rel_grasp = d.qpos[obj_z] - d.qpos[lift_q]
    go(CLOSED, UP, 2.0)
    go(CLOSED, UP, 3.0)
    if np.isnan(d.qpos).any():
        return False
    slip = (rel_grasp - (d.qpos[obj_z] - d.qpos[lift_q])) * 1000
    return slip < SLIP_MM


assert holds(0.05), "can't even hold 50 g - check the setup"
lo, hi = 0.05, 0.1
while holds(hi):  # grow until it fails
    lo, hi = hi, hi * 2
    if hi > 50:
        sys.exit(f"held {lo:.1f} kg - stopping (lift motor / solver limits, not the grip)")
for _ in range(7):  # bisect
    mid = (lo + hi) / 2
    lo, hi = (mid, hi) if holds(mid) else (lo, mid)

print(f"{OBJECT}, friction {FRICTION}, motor torque {TORQUE} N.m -> max payload ~{lo * 1000:.0f} g "
      f"(fails at {hi * 1000:.0f} g)")

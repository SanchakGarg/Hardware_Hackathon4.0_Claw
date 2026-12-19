"""Open the gripper in the MuJoCo viewer for manual control.
Usage: .venv/bin/python view.py [ball|box|egg|can|bottle|cube|capsule]
Sliders: 'worm' (-12 open .. +7 closed), 'lift' (gripper height; ball -0.145, box -0.115)."""
import sys
import mujoco
import mujoco.viewer
from objects import load

m, d, _ = load(sys.argv[1] if len(sys.argv) > 1 else "ball")

# Start with the fingers open, ready to lower over the object
d.ctrl[m.actuator("worm").id] = -10
for _ in range(2000):
    mujoco.mj_step(m, d)

mujoco.viewer.launch(m, d)

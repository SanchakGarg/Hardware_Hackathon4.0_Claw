"""Pick-and-place demo: open, lower, grasp, lift, hold, put down, release — on a loop.
Usage: .venv/bin/python pick.py [object|all] [mass_kg] [friction] [motor_torque_Nm]
  objects: ball box egg can bottle cube capsule; 'all' picks each one in turn
  e.g. pick.py box 1.4 0.5   -> watch the weight_test.py limit case
Add an .mp4 path as the last argument to record one full cycle instead (needs ffmpeg):
  pick.py all ~/Desktop/sim-demo.mp4
The script drives the sliders; close the window to stop."""
import sys
import subprocess
import numpy as np
import mujoco
import mujoco.viewer
from objects import load, place, GRASP_LIFT as LIFTS

VIDEO = sys.argv.pop() if sys.argv[-1].endswith(".mp4") else None
OBJECT = sys.argv[1] if len(sys.argv) > 1 else "ball"
SHOW = list(LIFTS) if OBJECT == "all" else [OBJECT]
OBJECT = SHOW[0]
m, d, GRASP_LIFT = load(OBJECT)
obj, body = m.geom(OBJECT).id, m.body(OBJECT).id
if len(sys.argv) > 2:  # same knobs as weight_test.py
    mass = float(sys.argv[2])
    m.body_inertia[body] *= mass / m.body_mass[body]
    m.body_mass[body] = mass
if len(sys.argv) > 3:
    m.geom_friction[obj, 0] = float(sys.argv[3])
if len(sys.argv) > 4:
    t = float(sys.argv[4])
    m.actuator_forcerange[m.actuator("worm").id] = [-t, t]
print(f"{OBJECT}: {m.body_mass[body]:.3f} kg, friction {m.geom_friction[obj, 0]}, "
      f"motor {m.actuator_forcerange[m.actuator('worm').id][1]} N.m")
OPEN, CLOSED = -10.0, 7.0  # worm angle (rad); closing stalls on the ball at the 1 N.m cap
UP = 0.08

# (time s, worm, lift) keyframes, linearly interpolated; the cycle repeats
KEYS = np.array([
    (0.0, OPEN, 0.05),
    (1.5, OPEN, 0.05),
    (3.0, OPEN, GRASP_LIFT),   # lower around the object
    (3.5, OPEN, GRASP_LIFT),
    (5.5, CLOSED, GRASP_LIFT), # grasp
    (6.0, CLOSED, GRASP_LIFT),
    (8.0, CLOSED, UP),         # lift
    (10.0, CLOSED, UP),        # hold
    (12.0, CLOSED, GRASP_LIFT),# put down
    (14.0, OPEN, GRASP_LIFT),  # release
    (15.5, OPEN, 0.05),        # back up
])
PERIOD = KEYS[-1, 0]

worm, lift = m.actuator("worm").id, m.actuator("lift").id
GRASP = KEYS[:, 2] == GRASP_LIFT  # keyframes at the object's grasp height
cycle = 0


def control(m, d):
    global cycle
    if len(SHOW) > 1 and int(d.time // PERIOD) != cycle:  # 'all': next object, gripper is up and open
        cycle = int(d.time // PERIOD)
        name = SHOW[cycle % len(SHOW)]
        place(m, d, name)
        mujoco.mj_forward(m, d)  # refresh contacts, else the old ones fling the moved objects
        KEYS[GRASP, 2] = LIFTS[name]
        print("picking", name)
    t = d.time % PERIOD
    d.ctrl[worm] = np.interp(t, KEYS[:, 0], KEYS[:, 1])
    d.ctrl[lift] = np.interp(t, KEYS[:, 0], KEYS[:, 2])


mujoco.set_mjcb_control(control)
if not VIDEO:
    mujoco.viewer.launch(m, d)
    sys.exit()

# Headless recording: 30 fps, one cycle per object, piped to ffmpeg
W, H, FPS = 1280, 720, 30
m.vis.global_.offwidth, m.vis.global_.offheight = W, H
cam = mujoco.MjvCamera()
cam.azimuth, cam.elevation, cam.distance, cam.lookat = 150, -15, 0.65, (0.02, 0, 0.15)
ffmpeg = subprocess.Popen(["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgb24",
                           "-s", f"{W}x{H}", "-r", str(FPS), "-i", "-", "-pix_fmt", "yuv420p", VIDEO],
                          stdin=subprocess.PIPE)
with mujoco.Renderer(m, H, W) as r:
    while d.time < PERIOD * len(SHOW):
        t_next = d.time + 1 / FPS
        while d.time < t_next:
            mujoco.mj_step(m, d)
        r.update_scene(d, cam)
        ffmpeg.stdin.write(r.render().tobytes())
ffmpeg.stdin.close()
ffmpeg.wait()
print("saved", VIDEO)

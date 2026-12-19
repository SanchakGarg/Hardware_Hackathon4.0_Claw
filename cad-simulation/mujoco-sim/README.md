# Adaptive 3-finger gripper — MuJoCo sim

Worm-driven, underactuated 3-finger gripper exported from Onshape with
[onshape-to-robot](https://github.com/Rhoban/onshape-to-robot), on an x/y/z gantry.

## Setup

```sh
cd mujoco-sim
python3.12 -m venv .venv            # Python 3.12 (3.15 breaks onshape-to-robot's deps)
.venv/bin/pip install -r requirements.txt
```

## Run

| Command | What it does |
|---|---|
| `.venv/bin/python view.py [object]` | Viewer with sliders: `worm` (-12 open .. +7 closed), `move_x`, `move_y`, `lift` |
| `.venv/bin/python pick.py [object\|all] [mass_kg] [friction] [torque_Nm]` | Scripted pick-and-place loop; `all` picks each object in turn |
| `.venv/bin/python pick.py all ~/Desktop/sim-demo.mp4` | Records one full cycle to video (needs ffmpeg) |
| `.venv/bin/python weight_test.py [object] [friction] [torque_Nm]` | Finds the heaviest object the grip holds (headless) |

Objects: `ball box egg can bottle cube capsule`. Grasp heights (`lift` slider) are in `objects.py`.

## Model

- **Drive:** servo → single-start worm → three 30T gears (30:1) → 13T pinion on each `link_1` (30/13). Net worm → `link_1` = 13:1.
- **Adaptive fingers:** finger bases are passive; each finger is a closed four-bar (`closing_*` mates). Tips have a light spring and 0–90° limits, so the finger swings as a unit until the base touches, then the tip curls in.
- **Motor:** worm position actuator capped at 1 N·m (MG995 stall).
- **Mass:** 0.511 kg, computed from meshes (density 1000 ≈ PLA) since the Onshape parts have no material.
- **Objects:** ball 90 mm (100 g, gets caged), box 60×60×120 mm (100 g, friction grip), egg (60 g), can (350 g), bottle (500 g), cube 60 mm (50 g), upright capsule (80 g). `objects.py` puts the chosen one under the gripper and parks the rest.

Sim payloads at 1 N·m: ball ≈ 11.75 kg (caged), box ≈ 3.5 kg (μ=1.0) / ≈ 1.4 kg (μ=0.5).
These are grip limits only — parts are rigid in sim. The clamp puts ~680 N on each gear tooth,
several times what module-1 PLA teeth survive: use a gentler squeeze or stronger gears.

## Re-export from Onshape

```sh
cp .env.example .env                 # add your Onshape API keys
.venv/bin/python export.py robot     # MuJoCo  -> robot/robot.xml (scene.xml is kept)
```

`export.py` roots the tree at the part fixed in Onshape. Post-export fixes run automatically:
`robot/postprocess.sh` (mass, pose, gantry, collisions, slider ranges) and `robot/fix_fingers.py`
(gear drives `link_1` relative to the palm; Onshape can't express that coupling).


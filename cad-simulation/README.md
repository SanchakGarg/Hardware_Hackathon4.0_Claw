<div align="center">

# Claw: CAD and simulation

**The three-finger worm-drive gripper, as a STEP assembly, printable STLs and a MuJoCo simulation.**

<img src="docs/gripper.png" alt="The gripper assembly from three angles" width="820">

[**STEP file**](cad/gripper.step) &nbsp;|&nbsp; [**Onshape**](https://cad.onshape.com/documents/689395a4fb04c61b59f785c5/w/44ff1aece244cf56c4ff6745/e/019875996c18ca3de65d2a07) &nbsp;|&nbsp; [STL parts](cad/assets) &nbsp;|&nbsp; [Simulation](mujoco-sim) &nbsp;|&nbsp; [Back to the project](../README.md)

</div>

---

## What's here

| Path | Contents |
|---|---|
| [`cad/gripper.step`](cad/gripper.step) | The whole assembly as STEP (AP242), for any CAD program |
| [`cad/assets/`](cad/assets) | An STL of every part, ready to print (+ `.part` metadata) |
| [`mujoco-sim/`](mujoco-sim) | MuJoCo simulation: pick-and-place on a gantry, payload test, 7 test objects |
| [`docs/`](docs) | Pictures, diagrams and simulation recordings used in these READMEs |

## The STEP file

[`cad/gripper.step`](cad/gripper.step) is the whole Onshape assembly "CAD" from the document "Gripper - Hackathon", exported as STEP AP242. It opens in Fusion, SolidWorks, FreeCAD, Onshape and most other CAD programs, with every part in place and named as in Onshape.

STEP has no way to store mates, so it's a static assembly. The movable model, with its mates, lives in [Onshape](https://cad.onshape.com/documents/689395a4fb04c61b59f785c5/w/44ff1aece244cf56c4ff6745/e/019875996c18ca3de65d2a07).

## How it moves

<p align="center"><img src="docs/drivetrain.svg" alt="Drive train: MG995 servo turns a single-start worm, which drives three 30-tooth gears (30:1), each turning a 13-tooth pinion on a finger link (30:13), which moves the three fingers" width="100%"></p>

- The servo turns the worm, and the worm turns all three gears together, so all three fingers close at once. A worm can't be turned backwards by its gear, so the grip holds with the power off.
- Each finger is a closed four-bar linkage with a sprung tip. The finger swings in as one piece until its base touches the object, then the tip curls around it.

## Parts

| Part (STL) | Qty | What it is |
|---|---|---|
| `gripper_mount` | 1 | Round top plate that bolts to the arm |
| `palm_1` | 1 | Base the fingers pivot on |
| `standoff_1` | 3 | Pillars between the mount and the palm |
| `worm_1__mx28_retain_1_solid1` | 1 | Worm on the servo shaft |
| `gear_30x4_1` | 3 | 30-tooth gears, one per finger |
| `link_1_1`, `link_2_1` | 3 each | Finger linkage bars |
| `phalanx_1_1`, `phalanx_2_1` | 3 each | Finger segments: base and tip |
| `part_1`, `part_1__2` | 1 each | Unnamed parts in the Onshape model |

The servo itself (MG995) is in the STEP for reference, and isn't printed.

## Simulation

[`mujoco-sim/`](mujoco-sim) simulates the gripper on an x/y/z gantry, picking up seven test objects, and measures the heaviest load it can hold. Setup and commands are in its [README](mujoco-sim/README.md).

**Picking up a ball:** lower, close, lift, hold, put down, open.

<p align="center"><img src="docs/sim-pick-ball.gif" alt="Simulation: the gripper picks up a ball, lifts it, puts it down and lets go" width="600"></p>

**All seven objects at 3× speed:** ball, box, egg, can, bottle, cube and capsule.

<p align="center"><img src="docs/sim-all-objects.gif" alt="Simulation at 3x speed: the gripper picks up and puts down a ball, box, egg, can, bottle, cube and capsule in turn" width="480"></p>

The full-speed recording is in [`docs/sim-demo.mp4`](docs/sim-demo.mp4). It was made with `pick.py all <file>.mp4` (camera pulled back a little).

An older simulation and a URDF are in the git history, up to commit `deb1596`.

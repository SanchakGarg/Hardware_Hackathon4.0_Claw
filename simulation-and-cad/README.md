# Gripper: CAD, MuJoCo simulation and URDF

Three-finger worm-drive gripper, exported from the Onshape document
"Gripper - Hackathon" (assembly "CAD") with onshape-to-robot.

## CAD

The CAD lives in Onshape:
https://cad.onshape.com/documents/689395a4fb04c61b59f785c5/w/44ff1aece244cf56c4ff6745/e/019875996c18ca3de65d2a07

`assets/` holds every part exported from it as STL (with onshape-to-robot's
`.part` metadata). To pull the CAD again and rebuild everything here (models,
URDF, zip), set ONSHAPE_API, ONSHAPE_ACCESS_KEY and ONSHAPE_SECRET_KEY, then:

```
pip install onshape-to-robot mujoco scipy
python3 export_gripper.py
```

`gripper_mujoco.zip` is the ready-to-share bundle: models, URDF, viewer
scripts and meshes, without the build scripts.

## Run

```
pip install mujoco
python view_gripper.py          # move the "motor" slider (right panel > Control)
python view_gripper.py --demo   # opens and closes on its own
```

On macOS use plain `python` (not `mjpython`).

To watch it go down, grab a ball and lift it:

```
python grab_ball.py                      # 80 mm ball
python grab_ball.py --ball-diameter 50   # another size, in mm
python grab_ball.py --manual             # "lift" and "motor" sliders
```

Backspace in the viewer resets and replays the grab.

## Files

- `scene.xml`: the gripper above a floor. Open this one.
- `gripper.xml`: the gripper alone, to include in other scenes.
- `gripper.urdf`: the same gripper as a URDF (see below).
- `assets/`: the part meshes (STL) from Onshape.
- `view_gripper.py`: opens the MuJoCo viewer.
- `scene_ball.xml`, `gripper_free.xml`, `grab_ball.py`: the ball-grabbing
  version (see below).
- `export_gripper.py`, `config.json`: pull from Onshape and run the steps below.
- `gripper_raw.xml`: onshape-to-robot's raw output.
- `build_model.py`, `make_urdf.py`, `make_ball_scene.py`: turn the raw export
  into `gripper.xml` + `scene.xml`, `gripper.urdf`, and the ball scene.

## How it moves

There is one control, `motor` (the worm, on the servo), from 0 (open) to
4.05 rad (about 232 degrees, closed). The worm turns the three gears (ratio
0.1), and each gear turns the pinion on one finger's link_1 (ratio 2.3).
link_1 turns on the same axis as the finger base (phalanx_1), and drives the
fingertip (phalanx_2) through the four-bar link_1 / link_2 / phalanx_2.

Each finger is underactuated, like the real mechanism: a light spring holds
the fingertip straight against a stop, so as the motor turns:

1. motor 0 to about 109 degrees: the whole finger swings in at its base, tip
   straight, until the base reaches its stop (25 degrees);
2. motor 109 to 232 degrees: the tip curls (to about 58 degrees), until the
   fingers are 3 mm apart.

If a finger touches an object before its base stop, the tip starts curling
around it early.

Limits: the motor and its slider stop at that range; the base stops at 0 and
25 degrees, the tip at straight and fully curled; the closed position stays
well clear of the four-bar's dead point. Keyframes `open` and `closed` are in
the viewer's Key panel.

## Grabbing a ball (scene_ball.xml)

`gripper_free.xml` is the same gripper with these changes:

- **No finger joint limits.** The finger base and tip turn freely, and
  collisions stop them: the ball, the floor, and the other fingers (a finger's
  own parts and the palm don't collide with it, because they overlap at the
  hinges). The tip spring rests at straight (0.3 N.m/rad), since there is no
  stop to preload it against.
- **The motor keeps a range:** 0 to 3.29 rad (189 degrees). That is as far as
  the four-bar can go if a finger's base is blocked straight away, while its
  transmission angle stays above 25 degrees, so it never reaches its dead point.
  With nothing to grab, the fingers swing in straight and stop 17 mm apart.
- **A `lift` slide** moves the whole gripper up and down (-0.25 to +0.05 m).

The grab: go down until the fingertips are 15 mm above the floor, close the
motor fully, lift, hold, put the ball back and open. The fingers swing in
straight until they touch the ball, then the tips curl under it and carry it. While it is held, the ball slowly rolls up toward the palm as the bases
keep swinging in; in the demo's 6 s hold it is still on the fingertips, and
after about 8 s it settles against the palm and both parts of all three
fingers. Balls from 30 to 110 mm (60 g) are all lifted. Small ones
are held by the fingertips only, with a lighter grip.

## URDF

`gripper.urdf` has the same links, meshes, masses and limits. URDF cannot
hold closed loops or springs, so `worm` is its only free joint and every
other joint follows it with `<mimic>`: the gears at their exact ratio, the
finger joints in a straight line from open to closed (so base and tip move
together, rather than one after the other as in MuJoCo). The four-bar's
closing hinge (link_2 to phalanx_2) is not in the URDF; it stays within
1 mm along the way.

`base_link` is on the top face of the gripper mount, on the worm axis, with
z pointing toward the fingertips. Mesh paths are relative (`assets/*.stl`);
for ROS, change them to `package://<your_package>/assets/...`.

## Differences from the CAD

- In the CAD, Gear 1 and Gear 3 turn their crank the same way as the gear,
  which meshing gears cannot do, and the opposite of Gear 2. Here every gear
  meshes like a real spur pair, so the three fingers close together.
- The CAD has no worm-to-gear relation for gear3 (and the ones for gear1 and
  gear2 were deleted). All three gears are linked to the worm, ratio 0.1.
- The three fingers sit in different poses in the CAD. Here they all start in
  the same open pose.
- The fingertip spring and the base and tip stops are not in the CAD.
- Parts have no material in Onshape. Masses are computed from the meshes at
  PLA density (1240 kg/m3).
- In `gripper.xml`, gripper parts do not collide with each other (their
  collision shapes overlap at the joints). They do collide with the floor and
  other objects. In `gripper_free.xml` each finger also collides with the
  other two.
- The worm in the CAD has a single-start thread (3 mm lead), which would turn
  the 30-tooth gears 30:1. The model uses the 0.1 (10:1) from the CAD's gear
  relation.
- The motor travel (about 232 degrees) is more than a standard MG995's 180.

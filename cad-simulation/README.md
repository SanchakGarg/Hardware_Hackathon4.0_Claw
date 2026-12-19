# Gripper: CAD, MuJoCo simulation and URDF

Three-finger worm-drive gripper, exported from the Onshape document
"Gripper - Hackathon" (assembly "CAD") with onshape-to-robot.

```
cad-simulation/
├── view_gripper.py      open the gripper, drive its one motor
├── grab.py              watch it grab a ball, a rock or a dumbbell
├── gripper_mujoco.zip   ready-to-run bundle (scripts, models, URDF, meshes)
├── cad/                 from Onshape
│   ├── gripper.step     the whole assembly as STEP (AP242), for any CAD program
│   ├── config.json      onshape-to-robot settings (document link)
│   ├── gripper_raw.xml  onshape-to-robot's raw output
│   └── assets/          STL of every part (+ .part metadata)
├── models/
│   ├── scene.xml        gripper above a floor, with stops (open this one)
│   ├── gripper.xml      that gripper alone, to include in other scenes
│   ├── gripper.urdf     the same gripper as a URDF
│   ├── gripper_free.xml no finger limits, plus an up/down slide
│   └── scene_ball.xml, scene_rock.xml, scene_dumbbell.xml, scene_dumbbell_lying.xml
└── tools/               rebuild everything from the CAD
    ├── export_gripper.py   pull from Onshape, then run the steps below
    ├── build_model.py      cad/gripper_raw.xml -> models/gripper.xml, scene.xml
    ├── make_grab_scenes.py -> gripper_free.xml and the object scenes
    └── make_urdf.py        -> gripper.urdf
```

## Run

```
pip install mujoco
python view_gripper.py          # move the "motor" slider (right panel > Control)
python view_gripper.py --demo   # opens and closes on its own
```

To watch it go down, grab an object, lift it, put it back and let go:

```
python grab.py                              # 80 mm ball
python grab.py --object rock                # irregular rock
python grab.py --object dumbbell            # 3 kg dumbbell, standing on end
python grab.py --object dumbbell_lying      # the same dumbbell lying down
python grab.py --ball-diameter 50           # another ball size, in mm
python grab.py --object rock --rotate 90    # the rock turned another way
python grab.py --object dumbbell --mass 2   # another mass, in kg
python grab.py --manual                     # "lift" and "motor" sliders
python grab.py --no-viewer                  # no window, just print the result
```

Backspace in the viewer resets and replays the grab. On macOS use plain
`python` (not `mjpython`).

## CAD

The CAD lives in Onshape:
https://cad.onshape.com/documents/689395a4fb04c61b59f785c5/w/44ff1aece244cf56c4ff6745/e/019875996c18ca3de65d2a07

`cad/assets/` holds every part exported from it as STL. To pull the CAD again
and rebuild everything (models, URDF, zip), set ONSHAPE_API,
ONSHAPE_ACCESS_KEY and ONSHAPE_SECRET_KEY, then:

```
pip install onshape-to-robot mujoco scipy
python3 tools/export_gripper.py             # pull from Onshape and rebuild
python3 tools/export_gripper.py --no-pull   # rebuild from cad/ without pulling
```

## How it moves (scene.xml)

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

## Grabbing objects (gripper_free.xml)

`gripper_free.xml` is the same gripper with these changes:

- **No finger joint limits.** The finger base and tip turn freely, and
  collisions stop them: the object, the floor, and the other fingers (a
  finger's own parts and the palm don't collide with it, because they overlap
  at the hinges). The tip spring rests at straight (0.3 N.m/rad), since there
  is no stop to preload it against.
- **The motor keeps a range:** 0 to 3.29 rad (189 degrees). That is as far as
  the four-bar can go if a finger's base is blocked straight away, while its
  transmission angle stays above 25 degrees, so it never reaches its dead point.
  With nothing to grab, the fingers swing in straight and stop 17 mm apart.
- **A `lift` slide** moves the whole gripper up and down (-0.35 to +0.05 m).
  It starts 100 mm higher than in `gripper.xml`, so the open fingers clear the
  standing dumbbell.
- **No contact creep** (`noslip_iterations="10"`). Without it, MuJoCo's soft
  contacts slowly slide under a steady load, and a held 3 kg dumbbell slides
  off the fingertips within a minute.

The grab: go down, close the motor fully, lift, hold for 6 s, put the object
back and open. The ball, the rock and the lying dumbbell are grabbed with the
fingertips just above the floor. The standing dumbbell is grabbed deep: the
gripper goes down until the top of the dumbbell is 40 mm below the finger
hinges (23 mm below the palm). The fingers swing in straight until they touch
the object, then the tips curl around it.

| Object | What happens |
|---|---|
| Ball, 80 mm, 60 g | Lifted. The tips curl under it, and it stays put if held longer than the demo's 6 s. Balls from 30 to 110 mm are lifted too; 40 mm and smaller are pinched by the straight fingertips, with a lighter grip. |
| Rock, 102 g, about 98 x 67 x 48 mm | Lifted. Lumpy and non-convex (five faceted lumps), resting off-centre on the floor, so each finger stops at a different angle. Lifted at every turn tried (`--rotate`, 0 to 270 degrees). |
| Dumbbell, 3 kg, standing on end | **Lifted.** The top head (87 mm across the flats, 45 mm thick) goes deep into the hand, and the fingertips curl under its lower edge, between head and handle. The tips carry all of its weight: it hangs on them, rather than being squeezed. A flat of the head faces each finger; it is also held turned 10 to 45 degrees (`--rotate`), and it stays put when held for 30 s. Up to 5 kg is lifted (`--mass 5`); with 6 kg, it and the gripper weigh more than the lift slide's 60 N. |
| Dumbbell, 3 kg, lying down | **Not held.** The handle (30 mm, 130 mm between the heads) lies square to one finger, which wraps it from one side while the other two wrap from the other; the fingers close part-way first so they fit between the heads. It slips out as the lift starts: only the fingertips reach under the handle, and the weight straightens them while the finger bases swing further in (they have no stop). It cannot go deeper: the fingers only come together near their tips (even fully closed they are 26 to 31 mm from the centre halfway down), so a 30 mm handle higher in the hand is missed. Up to 1.5 kg is held (`--mass 1.5`). |

## URDF

`models/gripper.urdf` has the same links, meshes, masses and limits as
`gripper.xml`. URDF cannot hold closed loops or springs, so `worm` is its only
free joint and every other joint follows it with `<mimic>`: the gears at their
exact ratio, the finger joints in a straight line from open to closed (so base
and tip move together, rather than one after the other as in MuJoCo). The
four-bar's closing hinge (link_2 to phalanx_2) is not in the URDF; it stays
within 1 mm along the way.

`base_link` is on the top face of the gripper mount, on the worm axis, with
z pointing toward the fingertips. Mesh paths are relative to the URDF
(`../cad/assets/*.stl`); for ROS, change them to `package://` paths.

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
- The gears are ideal: no friction, no backlash, and they never break. The
  motor travel (about 232 degrees in scene.xml) is more than a standard
  MG995's 180.

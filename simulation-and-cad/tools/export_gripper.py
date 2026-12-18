#!/usr/bin/env python3
"""
Pull the Onshape assembly "CAD" of "Gripper - Hackathon" with
onshape-to-robot (cad/gripper_raw.xml + cad/assets/), build the simulation
models from it (build_model.py: models/gripper.xml + scene.xml), the grabbing
scenes (make_grab_scenes.py), models/gripper.urdf (make_urdf.py), and pack
gripper_mujoco.zip.

    python3 tools/export_gripper.py             # pull from Onshape, rebuild all
    python3 tools/export_gripper.py --no-pull   # rebuild from cad/ as it is

Needs ONSHAPE_API / ONSHAPE_ACCESS_KEY / ONSHAPE_SECRET_KEY in the environment.

onshape-to-robot only turns mates named "dof_*" into joints and needs loops
closed with "closing_*" mates. Rather than renaming mates in the Onshape
document, this script gives them those names in memory, by feature id (ids
do not change when a mate is renamed). The Onshape document is not modified.
"""
import argparse
import copy
import glob
import os
import sys
import zipfile

from onshape_to_robot import export
from onshape_to_robot.onshape_api.client import Client

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)  # simulation-and-cad/
CAD = os.path.join(ROOT, "cad")  # onshape-to-robot's folder: config.json, outputs

# 'Fastened 1' (servo horn <-> worm-1). Exported as the worm's revolute joint,
# whose real axis is the servo's 'Revolute 1' inside the Servo MG995
# sub-assembly: same line, and onshape-to-robot ignores sub-assembly mates.
WORM_MOUNT = "MKS7k3RKNvkvfLnsg"
SERVO_REVOLUTE = "M7/G0gH1XA7XuCS7l"

# Onshape mate feature id -> onshape-to-robot name
MATES = {
    WORM_MOUNT: "dof_worm",
    # The three gear_30x4 gears on the palm, all meshing with the worm
    "M5N8Ic6K/PqNCDA2e": "dof_gear1",  # Revolute 1: gear_30x4 <1> - palm
    "MnMuPWk9Lj56af7KK": "dof_gear2",  # Revolute 2: gear_30x4 <2> - palm
    "M5D1okzNNL+BtCI9m": "dof_gear3",  # Revolute 3: gear_30x4 <3> - palm
    # Finger 1, driven by gear1 (phalanx_1/link_1/link_2/phalanx_2 <2>)
    "MYJKHr6T6gKY/yD1x": "dof_f1_proximal",  # Revolute 14: phalanx_1 - palm
    "M8jkgYsP/WpsttqOo": "dof_f1_crank",  # Revolute 15: link_1 - phalanx_1
    "MT2UT7vhQNeT4vLkW": "dof_f1_coupler",  # Revolute 16: link_2 - link_1
    "MGzj4DWLj/yguyaTN": "dof_f1_distal",  # Revolute 18: phalanx_2 - phalanx_1
    "ME18tizFdtHAl52gM": "closing_f1_loop",  # Revolute 17: phalanx_2 - link_2
    # Finger 2, driven by gear2 (<3> instances)
    "MUuuGXGi7P9jq0Yy5": "dof_f2_proximal",  # Revolute 4
    "Md80dlW6ickoISz6H": "dof_f2_crank",  # Revolute 5
    "M/Euaua4A26+UlBRc": "dof_f2_coupler",  # Revolute 6
    "MlNOjbdV6WDcCP1uc": "dof_f2_distal",  # Revolute 7
    "MpNwd3dmFodl14Kx4": "closing_f2_loop",  # Revolute 8
    # Finger 3, driven by gear3 (<1> instances)
    "MfMmO7O9n5L6c1+w5": "dof_f3_proximal",  # Revolute 9
    "MSM4uh/UnlrK9vs0L": "dof_f3_crank",  # Revolute 10
    "M/EaJByplC8aBQIZX": "dof_f3_coupler",  # Revolute 11
    "Mz9tkuWDcdDkrzaDo": "dof_f3_distal",  # Revolute 13
    "M5fs8Gp4D73ETyGeJ": "closing_f3_loop",  # Revolute 12
}

# Structural parts fused into one fixed base body, whether or not the CAD
# fastens them together (palm first, so it is the tree root).
BASE_INSTANCES = [
    "M8umV8+geYneEIIjg",  # palm-1 <1>
    "MtoHjQWDzbPDaa9YL",  # Gripper Mount <1> (grounded)
    "Mj0/BGGe9nGnBqTSj",  # Standoff-1 <1>
    "Mi2MI6G5XueZ9UpAp",  # Standoff-1 <2>
    "MkRp9K6eiowCsQySq",  # Standoff-1 <3>
]

# Worm -> gear links. All three gears mesh with the worm (same 25 mm centre
# distance), but the CAD does not relate the worm to all of them (it had
# Gear 4 / Gear 5 for gear1 / gear2 only, later deleted). Any gear the CAD
# does not already link to the worm gets a relation with the values those
# had: ratio 0.1, direction not reversed.
WORM_RATIO = "0.1"
WORM_GEARS = {
    "M5N8Ic6K/PqNCDA2e": "gear1",
    "MnMuPWk9Lj56af7KK": "gear2",
    "M5D1okzNNL+BtCI9m": "gear3",
}


def patch_assembly(data):
    data = copy.deepcopy(data)
    root = data["rootAssembly"]
    present = {f["id"] for f in root["features"]}
    for mate_id in MATES.keys() - present:
        print(f"WARNING: mate {mate_id} ({MATES[mate_id]}) is no longer in the assembly")
    for feature in root["features"]:
        fd = feature["featureData"]
        if (
            feature["featureType"] == "mate"
            and feature["id"] not in MATES
            and fd.get("mateType") != "FASTENED"
        ):
            print(f"WARNING: unmapped {fd.get('mateType')} mate {fd.get('name')!r} ({feature['id']})")
        if feature["id"] in MATES:
            fd["name"] = MATES[feature["id"]]
        if feature["id"] == WORM_MOUNT:
            fd["mateType"] = "REVOLUTE"
    root["features"].append(
        {
            "featureType": "mateGroup",
            "id": "base_group",
            "suppressed": False,
            "featureData": {
                "name": "base",
                "occurrences": [{"occurrence": [i]} for i in BASE_INSTANCES],
            },
        }
    )
    root["instances"].sort(key=lambda i: i["id"] != BASE_INSTANCES[0])
    return data


def relation_mates(feature):
    for parameter in feature["message"]["parameters"]:
        if parameter["message"].get("parameterId") == "matesQuery":
            return parameter["message"]["queries"]
    return []


def patch_features(data):
    data = copy.deepcopy(data)
    features = data["features"]
    relations = [f for f in features if f["typeName"] == "BTMMateRelation"]
    for feature in features:
        message = feature["message"]
        if message["featureId"] in MATES:
            message["name"] = MATES[message["featureId"]]
    for relation in relations:
        for query in relation_mates(relation):
            if query["message"].get("featureId") == SERVO_REVOLUTE:
                query["message"]["featureId"] = WORM_MOUNT

    if not relations or WORM_MOUNT not in MATES:
        return data  # not the gripper assembly
    linked = {
        q["message"].get("featureId")
        for r in relations
        if WORM_MOUNT in [q["message"].get("featureId") for q in relation_mates(r)]
        for q in relation_mates(r)
    }
    for gear_mate, gear in WORM_GEARS.items():
        if gear_mate in linked:
            continue
        added = copy.deepcopy(relations[0])
        added["message"]["featureId"] = f"added_worm_{gear}"
        added["message"]["name"] = f"worm-{gear} (added)"
        for query, mate in zip(relation_mates(added), [WORM_MOUNT, gear_mate]):
            query["message"]["featureId"] = mate
            query["message"]["path"] = []
        for parameter in added["message"]["parameters"]:
            pm = parameter["message"]
            if pm.get("parameterId") == "relationRatio":
                pm["expression"] = WORM_RATIO
            if pm.get("parameterId") == "reverseDirection":
                pm["value"] = False
        features.append(added)
    return data


def install_patches():
    get_assembly, get_features = Client.get_assembly, Client.get_features

    def patched_get_assembly(self, *args, **kwargs):
        return patch_assembly(get_assembly(self, *args, **kwargs))

    def patched_get_features(self, *args, **kwargs):
        return patch_features(get_features(self, *args, **kwargs))

    Client.get_assembly = patched_get_assembly
    Client.get_features = patched_get_features


# The ready-to-run bundle: viewer scripts, models, URDF and meshes, in the
# same layout as here (no build scripts or Onshape config)
ZIP_GLOBS = ["README.md", "view_gripper.py", "grab.py", "models/*.xml", "models/*.urdf",
             "cad/assets/*.stl"]


def make_zip(path=os.path.join(ROOT, "gripper_mujoco.zip")):
    files = [os.path.relpath(f, ROOT) for g in ZIP_GLOBS
             for f in sorted(glob.glob(os.path.join(ROOT, g)))]
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as zf:
        for f in files:
            zf.write(os.path.join(ROOT, f), os.path.join("gripper_mujoco", f))
    return path


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--no-pull", action="store_true",
                        help="skip Onshape; rebuild from cad/gripper_raw.xml as it is")
    args = parser.parse_args()
    if not args.no_pull:
        install_patches()
        sys.argv = ["onshape-to-robot", CAD]
        export.main()

    import build_model
    import make_grab_scenes
    import make_urdf

    for key, value in build_model.build().items():
        if key != "q_closed":
            print(f"{key}: {value}")
    print("Grab scenes:", make_grab_scenes.build())
    print("Wrote", make_urdf.write())
    worst, gap = make_urdf.check()
    print(f"URDF vs MuJoCo at open/closed: {worst:.1e}; closing-hinge gap <= {gap * 1000:.2f} mm")
    print("Wrote", make_zip())

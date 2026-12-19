"""Test objects in scene.xml: put one under the gripper, park the rest in a row out of reach."""
from pathlib import Path
import mujoco

SCENE = str(Path(__file__).parent / "robot" / "scene.xml")
# lift height that puts the object between the fingers
GRASP_LIFT = {"ball": -0.145, "box": -0.115, "egg": -0.145, "can": -0.13,
              "bottle": -0.12, "cube": -0.16, "capsule": -0.13}
CENTER = (0.009, 0.002)


def place(m, d, name):
    """Move `name` under the gripper (at rest), park every other object at x=0.3."""
    for i, obj in enumerate(GRASP_LIFT):
        j = m.joint(obj)
        qa, va = m.jnt_qposadr[j.id], m.jnt_dofadr[j.id]
        d.qpos[qa:qa + 7] = m.qpos0[qa:qa + 7]
        d.qpos[qa:qa + 2] = CENTER if obj == name else (0.3, 0.3 - 0.1 * i)
        d.qvel[va:va + 6] = 0


def load(name="ball"):
    """Model + data with `name` under the gripper. Returns (m, d, grasp_lift)."""
    if name not in GRASP_LIFT:
        raise SystemExit(f"unknown object {name!r}, choose from {list(GRASP_LIFT)}")
    m = mujoco.MjModel.from_xml_path(SCENE)
    d = mujoco.MjData(m)
    place(m, d, name)
    mujoco.mj_forward(m, d)
    return m, d, GRASP_LIFT[name]

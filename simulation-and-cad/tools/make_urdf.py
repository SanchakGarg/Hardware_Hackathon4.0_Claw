#!/usr/bin/env python3
"""
Write gripper.urdf from the built MuJoCo model (gripper.xml).

URDF has no closed loops and no springs, so the gripper is one degree of
freedom: `worm` is the only free joint and every other joint follows it
through <mimic>. The gears follow their exact ratio. The finger joints move
linearly between the model's "open" and "closed" keyframes, so the base and
tip move together here (in MuJoCo the base swings in first, then the tip
curls). The four-bar's closing hinge (link_2 - phalanx_2) is not modelled;
along the way it stays within the small gap reported by check().

Frame: base_link is at the top face of the gripper mount, on the worm axis,
with z pointing toward the fingertips. Mesh paths are relative to the URDF
(../cad/assets/*.stl); for ROS, replace them with package:// paths.
"""
import math
import os
import xml.etree.ElementTree as ET

import mujoco
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)  # simulation-and-cad/
CAD = os.path.join(ROOT, "cad")  # Onshape export: config, raw model, meshes
MODELS = os.path.join(ROOT, "models")  # built MuJoCo models and URDF
MESH_DIR = os.path.relpath(os.path.join(CAD, "assets"), MODELS)  # from models/
MOTOR_VELOCITY = 6.0  # rad/s, about an MG995 (0.17 s / 60 deg)
MOTOR_EFFORT = 0.9  # N.m


def quat_to_mat(q):
    m = np.zeros(9)
    mujoco.mju_quat2Mat(m, np.asarray(q, float))
    return m.reshape(3, 3)


def mat_to_rpy(R):
    pitch = math.asin(-max(-1.0, min(1.0, R[2, 0])))
    if abs(R[2, 0]) < 1 - 1e-9:
        roll = math.atan2(R[2, 1], R[2, 2])
        yaw = math.atan2(R[1, 0], R[0, 0])
    else:  # gimbal lock
        roll = 0.0
        yaw = math.atan2(-R[0, 1], R[1, 1])
    return roll, pitch, yaw


def rpy_to_mat(r, p, y):
    cr, sr, cp, sp, cy, sy = math.cos(r), math.sin(r), math.cos(p), math.sin(p), math.cos(y), math.sin(y)
    return np.array(
        [
            [cy * cp, cy * sp * sr - sy * cr, cy * sp * cr + sy * sr],
            [sy * cp, sy * sp * sr + cy * cr, sy * sp * cr - cy * sr],
            [-sp, cp * sr, cp * cr],
        ]
    )


def fmt(values):
    return " ".join(f"{v:.9g}" for v in values)


def vec(el, attr, default):
    return np.array([float(v) for v in el.get(attr, default).split()])


def origin(parent, pos, R):
    ET.SubElement(parent, "origin", xyz=fmt(pos), rpy=fmt(mat_to_rpy(R)))


def base_frame(m, d):
    """World pose of base_link: top of the mount, on the worm axis, z down."""
    mount = mujoco.mj_name2id(m, mujoco.mjtObj.mjOBJ_MESH, "gripper_mount")
    top = -np.inf
    for g in range(m.ngeom):
        if m.geom_dataid[g] == mount:
            start = m.mesh_vertadr[mount]
            v = m.mesh_vert[start : start + m.mesh_vertnum[mount]]
            top = max(top, (v @ d.geom_xmat[g].reshape(3, 3).T + d.geom_xpos[g])[:, 2].max())
    return np.array([0.0, 0.0, top]), np.diag([1.0, -1.0, -1.0])


def write(path=os.path.join(MODELS, "gripper.urdf")):
    xml_path = os.path.join(MODELS, "gripper.xml")
    tree = ET.parse(xml_path)
    root = tree.getroot()
    m = mujoco.MjModel.from_xml_path(xml_path)
    d = mujoco.MjData(m)
    mujoco.mj_resetDataKeyframe(m, d, m.key("open").id)
    mujoco.mj_forward(m, d)

    mesh_file = {
        mesh.get("name", os.path.splitext(mesh.get("file"))[0]): mesh.get("file")
        for mesh in root.iter("mesh")
        if mesh.get("file")
    }
    rgba = {mat.get("name"): mat.get("rgba", "1 1 1 1") for mat in root.iter("material")}

    # mimic multipliers: straight line from the open to the closed keyframe
    closed = m.key("closed").id
    motor_max = m.key_qpos[closed][m.jnt_qposadr[m.joint("worm").id]]
    multiplier = {
        m.joint(j).name: m.key_qpos[closed][m.jnt_qposadr[j]] / motor_max for j in range(m.njnt)
    }

    robot = ET.Element("robot", name="gripper")
    for name, color in rgba.items():
        ET.SubElement(ET.SubElement(robot, "material", name=name), "color", rgba=color)

    ET.SubElement(robot, "link", name="base_link")
    palm = root.find("worldbody").find("body")
    p_wb, R_wb = base_frame(m, d)
    p_wp, R_wp = vec(palm, "pos", "0 0 0"), quat_to_mat(vec(palm, "quat", "1 0 0 0"))
    joint = ET.SubElement(robot, "joint", name="base_link_to_palm", type="fixed")
    ET.SubElement(joint, "parent", link="base_link")
    ET.SubElement(joint, "child", link=palm.get("name"))
    origin(joint, R_wb.T @ (p_wp - p_wb), R_wb.T @ R_wp)

    def add_link(body):
        name = body.get("name")
        b = m.body(name).id
        link = ET.SubElement(robot, "link", name=name)
        inertial = ET.SubElement(link, "inertial")
        R_i = quat_to_mat(m.body_iquat[b])
        I = R_i @ np.diag(m.body_inertia[b]) @ R_i.T
        ET.SubElement(inertial, "origin", xyz=fmt(m.body_ipos[b]), rpy="0 0 0")
        ET.SubElement(inertial, "mass", value=f"{m.body_mass[b]:.9g}")
        ET.SubElement(
            inertial,
            "inertia",
            ixx=f"{I[0, 0]:.9g}", ixy=f"{I[0, 1]:.9g}", ixz=f"{I[0, 2]:.9g}",
            iyy=f"{I[1, 1]:.9g}", iyz=f"{I[1, 2]:.9g}", izz=f"{I[2, 2]:.9g}",
        )
        for geom in body.findall("geom"):
            kind = {"visual": "visual", "collision": "collision"}.get(geom.get("class"))
            if kind is None or geom.get("mesh") is None:
                continue
            el = ET.SubElement(link, kind)
            origin(el, vec(geom, "pos", "0 0 0"), quat_to_mat(vec(geom, "quat", "1 0 0 0")))
            ET.SubElement(
                ET.SubElement(el, "geometry"),
                "mesh",
                filename=f"{MESH_DIR}/{mesh_file[geom.get('mesh')]}",
            )
            if kind == "visual" and geom.get("material"):
                ET.SubElement(el, "material", name=geom.get("material"))

        for child in body.findall("body"):
            hinge = child.find("joint")
            j = ET.SubElement(
                robot,
                "joint",
                name=hinge.get("name"),
                type="revolute",
            )
            ET.SubElement(j, "parent", link=name)
            ET.SubElement(j, "child", link=child.get("name"))
            origin(j, vec(child, "pos", "0 0 0"), quat_to_mat(vec(child, "quat", "1 0 0 0")))
            ET.SubElement(j, "axis", xyz=fmt(vec(hinge, "axis", "0 0 1")))
            low, high = vec(hinge, "range", "0 0")
            jname = hinge.get("name")
            if jname == "worm":
                effort, velocity = MOTOR_EFFORT, MOTOR_VELOCITY
            else:
                k = abs(multiplier[jname])
                effort, velocity = MOTOR_EFFORT, max(MOTOR_VELOCITY * k, 1e-3)
            ET.SubElement(
                j, "limit", lower=f"{low:.9g}", upper=f"{high:.9g}",
                effort=f"{effort:g}", velocity=f"{velocity:.6g}",
            )
            if jname != "worm":
                ET.SubElement(j, "mimic", joint="worm", multiplier=f"{multiplier[jname]:.9g}", offset="0")
            add_link(child)

    add_link(palm)
    ET.indent(robot, "  ")
    header = (
        '<?xml version="1.0"?>\n'
        "<!-- Gripper (Onshape 'Gripper - Hackathon', assembly 'CAD'), from gripper.xml.\n"
        "     One free joint: worm (the servo). Every other joint mimics it.\n"
        "     base_link: top of the gripper mount, on the worm axis, z toward the fingertips. -->\n"
    )
    with open(path, "w") as fp:
        fp.write(header + ET.tostring(robot, encoding="unicode") + "\n")
    return path


def check(urdf_path=os.path.join(MODELS, "gripper.urdf")):
    """Forward kinematics of the URDF vs the MuJoCo model at open/closed, and
    the largest gap at the (unmodelled) four-bar closing hinge on the way."""
    robot = ET.parse(urdf_path).getroot()
    joints = {j.find("child").get("link"): j for j in robot.findall("joint")}
    m = mujoco.MjModel.from_xml_path(os.path.join(MODELS, "gripper.xml"))
    d = mujoco.MjData(m)

    def fk(worm):
        poses = {"base_link": (np.zeros(3), np.eye(3))}
        q = {}
        def pose(link):
            if link in poses:
                return poses[link]
            j = joints[link]
            p, R = pose(j.find("parent").get("link"))
            o = j.find("origin")
            p_o, R_o = vec(o, "xyz", "0 0 0"), rpy_to_mat(*vec(o, "rpy", "0 0 0"))
            angle = 0.0
            if j.get("type") == "revolute":
                mimic = j.find("mimic")
                angle = worm if mimic is None else float(mimic.get("multiplier")) * worm
                q[j.get("name")] = angle
            axis = vec(j.find("axis"), "xyz", "1 0 0") if j.find("axis") is not None else np.array([1.0, 0, 0])
            R_j = np.zeros(9)
            mujoco.mju_quat2Mat(R_j, np.r_[math.cos(angle / 2), math.sin(angle / 2) * axis / np.linalg.norm(axis)])
            poses[link] = (p + R @ p_o, R @ R_o @ R_j.reshape(3, 3))
            return poses[link]
        for link in joints:
            pose(link)
        return poses, q

    mujoco.mj_resetDataKeyframe(m, d, 0)
    mujoco.mj_forward(m, d)
    p_wb, R_wb = base_frame(m, d)
    worst = 0.0
    for key in ("open", "closed"):
        mujoco.mj_resetDataKeyframe(m, d, m.key(key).id)
        mujoco.mj_kinematics(m, d)
        poses, _ = fk(d.qpos[m.jnt_qposadr[m.joint("worm").id]])
        for link, (p, R) in poses.items():
            if link == "base_link":
                continue
            b = m.body(link).id
            worst = max(
                worst,
                np.linalg.norm((p_wb + R_wb @ p) - d.xpos[b]),
                np.abs(R_wb @ R - d.xmat[b].reshape(3, 3)).max(),
            )
    # gap at the four-bar's closing hinge along the URDF's straight-line motion
    motor_max = m.key_qpos[m.key("closed").id][m.jnt_qposadr[m.joint("worm").id]]
    gap = 0.0
    for worm in np.linspace(0, motor_max, 50):
        _, q = fk(worm)
        for name, value in q.items():
            d.qpos[m.jnt_qposadr[m.joint(name).id]] = value
        mujoco.mj_kinematics(m, d)
        for f in (1, 2, 3):
            a = d.site_xpos[m.site(f"closing_f{f}_loop_1").id]
            b = d.site_xpos[m.site(f"closing_f{f}_loop_2").id]
            gap = max(gap, np.linalg.norm(a - b))
    return worst, gap


if __name__ == "__main__":
    print("wrote", write())
    worst, gap = check()
    print(f"URDF vs MuJoCo at open/closed: {worst:.2e}; largest closing-hinge gap: {gap * 1000:.2f} mm")

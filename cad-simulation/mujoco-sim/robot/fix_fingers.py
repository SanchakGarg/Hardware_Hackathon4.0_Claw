"""Post-export fix: the 30T gear meshes with a 13T pinion on link_1, whose pivot is
coaxial with the finger base (phalanx_1 <-> palm). So the gear drives link_1's angle
relative to the PALM, and phalanx_1 is passive (underactuated finger).
Onshape relations can't express that (it's base + link_1), so replace them with a
fixed tendon per finger:  q_base + s*q_link + sg*(30/13)*q_gear = 0."""
import re
import mujoco
import numpy as np

XML = "robot/robot.xml"
RATIO = 30 / 13
FINGERS = [  # (gear, base: phalanx_1<->palm, link_1<->phalanx_1)
    ("Revolute 1", "Revolute 14", "Revolute 15"),
    ("Revolute 2", "Revolute 4", "Revolute 5"),
    ("Revolute 3", "Revolute 9", "Revolute 10"),
]

m = mujoco.MjModel.from_xml_path(XML)
d = mujoco.MjData(m)
mujoco.mj_forward(m, d)
axis = lambda j: d.xaxis[m.joint(j).id]

src = open(XML).read()
eq_line = r'\s*<joint joint1="{}" joint2="[^"]*" polycoef="[^"]*"[^/]*/>'
tendons, equalities = [], []
for gear, base, link in FINGERS:
    for j in (base, link):  # drop the Onshape gear->base and gear->link_1 relations
        src, n = re.subn(eq_line.format(j), "", src)
        assert n == 1, f"expected one relation on {j}, found {n}"
    a = axis(base)
    s = np.sign(a @ axis(link))  # link_1 angle about the base axis
    sg = np.sign(a @ axis(gear))  # external mesh: pinion turns opposite to the gear
    name = f"drive_{base.replace(' ', '')}"
    tendons.append(
        f'    <fixed name="{name}"><joint joint="{base}" coef="1"/>'
        f'<joint joint="{link}" coef="{s:g}"/><joint joint="{gear}" coef="{sg * RATIO:.6f}"/></fixed>'
    )
    equalities.append(f'    <tendon tendon1="{name}" solref="0.004 1" solimp="0.99 0.999 0.001"/>')

src = src.replace("  <equality>", "  <tendon>\n" + "\n".join(tendons) + "\n  </tendon>\n  <equality>\n" + "\n".join(equalities), 1)
open(XML, "w").write(src)
print("* fix_fingers: gear drives link_1 relative to palm (30/13), finger bases passive")

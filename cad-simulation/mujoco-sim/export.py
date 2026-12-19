"""onshape-to-robot, but rooted at the part fixed in Onshape (Gripper Mount).
Stock 1.11 roots the tree at the first instance (the worm), giving a floating base.
Usage: .venv/bin/python export.py robot"""
from onshape_to_robot import assembly, export

_build_trees = assembly.Assembly.build_trees

def build_trees(self):
    fixed = {p[0] for p, o in self.occurrences.items() if len(p) == 1 and o.get("fixed")}
    self.instance_body = dict(sorted(self.instance_body.items(), key=lambda kv: kv[0] not in fixed))
    _build_trees(self)

assembly.Assembly.build_trees = build_trees
export.main()

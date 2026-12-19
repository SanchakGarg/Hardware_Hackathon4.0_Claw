# Gripper CAD

CAD of the Claw three-finger worm-drive gripper, exported from the Onshape
document "Gripper - Hackathon" (assembly "CAD").

```
cad-simulation/
└── cad/
    ├── gripper.step   the whole assembly as STEP (AP242), for any CAD program
    └── assets/        STL of every part (+ .part metadata)
```

The CAD lives in Onshape:
https://cad.onshape.com/documents/689395a4fb04c61b59f785c5/w/44ff1aece244cf56c4ff6745/e/019875996c18ca3de65d2a07

`gripper.step` keeps the assembly with every part in place. Mates don't carry
over, since STEP has no way to store them.

The MuJoCo simulation and URDF that used to live here were removed. They are
still in the git history, up to commit deb1596.

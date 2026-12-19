#!/bin/sh
# Runs after every onshape-to-robot export (post_import_commands).
f=robot/robot.xml
# ponytail: parts have no Onshape material, so MuJoCo computes mass from meshes (density 1000 ~ PLA). Drop once materials are assigned.
sed -i '' -e '/<inertial /d' -e 's/<compiler /<compiler inertiafromgeom="true" /' $f
# Visual meshes duplicate the collision meshes: give them no mass so parts aren't counted twice.
sed -i '' 's|<geom type="mesh" contype="0" conaffinity="0" group="2"/>|<geom type="mesh" contype="0" conaffinity="0" group="2" density="0"/>|' $f
# Hang the gripper fingers-down, tips 15cm above the floor, on an x/y/z gantry (stand-in for an arm).
sed -i '' -e 's|<worldbody>|<worldbody><body name="gantry"><joint name="move_x" type="slide" axis="1 0 0" range="-0.35 0.35" damping="20"/><joint name="move_y" type="slide" axis="0 1 0" range="-0.35 0.35" damping="20"/><joint name="lift" type="slide" axis="0 0 1" range="-0.16 0.1" damping="20"/><body name="mount_pose" pos="-0.091 0.044 0.262" quat="0.7071068 -0.7071068 0 0">|' -e 's|</worldbody>|</body></body></worldbody>|' $f
# No self-collision (convex hulls of gears/links overlap); still collides with floor and objects.
sed -i '' 's|<joint frictionloss="0.1" armature="0.005"/>|&<geom contype="2" conaffinity="1"/>|' $f
# Worm range: -12 = wide open, +7 = fingertips meet (no finger-finger collision beyond that).
sed -i '' 's|\(<position class="robot" name="worm" [^/]*\)/>|\1 ctrlrange="-12 7"/>\
    <position name="move_x" joint="move_x" kp="5000" dampratio="1" ctrlrange="-0.35 0.35"/>\
    <position name="move_y" joint="move_y" kp="5000" dampratio="1" ctrlrange="-0.35 0.35"/>\
    <position name="lift" joint="lift" kp="5000" dampratio="1" ctrlrange="-0.16 0.1"/>|' $f
.venv/bin/python robot/fix_fingers.py

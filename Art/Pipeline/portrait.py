"""Render the editable head for the application icon, in a disposable session."""

import bpy, math, sys
from pathlib import Path
from mathutils import Vector as V

sys.path.insert(0, str(Path(__file__).resolve().parent))
import actions, armature, studio

blend, dst = sys.argv[-2:]
studio.isolated()
bpy.ops.wm.open_mainfile(filepath=str(Path(blend).resolve()), load_ui=False)
s = bpy.context.scene
rig = bpy.data.objects[armature.RIG]
actions.activate(rig, bpy.data.actions["Idle"])
s.frame_set(2)
for o in s.objects:
    if o.type == "MESH":
        o.hide_render = not ("Single crown" in o.name or "Honey eye" in o.name or "Closed eyelid" in o.name)
cam = s.camera
studio.orbit(0)
cam.parent = None
target = rig.pose.bones["Head"].head + V((0, 0, 0.166))
cam.location = target + V((0.62, -10.0, 1.33))
cam.rotation_mode = "QUATERNION"
cam.rotation_quaternion = (target - cam.location).to_track_quat("-Z", "Y")
cam.data.ortho_scale = 2.412
s.render.resolution_x = s.render.resolution_y = 1024
s.cycles.samples = 12
s.render.threads = 2
studio.render(dst)

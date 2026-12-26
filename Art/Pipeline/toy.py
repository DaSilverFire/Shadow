"""Render a freestanding copy of the wound ball from the editable scene.

Run with blender --background --factory-startup --python toy.py -- Shadow.blend output-dir
The Play surface uses the first of these four orthographic reviews.
"""

from pathlib import Path
import math
import sys
import bpy
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import studio


def render(blend, path):
    studio.isolated()
    bpy.ops.wm.open_mainfile(filepath=str(blend.resolve()), load_ui=False)
    path.mkdir(exist_ok=True, parents=True)
    scene = bpy.context.scene
    for item in scene.objects:
        if item.type == "MESH":
            item.hide_render = not item.name.endswith("·  yarn")
        elif item.type == "ARMATURE":
            item.data.pose_position = "REST"
    (ball,) = [
        obj for obj in scene.objects if obj.type == "MESH" and not obj.hide_render
    ]
    bpy.context.view_layer.update()
    center = ball.matrix_world @ (sum(map(Vector, ball.bound_box), Vector()) / 8)
    pivot = bpy.data.objects["Studio pivot"]
    pivot.location = center - Vector((0, 0, studio.LIFT))
    scene.camera.data.ortho_scale = 0.60
    scene.render.resolution_x = scene.render.resolution_y = 128
    scene.render.resolution_percentage = 100
    scene.cycles.samples = 32
    for i in range(4):
        pivot.rotation_euler.z = i * math.pi * 0.5
        studio.render(path / ("Tangerine.png" if i == 0 else f"Review-{i}.png"))


if __name__ == "__main__":
    render(*map(Path, sys.argv[-2:]))

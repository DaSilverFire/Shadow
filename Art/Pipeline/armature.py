"""Create and validate the skinned rig. No run-time scripts or external drivers."""

from pathlib import Path
from collections import Counter
import bpy, bmesh
from anatomy import *
import studio

RIG = "Shadow • puppet"


def bind():
    scene = bpy.context.scene
    data = bpy.data.armatures.new("Shadow • bones")
    rig = bpy.data.objects.new(RIG, data)
    studio.group("Shadow  ·  controls").objects.link(rig)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    for name, parent, origin, end, collection in bones():
        b = data.edit_bones.new(name)
        b.head = origin
        b.tail = end
        if parent:
            b.parent = data.edit_bones[parent]
        b.use_connect = False
        b.inherit_scale = "NONE"
        b.use_deform = name != "Root"
        if abs((end - origin).normalized().dot(RIGHT)) < 0.96:
            b.align_roll((end - origin).normalized().cross(RIGHT))
    bpy.ops.object.mode_set(mode="OBJECT")
    rig.show_in_front = False
    data.display_type = "STICK"
    data.pose_position = "POSE"
    for c in ("Body", "Paws", "Tail", "Face", "Props"):
        data.collections.new(c)
    for name, _, _, _, c in bones():
        b = data.bones[name]
        data.collections[c].assign(b)
        b.color.palette = {
            "Paws": "THEME04",
            "Face": "THEME03",
            "Tail": "THEME09",
            "Body": "THEME01",
            "Props": "THEME02",
        }[c]
        rig.pose.bones[name].rotation_mode = "QUATERNION"
    for o in list(scene.objects):
        if o.type != "MESH":
            continue
        for vg in o.vertex_groups:
            assert vg.name in data.bones, (o.name, vg.name)
        o.parent = rig
        mod = o.modifiers.new("Shadow  ·  skin", "ARMATURE")
        mod.object = rig
        mod.use_vertex_groups = True
        mod.use_deform_preserve_volume = False
        if len(o.modifiers) > 1:
            o.modifiers.move(len(o.modifiers) - 1, 0)
    bpy.context.view_layer.update()
    return rig


def inspect(rig):
    scene = bpy.context.scene
    report = {"bones": len(rig.data.bones), "parts": {}, "vertices": 0, "faces": 0}
    for o in scene.objects:
        if o.type != "MESH":
            continue
        bm = bmesh.new()
        bm.from_mesh(o.data)
        boundary = sum(e.is_boundary for e in bm.edges)
        loose = sum(not v.link_faces for v in bm.verts)
        zero = sum(f.calc_area() < 1e-11 for f in bm.faces)
        splits = sum(len(e.link_faces) > 2 for e in bm.edges)
        dupes = len(bm.verts) - len(set(tuple(v.co) for v in bm.verts))
        assert not (loose or zero or splits or dupes), (o.name, loose, zero, splits, dupes)
        if boundary:
            # Thin inlays terminate just inside the skull.
            assert o.name.startswith(("Honey eye", "Mew")), o.name
        for v in o.data.vertices:
            assert abs(1 - sum(g.weight for g in v.groups)) < 0.001
        report["vertices"] += len(bm.verts)
        report["faces"] += len(bm.faces)
        report["parts"][o.name] = {
            "vertices": len(bm.verts),
            "faces": len(bm.faces),
            "open_inlay_edges": boundary,
            "deformers": [m.type for m in o.modifiers],
            "joints": [g.name for g in o.vertex_groups],
        }
        bm.free()
    return report

"""Verify every editable file, including the four paw bindings and the 20 closed pad islands.

blender -b --factory-startup --python-exit-code 1 --python Art/Checks/Paws.py -- Art/Blender
"""

import sys
from pathlib import Path

import bmesh
import bpy

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Pipeline"))
import armature
import beans
import studio


def pads(obj):
    groups = [g.name for g in obj.vertex_groups]
    counts = dict.fromkeys(("Hand.L", "Hand.R", "Foot.L", "Foot.R"), 0)
    assert set(groups) == set(counts)
    assert obj.data.uv_layers.get("Artwork")
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    try:
        assert all(e.is_manifold and e.is_contiguous for e in bm.edges)
        assert bm.calc_volume(signed=True) > 0
        remaining = set(bm.verts)
        while remaining:
            first = remaining.pop()
            todo = [first]
            binding = set()
            while todo:
                v = todo.pop()
                weights = obj.data.vertices[v.index].groups
                assert len(weights) == 1 and weights[0].weight == 1
                binding.add(groups[weights[0].group])
                for edge in v.link_edges:
                    other = edge.other_vert(v)
                    if other in remaining:
                        remaining.remove(other)
                        todo.append(other)
            assert len(binding) == 1
            counts[binding.pop()] += 1
        assert all(n == 5 for n in counts.values())
    finally:
        bm.free()


def main(folder):
    studio.isolated()
    skeleton = None
    source = folder / "Shadow.blend"
    for file in [source] + sorted(f for f in folder.glob("*.blend") if f != source):
        bpy.ops.wm.open_mainfile(filepath=str(file.resolve()), load_ui=False)
        rig = bpy.data.objects[armature.RIG]
        bones = [
            (b.name, b.parent.name if b.parent else None, b.matrix_local.copy(), b.length)
            for b in rig.data.bones
        ]
        assert len(bones) == 48
        if skeleton is None:
            skeleton = bones
        assert bones == skeleton, file.name
        report = armature.inspect(rig)
        assert all(im.packed_file for im in bpy.data.images if im.source == "FILE")
        pads(bpy.data.objects[beans.LABEL])
        print(file.name, report["vertices"], "vertices, shared rig, 20 pads")


if __name__ == "__main__":
    main(Path(sys.argv[-1]))

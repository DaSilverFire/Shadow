"""Soft toe pads fitted to each rounded paw in rest space.

Call fit after binding, or use Blender -b --python beans.py -- in.blend out.blend
to put them on an existing cat. Each sole is a closed cushion and four little
ovals. The outer lip tucks inside the evaluated coat. There are no new joints.
"""

import math
import sys
from pathlib import Path
import bpy
import numpy as np
from mathutils.bvhtree import BVHTree

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import armature
import studio
from anatomy import SIDES

LABEL = "02  ·  Toe beans"
MATERIAL = "Toe beans"
FLAG = "shadow_toe_beans"
# Lit centre and rolled edge. The texture is stored inside the Blender file.
COLOURS = {
    "Bruno": ("D995AD", "7B546E"),
    "Frankie": ("E3908E", "8D4F53"),
    "Atlas": ("CC827F", "783D43"),
    "Dumpling": ("FAADAB", "BB6962"),
    "Chai": ("BE7867", "6B4248"),
    "Miso": ("FAAAC3", "AA607E"),
    "Biscuit": ("FFAB9A", "B45760"),
    "Sunny": ("F8A394", "AB5756"),
    "Koda": ("E998AB", "9A4D78"),
    "Pepper": ("FFA0BB", "AE5474"),
    "Shadow": ("FFA1B4", "CF526F"),
    "Domino": ("FF9DB6", "BE5069"),
    "Latte": ("E78A9F", "883E5D"),
    "Mango": ("FF9F97", "C55061"),
    "Mochi": ("FF99BC", "D95A87"),
    "Pebble": ("ED94AF", "934C79"),
    "Poppy": ("FF94A7", "C94A69"),
}


def remove():
    """A variant reuses Shadow's skeleton, but needs a fresh fit for its feet."""
    obj = bpy.data.objects.get(LABEL)
    if obj is None:
        return
    assert obj.get(FLAG)
    mesh = obj.data
    mat = mesh.materials[0]
    img = next(n.image for n in mat.node_tree.nodes if n.type == "TEX_IMAGE")
    bpy.data.objects.remove(obj, do_unlink=True)
    if mesh.users == 0:
        bpy.data.meshes.remove(mesh)
    if mat.users == 0:
        bpy.data.materials.remove(mat)
    if img.users == 0:
        bpy.data.images.remove(img)


def velvet(name):
    def rgb(code):
        return np.array(list(bytes.fromhex(code)), dtype=float) / 255.0

    face, edge = map(rgb, COLOURS.get(name, COLOURS["Shadow"]))
    n = 256
    v, u = np.mgrid[0:n, 0:n]
    x, y = [(a + 0.5) * 2 / n - 1 for a in (u, v)]
    distance = np.hypot(x + 0.08, y - 0.08)
    roll = np.clip((distance - 0.40) / 0.66, 0, 1)[..., None]
    bounce = np.exp(-(((x + 0.29) / 0.30) ** 2 + ((y - 0.37) / 0.22) ** 2))[..., None]
    pixels = np.ones((n, n, 4), np.float32)
    pixels[:, :, :3] = np.clip(
        face + (edge - face) * roll**1.55 + bounce * np.array([0.09, 0.17, 0.13]), 0, 1
    )
    img = bpy.data.images.new(name + " • pads", width=n, height=n, alpha=False)
    img.colorspace_settings.name = "sRGB"
    img.pixels.foreach_set(pixels.reshape(-1))
    img.update()
    img.filepath_raw = f"//{name} pads.png"
    img.pack()
    mat = bpy.data.materials.new(MATERIAL)
    mat.diffuse_color = (*face**2.2, 1)
    nodes = mat.node_tree.nodes
    nodes.clear()
    uv = nodes.new("ShaderNodeUVMap")
    uv.uv_map = "Artwork"
    tex = nodes.new("ShaderNodeTexImage")
    tex.image = img
    tex.extension = "EXTEND"
    emission = nodes.new("ShaderNodeEmission")
    output = nodes.new("ShaderNodeOutputMaterial")
    for i, node in enumerate((uv, tex, emission, output)):
        node.location = (-725 + i * 289, 0)
    for left, right in ((uv, tex), (tex, emission), (emission, output)):
        mat.node_tree.links.new(left.outputs[0], right.inputs[0])
    return mat


def surface(body):
    """The same final subdivision as the live exporter, with the armature at rest."""
    skin = next(m for m in body.modifiers if m.type == "ARMATURE")
    was = skin.show_viewport
    skin.show_viewport = False
    bpy.context.view_layer.update()
    view = body.evaluated_get(bpy.context.evaluated_depsgraph_get())
    mesh = view.to_mesh()
    try:
        mesh.calc_loop_triangles()
        p = np.asarray([v.co[:] for v in mesh.vertices])
        tree = BVHTree.FromPolygons(p, [f.vertices[:] for f in mesh.loop_triangles], all_triangles=True)
        return p, tree
    finally:
        view.to_mesh_clear()
        skin.show_viewport = was
        bpy.context.view_layer.update()


def fit(name, rig):
    remove()
    body = next(o for o in bpy.context.scene.objects if "Continuous body" in o.name)
    rest, tree = surface(body)
    vertices, faces, uv = [], [], []
    groups = {}
    for prefix, direction in (("Hand", -1), ("Foot", 1)):
        for sign, suffix in SIDES:
            joint = prefix + "." + suffix
            start = len(vertices)
            sole = rest[(rest[:, 0] * sign > 0) & (rest[:, 1] * direction > 0) & (rest[:, 2] < 0.060)]
            half = np.ptp(sole, axis=0) * 0.5
            center = sole.min(axis=0) + half
            bottom = float(sole[:, 2].min())
            assert 0.085 < half[0] < 0.18 and 0.10 < half[1] < 0.21, (name, joint, half)

            def pad(cx, cy, rx, ry, angle, palm=False):
                # A three-lobed metacarpal pad, and canted pairs of rounded toes.
                # Rings run from the face into the coat, then back to a sealed base.
                n = 28 if palm else 16
                last = []
                for r, lip in (
                    (0, -0.010),
                    (0.52, -0.009),
                    (0.82, -0.0046),
                    (0.96, -0.0023),
                    (1, 0.001),
                    (0.94, 0.008),
                    (0.57, 0.012),
                    (0, 0.014),
                ):
                    row = []
                    for i in range(n if r else 1):
                        a = math.tau * i / n
                        radius = r * (
                            1 + 0.158 * math.cos(3 * a) - 0.038 * math.cos(6 * a) if palm else 1.0
                        )
                        xx = math.sin(a) * radius * rx
                        yy = -math.cos(a) * radius * ry
                        x = center[0] + (cx + xx * math.cos(angle) - yy * math.sin(angle)) * half[0]
                        y = center[1] + (cy + xx * math.sin(angle) + yy * math.cos(angle)) * half[1]
                        hit = tree.ray_cast((x, y, -0.08), (0, 0, 1), 0.28)[0]
                        assert hit is not None and hit.z < 0.148, (joint, x, y, hit)
                        # Preserve the sole's contact height to less than a thousandth of a unit.
                        z = max(bottom - 0.00035, hit.z + lip)
                        row.append(len(vertices))
                        vertices.append((x, y, z))
                        uv.append(
                            (
                                0.5 + 0.493 * r * math.sin(a),
                                0.5 + 0.493 * r * math.cos(a),
                            )
                        )
                    if not r:
                        row *= n
                    if last:
                        for i in range(n):
                            j = (i + 1) % n
                            if last[i] == last[j]:
                                faces.append((last[i], row[j], row[i]))
                            elif row[i] == row[j]:
                                faces.append((last[i], last[j], row[i]))
                            else:
                                faces.append((last[i], last[j], row[j], row[i]))
                    last = row

            pad(0, 0.409, 0.639, 0.428, 0, True)
            for side in (-1, 1):
                pad(0.704 * side, -0.170, 0.207, 0.255, -0.43 * side)
                pad(0.269 * side, -0.46, 0.219, 0.238, -0.105 * side)
            groups[joint] = list(range(start, len(vertices)))

    mesh = bpy.data.meshes.new("Soles • four sets")
    mesh.from_pydata(vertices, [], faces)
    mesh.materials.append(velvet(name))
    mesh.polygons.foreach_set("use_smooth", np.ones(len(faces), bool))
    uv_layer = mesh.uv_layers.new(name="Artwork")
    uv_layer.data.foreach_set(
        "uv", np.asarray([uv[loop.vertex_index] for loop in mesh.loops], np.float32).ravel()
    )
    mesh.update()
    obj = bpy.data.objects.new(LABEL, mesh)
    obj[FLAG] = True
    body.users_collection[0].objects.link(obj)
    obj.parent = rig
    for joint, indices in groups.items():
        assert joint in rig.data.bones
        obj.vertex_groups.new(name=joint).add(indices, 1.0, "REPLACE")
    mod = obj.modifiers.new("Shadow  ·  skin", "ARMATURE")
    mod.object = rig
    mod.use_deform_preserve_volume = False
    bpy.context.view_layer.update()
    return obj


if __name__ == "__main__":
    studio.isolated()
    source, output = [Path(v).resolve() for v in sys.argv[-2:]]
    if source == output or output.exists():
        raise FileExistsError("Choose a new file for the result.")
    bpy.ops.wm.open_mainfile(filepath=str(source), load_ui=False)
    bpy.context.preferences.filepaths.save_version = 0
    rig = bpy.data.objects[armature.RIG]
    fit(source.stem, rig)
    report = armature.inspect(rig)
    print("Checked", report["parts"][LABEL])
    output.parent.mkdir(exist_ok=True, parents=True)
    bpy.ops.wm.save_as_mainfile(filepath=str(output), compress=True, relative_remap=False)

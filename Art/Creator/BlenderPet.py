"""Build, inspect or export the editable Acorn starter in Blender."""
import json
import math
from pathlib import Path
import struct
import sys

import bpy
import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from MakeExample import Animal

TAKES = ("01 · Balance", "02 · Waddle", "03 · Loping run", "07 · Brush blanket",
         "13 · Branch hug", "14 · Branch stretch")
NAME = "Acorn • editable coat"


def select(scene, rig, take, at):
    action = bpy.data.actions["Bright Eyes | " + TAKES[take]]
    anim = rig.animation_data_create()
    anim.action = action
    anim.action_slot = action.slots[0]
    scene.frame_start = 1
    scene.frame_end = round(action.frame_end)
    scene.frame_set(1 + round(at * (scene.frame_end - 1)))


def build(scene, rig, animal, target):
    # Keep the existing bind matrices and armature modifier. Replace all
    # original geometry with a single editable chipmunk and its own weights.
    carrier = next(obj for obj in bpy.data.objects if obj.name.startswith("01 "))
    assert any(m.type == "ARMATURE" for m in carrier.modifiers)
    for obj in list(bpy.data.objects):
        if obj.type == "MESH" and obj != carrier:
            bpy.data.objects.remove(obj, do_unlink=True)
    mesh = bpy.data.meshes.new("Acorn • chipmunk")
    coords, directions, paint, assignments = zip(*animal.points)
    def from_y_up(items):
        return [(x, -z, y) for x, y, z in items]
    mesh.from_pydata(from_y_up(coords), [], animal.faces, shade_flat=False)
    mesh.normals_split_custom_set_from_vertices(from_y_up(directions))
    mesh.materials.append(carrier.data.materials[0])
    carrier.name = NAME
    carrier.data = mesh
    carrier.vertex_groups.clear()
    grouped = {}
    for i, mix in enumerate(assignments):
        for name, amount in mix.items():
            if amount > 0:
                grouped.setdefault(name, {}).setdefault(amount, []).append(i)
    for name, table in grouped.items():
        assert name in rig.pose.bones
        group = carrier.vertex_groups.new(name=name)
        for value, indices in table.items():
            group.add(indices, value, "REPLACE")
    colors = mesh.color_attributes.new("Coat", "FLOAT_COLOR", "POINT")
    rgb = np.array(paint, dtype=np.float32)
    rgb = np.where(rgb <= .04045, rgb / 12.92, ((rgb + .055) / 1.055) ** 2.4)
    rgba = np.column_stack((rgb, np.ones(len(rgb), dtype=np.float32)))
    colors.data.foreach_set("color", rgba.ravel())
    # The glTF color attribute already holds linear light. Bypass the
    # original display-to-linear conversion on Jun's preview material.
    tree = mesh.materials[0].node_tree
    source = next(n for n in tree.nodes if n.label == "Coat • painted on the skin")
    pigment = next(n for n in tree.nodes if n.label == "Coat × light")
    tree.links.new(pigment.inputs["Color2"], source.outputs["Color"])
    mesh.update()
    assert not mesh.validate(verbose=True, clean_customdata=False)
    for action in list(bpy.data.actions):
        if action.name not in {"Bright Eyes | " + s for s in TAKES}:
            bpy.data.actions.remove(action)
    for note in list(bpy.data.texts):
        bpy.data.texts.remove(note)
    guide = bpy.data.texts.new("00 | Acorn")
    guide.write("Acorn   /   A chipmunk for Shadow\n\n")
    guide.write("Paint the Coat color attribute or edit the mesh in its rest pose.\n")
    guide.write("The named vertex groups attach to the same 48-bone armature as every pet.\n")
    guide.write("Choose a Bright Eyes action on Shadow • puppet. These six tests use Jun’s movement.\n")
    guide.write("Use the GLB export steps in the kit README. Shadow supplies movement when you import.\n\n")
    for name in TAKES:
        guide.write(name + "\n")
    scene.name = "Acorn | Shadow starter"
    scene.render.filepath = "//Frames/"
    select(scene, rig, 0, .07)
    pivot = bpy.data.objects["Studio pivot"]
    pivot.rotation_euler[2] = math.radians(-25)
    assert "FINISHED" in bpy.ops.wm.save_as_mainfile(filepath=str(target), compress=True,
                                                    relative_remap=False)


def review(scene, rig, animal, folder):
    assert len(bpy.data.actions) == 6
    assert [o.name for o in bpy.data.objects if o.type == "MESH"] == [NAME]
    body = bpy.data.objects[NAME]
    assert len(body.data.vertices) == len(animal.points)
    assert not body.data.validate(verbose=True, clean_customdata=False)
    colors = body.data.color_attributes.get("Coat")
    actual = np.empty((len(animal.points), 4), np.float32)
    colors.data.foreach_get("color", actual.ravel())
    rgb = np.array([p[2] for p in animal.points])
    expected = np.where(rgb <= .04045, rgb / 12.92, ((rgb + .055) / 1.055) ** 2.4)
    assert np.max(np.abs(actual[:, :3] - expected)) < .00001
    for vertex, (at, _, _, mix) in zip(body.data.vertices, animal.points):
        x, y, z = at
        assert np.max(np.abs(np.array(vertex.co) - (x, -z, y))) < .00001
        weights = {body.vertex_groups[r.group].name: r.weight for r in vertex.groups}
        assert abs(sum(weights.values()) - 1) < .00001
        assert all(abs(weights.get(key, 0) - w) < .00001 for key, w in mix.items())
    scene.render.resolution_x = scene.render.resolution_y = 540
    scene.render.resolution_percentage = 100
    scene.render.film_transparent = True
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    pivot = bpy.data.objects["Studio pivot"]
    for i, (take, yaw, phase) in enumerate([(0, 0, .08), (0, -42, .13), (0, 92, .15), (0, 165, .15),
                                           (1, 53, .23), (2, -63, .55), (3, -25, .27),
                                           (4, 14, .45), (5, -57, .54)]):
        select(scene, rig, take, phase)
        pivot.rotation_euler[2] = math.radians(yaw)
        scene.render.filepath = str(folder / f"view-{i}.png")
        assert "FINISHED" in bpy.ops.render.render(write_still=True)
    print("Acorn verified. Nine views, six actions and all rest positions, colors and weights.")


def export(rig, target):
    # Use a separate background process. Never resave the artist's scene.
    rig.data.pose_position = "REST"
    assert "FINISHED" in bpy.ops.export_scene.gltf(
        filepath=str(target), export_materials="NONE", export_vertex_color="NAME",
        export_vertex_color_name="Coat", export_all_vertex_colors=False,
        export_animations=False, export_skins=True, export_influence_nb=4,
        export_rest_position_armature=True, export_normals=True, export_yup=True,
        export_morph=False, export_lights=False, export_cameras=False, export_extras=False)
    data = target.read_bytes()
    assert data[:4] == b"glTF" and struct.unpack_from("<I", data, 8)[0] == len(data)
    gltf = json.loads(data[20:20 + struct.unpack_from("<I", data, 12)[0]])
    assert len(gltf["meshes"]) == len(gltf["skins"]) == 1
    primitive = gltf["meshes"][0]["primitives"][0]
    assert {"POSITION", "COLOR_0", "JOINTS_0", "WEIGHTS_0"} <= primitive["attributes"].keys()
    assert not gltf.get("animations") and not gltf.get("extensionsRequired")
    print("Exported weighted GLB with", len(gltf["skins"][0]["joints"]), "named joints")


def main(mode, starting_path, destination_dir):
    starting_path, destination_dir = Path(starting_path).resolve(), Path(destination_dir).resolve()
    if destination_dir.exists():
        raise FileExistsError(destination_dir)
    destination_dir.mkdir(parents=True)
    assert "FINISHED" in bpy.ops.wm.open_mainfile(filepath=str(starting_path), load_ui=False, use_scripts=False)
    scene = bpy.data.scenes[0]
    rig = bpy.data.objects["Shadow • puppet"]
    assert len(rig.pose.bones) == 48
    if mode == "build":
        build(scene, rig, Animal().design(), destination_dir / "Acorn.blend")
    elif mode == "verify":
        review(scene, rig, Animal().design(), destination_dir)
    elif mode == "export":
        export(rig, destination_dir / "Acorn.glb")
    else:
        raise ValueError("Choose build, verify or export.")


if __name__ == "__main__":
    main(*sys.argv[sys.argv.index("--") + 1:])

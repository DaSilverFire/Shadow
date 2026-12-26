"""Bake an editable camera take from the live bones and marks. See bake.sh."""

import math
import sys
from pathlib import Path

import bpy
from mathutils import Matrix, Vector

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import armature
import build
import studio


def frames(file):
    with file.open() as data:
        for line in data:
            frame, joints, marks, *camera = line.split()
            skin = []
            for _ in range(int(joints)):
                r = list(map(float, next(data).split()))
                skin.append(Matrix((r[:4], r[4:8], r[8:], (0, 0, 0, 1))))
            signs = []
            for _ in range(int(marks)):
                kind, *values = next(data).split()
                signs.append((kind, *map(float, values)))
            yield int(frame), skin, signs, list(map(float, camera))


def bake(rig, take):
    rig.animation_data_clear()
    for action in list(bpy.data.actions):
        bpy.data.actions.remove(action)
    previous = {}
    for frame, skin, _, _ in take:
        assert len(skin) == len(rig.data.bones)
        desired = {b.name: transform @ b.matrix_local for b, transform in zip(rig.data.bones, skin)}
        for pb in rig.pose.bones:
            bone = pb.bone
            if bone.name.startswith(("Thread", "Mote.", "Yarn")):
                continue
            parent = bone.parent
            opts = (
                {}
                if not parent
                else dict(parent_matrix=desired[parent.name], parent_matrix_local=parent.matrix_local)
            )
            local = bone.convert_local_to_pose(
                desired[bone.name], bone.matrix_local, invert=True, **opts
            )
            location, rotation, scale = local.decompose()
            if pb.name in previous and previous[pb.name].dot(rotation) < 0:
                rotation.negate()
            previous[pb.name] = rotation
            pb.location, pb.rotation_quaternion, pb.scale = location, rotation, scale
            for prop in ("location", "rotation_quaternion", "scale"):
                pb.keyframe_insert(prop, frame=frame, group=pb.name)
    act = rig.animation_data.action
    act.name = "Balloon pop"
    act.use_fake_user = True
    act.use_frame_range = True
    act.frame_start, act.frame_end = take[0][0], take[-1][0]
    act["trigger_frame"] = 19
    act["source"] = "Sources/ShadowCore/Balloon.hpp"
    act.deselect_keys()
    # In particular, the inflated rib cage must remain expressible as
    # rotation and scale keys. A sheared parent would displace the whole face.
    for frame, skin, _, _ in take:
        bpy.context.scene.frame_set(frame)
        for bone, transform in zip(rig.data.bones, skin):
            if bone.name.startswith(("Thread", "Mote.", "Yarn")):
                continue
            delta = rig.pose.bones[bone.name].matrix - transform @ bone.matrix_local
            assert max(abs(v) for row in delta for v in row) < 0.0015, (frame, bone.name)


def paint(name, rgb):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*rgb, 1)
    tree = mat.node_tree
    tree.nodes.clear()
    emit = tree.nodes.new("ShaderNodeEmission")
    emit.inputs[0].default_value = mat.diffuse_color
    output = tree.nodes.new("ShaderNodeOutputMaterial")
    output.location.x = 275
    tree.links.new(emit.outputs[0], output.inputs[0])
    return mat


def graphic(kind, colours):
    # Camera-facing, editable vector cutouts. The outer ring is ivory.
    if kind == "Quiver":
        points = [
            (0.082 * math.cos(3.98 * j / 24) + w, 0.83 * j / 24)
            for w, steps in ((0.019, range(-12, 13)), (-0.019, range(12, -13, -1)))
            for j in steps
        ]
        faces, rim = [tuple(range(len(points)))], 0
    else:
        star = kind == "Star"
        n = 10 if star else 40
        points = []
        for radius in (0.432, 0.364):
            for i in range(n):
                a = math.pi / 2 + math.tau * i / n
                r = radius * (0.51 if star and i % 2 else 1)
                points.append((math.cos(a) * r, math.sin(a) * r))
        rim = n
        faces = [(i, (i + 1) % n, n + (i + 1) % n, n + i) for i in range(n)] + [tuple(range(n, n * 2))]
    mesh = bpy.data.meshes.new(kind)
    mesh.from_pydata([(x, y, 0) for x, y in points], [], faces)
    mesh.materials.append(colours[kind])
    mesh.materials.append(colours["Rim"])
    for face in mesh.polygons:
        face.material_index = int(face.index < rim)
    mesh.update()
    return mesh


def effects(take, camera, center):
    collection = studio.group("Balloon pop  ·  sparks and dust")
    colours = {
        key: paint(key, value)
        for key, value in {
            "Rim": (1, 0.934, 0.765),
            "Star": (1, 0.488, 0.047),
            "Puff": (0.685, 0.608, 0.516),
            "Quiver": (0.054, 0.034, 0.057),
        }.items()
    }
    meshes = {key: graphic(key, colours) for key in ("Star", "Puff", "Quiver")}
    # A separate object for each travelling spark, even after its neighbour fades.
    paths = []
    for frame, _, marks, _ in take:
        for kind, x, y, size, angle, alpha, behind, flip in marks:
            candidates = [
                (math.hypot(keys[frame - 1][0] - x, keys[frame - 1][1] - y), i)
                for i, (name, keys) in enumerate(paths)
                if name == kind and frame - 1 in keys and frame not in keys
            ]
            if candidates:
                i = min(candidates)[1]
            else:
                i = len(paths)
                paths.append((kind, {}))
            paths[i][1][frame] = (x, y, size, angle, alpha, behind, flip)
    for index, (name, keys) in enumerate(paths):
        obj = bpy.data.objects.new(f"{name}  ·  {index + 1:02d}", meshes[name])
        collection.objects.link(obj)
        obj.parent = camera
        start, end = min(keys), max(keys)
        for frame in range(start - 1, end + 2):
            x, y, size, angle, alpha, behind, flip = keys[min(end, max(start, frame))]
            obj.location = (x, y - center, -12 - 0.01 * index if behind else -8 + 0.01 * index)
            obj.rotation_euler.z = angle
            factor = size * math.sqrt(alpha) if frame in keys else 0.00001
            obj.scale = (factor * flip, factor, factor)
            for key in ("location", "rotation_euler", "scale"):
                obj.keyframe_insert(key, frame=frame)


def main(source, input_file, destination):
    studio.isolated()
    if destination.exists() or destination.suffix != ".blend":
        raise FileExistsError("Choose a new .blend file for the rehearsal.")
    bpy.ops.wm.open_mainfile(filepath=str(source), load_ui=False)
    scene = bpy.context.scene
    rig = bpy.data.objects[armature.RIG]
    take = list(frames(input_file))
    bpy.context.preferences.edit.keyframe_new_interpolation_type = "LINEAR"
    scene.name = f"{source.stem}   /   Balloon pop"
    scene.frame_start, scene.frame_end = take[0][0], take[-1][0]
    scene.render.fps = 60
    scene.render.filepath = "//Frames/"
    scene.timeline_markers.clear()
    for frame, name in [
        (19, "Draw breath"),
        (25, "Squash"),
        (39, "Full"),
        (42, "Pop!"),
        (52, "Return"),
        (61, "Spring"),
        (70, "Land"),
        (79, "Ear flick"),
    ]:
        scene.timeline_markers.new(name, frame=frame)
    for prop in list(scene.objects):
        if prop.name.startswith(("Tangerine", "Firefly")):
            bpy.data.objects.remove(prop, do_unlink=True)
    yaw, elevation, width, pivot = take[0][3]
    cam = scene.camera
    center = width * (pivot - 0.5)
    aim = Vector((0, 0, center / math.cos(elevation)))
    cam.parent.rotation_euler.z = -yaw
    cam.data.ortho_scale = width
    cam.location = aim + Vector((0, -10 * math.cos(elevation), 10 * math.sin(elevation)))
    cam.rotation_euler = (aim - cam.location).to_track_quat("-Z", "Y").to_euler()
    bake(rig, take)
    effects(take, cam, center)
    for text in list(bpy.data.texts):
        if text.name.startswith("Read me"):
            bpy.data.texts.remove(text)
    note = bpy.data.texts.new("Read me · Pop")
    note.write(
        "Balloon pop  /  " + source.stem + "\n\nPlay the camera view at 60 fps. "
        "Timeline markers pick out the main poses. The cat's keys are on the armature. "
        "The sparks and puffs are under the camera in their own collection.\n\n"
        "This is a rehearsal of the shared motion. Change the live trick in Balloon.hpp and "
        "Companion.cpp, then run Art/Pipeline/Pop/bake.sh for a new editable take.\n"
    )
    scene.frame_set(39)
    build.configure(rig)
    bpy.data.orphans_purge(do_recursive=True)
    destination.parent.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=str(destination), compress=True, relative_remap=False)


if __name__ == "__main__":
    main(*(Path(arg).resolve() for arg in sys.argv[-3:]))

"""Pack a cat into one small file that the app draws live.

    blender -b --python live.py -- Shadow.blend Shadow.cat [--name Shadow] [--check poses.bin | --check-all poses.bin]

It holds the skinned model at rest, its bones, the painted materials, and every
performance as a track of landmarks (hip, chest, head, paws, tail and so on), sixty
a second. The app blends landmarks, never pictures, so he can face any way and be
part way through anything. A new cat needs nothing else but a file like this one.
"""

import argparse, struct, sys, wave, zlib
from pathlib import Path

import bpy
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import actions, armature, beans, contact, export, motions, pose, timing
from anatomy import SIDES

VERSION = 1
RATE = 60
CHANNELS = 139
FLAT = ("Lid", "Line", "Mouth", "Tongue")


def landmarks(p):
    """One pose as numbers. The order is mirrored in Sources/ShadowCore/Pose.hpp."""
    out = [*p.hip, *p.chest, *p.head, *p.back, *p.face, p.bodyTwist, p.haunchTwist]
    for s, _ in SIDES:
        out += [*p.ears[s]]
    out += [p.blink[1], p.blink[-1], *p.gaze, p.jaw, p.squeeze, getattr(p, "spiral", 0.0), *p.tailRoot]
    for v in p.tail[1:]:
        out += [*v]
    for i in (0, 1):
        for s, _ in SIDES:
            bend, root = (p.elbows, p.shoulders) if i == 0 else (p.knees, p.thighs)
            hock = p.hocks[s] if i else (0.0, 0.0, 0.0)
            out += [*p.paws[s, i], *p.toes[s, i], *bend[s], *hock, *root[s]]
    out += [*p.offset, *p.pivot, *p.turn]
    assert len(out) == CHANNELS, len(out)
    return out


def meshes(rig):
    """Every part he is drawn with, subdivided as it is in the pictures, at rest."""
    names = [b.name for b in rig.data.bones]
    vertices, triangles, parts = [], [], []
    materials = []
    count = 0
    # Append the inlays last to preserve all the original part and vertex indices.
    for obj in sorted(bpy.context.scene.objects, key=lambda o: (bool(o.get(beans.FLAG)), o.name)):
        if obj.type != "MESH" or obj.name.startswith(("Tangerine", "Firefly")):
            continue
        for m in obj.modifiers:
            if m.type == "ARMATURE":
                m.show_viewport = False
        bpy.context.view_layer.update()
        graph = bpy.context.evaluated_depsgraph_get()
        shown = obj.evaluated_get(graph)
        mesh = shown.to_mesh(preserve_all_data_layers=True, depsgraph=graph)
        mesh.calc_loop_triangles()
        groups = [names.index(g.name) if g.name in names else -1 for g in obj.vertex_groups]
        n = len(mesh.vertices)
        co = np.empty(n * 3, np.float32)
        mesh.vertices.foreach_get("co", co)
        world = np.array(obj.matrix_world, np.float32)
        co = np.c_[co.reshape(-1, 3), np.ones(n, np.float32)] @ world.T
        normal = np.array([v.normal[:] for v in mesh.vertices], np.float32)
        bone = np.zeros((n, 4), np.uint8)
        weight = np.zeros((n, 4), np.float64)
        spread = 0
        for v in mesh.vertices:
            w = sorted(((g.weight, groups[g.group]) for g in v.groups if groups[g.group] >= 0), reverse=True)
            w = [q for q in w if q[0] > 1e-4]
            spread = max(spread, len(w))
            w = w[:4]
            total = sum(q[0] for q in w)
            assert total > 0, (obj.name, v.index)
            for k, (a, b) in enumerate(w):
                bone[v.index, k] = b
                weight[v.index, k] = a / total
        uv = np.zeros((n, 2), np.float32)
        layer = mesh.uv_layers.get("Artwork")
        if layer:
            for loop, d in zip(mesh.loops, layer.data):
                uv[loop.vertex_index] = d.uv
        dye = dyed(mesh)
        if dye is not None:
            uv = np.c_[dye[:, 0] * 256 + dye[:, 1], dye[:, 2]].astype(np.float32)
        tri = np.array([t.vertices[:] for t in mesh.loop_triangles], np.uint32)
        kind = np.array([t.material_index for t in mesh.loop_triangles])
        # Weights must add up to exactly 255 for the skin to stay closed.
        whole = np.floor(weight * 255 + 0.5).astype(np.int32)
        whole[:, 0] += 255 - whole.sum(1)
        block = np.zeros(n, dtype=[("p", "<3f4"), ("n", "<3f4"), ("uv", "<2f4"), ("b", "4u1"), ("w", "4u1")])
        block["p"], block["n"], block["uv"], block["b"], block["w"] = co[:, :3], normal, uv, bone, whole
        vertices.append(block)
        for index, m in enumerate(obj.data.materials):
            chosen = tri[kind == index]
            if not len(chosen):
                continue
            if m.name not in materials:
                materials.append(m.name)
            parts.append((sum(len(t) for t in triangles) * 3, len(chosen) * 3, materials.index(m.name)))
            triangles.append(chosen + count)
        count += n
        shown.to_mesh_clear()
        print("PART", obj.name, n, "vertices", len(tri), "triangles, up to", spread, "bones")
    return np.concatenate(vertices), np.concatenate(triangles), parts, materials


def dyed(mesh):
    """The colour of every vertex, 0 to 255, if this mesh has markings. They are in a
    colour attribute called Coat, as plain numbers from 0 to 1 the way they should look
    on screen, and multiply the picture of his coat."""
    marks = mesh.color_attributes.get("Coat")
    if marks is None:
        return None
    assert marks.domain == "POINT", "Paint Coat on the points, not the corners"
    c = np.empty(len(marks.data) * 4, np.float32)
    marks.data.foreach_get("color", c)
    return np.clip(np.round(c.reshape(-1, 4)[:, :3] * 255), 0, 255)


def painting(word, side):
    """A material picture, stored the way it is displayed, top row first. It is the one
    in the material that has this word in its name."""
    material = next(m for m in bpy.data.materials if word in m.name)
    source = next(n.image for n in material.node_tree.nodes if n.type == "TEX_IMAGE")
    img = source.copy()
    img.scale(side, side)
    px = np.empty(side * side * 4, np.float32)
    img.pixels.foreach_get(px)
    px = px.reshape(side, side, 4)[::-1]
    bpy.data.images.remove(img)
    out = np.empty((side, side, 4), np.uint8)
    out[:, :, :3] = np.clip(px[:, :, :3] * 255 + 0.5, 0, 255)
    out[:, :, 3] = 255
    return out


def flat(name):
    node = next(n for n in bpy.data.materials[name].node_tree.nodes if n.type == "EMISSION")
    c = np.array(node.inputs["Color"].default_value[:3])
    return tuple(np.where(c <= 0.0031308, c * 12.92, 1.055 * np.maximum(c, 0) ** (1 / 2.4) - 0.055)) + (1.0,)


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("blend", type=Path)
    ap.add_argument("out", type=Path)
    ap.add_argument("--name", default="Shadow")
    proof = ap.add_mutually_exclusive_group()
    proof.add_argument("--check", type=Path, help="Write 160 poses as a reference for the live solver")
    proof.add_argument("--check-all", type=Path, help="Write reference matrices at every live sample")
    args = ap.parse_args(argv)
    bpy.ops.wm.open_mainfile(filepath=str(args.blend.resolve()), load_ui=False)
    rig = bpy.data.objects[armature.RIG]
    rig.animation_data_clear()
    for b in rig.pose.bones:
        b.matrix_basis.identity()
    envelope = contact.Envelope(rig)
    bones = list(rig.data.bones)
    rest = np.array([np.array(b.matrix_local, np.float32) for b in bones])
    length = np.array([b.length for b in bones], np.float32)

    # Keep the authored action labels when repacking an older puppet. The live
    # player and clip catalog identify each performance by its key.
    labels = {a["key"]: a.name for a in bpy.data.actions if "key" in a}
    catalog = {key: actions.for_pet(bpy.context.scene, clip) for key, clip in motions.CLIPS.items()}

    def performance(key, t):
        return envelope.prepare(catalog[key].pose(t))

    clips, tracks, first = [], [], 0
    # Choose the verification rows in advance so even a full reference
    # export evaluates each procedural performance only once.
    lengths = {}
    for key in export.ORDER + export.LIVE:
        seconds = timing.LENGTHS.get(key, catalog[key].duration)
        lengths[key] = (seconds, max(2, round(seconds * RATE)) + 1)
    total = sum(n for _, n in lengths.values())
    picks = set(np.random.default_rng(5).choice(total, 160, replace=False)) if args.check else set()
    proofs = bytearray()
    for key, (seconds, n) in lengths.items():
        c = catalog[key]
        rows = []
        for i in range(n):
            p = performance(key, i / (n - 1))
            rows.append(landmarks(p))
            if args.check_all or first + i in picks:
                m = pose.transforms(p, rig)
                proofs.extend(struct.pack("<I", first + i))
                proofs.extend(np.asarray([m[b.name] for b in bones], dtype="<f4").tobytes())
        tracks.append(np.array(rows, np.float32))
        clips.append((key, labels.get(key, c.title), c.family, seconds, n, first, int(c.loop), motions.STRIDES.get(key, 0.0)))
        first += n
    tracks = np.concatenate(tracks)
    assert np.isfinite(tracks).all()

    if args.check or args.check_all:
        with (args.check or args.check_all).open("wb") as f:
            f.write(struct.pack("<II", total if args.check_all else len(picks), len(bones)))
            f.write(proofs)

    vertices, triangles, parts, materials = meshes(rig)
    side = 256
    pictures = [painting("velvet", side), painting("iris", side)]
    if beans.MATERIAL in materials:
        pictures.append(painting(beans.MATERIAL, side))
    coats = [o for o in bpy.context.scene.objects if o.type == "MESH" and any("velvet" in m.name for m in o.data.materials)]
    marked = [o.data.color_attributes.get("Coat") is not None for o in coats]
    assert all(marked) or not any(marked), "Either every part of his coat has markings or none has"
    kinds = []
    for name in materials:
        if "velvet" in name:
            # Painted by the angle of the surface, and dyed if he has markings.
            kinds.append((3 if all(marked) else 0, 0, (1.0, 1.0, 1.0, 1.0)))
        elif name == beans.MATERIAL:
            kinds.append((1, 2, (1.0, 1.0, 1.0, 1.0)))
        elif "iris" in name:
            kinds.append((1, 1, (1.0, 1.0, 1.0, 1.0)))  # painted flat, by its own map
        else:
            assert name in FLAT, name
            kinds.append((2, 0, flat(name)))

    # The line around him: red, green, blue and strength, 0 to 1.
    if "outline" in bpy.context.scene:
        kinds.append((4, 0, tuple(float(v) for v in bpy.context.scene["outline"])))
    # What his pages in the app are painted in.
    if "page" in bpy.context.scene:
        kinds.append((5, 0, (*(float(v) for v in bpy.context.scene["page"]), 1.0)))

    order = [b.name for b in bones]
    body = bytearray()
    offsets = []

    def put(data):
        while len(body) % 16:
            body.append(0)
        offsets.append(len(body))
        body.extend(data)

    put(b"".join(struct.pack("<24s", n.encode()) for n in order))
    put(rest.tobytes())
    put(length.tobytes())
    # The idle row's first reserved word tells the player which effects and
    # voices go with this puppet. The 80-byte rows and all slot IDs stay put.
    dog = bool(bpy.context.scene.get("breed"))
    # An optional mono purr follows the pose block. Earlier players locate
    # the vertex data by its directory entry and skip these extra bytes.
    purr = b""
    if not dog:
        path = Path(__file__).resolve().parents[1] / "Audio" / "Purr.wav"
        with wave.open(str(path), "rb") as voice:
            assert (voice.getframerate(), voice.getnchannels(), voice.getsampwidth()) == (24000, 1, 2)
            assert voice.getnframes() == round(24000 * timing.LENGTHS["purr"])
            purr = voice.readframes(voice.getnframes())

    def metadata(key):
        if key == "purr" and purr:
            return 24000, len(purr) // 2
        return int(key == "idle" and dog), 0

    assert all(len(t.encode()) < 24 for _, t, *_ in clips), "Action name too long"
    put(b"".join(struct.pack("<12s24s16sfIIIfII", k.encode(), t.encode(), f.encode(), s, n, a, loop, d,
                             *metadata(k))
                 for k, t, f, s, n, a, loop, d in clips))
    put(tracks.tobytes() + purr)
    put(vertices.tobytes())
    put(triangles.astype("<u4").tobytes())
    put(b"".join(struct.pack("<IIII", a, n, m, 0) for a, n, m in parts))
    put(b"".join(struct.pack("<IIII4f", kind, picture, 0, 0, *colour) for kind, picture, colour in kinds))
    put(b"".join(p.tobytes() for p in pictures))
    counts = [len(bones), len(clips), CHANNELS, len(tracks), len(vertices), len(triangles) * 3, len(parts), len(kinds), len(pictures), side]
    head = struct.pack("<8sII32s", b"SHDWCAT1", VERSION, zlib.crc32(bytes(body)), args.name.encode())
    head += struct.pack("<10I", *counts) + struct.pack("<10I", *offsets)
    assert len(head) == 128, len(head)
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_bytes(head + bytes(body))
    print("CAT", args.out, round(args.out.stat().st_size / 1e6, 2), "MB", dict(zip("bones clips channels frames vertices indices parts materials pictures side".split(), counts)))


if __name__ == "__main__":
    main(sys.argv[sys.argv.index("--") + 1 :])

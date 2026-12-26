"""Render the dream toys in Shadow's studio. Run in a fresh background Blender process."""
import argparse
import sys
from pathlib import Path

import bpy

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent)]
import miniatures
import studio


def linear(c):
    v = int(c, 16) / 255
    return v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4


def finish(label, rough, glint):
    pigment = bpy.data.materials.new("Toy · " + label)
    pigment.diffuse_color = tuple(linear(label[i:i+2]) for i in (0, 2, 4)) + (1.0,)
    pigment.roughness = rough
    pigment.specular_intensity = glint
    sockets = pigment.node_tree.nodes["Principled BSDF"].inputs
    sockets["Base Color"].default_value = pigment.diffuse_color
    sockets["Roughness"].default_value = rough
    sockets["Specular IOR Level"].default_value = glint
    sockets["Sheen Weight"].default_value = 0.17 if rough > 0.72 else 0.0
    return pigment


def solid(label, vertices, faces, tones, collection, mat):
    mesh = bpy.data.meshes.new(label)
    mesh.from_pydata(vertices.tolist(), [], faces)
    assert not mesh.validate(verbose=True), label
    mesh.shade_smooth()
    colors = list(dict.fromkeys(tones))
    for color in colors:
        mesh.materials.append(mat(color))
    if len(colors) > 1:
        ids = {name: i for i, name in enumerate(colors)}
        for polygon, color in zip(mesh.polygons, tones):
            polygon.material_index = ids[color]
    subject = bpy.data.objects.new(label, mesh)
    collection.objects.link(subject)
    return subject


def assemble(name, size, samples, clay, pose=0.0):
    studio.WIDTH = 4.0
    studio.ELEVATION = 5
    studio.LIFT = 1
    scene = studio.setup(side=size, samples=samples)
    studio.turntable(scene)
    for lamp in bpy.data.lights:
        lamp.energy *= .77
    scene.world.color = (.62, .62, .74)
    print("Studio", scene.render.engine, scene.view_settings.view_transform)
    tray = studio.group("Daydream · " + name.title())
    bank = {}
    items = miniatures.make(name, not clay)
    counts = [0, 0]
    for label, v, faces, tones, rough, glint, group in items:
        if pose:
            miniatures.flex(name, v, group, pose)
        v[:, 2] += 1
        def material(color, rough=rough, glint=glint):
            token = ("989297", .68, .21) if clay else (color, rough, glint)
            if token not in bank:
                bank[token] = finish(*token)
            return bank[token]
        solid(label, v, faces, tones, tray, material)
        counts[0] += len(v)
        counts[1] += len(faces)
    print("MADE", name, len(items), "pieces", counts[0], "vertices", counts[1], "polygons")
    return scene


def take(opts, name):
    view = {"fish": -.18, "mouse": -.27, "disc": .13}.get(name, 0)
    scene = assemble(name, opts.size, opts.samples, opts.clay)
    studio.orbit(view)
    if opts.save:
        target = opts.folder / (name.title() + ".blend")
        if target.exists():
            raise FileExistsError(target)
        scene.render.filepath = "//" + name + ".png"
        assert "FINISHED" in bpy.ops.wm.save_as_mainfile(filepath=str(target), compress=True)
        assert "FINISHED" in bpy.ops.wm.open_mainfile(filepath=str(target), load_ui=False, use_scripts=False)
    studio.render(opts.folder / (name + ".png"))
    if opts.proof:
        for angle, suffix in [(-.95, "-three"), (1.84, "-side")]:
            studio.orbit(angle)
            studio.render(opts.folder / (name + suffix + ".png"))
    if opts.motion and name in ("fish", "butterfly"):
        for j in range(1, 6):
            assemble(name, opts.size, opts.samples, False, j / 5)
            studio.orbit(view)
            studio.render(opts.folder / (name + "-" + str(j) + ".png"))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("toys", nargs="*", default=miniatures.SUBJECTS)
    parser.add_argument("--size", type=int, default=256)
    parser.add_argument("--samples", type=int, default=16)
    parser.add_argument("--clay", action="store_true")
    parser.add_argument("--save", action="store_true")
    parser.add_argument("--proof", action="store_true")
    parser.add_argument("--motion", action="store_true")
    options = parser.parse_args(sys.argv[sys.argv.index("--")+1:])
    options.folder = options.folder.resolve()
    options.folder.mkdir(parents=True, exist_ok=True)
    for word in options.toys:
        assert word in miniatures.SUBJECTS
        take(options, word)

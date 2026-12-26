"""Paint the material captures and the amber eye texture inside Blender.

The captures encode camera-relative illumination. Surface normals, curvature,
occlusion and silhouette are sampled from each deformed mesh at render time.
"""

import bpy
import numpy as np
from pathlib import Path


def srgb8(rgb):
    c = np.clip(np.asarray(rgb) / 255.0, 0, 1)
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


def rgb(hexcode):
    return tuple(float(x) for x in srgb8(bytes_to_rgb(hexcode))) + (1.0,)


def bytes_to_rgb(hexcode):
    return [int(hexcode[i : i + 2], 16) for i in (0, 2, 4)]


def texture(name, values, folder):
    h, w = values.shape[:2]
    # Generated in scene-linear space. Pack the very same PNG kept beside the .blend.
    img = bpy.data.images.new(name, width=w, height=h, alpha=False, float_buffer=True)
    img.colorspace_settings.name = "Linear Rec.709"
    px = np.ones((h, w, 4), dtype=np.float32)
    px[:, :, :3] = srgb8(values)
    img.pixels.foreach_set(px.ravel())
    img.update()
    img.file_format = "PNG"
    img.filepath_raw = str(folder / (name + ".png"))
    img.save_render(img.filepath_raw, scene=bpy.context.scene)
    path = img.filepath_raw
    bpy.data.images.remove(img)
    result = bpy.data.images.load(path, check_existing=False)
    result.name = name
    result.pack()
    return result


def paint(folder, n=512):
    folder = Path(folder).resolve()
    folder.mkdir(parents=True, exist_ok=True)
    yy, xx = np.mgrid[0:n, 0:n]
    x, y = (((axis + 0.5) / n * 2 - 1)[..., None] for axis in (xx, yy))
    rad = np.sqrt(x * x + y * y)
    z = np.sqrt(np.maximum(0.0, 1.0 - rad * rad))
    a = np.arctan2(y, x)

    def key(nx, ny, nz, e):
        return np.clip((nx * x + ny * y + nz * z) / (nx * nx + ny * ny + nz * nz) ** 0.5, 0, 1) ** e

    def blob(cx, cy, wx, wy):
        return np.exp(-(((x - cx) / wx) ** 2) - ((y - cy) / wy) ** 2)

    # Ink-black broad planes and a slender cool rim make the outer
    # contour carry the pose. A slight reflected edge separates crossing paws.
    base = [6.0, 6.0, 9.0] + key(-0.65, 0.77, 0.52, 1.4) * [5, 5, 7] + key(0.84, 0.33, 0.41, 2) * [2, 2, 3]
    edge = np.maximum(0, 1 - z)
    base += edge**6.2 * ([32, 32, 35] + key(-0.64, 0.84, 0.13, 2) * [12, 12, 16])
    base += edge**3.8 * key(0.72, 0.67, 0.15, 3) * [9, 9, 14]
    coat = texture("Midnight velvet", base, folder)
    # A single soft ring of gold. No catchlights, markings or applied decals.
    honey = [251.0, 202.0, 80.0] - y * [4.0, 12.0, 13.0]
    inside = np.clip((0.739 - rad) * 130 + 0.5, 0, 1)
    gold = honey + (np.array([6.0, 6.0, 10.0]) - honey) * inside
    iris = texture("Honey and sunlight", gold, folder)
    brass = (
        [238.0, 149.0, 42.0]
        + key(-0.65, 0.72, 0.41, 4) * [45, 97, 140]
        + key(0.87, 0.4, 0.13, 8) * [22, 73, 72]
    )
    brass += blob(0.02, -0.55, 0.98, 0.25) * [32, 52, 40] - blob(0.2, -0.185, 1.04, 0.16) * [74, 71, 23]
    brass += edge * [34, 82, 88]
    metal = texture("Little moon", brass, folder)
    return coat, iris, metal


class Shader:
    def __init__(self, name, color):
        m = self.mat = bpy.data.materials.new(name)
        m.use_nodes = True
        m.diffuse_color = rgb(color)
        self.tree = m.node_tree
        self.tree.nodes.clear()
        out = self.new("OutputMaterial", 690, 100)
        self.em = self.new("Emission", 455, 100)
        self.em.inputs["Color"].default_value = rgb(color)
        self.link(self.em.outputs[0], out.inputs[0])

    def new(self, kind, x, y):
        n = self.tree.nodes.new("ShaderNode" + kind)
        n.location = (x, y)
        return n

    def link(self, a, b):
        self.tree.links.new(a, b)

    def paint(self, texture, cap=True):
        node = self.new("TexImage", -520, 100)
        node.image = texture
        node.extension = "EXTEND"
        node.interpolation = "Linear"
        if cap:
            geo = self.new("NewGeometry", -1420, 90)
            view = self.new("VectorTransform", -1210, 90)
            view.vector_type = "NORMAL"
            view.convert_from = "WORLD"
            view.convert_to = "CAMERA"
            self.link(geo.outputs["Normal"], view.inputs["Vector"])
            mad = self.new("VectorMath", -950, 90)
            mad.operation = "MULTIPLY_ADD"
            mad.inputs[1].default_value = (0.5, 0.5, 0.5)
            mad.inputs[2].default_value = (0.5, 0.5, 0.5)
            self.link(view.outputs[0], mad.inputs[0])
            self.link(mad.outputs[0], node.inputs[0])
        else:
            uv = self.new("UVMap", -800, 100)
            uv.uv_map = "Artwork"
            self.link(uv.outputs[0], node.inputs[0])
        return node.outputs[0]

    def finish(self, source, contact=0):
        if contact:
            ao = self.new("AmbientOcclusion", -198, -152)
            ao.samples = 3
            ao.inputs["Distance"].default_value = 0.295
            blend = self.new("MixRGB", 163, 100)
            blend.blend_type = "MULTIPLY"
            blend.inputs[0].default_value = contact
            self.link(source, blend.inputs[1])
            self.link(ao.outputs[1], blend.inputs[2])
            source = blend.outputs[0]
        self.link(source, self.em.inputs[0])
        return self.mat


def inks(folder):
    coat, iris, metal = paint(folder)
    mats = {}
    s = Shader("01 · Midnight velvet", "22212c")
    mats["coat"] = s.finish(s.paint(coat), 0.74)
    s = Shader("03 · Marigold iris", "ffc447")
    mats["iris"] = s.finish(s.paint(iris, False))
    s = Shader("04 · Brass", "fac752")
    mats["brass"] = s.finish(s.paint(metal), 0.27)
    for n, h in {
        "pad": "16151a",
        "line": "0e0d17",
        "lid": "fbd572",
        "mouth": "3f1932",
        "tongue": "f4949a",
        "star": "ffe098",
    }.items():
        mats[n] = Shader(n.capitalize(), h).mat
    for mat, color in (("wool", "be5535"), ("strand", "ffac56"), ("wrap", "f68440")):
        s = Shader(mat.capitalize(), color)
        matcap = s.paint(metal)
        blend = s.new("MixRGB", -180, 180)
        blend.blend_type = "MULTIPLY"
        blend.inputs[0].default_value = 0.53 if mat == "wool" else 0.35
        blend.inputs[1].default_value = rgb(color)
        s.link(matcap, blend.inputs[2])
        mats[mat] = s.finish(blend.outputs[0], 0.5)
    return mats

# The colour his pages in the app are painted in, as it looks on screen. It goes with his eyes.
PAGE = (0xFF / 255, 0xD2 / 255, 0x57 / 255)

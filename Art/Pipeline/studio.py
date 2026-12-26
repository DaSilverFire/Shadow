"""Fixed lighting, orthographic eight-view camera and repeatable render settings."""

import bpy
from math import sin, cos, radians
from mathutils import Vector as V
from pathlib import Path

ELEVATION = 18.0
LIFT = 1.115
WIDTH = 4.76
# Actor's projected direction, clockwise from the lower edge of the display
DIRECTIONS = ("S", "SW", "W", "NW", "N", "NE", "E", "SE")


def isolated():
    if not bpy.app.background:
        raise RuntimeError("Run the Shadow pipeline in a new Blender --background process.")


def setup(side=480, samples=8):
    isolated()
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version = 0
    s = bpy.context.scene
    s.name = "Shadow   /   Moonlight"
    s.unit_settings.system = "METRIC"
    s.unit_settings.scale_length = 0.1
    s.render.engine = "CYCLES"
    s.render.film_transparent = True
    s.render.dither_intensity = 0.0
    s.render.fps = 30
    s.render.resolution_x = s.render.resolution_y = side
    s.render.resolution_percentage = 100
    s.render.image_settings.file_format = "PNG"
    s.render.image_settings.color_mode = "RGBA"
    s.render.image_settings.color_depth = "8"
    s.render.image_settings.compression = 12
    s.render.use_persistent_data = True
    s.render.threads_mode = "FIXED"
    s.render.threads = 5
    s.view_settings.view_transform = "Standard"
    s.cycles.samples = samples
    s.cycles.use_denoising = False
    s.cycles.use_adaptive_sampling = False
    s.cycles.max_bounces = 1
    s.cycles.diffuse_bounces = 0
    s.cycles.glossy_bounces = 0
    s.cycles.transparent_max_bounces = 3
    s.cycles.use_animated_seed = False
    s.cycles.seed = 19
    s.cycles.filter_width = 1.35
    world = bpy.data.worlds.new("Twilight")
    world.color = (0.4, 0.425, 0.466)
    s.world = world
    return s


def group(name):
    c = bpy.data.collections.new(name)
    bpy.context.scene.collection.children.link(c)
    return c


def turntable(scene, lights=True):
    c = group("Studio  ·  orthographic orbit")
    anchor = bpy.data.objects.new("Studio pivot", None)
    c.objects.link(anchor)
    anchor.empty_display_size = 0.135
    data = bpy.data.cameras.new("Eight-view lens")
    data.type = "ORTHO"
    data.ortho_scale = WIDTH
    cam = bpy.data.objects.new("Eight-view lens", data)
    c.objects.link(cam)
    a = radians(ELEVATION)
    cam.location = V((0, -10 * cos(a), 10 * sin(a) + LIFT))
    cam.rotation_euler = (V((0, 0, LIFT)) - cam.location).to_track_quat("-Z", "Y").to_euler()
    cam.parent = anchor
    scene.camera = cam
    if lights:
        for name, co, color, energy, size in [
            ("Window", (-3, -4, 6), (1, 0.936, 0.88), 380, 4.5),
            ("Bounce", (4, -3, 2), (0.67, 0.82, 1), 140, 4),
            ("Moon edge", (2, 3, 4), (0.82, 0.86, 1), 580, 3.2),
        ]:
            d = bpy.data.lights.new(name, "AREA")
            d.shape = "DISK"
            d.energy = energy
            d.color = color
            d.size = size
            o = bpy.data.objects.new(name, d)
            c.objects.link(o)
            o.parent = anchor
            o.location = co
            o.rotation_euler = (V((0, 0, 1)) - o.location).to_track_quat("-Z", "Y").to_euler()
    return anchor


def orbit(index):
    # From camera +X the cat looks to screen left.
    bpy.data.objects["Studio pivot"].rotation_euler.z = radians(45 * index)


def render(path):
    s = bpy.context.scene
    s.render.filepath = str(Path(path).resolve())
    bpy.ops.render.render(write_still=True)


def clay():
    mat = bpy.data.materials.new("Bisque  ·  silhouette proof")
    mat.diffuse_color = (0.44, 0.422, 0.386, 1)
    mat.roughness = 0.79
    return {s: mat for s in ("coat", "ear", "pad")}

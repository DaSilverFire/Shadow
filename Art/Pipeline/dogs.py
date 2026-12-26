"""Puppies for the live pet catalog. Build with Blender in a clean background session.

blender -b --factory-startup --python-exit-code 1 --python Art/Pipeline/dogs.py -- Art/Blender/Shadow.blend Art/Blender [names...]
"""

import math
import sys
from pathlib import Path
import bpy
import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import armature
import beans
import cats
import studio
from anatomy import HEAD, SIDES, V
from cats import SKULL, CROWN, Skin, Ear, ink, ramp, union, on_head, blot
from sculpt import surface
from topology import Mesh


def coat_mesh(mesh, name, colour):
    """A small closed detail, skinned and dyed in the same material as the body."""
    crown = cats.parts(CROWN)[0]
    obj = mesh.create(name, {"fur": crown.data.materials[0]}, crown.users_collection[0])
    obj.parent = bpy.data.objects[armature.RIG]
    modifier = obj.modifiers.new("Shadow  ·  skin", "ARMATURE")
    modifier.object = obj.parent
    g = obj.data.color_attributes.new("Coat", "FLOAT_COLOR", "POINT")
    co = cats.read(obj.data)
    rgb = colour(co) if callable(colour) else np.broadcast_to(colour, co.shape)
    g.data.foreach_set("color", np.c_[rgb, np.ones(len(co))].astype(np.float32).ravel())
    return obj


def front(field, x, z):
    """Front intersection on the muzzle, including the slope at its lower edge."""
    a, b = np.full_like(x, -1.05), np.full_like(x, 0.0)
    for _ in range(20):
        half = (a + b) / 2
        outer = field(x, half, z) > 0
        a, b = np.where(outer, half, a), np.where(outer, b, half)
    return (a + b) / 2


def face(field, nose, spacing, size, sniff):
    # Keep the eye centres near the gaze and lid pivots, even as the skull changes.
    for word in cats.FACE:
        for obj in cats.parts(word):
            points = cats.read(obj.data) - SKULL
            x, y, z = points.T.copy()
            depth = y - np.array([surface(u, v) for u, v in zip(x, z)])
            if word == "Mew":
                x *= 0.93
                z = -0.331 + (z + 0.279) * 0.91
                # The jaw pulls the dark patch and its tongue out of the muzzle.
                # Recess both at rest, then meet the curved chin when open.
                y = front(field, x, z) + depth - 0.005
            else:
                x = (x - np.sign(x) * 0.262) * size + np.sign(x) * spacing
                z = (z + 0.055) * size - 0.015
                y = front(field, x, z) + depth
            cats.write(obj.data, SKULL + np.column_stack([x, y, z]))
    # Slightly rounded triangular nose. A small cool highlight is painted directly on it.
    mesh = Mesh()
    center = HEAD + V((0, -sniff, -0.158))

    def sculpt(v):
        x, y, z = v
        return V((x * (1 + 0.26 * z / 0.075), y - 0.16 * z, z))

    mesh.lens(center, (nose, 0.075, 0.076), "Head", "fur", shape=sculpt, n=28, h=18)

    def dye(co):
        x, y, z = (co - np.asarray(center)).T
        sheen = np.exp(
            -(((x + 0.024) / 0.052) ** 2 + ((z - 0.044) / 0.02) ** 2 + ((y + 0.069) / 0.054) ** 2)
        )
        return (
            ink("211D29")
            + ramp(z, -0.035, 0.069)[:, None] * ink("201F29")
            + sheen[:, None] * ink("47414B")
        )

    coat_mesh(mesh, "05  ·  Button nose", dye)


def floppy(side, joint, golden, colour, spot=False):
    """A continuous drop from a tucked crown root to a broad, rounded ear tip."""
    mesh = Mesh()
    # x, y, z, depth, width, influence of the moving ear bone
    shape = [
        (0.485, 0.038, 0.501, 0, 0, 0.22),
        (0.512, 0.032, 0.476, 0.126, 0.087, 0.32),
        (0.595, 0.018, 0.409, 0.228, 0.135, 0.48),
        (0.677, 0.007, 0.320, 0.291, 0.143, 0.62),
        (0.718, -0.036, 0.133, 0.300, 0.150, 0.73),
        (0.752, -0.065, -0.046, 0.283, 0.152, 0.82),
        (0.752, -0.099, -0.199, 0.229, 0.138, 0.85),
        (0.718, -0.120, -0.285, 0.138, 0.091, 0.87),
        (0.670, -0.139, -0.316, 0, 0, 0.88),
    ]

    def sample(record, a, t):
        x, y, z, broad, wide, influence = record
        u, v = math.sin(a), math.cos(a)
        x += wide * v - 0.21 * broad * u
        y += broad * u + 0.21 * wide * v
        z += 0.065 * u * broad
        if golden:
            x += 0.058 * ramp(t, 4, 7) + 0.021 * math.cos(3 * a + 0.36 * t) * ramp(t, 3, 5) * ramp(
                t, 8, 6
            )
            z -= 0.087 * ramp(t, 3, 8)
            y += 0.08 * ramp(t, 4, 8)
        else:
            y -= 0.059 * ramp(t, 5, 8)
        p = HEAD + V((side * x, y, z))
        return p, {"Head": 1 - influence, joint: influence}

    mesh.loft(shape, sample, "fur", n=44, steps=6)

    def dye(co):
        x, y, z = (co - SKULL).T
        edge = ramp(z, 0.26, -0.25)
        base = colour * (1 - 0.13 * edge[:, None])
        return base

    name = "05  ·  Velvet ear " + joint
    ear = coat_mesh(mesh, name, dye)
    if spot:
        # Subdivide precisely on the two spot outlines so their curves hold at close range.
        weights = np.asarray([[w.get("Head", 0), w.get(joint, 0)] for w in mesh.weights])
        ring = Skin(
            name,
            np.array(mesh.vertices),
            np.array([p.vertices[:] for p in ear.data.polygons if len(p.vertices) == 4]),
            weights,
            ["Head", joint],
        )
        ring.tris = np.array([p.vertices[:] for p in ear.data.polygons if len(p.vertices) == 3])
        ring.base(lambda s: dye(s.p))

        def dots(s):
            _, y, z = on_head(s)
            a = np.hypot((y + 0.13) * 1.05, z - 0.16)
            b = np.hypot(y - 0.024, z + 0.126)
            return np.maximum(0.127 - a, 0.087 - b)

        ring.mark(ink("2C2D41"), dots)
        ring.finish()


class Puppy:
    def __init__(
        self,
        breed,
        ear,
        tail,
        *,
        trunk,
        cheeks=0.056,
        crown=0.56,
        snout=0.795,
        eye=0.865,
        spacing=0.289,
        nose=0.106,
        joints=9.0,
        feather=0,
        second=None,
        muzzle_width=0.255,
        breadth=1.0,
    ):
        bpy.context.scene["breed"] = breed
        bpy.context.scene["species"] = "dog"
        left = Ear(**ear) if ear else None
        right = Ear(**{**ear, **second}) if second else left

        def field(x, y, z):
            shape = cats.skull(x / breadth, y, z, cheeks, crown)
            # Short, broad snout. The oral plane recedes a little into the chin.
            d = np.sqrt(
                (x / muzzle_width) ** 2 + ((y + 0.535) / (snout - 0.535)) ** 2 + ((z + 0.247) / 0.187) ** 2
            )
            muzzle = (d - 1) * 0.219
            shape = union(shape, muzzle, 0.093)
            if left:
                shape = union(union(shape, left.solid(x, y, z), 0.115), right.solid(-x, y, z), 0.115)
            return shape

        p, quads = cats.net(field, (-0.99, min(-0.93, -snout - 0.086), -0.67), (0.99, 0.73, 1.21), 0.0235)
        positive = p[:, 0] > 0
        lift = np.zeros(len(p))
        if left:
            lift = ramp(p[:, 2], 0.21, 0.72) * ramp(np.abs(p[:, 0]), 0.10, 0.29)
        weights = np.column_stack((1 - lift, lift * positive, lift * ~positive))
        self.head = Skin(CROWN, p + SKULL, quads, weights, ["Head", "Ear.L", "Ear.R"])
        self.body = cats.new_body(**trunk)
        self.tail = cats.new_tail(tail, joints=joints, feather=feather)
        self.ears = (left, right)
        face(field, nose, spacing, eye, snout - 0.021)

    def tint(self, base):
        for coat in (self.head, self.body, self.tail):
            coat.base(base)

    def finish(self, eyes, edge, hue, shade, rim, inside=None):
        if inside:
            self.head.mark(ink(inside), cats.inner_ear(*self.ears), soft=0.041)
        for coat in (self.head, self.body, self.tail):
            coat.finish()
        cats.light(shade, rim)
        cats.eyes(eyes, "201C29", "302333", "31202A", size=0.754)
        x, y, _ = cats.ball()
        k = ramp(-y, -0.56, 0.85)
        radius = np.hypot(x, y)
        light = ink(eyes)
        iris = light * (0.74 + 0.26 * k[..., None])
        pupil = ink("211C27") + 0.028 * k[..., None]
        c = pupil + (iris - pupil) * ramp(radius, 0.685, 0.767)[..., None]
        gleam = ramp(np.hypot(x + 0.30, y - 0.36), 0.205, 0.157)
        cats.picture("iris", c + (ink("FFF9E6") - c) * gleam[..., None])
        cats.flat("Mouth", "582439")
        cats.flat("Tongue", "FF8596")
        cats.page(hue)
        cats.outline(edge, 0.72)


def biscuit():
    """A fawn corgi with a cream blaze, a pair of satellite ears and a bouncing pom tail."""
    d = Puppy(
        "corgi",
        dict(
            base=(0.346, 0.036, 0.201),
            tip=(0.607, -0.118, 0.785),
            wide=0.36,
            point=0.090,
            turn=29,
            thick=0.9,
            full=0.08,
        ),
        (0.166, 0.209, 0.228, 0.220, 0.157, 0.103),
        trunk=dict(wide=1.13, legs=1.11, low=0.064, haunch=0.107, bib=0.088),
        cheeks=0.095,
        crown=0.513,
        snout=0.783,
        joints=3.95,
        spacing=0.292,
    )
    gold = ink("E68D3C")
    white = ink("FFF4D9")
    d.tint(gold)
    d.body.mark(ink("BF5626"), lambda s: s.p[:, 2] - 1.135, soft=0.397, cut=False, strength=0.67)
    d.body.mark(white, cats.socks(0.307, 0.320))
    d.body.mark(white, cats.belly)

    def front_ribbon(s):
        x, y, z = s.p.T
        return (
            -0.405
            - y
            + 0.247 * ramp(z, 0.55, 1.30)
            + 0.064 * np.cos(7 * x)
            - 0.122 * ramp(0.61 - z, -0.11, 0.27)
        )

    d.body.mark(white, front_ribbon)

    def blaze(s):
        x, y, z = on_head(s)
        width = 0.077 + 0.046 * ramp(z, 0.042, 0.45) + 0.235 * ramp(-z, 0.04, 0.22)
        jaw = -z - 0.257 + 0.085 * np.cos(x * 4.5) + 0.098 * ramp(np.abs(x), 0.29, 0.66)
        return np.minimum(
            np.maximum(width - np.abs(x - 0.018 * np.cos(z * 9)), jaw), -y + 0.10 - 0.52 * np.abs(x)
        )

    d.head.mark(white, blaze)
    d.tail.mark(white, cats.beyond(0.57))
    d.finish("935125", "864C32", "F6C063", "E1C4BB", "D6AA9B", "F69889")


def sunny():
    """A golden retriever with warm honey ears, a soft bib and a feathery wag."""
    d = Puppy(
        "retriever",
        None,
        (0.149, 0.154, 0.189, 0.217, 0.214, 0.166, 0.104, 0.069),
        joints=9.2,
        feather=0.082,
        trunk=dict(wide=1.125, legs=1.078, bib=0.120, haunch=0.043),
        cheeks=0.077,
        crown=0.595,
        snout=0.839,
        nose=0.119,
        spacing=0.303,
    )
    d.tint(ink("F5BA59"))
    d.body.mark(ink("FFE196"), cats.bib(0.357, 0.403), soft=0.134, cut=False)
    d.body.mark(ink("FFDA83"), cats.socks(0.193, 0.192), soft=0.177, cut=False)
    d.body.mark(ink("E69236"), lambda s: s.p[:, 2] - 1.04, soft=0.481, cut=False, strength=0.75)
    d.tail.mark(
        ink("FFDA87"),
        lambda s: 0.21 * s.t - (s.q[:, 2] - 0.992) * 0.018,
        soft=0.25,
        cut=False,
        strength=0.74,
    )

    def muzzle(s):
        x, y, z = on_head(s)
        return np.minimum(0.315 - np.hypot(0.9 * x, 1.15 * (z + 0.362)), -y - 0.405)

    d.head.mark(ink("FFE099"), muzzle, soft=0.102, cut=False)
    for sign, suffix in SIDES:
        floppy(sign, "Ear." + suffix, True, ink("DA8236"))
    d.finish("824022", "9F5A31", "FFC176", "E3B99F", "ECB480")


def koda():
    """A northern puppy in slate and snow, with ice blue eyes and a curled white brush."""
    d = Puppy(
        "husky",
        dict(
            base=(0.318, 0.051, 0.229),
            tip=(0.49, -0.053, 0.854),
            wide=0.325,
            point=0.058,
            turn=33,
            full=0.046,
        ),
        (0.179, 0.17, 0.178, 0.195, 0.22, 0.227, 0.212, 0.169, 0.105),
        trunk=dict(wide=1.043, bib=0.143, haunch=0.067, legs=1.055),
        cheeks=0.092,
        crown=0.554,
        snout=0.826,
        spacing=0.297,
        joints=10.4,
        feather=0.043,
    )
    snow = ink("FAFDFF")
    d.tint(ink("526078"))

    def mantle(s):
        x, y, z = s.p.T
        return z - 0.846 - 0.10 * np.sin(y * 6) + 0.093 * np.cos(x * 7.0)

    d.body.mark(ink("2E354C"), mantle, soft=0.14, cut=False)

    def snowline(s):
        x, y, z = s.p.T
        chest = -y - 0.427 + 0.225 * ramp(z, 0.68, 1.405) - 0.061 * np.cos(5 * x)
        return -union(-chest, z - 0.63 - 0.108 * np.cos(6 * y), 0.204)

    d.body.mark(snow, snowline, soft=0.061)
    d.body.mark(snow, cats.bib(0.432, 0.321))

    def mask(s):
        x, y, z = on_head(s)
        bridge = (
            0.090
            - 0.103 * ramp(z, 0.125, 0.414)
            + 0.067 * ramp(-z, -0.05, 0.177)
            + 0.198 * ramp(-z, 0.057, 0.304)
            - np.abs(x)
        )
        brow = 0.307 - np.hypot(np.abs(x) - 0.343, z + 0.084)
        beard = -z - 0.128 + 0.084 * np.sin(np.abs(x) * 5)
        return np.maximum(
            np.minimum(np.maximum(bridge, brow), -y - 0.076), np.minimum(beard, -y + 0.219)
        )

    d.head.mark(ink("30394C"), lambda s: -s.p[:, 1] - 0.522, soft=0.525, cut=False)
    d.head.mark(snow, mask)
    d.tail.mark(snow, cats.beyond(0.57), soft=0.067)
    d.finish("61C8FE", "536175", "8FD7EF", "B5C0D9", "C9D8EF", "DBA4B4")


def pepper():
    """A Dalmatian with one ink ear, an eye patch and a scatter of charcoal spots."""
    d = Puppy(
        "dalmatian",
        None,
        (0.135, 0.108, 0.094, 0.088, 0.085, 0.073, 0.068),
        joints=9.4,
        trunk=dict(wide=0.929, legs=0.961, haunch=0.055, bib=0.046),
        cheeks=0.018,
        crown=0.564,
        spacing=0.288,
        eye=0.891,
        snout=0.81,
    )
    inkspot = ink("292837")
    paper = ink("FFFEF6")
    d.tint(paper)
    d.head.mark(
        inkspot,
        blot(
            ((-0.343, -0.411, 0.045), (0.303, 0.321, 0.349)),
            ((-0.438, -0.06, 0.28), (0.245, 0.347, 0.236)),
            at=SKULL,
        ),
    )
    d.head.mark(
        inkspot,
        blot(
            ((0.189, 0.156, 0.526), (0.150, 0.155, 0.116)),
            ((0.272, 0.468, 0.213), (0.125, 0.127, 0.127)),
            at=SKULL,
        ),
    )
    d.body.mark(
        inkspot,
        blot(
            ((0.403, 0.295, 1.061), (0.198, 0.173, 0.199)),
            ((0.485, 0.054, 0.772), (0.145, 0.103, 0.106)),
            ((0.334, 0.608, 0.790), (0.244, 0.155, 0.119)),
            ((0.474, -0.384, 0.892), (0.157, 0.134, 0.143)),
            ((0.067, 0.319, 1.289), (0.171, 0.132, 0.142)),
            ((-0.334, 0.528, 0.986), (0.215, 0.210, 0.175)),
            ((-0.436, 0.077, 0.848), (0.201, 0.148, 0.171)),
            ((-0.397, -0.361, 1.184), (0.237, 0.165, 0.247)),
            ((-0.309, 0.78, 0.772), (0.189, 0.125, 0.102)),
            ((-0.468, -0.529, 0.373), (0.129, 0.108, 0.113)),
            ((0.48, 0.563, 0.421), (0.112, 0.092, 0.097)),
            ((-0.12, -0.74, 0.835), (0.136, 0.116, 0.134)),
        ),
    )
    d.tail.mark(
        inkspot, lambda s: np.maximum(0.054 - np.hypot(s.t - 0.396, s.q[:, 0] - 0.05), s.t - 0.83)
    )
    for sign, suffix in SIDES:
        floppy(sign, "Ear." + suffix, False, inkspot if sign < 0 else paper, spot=sign > 0)
    d.finish("BC713F", "61546C", "E5A8BC", "D3C9D1", "D2CCDB")


def rose_ear(side, joint):
    """A broad, uncropped ear. The top rolls back and leaves a sliver of the inner cup visible."""
    mesh = Mesh()
    # x, y, height, width along the head, thickness, ear influence
    shape = [
        (0.279, 0.068, 0.304, 0, 0, 0.07),
        (0.330, 0.053, 0.374, 0.152, 0.137, 0.17),
        (0.416, 0.024, 0.450, 0.216, 0.183, 0.30),
        (0.531, -0.018, 0.504, 0.234, 0.182, 0.47),
        (0.612, -0.045, 0.514, 0.200, 0.151, 0.55),
        (0.699, -0.077, 0.474, 0.157, 0.112, 0.66),
        (0.791, -0.114, 0.399, 0.118, 0.080, 0.74),
        (0.845, -0.153, 0.346, 0.073, 0.052, 0.84),
        (0.865, -0.191, 0.313, 0, 0, 0.87),
    ]

    def sample(row, a, t):
        x, y, z, w, h, lift = row
        u, v = math.cos(a), math.sin(a)
        z += v * h + 0.039 * u * w
        y += u * w + 0.067 * v * v * ramp(t, 2.0, 4.5) * ramp(t, 7.6, 5.0)
        if side < 0:
            z += 0.054 * ramp(t, 1, 5)
        return HEAD + V((x * side, y, z)), {"Head": 1 - lift, joint: lift}

    mesh.loft(shape, sample, "fur", n=38, steps=6)

    def dye(co):
        x, y, z = (co - SKULL).T
        x = x * side
        z -= 0.054 * (side < 0)
        fold = np.maximum(
            np.hypot((x - 0.522) / 0.152, (z - 0.451 - 0.13 * (x - 0.57)) / 0.138),
            (y + 0.172) / 0.065,
        )
        warm = ink("DB8791") + ramp(z, 0.48, 0.36)[:, None] * ink("1B2922")
        outer = ink("414357") + ramp(z, 0.35, 0.67)[:, None] * ink("1B1C22")
        return outer + (warm - outer) * ramp(fold, 1, 0.59)[:, None]

    coat_mesh(mesh, "05  ·  Rose ear " + joint, dye)


def bruno():
    """A blue pit bull with rose ears, a broad cream muzzle and a white sock just a little too long."""
    d = Puppy(
        "pitbull", None, (0.137, 0.109, 0.096, 0.083, 0.071, 0.058, 0.048),
        joints=7.85,
        trunk=dict(wide=1.16, low=0.046, legs=1.15, bib=0.148, haunch=0.097),
        cheeks=0.137, crown=0.537, snout=0.772, nose=0.132, eye=0.848,
        spacing=0.319, muzzle_width=0.317, breadth=1.046,
    )
    d.tint(ink("62677C"))
    china = ink("FFF6E8")

    def velvet(s):
        x, y, z = s.p.T
        return z - 0.852 + 0.23 * np.sin(3 * y)

    def shirt(s):
        x, y, z = s.p.T
        shift = 0.022 * np.sin(8 * z)
        crest = 0.461 - np.hypot(x - shift, 0.85 * (z - 0.917))
        chin = 0.391 - np.hypot(0.89 * x, 0.77 * (z - 1.099))
        return np.minimum(-y - 0.475, np.maximum(crest, chin))

    def socks(s):
        x, y, z = s.p.T
        long = ramp(x, 0.08, 0.14) * ramp(y, -0.22, -0.31)
        return 0.212 + 0.173 * long - z + 0.024 * np.sin(x * 12 + y * 5.1)

    def chin(s):
        x, y, z = on_head(s)
        smile = 0.201 - np.hypot(x * 0.46, (z + 0.330 - x * x * 0.21) * 0.98)
        blaze = 0.108 - np.abs(x + 0.042 * np.sin(7 * z)) - 0.35 * np.maximum(0, z + 0.065)
        return np.minimum(np.maximum(smile, blaze), -y - 0.170)

    d.body.mark(ink("494E65"), velvet, soft=0.57, cut=False)
    d.body.mark(china, shirt, soft=0.035)
    d.body.mark(china, socks)
    d.body.mark(china, cats.belly)
    d.head.mark(china, chin, soft=0.032)
    d.tail.mark(ink("474C65"), cats.beyond(0.66), soft=0.48, cut=False)
    d.tail.mark(china, cats.beyond(0.889), soft=0.034)
    for side, suffix in SIDES:
        rose_ear(side, "Ear." + suffix)
    d.finish("C98639", "343343", "A1B1EB", "D0C4D4", "B8BCCF")


def leather_ear(side, bone):
    """Long, rounded ear leathers curving back past the cheek."""
    mesh = Mesh()
    profile = [
        (0.424, -0.012, 0.492, 0, 0, 0.20),
        (0.493, -0.023, 0.456, 0.146, 0.087, 0.29),
        (0.583, -0.047, 0.377, 0.230, 0.143, 0.46),
        (0.635, -0.083, 0.225, 0.267, 0.147, 0.52),
        (0.672, -0.112, 0.024, 0.300, 0.137, 0.62),
        (0.715, -0.100, -0.190, 0.322, 0.141, 0.72),
        (0.740, -0.064, -0.372, 0.287, 0.163, 0.78),
        (0.728, -0.027, -0.471, 0.205, 0.138, 0.82),
        (0.704, 0.016, -0.512, 0.114, 0.084, 0.84),
        (0.673, 0.040, -0.524, 0, 0, 0.86),
    ]

    def sample(row, a, t):
        x, y, z, length, width, lift = row
        u, v = math.sin(a), math.cos(a)
        x += width * v - 0.26 * length * u
        y += length * u + 0.26 * width * v
        z += 0.08 * length * u
        return HEAD + V((side * x, y, z)), {"Head": 1 - lift, bone: lift}

    mesh.loft(profile, sample, "fur", n=42, steps=5)

    def lacquer(co):
        x, y, z = (co - SKULL).T
        edge = ramp(z, -0.30, -0.55) * ramp(y, -0.18, -0.42)
        return ink("392C34") + ramp(z, 0.09, -0.44)[:, None] * ink("110505") + edge[:, None] * ink("2A1406")

    coat_mesh(mesh, "05  ·  Hound ear " + bone, lacquer)


def frankie():
    """A long, low black-and-tan dachshund. Russet brows, apricot feet and curved velvet ears."""
    d = Puppy(
        "dachshund", None, (0.102, 0.084, 0.068, 0.061, 0.055, 0.050, 0.045),
        joints=9.82,
        trunk=dict(wide=0.944, low=0.119, legs=1.016, bib=0.071, haunch=0.015),
        cheeks=0.032, crown=0.518, snout=0.929, eye=0.86, spacing=0.278,
        nose=0.116, muzzle_width=0.247, breadth=0.95,
    )
    # Lengthen the saddle and lower the shoulders above the unchanged paw cuffs.
    x, y, z = d.body.p.T.copy()
    coat = ramp(z, 0.324, 0.783)
    stretch = 0.184 - 0.112 * ramp(y, 0.12, 0.93)
    d.body.p[:, 1] += y * stretch * coat
    d.body.p[:, 2] -= 0.121 * coat + 0.021 * ramp(z, 0.78, 1.24)
    d.body.p[:, 2] += 0.037 * np.exp(-((y - 0.663) / 0.32) ** 2) * ramp(z, 0.71, 1.30)
    d.tint(ink("302B36"))
    tan, caramel = ink("C96831"), ink("EB974B")

    def face_tan(s):
        x, y, z = on_head(s)
        bridge = 0.255 - np.hypot(x * 0.77, (z + 0.343 - 0.108 * x * x))
        edge = 0.139 - np.hypot((np.abs(x) - 0.348) * 0.91, z + 0.348)
        return np.minimum(np.maximum(bridge, edge), -y - 0.292)

    def brow(s):
        x, y, z = on_head(s)
        return np.minimum(
            0.063 - np.hypot((np.abs(x) - 0.314) * 0.68, z - 0.208 + 0.17 * (np.abs(x) - 0.252)),
            -y - 0.365,
        )

    d.head.mark(tan, face_tan)
    d.head.mark(caramel, brow, soft=0.032)
    d.body.mark(tan, cats.socks(0.331, 0.311), soft=0.038)
    d.body.mark(caramel, cats.socks(0.139, 0.141), soft=0.079, cut=False, strength=0.66)
    d.body.mark(tan, cats.bib(0.26, 0.406))
    d.body.mark(tan, cats.belly)
    d.tail.mark(tan, lambda s: -s.q[:, 2] + 0.94, soft=0.12, cut=False)
    for side, suffix in SIDES:
        leather_ear(side, "Ear." + suffix)
    d.finish("DD9341", "827184", "E8AB80", "CFB8BE", "CDC1CD")
    # Carry the whole face with the muzzle. The eye, blink and jaw meshes
    # receive exactly the same rest-space transform as the fur and nose.
    for word in (*cats.FACE, CROWN, "Button nose", "Hound ear"):
        for obj in cats.parts(word):
            co = cats.read(obj.data) - SKULL
            co[:, 2] *= 0.927
            cats.write(obj.data, SKULL + co + np.array((0, -0.157, -0.019)))



DOGS = {fn.__name__.capitalize(): fn for fn in (biscuit, sunny, koda, pepper, bruno, frankie)}


def main(source, folder, *names):
    studio.isolated()
    folder = Path(folder).resolve()
    folder.mkdir(parents=True, exist_ok=True)
    for name in names or DOGS:
        design = DOGS[name]
        bpy.ops.wm.open_mainfile(filepath=str(Path(source).resolve()), load_ui=False)
        for action in list(bpy.data.actions):
            bpy.data.actions.remove(action)
        design()
        beans.fit(name, bpy.data.objects[armature.RIG])
        cats.save(name, folder / f"{name}.blend", design)
        print("Puppy", name)


if __name__ == "__main__":
    main(*sys.argv[sys.argv.index("--") + 1 :])

"""Pond and Moonrise — a pocket garden beyond a cypress veranda.

The high arch, curved rails and lily pads are closed meshes. All the plants
are built from the same handful of forms as the other toy landscapes.
"""
from math import atan

from kit import *

_POOL = -0.22
_CENTER = -1.65
_HALF = 2.48


def _rise(u):
    return 0.2 + 0.82 * (1 - u * u)


def _rail(label, depth, reach, width, thickness, tint):
    """Sweep a rectangular section along the bridge's shallow arch."""
    verts = []
    quads = [(0, 3, 2, 1)]
    for i in range(33):
        u = i / 16 - 1
        x = _CENTER + _HALF * u
        z = _rise(u) + reach
        # Each section runs counterclockwise when viewed from the right.
        for dy, dz in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
            verts.append((x, depth + 0.5 * dy * width, z + 0.5 * dz * thickness))
        if i:
            start = 4 * (i - 1)
            for j in range(4):
                a = start + j
                b = start + (j + 1) % 4
                quads.append((a, b, b + 4, a + 4))
    quads.append((128, 129, 130, 131))
    face(label, verts, quads, tint, bevel=min(0.035, thickness * 0.36))


def _bridge():
    y = 9.20
    vermilion, brick, gold = 0xDA4733, 0x96333B, 0xF6B34F
    _rail("Bridge • curved bed", y, -0.13, 1.06, 0.22, brick)
    for i in range(22):
        u = (i + 0.5) / 11 - 1
        slope = 1.64 * u / _HALF
        step = _HALF / 11 * (1 + slope * slope) ** 0.5
        box("Bridge • cedar tread", (_CENTER + _HALF * u, y, _rise(u)),
            (step - 0.005, 1.14, 0.088), (0xD87950, 0xDC8560)[i % 2],
            0.017, (0, atan(slope), 0))
    for side in (-1, 1):
        row = y + side * 0.53
        _rail("Bridge • lacquer rim", row, -0.07, 0.14, 0.23, vermilion)
        _rail("Bridge • lacquer handrail", row, 0.47, 0.145, 0.125, vermilion)
        _rail("Bridge • gold edge", row, 0.533, 0.105, 0.028, gold)
        for i in range(-4, 5):
            x = _CENTER + i * _HALF / 4
            z = _rise(i / 4)
            end = abs(i) == 4
            r = 0.16 if end else 0.106
            box("Bridge • post", (x, row, z + 0.23), (r, r, 0.68), vermilion, 0.022)
            cone("Bridge • brass stud", (x, row, z + 0.579),
                 r * 0.72, r * 0.57, 0.052, gold, 0.013)
            if end:
                ball("Bridge • finial", (x, row, z + 0.66), (0.075, 0.075, 0.09), gold)


def _lantern(x, y, s, night):
    """Garden lights with a stone base, paper screens and flared tiled eaves."""
    stone, rim = 0x71687B, 0x50495F
    wood, cap = 0x693F42, 0xB87A48
    paper = glow(0xFFB456, 3.2) if night else 0xFFDA8C

    def tier(z, a, b, height, color):
        cone("Lantern • octagonal tier", (x, y, z * s), s * a, s * b, s * height, color,
             min(0.027, height * 0.3) * s, sides=8)

    tier(0.06, 0.35, 0.32, 0.12, rim)
    tier(0.16, 0.29, 0.18, 0.11, stone)
    tier(0.46, 0.165, 0.15, 0.57, stone)
    tier(0.757, 0.205, 0.307, 0.14, rim)
    tier(0.86, 0.34, 0.34, 0.10, cap)
    box("Lantern • rice paper", (x, y, 1.14 * s), (0.41 * s, 0.41 * s, 0.485 * s),
        paper, 0.07 * s)
    for dx in (-1, 1):
        for dy in (-1, 1):
            box("Lantern • screen frame", (x + 0.19 * dx * s, y + 0.19 * dy * s, 1.14 * s),
                (0.05 * s, 0.05 * s, 0.5 * s), wood, 0.01 * s)
    tier(1.402, 0.346, 0.35, 0.08, wood)
    tier(1.49, 0.49, 0.33, 0.14, rim)
    tier(1.617, 0.33, 0.133, 0.15, stone)
    ball("Lantern • bronze crown", (x, y, 1.73 * s), (0.105 * s, 0.105 * s, 0.12 * s), cap)


def _pine(x, y, s, direction):
    """A windswept miniature pine with cloud-pruned branches."""
    def p(dx, dy, z):
        return x + dx * direction * s, y + dy * s, z * s

    trunk = 0x70434B
    # Each fork is an actual vertex of the trunk. The shared start keeps
    # even the low branch connected on the tall and mirrored pines.
    forks = [p(-0.10, 0, 0.55), p(0.16, 0, 0.9),
             p(0.08, 0, 1.30), p(0.25, 0, 1.625)]
    rope("Pine • trunk", [p(0, 0, -0.17), *forks, p(0.42, 0, 1.95)], 0.112 * s, trunk)
    for i, (dx, dy, z, r) in enumerate(((0.73, -0.1, 0.94, 0.68),
                                        (-0.51, 0.05, 1.29, 0.66),
                                        (0.72, -0.07, 1.64, 0.54),
                                        (0.36, 0, 2.07, 0.71))):
        rope("Pine • branch", [forks[i], p(dx * 0.71, dy, z - 0.30), p(dx, dy, z)],
             0.069 * s, trunk)
        base = (0x398568, 0x4DA77A, 0x5FAD78, 0x73B978)[i]
        ball("Pine • branch cloud", p(dx, dy, z), (s * r, s * r * 0.75, s * r * 0.38), base)
        ball("Pine • branch tip", p(dx + 0.3 * r, dy - 0.12, z + 0.14 * r),
             (s * r * 0.54, s * r * 0.45, s * r * 0.39), base)


def _sakura(x, y, s, direction):
    def p(dx, dy, z):
        return x + dx * direction * s, y + dy * s, z * s

    bark = 0x81464C
    rope("Cherry • trunk", [p(0, 0, -0.20), p(-0.1, 0, 0.6), p(0.24, 0, 1.45),
                            p(0.11, 0, 2.3)], 0.144 * s, bark)
    for dx, z in ((0.95, 1.91), (-0.78, 1.66)):
        rope("Cherry • branch", [p(0.03, 0, 0.83), p(0.42 * dx, 0, 1.25), p(dx, 0, z)],
             0.086 * s, bark)
    parts = ((0.02, 0.12, 2.12, 0.92), (-0.79, 0.10, 1.90, 0.72),
             (0.78, -0.12, 2.01, 0.75), (0.08, -0.03, 2.66, 0.57),
             (1.28, -0.02, 1.73, 0.48), (-0.46, -0.31, 2.41, 0.59),
             (0.33, -0.50, 2.07, 0.66), (-0.88, -0.26, 1.85, 0.47),
             (1.02, -0.36, 2.29, 0.42))
    for i, (dx, dy, z, r) in enumerate(parts):
        color = (0xEF82A1, 0xF69CA7, 0xFFC3BC, 0xFFB4BA)[i % 4]
        ball("Cherry • petal cloud", p(dx, dy, z), (s * r, s * r * 0.87, s * r * 0.75), color)
    # Tiny clusters give the clouds a blossom texture from close camera angles.
    for dx, dy, z in ((0.31, -1.055, 2.17), (1.03, -0.71, 2.34), (-0.49, -0.81, 2.52)):
        for i in range(5):
            a = i * 2 * pi / 5
            ball("Cherry • blossom", p(dx + 0.085 * cos(a), dy, z + 0.085 * sin(a)),
                 (0.078 * s, 0.06 * s, 0.076 * s), 0xFFE7D9)
        ball("Cherry • pollen", p(dx, dy - 0.05, z), (0.052 * s,) * 3, 0xF3A543)


def _lotus(x, y, r, angle, tint, flower=False):
    # Fan a notched leaf into a closed slab, then float a bud beside it.
    rim = [(x, y)] + [
        (x + r * cos(angle + a * pi / 16), y + r * sin(angle + a * pi / 16))
        for a in range(2, 31)]
    n = len(rim)
    verts = [(px, py, _POOL + dz) for dz in (0.012, 0.044) for px, py in rim]
    sides = [(j, (j + 1) % n, n + (j + 1) % n, n + j) for j in range(n)]
    for i in range(1, n - 1):
        sides.extend(((0, i + 1, i), (n, n + i, n + i + 1)))
    face("Lotus • floating leaf", verts, sides, tint, bevel=0.012)
    if not flower:
        return
    fx, fy = x - r * 0.20 * cos(angle), y - r * 0.20 * sin(angle)
    for i in range(7):
        a = i * pi * 2 / 7
        ball("Lotus • petal", (fx + cos(a) * r * 0.28, fy + sin(a) * r * 0.28,
                               _POOL + r * 0.30 + 0.045),
             (0.36 * r, 0.155 * r, 0.10 * r), (0xFFD0D8, 0xF98FA7)[i % 2],
             (0, -0.61, a))
    ball("Lotus • pollen", (fx, fy, _POOL + 0.19 * r + 0.04),
         (0.22 * r, 0.22 * r, 0.21 * r), 0xFFB84D)


def _pool(night, rng):
    # End beneath the far bank, so no flat strip of water peeks over the hills.
    box("Pond • still jade", (0, 8.5, _POOL - 0.18), (35, 9.6, 0.36),
        water(0x276B83 if night else 0x51BABB), 0.03)
    # Tiny horizontal glints make the glaze legible beyond the main reflection.
    shimmer = glow(0xFCDA83, 1.25) if night else 0xFFF2C8
    for i in range(9):
        y = 6.7 + 0.46 * i
        x = 2.15 + rng.uniform(-0.34, 0.34)
        ball("Pond • reflected sky", (x, y, _POOL + 0.006),
             (rng.uniform(0.13, 0.55), 0.055, 0.009), shimmer)
    for i in range(29):
        x = -15.7 + 1.09 * i
        y = rng.uniform(5.2, 11.8)
        if abs(x - 2.15) > 0.85:
            ball("Pond • ripple", (x, y, _POOL + 0.008),
                 (rng.uniform(0.16, 0.49), 0.044, 0.011), 0x85D3CE)

    for x, y, r, angle in ((-13.57, 6.7, 0.68, -1.1), (-8.63, 7.24, 0.51, -2.0),
                            (-6.65, 5.75, 0.59, -0.44), (-3.1, 6.8, 0.56, -2.2),
                            (2.75, 5.87, 0.56, -0.9), (6.0, 7.2, 0.64, -1.32),
                            (11.37, 8.3, 0.58, -2.18), (14.8, 5.7, 0.45, -1.55)):
        _lotus(x, y, r, angle, 0x71B857, True)
        _lotus(x + r * 1.64, y + 0.54 * r, r * 0.82, angle + 1.04, 0x5BA66A)
        _lotus(x - r * 1.20, y - 0.94 * r, r * 0.61, angle - 0.66, 0x97CA63)


def _banks(night, rng):
    # Hills rise out of the far edge of the water in receding color bands.
    for i in range(13):
        x = i * 2.86 - 17
        h = 0.68 if abs(x - 2.15) < 2 else rng.uniform(1.12, 1.87)
        ball("Far bank • hills", (x, 15.1, -0.72),
             (rng.uniform(2.5, 4.05), 1.42, h),
             (0x748DB0, 0x9BAECD, 0x94BECA)[i % 3])
    box("Far bank • shore", (0, 13.54, -0.34), (35, 2.86, 0.55), 0x638F7A, 0.15)
    for i in range(36):
        x = i - 17
        color = (0x77B687, 0x69AA79, 0x5BA380, 0x95BA74)[i % 4]
        ball("Far bank • hedge", (x, rng.uniform(12.27, 13.35), -0.17),
             (rng.uniform(0.8, 1.45), 1.18, rng.uniform(0.47, 0.93)), color)
    islands = ((-14.0, 10.61, 2.42), (-9.07, 10.52, 1.82),
               (-4.79, 10.08, 1.71), (1.11, 10.38, 1.32),
               (4.96, 10.85, 2.03), (9.06, 9.44, 2.13), (14.41, 10.49, 2.04))
    for x, y, r in islands:
        ball("Island • stone", (x, y, -0.41), (r, 1.96, 0.59), 0x756C76)
        ball("Island • moss", (x, y, -0.23), (r * 0.91, 1.67, 0.49), 0x84B459)
        for j in range(6):
            a = j * pi / 5
            dx, dy = r * 0.917 * cos(a), -sin(a) * 1.71
            s = rng.uniform(0.22, 0.42)
            ball("Island • smooth river rock", (x + dx, y + dy, _POOL + s * 0.13),
                 (s * 1.35, s * 0.921, s * 0.70),
                 (0x89869A, 0x979BA3, 0x79768B)[j % 3], (0, 0, a))
    # Broad flat abutments support the two ends of the arch.
    for sign in (-1, 1):
        x = _CENTER + sign * (_HALF + 0.12)
        box("Bridge • footing", (x, 9.14, -0.048), (0.71, 1.46, 0.45), 0x877483, 0.105)
    _pine(-14.08, 10.54, 0.91, 1)
    _pine(-9.04, 10.56, 1.27, -1)
    _sakura(-4.81, 10.46, 1.0, 1)
    _pine(4.68, 10.78, 1.03, -1)
    _sakura(9.12, 9.52, 1.14, 1)
    _pine(14.22, 10.63, 1.17, -1)
    if night:
        sparks = glow(0xFFF288, 3.6)
        for i in range(27):
            x = -15.5 + rng.uniform(0, 0.85) + i * 1.16
            y = rng.uniform(6.8, 10.3)
            z = rng.uniform(0.42, 1.80)
            ball("Pond • firefly", (x, y, z), (rng.uniform(0.029, 0.052),) * 3, sparks)


def _veranda(night, rng):
    box("Veranda • foundation", (0, -3.2, -0.41), (35, 15.5, 0.56), 0x95604A, 0.035)
    palette = (0xE3A568, 0xEBAF74, 0xEDB67E, 0xECAB70)
    for row in range(12):
        y = 3.70 - row * 1.28
        joint = (3.57, -6.52, -3.62, 6.58)[row % 4]
        xs = (-17.4, joint - 9.22, joint, joint + 9.22, 17.4)
        for i in range(4):
            x = (xs[i] + xs[i + 1]) * 0.5
            width = xs[i + 1] - xs[i] - 0.019
            box("Veranda • cypress board", (x, y, -0.074),
                (width, 1.256, 0.148), rng.choice(palette), 0.024)
    box("Veranda • rounded edge", (0, 4.46, -0.057), (35, 0.225, 0.19), 0xC78952, 0.055)
    for x, s in ((-12.68, 1.16), (-4.00, 0.97), (4.00, 0.97), (12.68, 1.16)):
        _lantern(x, 3.89, s, night)
        if night:
            lamp("Lantern • warm pool", (x, 3.49, s * 1.15), 0xFF9942, 28 * s, 0.55)


def build(night):
    _pool(night, random.Random(135))
    _banks(night, random.Random(810))
    _bridge()
    _veranda(night, random.Random(31))

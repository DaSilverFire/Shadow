"""Pond companions. Mesh-space contours, articulation and pigment for the live rigs and Blender.

X is lateral, -Y faces the viewer, Z points up. Each gill tree is attached
to the head with a shared ear weight field. The fluted carapace rides the spine. The gecko's
sticky digits follow each planted foot independently of the torso.
"""

import math
import struct

import numpy as np
from pigments import blend, rgb
from surface import ball, closed, normals, smooth, surface_y, union

STYLES = ("axolotl", "gecko", "turtle")


def designs(D):
    # Use the otter's low paddle, the ferret's loose undulating spine
    # and the cavy's short, low steps. Keep the original action slots.
    return {
        "Lotus": D(
            "Koda",
            "otter",
            "Axolotl",
            "FFB7C6 FFF5E2 E85380 733158 FFD6DA 994665",
            (0.02, 0.43, 1.10, 0.751, 0.26),
            (0.79, 0, 0, 0),
            (10.94, (0.177, 0.182, 0.169, 0.157, 0.137, 0.096, 0.051, 0.015), 0),
            silhouette="axolotl",
        ),
        "Kiwi": D(
            "Koda",
            "ferret",
            "Gecko",
            "99DC50 FFF4A1 227455 F59C28 E1F1A6 3F694D",
            (0.02, 0.43, 0.96, 0.770, 0.26),
            (0.74, 0, 0, 0),
            (11.31, (0.134, 0.176, 0.206, 0.188, 0.155, 0.099, 0.056, 0.029), 0),
            silhouette="gecko",
        ),
        "Shelly": D(
            "Koda",
            "guineaPig",
            "Turtle",
            "66BD8C FFF3B8 235853 965532 FFE2A3 306B63",
            (0.03, 0.435, 0.94, 0.751, 0.21),
            (0.84, 0, 0, 0),
            (1.84, (0.112, 0.094, 0.067, 0.033, 0.016), 0),
            silhouette="turtle",
        ),
    }


# The six axolotl gill trees fan away from the skull. They travel on the old
# ear joints, but each swept branch is built in 3D with its own tapered pinnae.
FANS = [
    ((0.408, 0.096, 0.043), (0.52, 0.088, 0.448), (0.515, 0.251, 0.792)),
    ((0.530, 0.042, -0.045), (0.791, 0.121, 0.278), (1.037, 0.208, 0.370)),
    ((0.571, 0.081, -0.144), (0.789, 0.132, -0.224), (1.070, 0.300, -0.248)),
]


def profile(x, y, z, style):
    a = np.abs(x)
    if style == "axolotl":
        # A smooth low pad across the full width of the jaw. The two small
        # socket ridges rise out of the upper plane rather than a round brow.
        h = (z + 0.095 - 0.019 * smooth(-0.33, -0.64, y)) / 0.386
        l = (y + 0.119) / 0.670
        wide = 0.815 * (1 + 0.024 * l - 0.064 * h)
        mask = 0.48 * ((abs(x / wide) ** 2.44 + abs(l) ** 2.53 + abs(h) ** 2.32) ** 0.419 - 1)
        eye = ball(a - 0.423, y + 0.485, z + 0.003, (0.247, 0.228, 0.251))
        cheek = ball(a - 0.536, y + 0.462, z + 0.160, (0.255, 0.238, 0.224))
        return union(union(mask, eye, 0.107), cheek, 0.085)
    if style == "gecko":
        # A broad triangular skull behind bulbous orbits, tapering
        # in width AND height through the long upper jaw.
        t = smooth(0.005, -0.843, y)
        width = 0.658 - 0.293 * t
        crown = 0.379 - 0.147 * t
        mask = 0.46 * (
            (
                abs(x / width) ** 2.34
                + (abs(y + 0.166) / 0.684) ** 2.30
                + abs((z + 0.112 + 0.045 * t) / crown) ** 2.28
            )
            ** 0.439
            - 1
        )
        temple = ball(a - 0.439, y + 0.038, z + 0.144, (0.200, 0.388, 0.258))
        mask = union(mask, temple, 0.089)
        lid = ball(a - 0.440, y + 0.367, z - 0.010, (0.254, 0.244, 0.245))
        return union(mask, lid, 0.087)
    # Turtle. A distinct upper bill with a low central point and a receding
    # jaw. The skin continues down the throat to the long cylindrical neck.
    t = smooth(-0.116, -0.805, y)
    wide = 0.509 - 0.164 * t
    h = (z + 0.093 + 0.018 * t) / (0.375 - 0.054 * t)
    head = 0.42 * (
        (abs(x / wide) ** 2.14 + (abs(y + 0.158) / 0.577) ** 2.38 + abs(h) ** 2.238) ** 0.435 - 1
    )
    temple = ball(a - 0.329, y + 0.379, z + 0.001, (0.185, 0.187, 0.193))
    head = union(head, temple, 0.069)
    bill = ball(a, y + 0.662, z + 0.158 + 0.084 * np.exp(-((a / 0.112) ** 2)), (0.273, 0.188, 0.137))
    return union(head, bill, 0.083)


def rings(points, reverse=False):
    # One vertex per cap ensures manifold ends with no radial seam.
    width = points.shape[1]
    v = np.concatenate([points[0, :1], points[1:-1].reshape(-1, 3), points[-1, :1]])
    row = np.arange(1, len(v) - 1).reshape(-1, width)
    row = np.vstack((np.zeros(width, int), row, np.full(width, len(v) - 1)))
    a, b = row[:-1], row[1:]
    c, d = np.roll(a, -1, axis=1), np.roll(b, -1, axis=1)
    left = np.stack((a, c, d), axis=2)
    right = np.stack((a, d, b), axis=2)
    tri = np.vstack((left[a != c], right[b != d]))
    return v, tri[:, ::-1] if reverse else tri


def plume(a, b, c, r, sections, sides=8):
    a, b, c = map(np.asarray, (a, b, c))
    t = np.linspace(0, 1, sections + 1)[:, None]
    path = (1 - t) ** 2 * a + 2 * t * (1 - t) * b + t * t * c
    axis = (1 - t) * (b - a) + t * (c - b)
    axis /= np.linalg.norm(axis, axis=1, keepdims=True)
    side = np.cross(axis, [0, 1, 0])
    side /= np.linalg.norm(side, axis=1, keepdims=True)
    depth = np.cross(axis, side)
    # Rounded tips, as if the gill branches were tiny overlapping petals.
    radius = r * np.sin(t * math.pi) ** 0.262 * (1.10 - 0.227 * t)
    if sections == 10:
        radius *= 1.0 + 0.24 * smooth(0.21, 0.79, t)
    theta = np.arange(sides)[None, :] * math.tau / sides
    return rings(
        path[:, None, :]
        + (radius * np.cos(theta))[:, :, None] * side[:, None, :]
        + (radius * np.sin(theta))[:, :, None] * depth[:, None, :] * 0.82
    )


def crown(field, d):
    style = d.silhouette
    if style != "axolotl":
        return closed(field, (-0.74, -0.967, -0.648), (0.74, 0.627, 0.433), step=0.0175)
    p, f = closed(field, (-0.94, -0.914, -0.562), (0.94, 0.648, 0.367), step=0.018)
    points = [p]
    indices = [f]
    offset = len(p)
    for side in (-1, 1):
        for i, fan in enumerate(FANS):
            a, b, c = np.array(fan) * np.array([side, 1, 1])
            parts = [plume(a, b, c, 0.082, 22, 12)]
            for j in range(6):
                for sign in (-1, 1):
                    t = 0.206 + 0.131 * j + 0.022 * sign
                    base = (1 - t) ** 2 * a + 2 * t * (1 - t) * b + t * t * c
                    u = (1 - t) * (b - a) + t * (c - b)
                    u /= np.linalg.norm(u)
                    v = side * sign * np.cross([0, 1, 0], u)
                    width = (0.108 + 0.043 * np.sin(t * math.pi)) * (1.0 - 0.37 * (j == 5))
                    if i == 2:
                        width *= 0.865
                    end = base + width * v + (0.108 + 0.015 * j) * u + [0, 0.050, 0.009]
                    bend = base + 1.12 * width * v + 0.029 * u + [0, 0.049, 0.019]
                    parts.append(plume(base, bend, end, 0.040 + (0.005 if j < 4 else 0), 10))
            for pt, tri in parts:
                points.append(pt)
                indices.append(tri + offset)
                offset += len(pt)
    return np.concatenate(points), np.vstack(indices)


def frond_weight(q, d):
    if d.silhouette != "axolotl":
        return np.zeros(len(q))
    return 0.71 * smooth(0.540, 0.940, np.hypot(q[:, 0], q[:, 2] + 0.015)) * smooth(-0.16, 0.13, q[:, 1])


def eyes(vertices, centre, new, old, d):
    # Project along an anatomical socket normal. Projecting every point along
    # the frontal axis would stretch the gecko's eyes around its temples.
    scale, wide, high, angle = {
        "axolotl": (1.158, 0.466, 0.074, 0.291),
        "gecko": (1.431, 0.593, 0.022, 0.761),
        "turtle": (1.036, 0.404, -0.018, 0.684),
    }[d.silhouette]
    x, y, z = (vertices.astype(float) - centre).T.copy()
    sign = np.sign(x)
    gap = y - surface_y(x, z, old)
    u = (abs(x) - 0.297) * scale
    if d.silhouette == "axolotl":
        u *= 1.076
    w = (z + 0.015) * scale + high
    ca, sa = math.cos(angle), math.sin(angle)
    y0 = surface_y(np.array([wide]), np.array([high]), new)[0]
    h = wide + ca * u
    depth = y0 + sa * u
    lo, hi = np.full_like(x, -0.23), np.full_like(x, 0.24)
    for _ in range(22):
        t = (lo + hi) * 0.5
        inside = new(h + t * sa, depth - t * ca, w) < 0.0
        lo = np.where(inside, t, lo)
        hi = np.where(inside, hi, t)
    vertices[:, 0] = (h + sa * lo) * sign + centre[0]
    vertices[:, 1] = depth - ca * lo + gap + centre[1]
    vertices[:, 2] = w + centre[2]


def nose(v, indices, d, paint):
    # The mouth solver reads a bridge under the smooth snout, leaving
    # a pair of tiny nostrils above a broad lip instead of a button nose.
    x, y, z = v["co"].astype(float).T
    width = {"axolotl": 1.58, "gecko": 1.46, "turtle": 1.19}[d.silhouette]
    p = np.column_stack((width * x, -1.174 + 0.39 * (y + 1.46), 1.318 + (z - 1.32) * 0.614))
    v["co"] = p
    v["n"] = normals(p, indices)
    paint(v, np.broadcast_to(d.palette[0], p.shape))


def face(p, d):
    x, y, z = p.T
    a = np.abs(x)
    main, belly, dark, *_ = d.palette
    if d.silhouette == "axolotl":
        face = blend(
            rgb("FFC7D7"), rgb("FFF1EB"), 0.49 * smooth(0.09, -0.38, z) + 0.45 * smooth(0.15, -0.66, y)
        )
        cheek = np.hypot((a - 0.540) / 0.176, (z + 0.177) / 0.092)
        face = blend(face, rgb("FF7790"), 0.88 * smooth(1.38, 0.358, cheek) * smooth(-0.23, -0.50, y))
        for h, v, r in ((0.492, -0.181, 0.019), (0.551, -0.151, 0.023), (0.607, -0.186, 0.017)):
            face = blend(
                face,
                rgb("FFF5DA"),
                smooth(r + 0.012, r - 0.006, np.hypot(a - h, z - v)) * smooth(-0.28, -0.48, y),
            )
        bridge = np.hypot(a - 0.122, (z + 0.097) * 1.22)
        face = blend(face, rgb("AD4B70"), smooth(0.026, 0.012, bridge) * smooth(-0.67, -0.74, y))
        # Glassy edges and a brighter, warm-pink central stem in each plume.
        stem = np.full(len(x), 20.0)
        for fan in FANS:
            for t in np.linspace(0.0, 1.0, 31):
                c = np.array([(1 - t) ** 2, 2 * t * (1 - t), t * t]) @ fan
                r = np.sqrt((a - c[0]) ** 2 + (y - c[1]) ** 2 + (z - c[2]) ** 2)
                stem = np.minimum(stem, r)
        tint = blend(rgb("F54478"), rgb("FFB3C6"), smooth(0.020, 0.162, stem))
        tint = blend(tint, rgb("FFD0DB"), 0.67 * smooth(0.090, 0.042, stem))
        amt = smooth(0.727, 0.844, np.hypot(a, z + 0.073)) * smooth(-0.117, 0.10, y)
        amt = np.maximum(
            amt, smooth(0.117, 0.14, y) * smooth(0.35, 0.50, a) * smooth(0.253, 0.056, stem)
        )
        return blend(face, tint, amt)
    if d.silhouette == "gecko":
        golden = rgb("F7F567")
        face = blend(main, rgb("C4F149"), smooth(-0.11, 0.23, z))
        flank = smooth(0.26, 0.50, a)
        orbit = np.sqrt((a - 0.593) ** 2 + (y + 0.543) ** 2 + (z - 0.022) ** 2)
        band = smooth(0.147, 0.060, abs(z + 0.063 - 0.108 * y)) * flank
        face = blend(face, dark, 0.78 * band)
        face = blend(face, golden, smooth(0.282, 0.207, orbit))
        face = blend(face, belly, smooth(-0.234, -0.327, z + 0.028 * np.cos(6.0 * a)))
        for x0, y0, r in (
            (0.0, -0.102, 0.064),
            (0.15, -0.223, 0.051),
            (0.22, -0.008, 0.053),
            (0.347, 0.093, 0.046),
            (0.128, 0.176, 0.041),
        ):
            face = blend(
                face,
                dark,
                smooth(r + 0.011, r - 0.008, np.hypot(a - x0, y - y0)) * smooth(-0.027, 0.131, z),
            )
        for y0, z0, r in (
            (-0.174, -0.06, 0.039),
            (0.051, 0.065, 0.039),
            (0.252, -0.075, 0.064),
            (0.151, -0.182, 0.031),
        ):
            face = blend(face, golden, smooth(r + 0.014, r - 0.008, np.hypot(y - y0, z - z0)) * flank)
        return blend(
            face,
            rgb("245844"),
            smooth(0.038, 0.018, np.hypot(a - 0.155, z + 0.118)) * smooth(-0.735, -0.793, y),
        )
    face = blend(rgb("8CD989"), rgb("309C79"), smooth(-0.203, 0.216, z))
    cheek = smooth(0.324, 0.445, a)
    wing = smooth(0.096, 0.058, abs(z + 0.102 - 0.141 * y)) * cheek
    face = blend(face, rgb("FFDD62"), wing)
    face = blend(
        face,
        rgb("FF8841"),
        smooth(1.15, 0.86, np.hypot((y + 0.117) / 0.135, (z + 0.116) / 0.075)) * cheek,
    )
    face = blend(face, belly, smooth(-0.205, -0.276, z + 0.031 * np.cos(9 * a)))
    tip = smooth(-0.624, -0.79, y)
    face = blend(face, rgb("DAA14A"), 0.54 * tip * smooth(-0.083, -0.231, z))
    face = blend(
        face,
        rgb("374948"),
        smooth(0.031, 0.013, np.hypot(a - 0.101, z + 0.143)) * smooth(-0.68, -0.744, y),
    )
    for dx, dy, r in ((0.078, -0.244, 0.061), (0.179, -0.143, 0.040), (0.051, -0.036, 0.047)):
        face = blend(
            face,
            rgb("268774"),
            smooth(r + 0.015, r - 0.012, np.hypot(a - dx, y - dy)) * smooth(0.080, 0.170, z),
        )
    return face


def body(p, d):
    # Pigment coordinates are defined on the spindle between the shoulders
    # and hips, independent of the skinning operation and the gait.
    x, y, z = p.T
    a = np.abs(x)
    main, belly, dark, *_ = d.palette
    if d.silhouette == "axolotl":
        base = blend(main, rgb("FF95AF"), smooth(0.80, 1.22, z))
        base = blend(base, belly, smooth(0.861, 0.637, z) * 0.90)
        base = blend(base, rgb("FFE2DA"), 0.59 * smooth(-0.384, -0.743, y))
        for cy, cz, r in (
            (-0.460, 0.974, 0.055),
            (-0.27, 1.093, 0.064),
            (-0.207, 0.947, 0.032),
            (-0.045, 0.995, 0.073),
            (0.144, 1.089, 0.062),
            (0.382, 1.002, 0.052),
            (0.533, 1.041, 0.071),
            (0.681, 0.962, 0.053),
            (0.765, 1.057, 0.043),
        ):
            q = np.hypot(y - cy, z - cz)
            base = blend(
                base, rgb("F04F80"), 0.68 * smooth(r + 0.018, r - 0.012, q) * smooth(0.178, 0.32, a)
            )
        return base
    if d.silhouette == "gecko":
        base = blend(main, belly, smooth(0.844, 0.683, z))
        flank = smooth(0.16, 0.307, a)
        mask = smooth(0.064, 0.027, abs(z - 0.878 - 0.028 * np.sin(6 * y))) * flank
        base = blend(base, rgb("FFF77D"), mask)
        for cy, cz, r in (
            (-0.406, 0.975, 0.068),
            (-0.271, 1.078, 0.037),
            (-0.202, 0.963, 0.036),
            (-0.045, 1.043, 0.091),
            (0.123, 0.981, 0.060),
            (0.240, 1.064, 0.041),
            (0.387, 1.028, 0.079),
            (0.542, 0.996, 0.039),
            (0.678, 1.019, 0.058),
        ):
            q = np.hypot((y - cy) * 0.91, z - cz)
            base = blend(base, dark, smooth(r + 0.012, r - 0.009, q) * flank)
            base = blend(base, rgb("FFDE54"), smooth(0.46 * r, 0.16 * r, q) * flank * (r > 0.067))
        for cx, cy, r in (
            (0.031, -0.448, 0.098),
            (0.152, -0.328, 0.053),
            (0.154, -0.162, 0.068),
            (0.062, 0.058, 0.102),
            (0.201, 0.241, 0.055),
            (0.081, 0.425, 0.084),
            (0.090, 0.601, 0.046),
        ):
            q = np.hypot(a - cx, y - cy)
            base = blend(base, dark, smooth(r + 0.011, r - 0.010, q) * smooth(1.006, 1.133, z))
        pebbles = (
            np.cos(99.0 * x + 1.6 * np.cos(18 * y))
            + np.cos(102.0 * y - 2.1 * np.sin(22 * z))
            + np.sin(z * 84.0)
        )
        return blend(base, rgb("FFFFB5"), 0.13 * smooth(0.664, 2.0, pebbles))
    shade = blend(rgb("76D58C"), rgb("2E9170"), smooth(0.693, 1.118, z))
    front = smooth(-0.21, -0.522, y)
    collar = smooth(0.052, 0.019, abs(a - 0.181)) * smooth(0.97, 1.349, z)
    shade = blend(shade, rgb("FFD462"), front * collar * 0.94)
    return blend(shade, belly, smooth(0.80, 0.588, z))


def capsule(x, y, z, a, b, r, tip):
    u, v, w = np.subtract(b, a)
    x, y, z = x - a[0], y - a[1], z - a[2]
    t = np.clip((x * u + y * v + z * w) / (u * u + v * v + w * w), 0.0, 1.0)
    return np.sqrt((x - u * t) ** 2 + (y - v * t) ** 2 + (z - w * t) ** 2) - r - (tip - r) * t


def trunk(d, mesh):
    # The back follows the spine in bind space. The long narrow throat
    # continues up into the back of the head, including when it turns.
    width, high, throat = {
        "axolotl": (0.394, 0.306, 0.300),
        "gecko": (0.365, 0.267, 0.252),
        "turtle": (0.505, 0.275, 0.234),
    }[d.silhouette]

    def field(x, y, z):
        u = (y - 0.065) / (0.769 if d.silhouette == "turtle" else 0.904)
        h = (z - 0.903 + 0.038 * u) / high
        w = width * (1.0 - 0.128 * smooth(0.23, 1.0, abs(u)))
        trunk = 0.42 * (((x / w) ** 2 + abs(u) ** 3.24 + abs(h) ** 2.22) ** 0.451 - 1)
        neck = capsule(x, y, z, (0.0, -0.428, 0.961), (0.0, -0.660, 1.334), throat, throat * 0.706)
        if d.silhouette == "axolotl":
            # A fine translucent-looking crest rises directly from the
            # back. Sculpt it as part of the closed trunk to avoid cracks.
            sail = ball(x, y - 0.367, z - 1.084, (0.061, 0.58, 0.285))
            trunk = union(trunk, sail, 0.024)
        return union(trunk, neck, 0.087)

    p, f = closed(field, (-0.702, -1.143, 0.444), (0.702, 1.108, 1.74), step=0.0198)
    x, y, z = p.T
    tint = body(p, d)
    if d.silhouette == "axolotl":
        crest = smooth(1.152, 1.203, z) * smooth(-0.472, -0.165, y) * smooth(0.121, 0.036, abs(x))
        blush = blend(rgb("FF6B91"), rgb("FFE6DE"), smooth(1.178, 1.35, z))
        tint = blend(tint, blush, crest)
    # Weights transition from hip (1) to spine (2) and shoulder (3).
    # The neck rides joint 4, with its lower edge inside the chest.
    rear = y > 0.008
    neck = smooth(0.941, 1.242, z) * smooth(-0.366, -0.510, y)
    first = np.where(neck > 0, 3, 2)
    second = np.where(neck > 0, 4, np.where(rear, 1, 3))
    amount = np.where(neck > 0, neck, smooth(0.0, 0.362, abs(y - 0.008)))
    return mesh(p, f, first, second, amount, tint), f


def limb(d, side, front, mesh):
    # The bends are at the original joint centers. A flattened palm carries
    # the original pad inlays. Each part is continuous through the ankle.
    if front:
        root = (0.282, -0.431, 0.924)
        bend = (0.300, -0.342, 0.556)
        foot = (0.307, -0.502, 0.169)
        joint = 17 if side > 0 else 20
    else:
        root = (0.262, 0.500, 0.897)
        bend = (0.320, 0.312, 0.571)
        hock = (0.314, 0.642, 0.326)
        foot = (0.311, 0.529, 0.164)
        joint = 23 if side > 0 else 27
    arm, elbow, ankle, palm = {
        "axolotl": (0.155, 0.112, 0.091, 0.171),
        "gecko": (0.152, 0.103, 0.081, 0.173),
        "turtle": (0.191, 0.152, 0.130, 0.204),
    }[d.silhouette]
    if not front:
        arm += 0.021
        elbow += 0.021
        palm += 0.013

    def field(x, y, z):
        bone = capsule(x, y, z, root, bend, arm, elbow)
        if front:
            lower = capsule(x, y, z, bend, foot, elbow, ankle)
        else:
            lower = union(
                capsule(x, y, z, bend, hock, elbow, ankle),
                capsule(x, y, z, hock, foot, ankle, ankle),
                0.042,
            )
        pad = ball(x - foot[0], y - foot[1], z - 0.104, (palm, palm * 1.07, 0.099))
        return union(union(bone, lower, 0.033), pad, 0.036)

    p, f = closed(
        field,
        (-0.053, -0.845 if front else 0.029, -0.054),
        (0.628, -0.075 if front else 0.886, 1.248),
        step=0.0143,
    )
    x, y, z = p.T.copy()
    if side < 0:
        p[:, 0] *= -1
        f = f[:, ::-1]
    if front:
        distal = smooth(0.304, 0.164, z)
        a, b = np.where(distal > 0, joint + 1, joint), np.where(distal > 0, joint + 2, joint + 1)
        weight = np.where(distal > 0, distal, smooth(0.706, 0.396, z))
    else:
        hip = smooth(0.734, 0.485, z)
        ankle = smooth(0.456, 0.303, z)
        palm = smooth(0.301, 0.172, z)
        a = joint + (ankle > 0).astype(int) + (palm > 0)
        b = a + 1
        weight = np.where(palm > 0, palm, np.where(ankle > 0, ankle, hip))
    main, _, dark, *_ = d.palette
    if d.silhouette == "axolotl":
        tint = blend(rgb("FF859F"), rgb("FFBFCC"), smooth(0.06, 0.40, z))
    elif d.silhouette == "gecko":
        tint = blend(rgb("FFD15A"), main, smooth(0.093, 0.330, z))
        spots = np.cos(35 * z) * np.sin(24 * y + 5.0 * x)
        tint = blend(tint, dark, 0.79 * smooth(0.50, 0.83, spots) * smooth(0.18, 0.48, z))
    else:
        tint = blend(rgb("80CF83"), rgb("33966F"), smooth(0.133, 0.644, z))
        q = np.cos(31 * z) * np.cos(26 * y - 4 * x) + np.sin(32 * x)
        tint = blend(tint, dark, 0.61 * smooth(-0.18, 0.34, q))
        tint = blend(tint, rgb("BFE779"), 0.69 * smooth(1.12, 1.72, q))
    return mesh(p, f, a, b, weight, tint), f


def tail(t, d):
    main, belly, dark, *_ = d.palette
    if d.silhouette == "gecko":
        shade = blend(main, rgb("FCDF63"), smooth(0.01, 0.93, t))
        return blend(
            shade,
            dark,
            smooth(0.24, 0.49, np.cos(2 * math.pi * (4.7 * t - 0.167)))
            * smooth(0.074, 0.179, t)
            * smooth(0.991, 0.799, t),
        )
    if d.silhouette == "turtle":
        return blend(main, belly, smooth(0.25, 1, t))
    return blend(main, dark, smooth(0.09, 0.96, t) * 0.64)


def tail_shape(p, t, rest, d):
    if d.silhouette == "turtle":
        return
    # Flatten the swimming tail and lift a translucent-looking pink ridge
    # along the dorsal edge. Arc length is shared with the native tail bones.
    stations = rest[31:43, :3, 3]
    path = np.vstack([stations, stations[-1] + rest[42, :3, 1] * 0.172])
    u = t * (d.tail[0] + d.tail[1][-1] / 0.172)
    row = np.clip(u.astype(int), 0, 11)
    c = path[row] + (path[row + 1] - path[row]) * (u - row)[:, None]
    axis = path[row + 1] - path[row]
    axis /= np.linalg.norm(axis, axis=1)[:, None]
    # The root travels in a lateral arc, so transport the fin normal.
    side = np.array([1.0, 0.0, 0.0])
    vertical = []
    for a in np.diff(path, axis=0):
        a /= np.linalg.norm(a)
        side -= a * np.dot(side, a)
        side /= np.linalg.norm(side)
        vertical.append(np.cross(side, a))
    # Average the adjacent frames at a joint. Switching abruptly at
    # integral stations would form straight notches along the fin.
    lo = np.clip(np.floor(u - 0.5).astype(int), 0, 11)
    hi = np.minimum(lo + 1, 11)
    s = np.clip(u - 0.5 - lo, 0, 1)[:, None]
    normal = (1 - s) * np.asarray(vertical)[lo] + s * np.asarray(vertical)[hi]
    normal /= np.linalg.norm(normal, axis=1)[:, None]
    lateral = np.cross(axis, normal)
    # A small final flick past the last animated joint. Keep all weight
    # and collision anchors near the root unmodified.
    if d.silhouette == "gecko":
        # The end bends significantly in its rest pose. A continuous
        # offset into the tip frame avoids a crease at a bone boundary.
        swing = smooth(0.74, 0.985, t)[:, None]
        end = 0.108 * lateral[-1] + 0.054 * normal[-1]
        p += swing * (end + 4 * (1 - swing) * np.array([0.023, -0.051, 0.018]))
        return
    dx = np.sum((p - c) * lateral, axis=1)
    dz = np.sum((p - c) * normal, axis=1)
    fin = smooth(0.001, 0.21, t) * smooth(1.0, 0.821, t)
    ridge = fin * (0.144 + 0.060 * np.sin(2.11 * t)) * smooth(0.016, 0.054, np.abs(dz))
    relief = ridge * (0.682 * smooth(0.004, 0.121, dz) - 0.134 * smooth(-0.012, -0.117, dz))
    p += normal * relief[:, None] - lateral * (fin * 0.412 * dx)[:, None]
    p += 0.008 * smooth(0.824, 0.998, t)[:, None] * normal
    edge = np.clip(np.abs(dz) / np.maximum(0.01, np.hypot(dx, dz)), 0, 1)
    fill = blend(rgb("FC799D"), rgb("FFB3C5"), smooth(0.154, 0.796, edge))
    fill = blend(fill, rgb("FFEBD9"), smooth(0.639, 0.975, edge))
    line = smooth(0.109, 0.019, abs(edge - 0.695)) * smooth(0.269, 0.79, t)
    fill = blend(fill, rgb("F36992"), line * 0.82)
    return blend(tail(t, d), fill, fin)


def dome(u, v, lift):
    # Azimuthal coordinates on the shell. Each scute follows the vault
    # over its entire surface, including the ones nearest the curled lip.
    arc = np.hypot(u, v)
    angle = arc * 1.449
    gain = np.sin(angle) / np.maximum(1.0e-8, arc)
    x = u * (0.777 + 0.024 * v + lift) * gain
    y = 0.193 + v * (0.925 + lift) * gain
    z = 1.013 + (0.824 + lift) * np.cos(angle)
    return np.stack([x, y, z], axis=2)


def scutes(mesh):
    # Five vertebral and four costal plates to either side. Construct their
    # footprint in the dome's own coordinates. The gentle power blend rounds
    # the corners, leaving a visible channel between adjacent plates.
    centers = [(0.0, y) for y in (-0.78, -0.39, 0.0, 0.39, 0.78)]
    for sign in (-1, 1):
        centers.extend(
            (sign * x, y) for x, y in ((0.45, -0.578), (0.491, -0.198), (0.499, 0.208), (0.466, 0.602))
        )
    t = np.array(
        [
            0.0,
            0.185,
            0.278,
            0.345,
            0.446,
            0.533,
            0.644,
            0.714,
            0.771,
            0.828,
            0.887,
            0.93,
            0.967,
            0.986,
            0.998,
            0.987,
            0.931,
            0.6,
            0.3,
            0.0,
        ]
    )[:, None]
    lift = np.array(
        [
            0.086,
            0.085,
            0.082,
            0.078,
            0.072,
            0.065,
            0.064,
            0.059,
            0.054,
            0.052,
            0.047,
            0.042,
            0.032,
            0.021,
            0.006,
            -0.016,
            -0.037,
            -0.036,
            -0.035,
            -0.035,
        ]
    )[:, None]
    phase = np.arange(64)[None, :] * (math.tau / 64)
    x, y = np.cos(phase), np.sin(phase)
    for i, (a, b) in enumerate(centers):
        reach = a * x + b * y
        edge = np.sqrt(1.0 - a * a - b * b + reach * reach) - reach
        limit = (1 / edge) ** 18
        for c, d in centers:
            if (a, b) == (c, d):
                continue
            normal = 2 * (x * (c - a) + y * (d - b)) / ((c - a) ** 2 + (d - b) ** 2)
            limit += np.maximum(0.0, normal) ** 18
        r = limit ** (-1.0 / 18)
        u, v = a + t * x * r, b + t * y * r
        pts, f = rings(dome(u, v, lift), reverse=True)
        j = abs(i - 2) if i < 5 else ((i - 5) % 4)
        base = rgb(
            ("79B63B", "87B638", "7DAB34")[j] if i < 5 else ("449443", "3B873E", "479645", "46853F")[j]
        )
        # Curving bands of keratin echoed around each plate. The yellow
        # lip belongs to the marginal row, not the raised central tiles.
        m = t + 0.016 * np.sin(3 * phase + 2 * v) + 0.012 * np.cos(6 * phase)
        tint = blend(base, rgb("D7DF57"), 0.47 * smooth(0.75, 0.05, m))
        tint = blend(tint, rgb("FBDF5F"), 0.72 * smooth(0.088, 0.019, abs(m - 0.777)))
        tint = blend(tint, rgb("274839"), 0.69 * smooth(0.874, 0.992, m))
        tint = blend(tint, rgb("24733A"), 0.45 * smooth(0.065, 0.027, abs(m - 0.501)))
        tint = np.concatenate([tint[0, :1], tint[1:-1].reshape(-1, 3), tint[-1, :1]])
        yield shell_piece(pts, f, tint, mesh)


def shell_piece(p, f, tint, mesh):
    y = p[:, 1]
    amount = 0.264 * smooth(0.02, 0.693, abs(y - 0.037))
    return mesh(p, f, 2, np.where(y > 0.037, 1, 3), amount, tint), f


def carapace(mesh):
    # The domed foundation and the rolled ivory-colored rim are a single
    # closed shape. The lip fans into 22 shallow marginal grooves.
    theta = np.linspace(0.0, math.pi * 0.5, 37)[:-1]
    r = np.r_[np.sin(theta), 1.022, 1.051, 1.055, 1.048, 1.009, 0.978, 0.915, 0.787, 0.58, 0.269, 0.0][
        :, None
    ]
    h = np.r_[
        0.824 * np.cos(theta),
        0.018,
        -0.003,
        -0.065,
        -0.117,
        -0.136,
        -0.161,
        -0.212,
        -0.281,
        -0.346,
        -0.371,
        -0.376,
    ][:, None]
    phase = math.tau * np.arange(264)[None, :] / 264
    wave = np.cos(22 * phase)
    edge = smooth(-0.777, -0.988, wave)
    margin = smooth(0.073, 0.011, h) * smooth(-0.224, -0.119, h)
    q = r + margin * (0.006 * wave - 0.020 * edge)
    z = h + 1.013 + (0.004 * wave + 0.007 * edge) * margin
    x = (0.777 + 0.024 * q * np.sin(phase)) * q * np.cos(phase)
    y = 0.193 + 0.925 * q * np.sin(phase)
    pts, f = rings(np.stack([x, y, z], axis=2), reverse=True)
    shadow = blend(rgb("223D35"), rgb("377144"), smooth(0.156, 0.749, h))
    rim = blend(rgb("DC873C"), rgb("FFDF83"), 0.70 + 0.263 * wave)
    rim = blend(rim, rgb("9B5C35"), 0.85 * edge)
    tint = blend(shadow, rim, margin)
    tint = blend(tint, rgb("F3B356"), smooth(-0.147, -0.247, h))
    tint = blend(tint, rgb("FFE499"), smooth(-0.224, -0.365, h))
    tint = np.concatenate([tint[0, :1], tint[1:-1].reshape(-1, 3), tint[-1, :1]])
    return [shell_piece(pts, f, tint, mesh), *scutes(mesh)]


def iris_pixels(side, d):
    # A softly lit glassy dome with a darker upper arc. The gecko's pupil
    # is taller than it is wide. The gaze deformation and blinks remain live.
    j, i = np.mgrid[0:side, 0:side]
    x, y = (i + 0.5) * 2 / side - 1, (j + 0.5) * 2 / side - 1
    r = np.hypot(x, y)
    phase = np.arctan2(y, x)
    if d.silhouette == "gecko":
        gold = blend(rgb("B56819"), rgb("FFDF5B"), smooth(-0.841, 0.78, y))
        fire = 0.083 * np.sin(39 * phase + 3 * r) + 0.051 * np.sin(27 * phase - 7 * r)
        shade = gold + fire[:, :, None] * [1.0, 1.0, 0.62]
        shade = blend(shade, rgb("8A4821"), smooth(0.85, 1.0, r))
        pupil = np.hypot(x / 0.453, y / 0.765)
    elif d.silhouette == "turtle":
        shade = blend(rgb("58392D"), rgb("ECAB51"), smooth(-0.43, 0.793, y))
        pupil = r / 0.729
    else:
        # Plum glass, a low reflected arc, two bright lights and a
        # pinpoint glint. The highlights live on the moving iris.
        shade = blend(rgb("391630"), rgb("D95484"), smooth(-0.33, 0.945, y))
        shade = blend(shade, rgb("FFD0A6"), 0.65 * smooth(0.645, 0.856, y) * smooth(1.00, 0.78, r))
        shade = blend(shade, rgb("571737"), smooth(0.86, 1.013, r))
        pupil = np.hypot(x, y + 0.034) / 0.729
    ink = blend(rgb("1D1724"), rgb("403042"), 0.74 * smooth(0.29, 0.99, y))
    shade = blend(ink, shade, smooth(0.934, 1.038, pupil))
    reflections = ((-0.30, -0.341, 0.193), (0.307, 0.279, 0.081))
    if d.silhouette == "axolotl":
        glass = blend(rgb("2D0B2F"), rgb("5C214E"), smooth(-0.42, 0.76, y))
        shade = blend(shade, glass, smooth(1.041, 0.906, pupil))
        sheen = np.hypot((x + 0.08) / 0.84, (y + 0.51) / 0.417)
        shade = blend(shade, rgb("FFDCEC"), 0.267 * smooth(1.08, 0.76, sheen))
        reflections = ((-0.327, -0.326, 0.304), (0.246, -0.451, 0.115), (0.290, 0.287, 0.132))
    for cx, cy, radius in reflections:
        shine = smooth(radius + 0.029, radius - 0.028, np.hypot(x - cx, y - cy))
        shade = blend(shade, rgb("FFFEFA" if d.silhouette == "axolotl" else "FFFBE5"), shine)
    rgba = np.concatenate((np.clip(shade, 0.0, 1.0), np.ones((side, side, 1))), axis=2)
    return np.rint(255 * rgba).astype("u1")


def toe(x, y, ang, length, radius, foot, d, mesh):
    # The foot plate extends into narrow articulated rays. A gecko has
    # spoon-shaped toe pads, a turtle short hooked nails, and an axolotl
    # lightly tapered fingers, four at the front and five at the back.
    t = np.linspace(0, 1, 22)[:, None]
    arch = np.sin(math.pi * t)
    lead = arch**0.40
    if d.silhouette == "gecko":
        end = np.exp(-(((t - 0.831) / 0.143) ** 2))
        width = radius * lead * (0.975 - 0.35 * arch + 1.03 * end)
        height = 0.078 - 0.026 * t + 0.021 * arch - 0.018 * end
        rise = 0.039 * lead * (1.1 - 0.47 * t + 0.33 * end)
        h1, h2 = "FFA633", "FFE47C"
    elif d.silhouette == "axolotl":
        width = radius * arch**0.266 * (1.069 - 0.238 * t)
        height = 0.079 - 0.043 * t + 0.019 * arch
        rise = 0.038 * arch**0.266 * (1.09 - 0.376 * t)
        h1, h2 = "FF748F", "FFBAC4"
    else:
        width = radius * lead * (1.28 - 0.61 * t) * (0.98 - 0.39 * smooth(0.58, 1.0, t))
        height = 0.088 - 0.048 * t + 0.023 * arch
        rise = 0.067 * lead * (1.13 - 0.53 * t) * (0.98 - 0.39 * smooth(0.58, 1.0, t))
        h1, h2 = "81C365", "FFDE86"
    phase = math.tau * np.arange(14)[None, :] / 14
    across = 0.015 * arch + np.cos(phase) * width
    forward = length * t
    z = height + np.sin(phase) * rise
    px = x + across * np.cos(ang) + forward * np.sin(ang)
    py = y + across * np.sin(ang) - forward * np.cos(ang)
    pts, f = rings(np.stack([px, py, z], axis=2))
    u = np.r_[0.0, np.repeat(t[1:-1], 14), 1.0]
    tint = blend(rgb(h1), rgb(h2), smooth(0.53, 0.65 if d.silhouette == "turtle" else 0.84, u))
    return mesh(pts, f, foot, foot, np.zeros(len(pts)), tint), f


def details(v, indices, d, mesh):
    parts = [trunk(d, mesh)]
    if d.silhouette == "turtle":
        parts.extend(carapace(mesh))
    for side in (-1, 1):
        for front in (True, False):
            parts.append(limb(d, side, front, mesh))
            foot = (19 if side > 0 else 22) if front else (26 if side > 0 else 30)
            y = -0.529 if front else 0.519
            spread = 0.57 if front else 1.39
            if d.silhouette == "gecko":
                row = [(-1.14, 0.354), (-0.59, 0.439), (0.0, 0.477), (0.556, 0.449), (1.137, 0.359)]
                r = 0.048
            elif d.silhouette == "axolotl":
                row = [(-0.881, 0.323), (-0.292, 0.422), (0.28, 0.404), (0.886, 0.335)]
                if not front:
                    row.append((1.493, 0.304))
                r = 0.044
            else:
                row = [(-0.645, 0.312), (-0.217, 0.348), (0.227, 0.357), (0.663, 0.314)]
                r = 0.064
            for ang, length in row:
                parts.append(toe(0.309 * side, y, side * (spread + ang), length, r, foot, d, mesh))
    verts = []
    faces = []
    offset = 0
    for piece, f in parts:
        verts.append(piece)
        faces.append(f + offset)
        offset += len(piece)
    return np.concatenate(verts), np.vstack(faces)


def carriage(tracks, d, rows):
    # Widen elbows more than the planted feet to give the limbs a lateral
    # bend. Keep Z exactly at the keyed height during every contact.
    low, reach, wide, dropHead, forward = {
        "axolotl": (0.281, 0.103, 0.307, 0.523, 0.320),
        "gecko": (0.302, 0.149, 0.343, 0.555, 0.302),
        "turtle": (0.211, 0.052, 0.249, 0.309, 0.669),
    }[d.silhouette]
    level = np.minimum(tracks[:, 2], tracks[:, 5])
    h = smooth(0.539, 0.832, level) * smooth(0.717, 1.171, tracks[:, 8])
    if d.silhouette == "turtle":
        # The wake-up stretches up, dips once and settles. Ease the long
        # neck through that dip instead of withdrawing the whole head in
        # two display frames during the shorter Bed and Box Nap replays.
        slot = next(k for k in range(0, 59 * 80, 80) if rows[k : k + 5] == b"wake\0")
        count, first = struct.unpack_from("<II", rows, slot + 56)
        wake = h[first : first + count]
        kernel = np.arange(6) + 1
        kernel = np.r_[kernel, kernel[-2::-1]]
        result = np.convolve(np.pad(wake, 5, mode="edge"), kernel / kernel.sum(), mode="valid")
        wake[1:-1] = result[1:-1]
    legs = tracks[:, 70:130].reshape(-1, 4, 15)
    tracks[:, 2] -= h * (low - (0.068 if d.silhouette != "turtle" else 0))
    tracks[:, 5] -= h * low
    tracks[:, 8] -= h * dropHead
    tracks[:, 1] += h * reach
    tracks[:, 4] -= h * reach
    tracks[:, 7] -= h * (reach + forward)
    for i in range(4):
        side = -1 if i % 2 else 1
        direction = -1 if i < 2 else 1
        for k, w in [(0, 0.0), (6, 0.633), (9, 0.442), (12, 1.0)]:
            if k == 9 and i < 2:
                continue
            gain = 0.644 if k == 0 else 1.05 if k == 6 else 0.779 if k == 9 else -0.042
            legs[:, i, k] += side * h * wide * gain
            legs[:, i, k + 1] += direction * h * reach
            if k == 6:
                legs[:, i, k + 1] -= direction * h * (0.077 if d.silhouette == "turtle" else 0.086)
            legs[:, i, k + 2] -= h * low * w

    support(tracks, rows, {"axolotl": "Lotus", "gecko": "Kiwi", "turtle": "Shelly"}[d.silhouette])


# A broad somersault can put an outer toe or a plume on the floor.
# These smooth support curves are fitted from upright and inverted skin
# samples taken in the uncorrected pose. Only the listed clips move.
# Each row gives B-spline control heights in thousandths of a model unit.
# fmt: off
SUPPORT={
    "Lotus":{
        "spin":(5,3,17,62,52,64,64,47,53,94,74,47,278,437,214,194,187,152,201,249,216,193,35,3,5,),
        "stretch":(0,0,2,2,0,3,18,23,3,0,2,2,0,0,2,2,0,0,2,),
        "roll":(42,127,196,255,245,119,60,141,126,107,131,145,224,368,338,242,109,3,23,171,266,243,200,148,37,),
        "quick":(2,2,0,2,8,22,13,29,72,72,16,0,0,3,2,0,0,2,2,2,0,0,2,2,0,),
        "curl":(4,5,6,6,12,22,33,42,53,68,87,113,140,164,185,202,216,222,223,225,228,231,235,238,240,),
        "uncurl":(209,207,203,196,187,173,158,141,121,91,47,13,4,6,6,5,5,5,4,4,4,4,4,4,4,),
        "belly":(5,108,253,358,287,294,300,288,273,238,181,208,268,283,282,298,312,302,299,311,355,308,220,92,3,),
        "resettle":(0,0,0,0,0,0,5,30,19,2,0,0,0,0,0,0,0,0,0,),
        "trip":(5,3,15,47,38,53,34,5,4,5,35,44,6,11,9,2,0,3,50,113,60,3,4,5,5,),
        "teeter":(3,9,42,47,48,38,84,21,2,0,0,4,32,77,32,39,80,17,0,),
        "coin":(4,4,8,18,19,5,3,50,122,151,256,371,361,294,165,211,322,314,316,339,100,2,2,5,7,),
        "copter":(3,8,25,12,2,0,2,2,0,0,2,2,0,2,3,5,5,4,4,),
        "timber":(4,4,9,22,25,11,3,2,3,4,0,0,6,152,382,332,206,248,338,374,211,5,3,4,9,),
        "puff":(2,19,40,58,73,87,99,111,126,142,128,40,3,5,5,5,4,4,4,4,4,4,4,4,4,),
        "tiny":(4,4,4,5,5,6,6,8,19,15,3,7,9,8,5,4,4,4,4,),
        "rear":(3,),
        "duck":(3,),
        "huddle":(5,),
        "star":(3,),
    },
    "Kiwi":{
        "spin":(5,3,19,73,67,64,75,68,64,107,84,59,331,503,62,0,0,5,0,2,101,301,76,3,5,),
        "roll":(65,135,201,274,289,194,79,3,0,0,3,2,0,2,3,0,0,0,89,238,309,264,208,168,58,),
        "grip":(4,),
        "curl":(4,5,7,15,25,36,48,59,72,90,108,125,152,179,199,217,232,239,241,244,250,256,263,270,275,),
        "uncurl":(221,217,211,201,190,179,167,150,131,103,61,26,12,10,6,5,5,5,4,4,4,4,4,4,4,),
        "belly":(6,222,243,15,0,0,3,2,0,0,2,2,0,2,2,0,0,3,3,0,0,45,285,145,2,),
        "trip":(4,8,46,57,62,18,0,8,23,7,0,0,0,5,24,12,2,4,5,),
        "teeter":(5,3,20,57,46,64,31,34,80,21,0,0,3,0,0,10,45,122,126,10,18,77,33,5,4,),
        "coin":(4,4,9,21,27,9,27,96,191,224,344,494,490,419,293,339,443,436,451,465,136,3,4,6,7,),
        "copter":(3,10,34,16,2,0,2,2,0,0,2,2,0,2,2,0,2,4,5,),
        "timber":(5,4,12,32,26,35,19,6,7,17,28,7,39,217,502,463,328,373,454,513,286,6,4,4,10,),
        "puff":(2,23,44,60,75,88,101,114,130,146,131,47,3,5,5,5,4,4,4,4,4,4,4,4,4,),
        "tiny":(4,4,4,5,5,6,6,8,29,25,4,7,9,8,5,4,4,4,4,),
        "rear":(3,),
        "duck":(3,),
        "huddle":(5,),
        "star":(3,),
    },
    "Shelly":{
        "spin":(5,4,12,39,35,40,39,28,38,67,53,31,161,305,448,352,352,324,359,434,409,97,3,4,9,),
        "roll":(33,82,111,98,44,3,59,163,141,141,160,179,242,318,312,200,148,141,53,7,48,87,110,105,28,),
        "curl":(4,5,5,4,2,3,11,18,26,38,50,63,84,102,114,121,123,118,107,98,90,83,76,70,63,),
        "uncurl":(96,97,100,105,109,108,103,93,81,60,25,5,5,6,6,5,5,5,4,4,4,4,4,4,4,),
        "belly":(5,57,110,259,281,331,401,405,328,249,239,302,377,396,334,234,186,237,341,415,441,231,88,46,4,),
        "trip":(4,7,24,27,29,11,3,8,14,5,0,2,0,3,41,42,5,4,5,),
        "teeter":(4,7,26,28,27,16,11,3,0,2,2,2,2,0,0,4,16,9,3,),
        "coin":(5,4,8,16,19,8,15,58,118,138,237,311,251,178,59,100,212,201,188,242,99,3,5,5,6,),
        "copter":(4,8,21,10,2,0,2,2,0,0,2,0,0,2,2,0,3,5,5,),
        "timber":(5,4,9,20,16,20,13,6,8,11,18,12,28,162,332,213,97,144,219,247,179,10,4,4,8,),
        "puff":(5,10,19,33,45,56,65,74,85,97,86,24,4,5,5,5,4,4,4,4,4,4,4,4,4,),
        "tiny":(4,4,5,5,6,7,8,10,15,10,3,7,9,8,5,4,5,4,4,),
        "rear":(3,),
        "duck":(3,),
        "huddle":(6,),
        "star":(3,),
    },
}

# fmt: on


def support(tracks, rows, key):
    # Nonnegative cubic B-spline supports, in thousandths of one model
    # unit. Only adjust the vertical translation for a pose that can
    # cross the floor, without altering the bones or their timing.
    for start in range(0, 59 * 80, 80):
        name = bytes(rows[start : start + 48]).split(b"\0", 1)[0].decode()
        if name not in SUPPORT[key]:
            continue
        count, first = struct.unpack_from("<II", rows, start + 56)
        controls = np.array(SUPPORT[key][name])
        phase = np.linspace(0.0, len(controls) - 1, count)
        base = phase.astype(int)
        u = phase - base
        coefficients = ((1 - u) ** 3, 4 - 6 * u * u + 3 * u**3, 1 + 3 * u + 3 * u * u - 3 * u**3, u**3)
        lift = sum(
            c * controls[np.clip(base + i - 1, 0, len(controls) - 1)] for i, c in enumerate(coefficients)
        )
        tracks[first : first + count, 132] += lift / 6000.0

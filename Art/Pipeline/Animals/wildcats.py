"""Three big cats, sculpted in the original cat rig's rest coordinates."""

import numpy as np
from pigments import blend, rgb, spot
from surface import bowl, smooth, union


def designs(D):
    # Main fur, bib, dark accents, iris, picker background and keyline.
    # Keep the same eye sockets, jaw and pads as the domestic cats.
    return {
        "Sola": D(
            "Pebble",
            "cat",
            "Tiger",
            "F29338 FFF5DD 342230 8CC679 ACE3CE 7E4225",
            (0.139, 0.567, 1.044, 0, 0),
            (1.086, 0.12, 0.062, 0.158),
            (11.36, (0.113, 0.122, 0.117, 0.114, 0.111, 0.097, 0.079), 0.021),
            (0.476, 0.471, 0.179, 0.202, 0.396, 0.008, 0.016),
            1.0,
            "tiger",
        ),
        "Lumi": D(
            "Pebble",
            "cat",
            "Snow leopard",
            "BBC4D1 FFFBEE 434558 67D2E7 FBCBB1 59657B",
            (0.174, 0.573, 1.017, 0, 0),
            (1.051, 0.128, 0.128, 0.196),
            (11.48, (0.137, 0.155, 0.171, 0.193, 0.197, 0.196, 0.181, 0.144), 0.055),
            (0.448, 0.454, 0.157, 0.175, 0.392, 0.008, 0.019),
            1.0,
            "leopard",
        ),
        "Leo": D(
            "Pebble",
            "cat",
            "Lion",
            "F6B551 FFE4AD 83322C 7BBDBD C7DCFF 76332A",
            (0.071, 0.557, 0.984, 0, 0),
            (1.035, 0.131, 0.075, 0),
            (11.11, (0.105, 0.082, 0.067, 0.063, 0.067, 0.074, 0.13, 0.176, 0.179, 0.108), 0.116),
            (0.515, 0.55, 0.18, 0.191, 0.356, 0.131, 0.013),
            1.0,
            "lion",
        ),
    }


def mane(head, a, y, z):
    # One continuous collar. Each offset lobule is fuller at the root,
    # then pinches to a tip that sweeps down and away from the cheek.
    angle = np.arctan2(a, z + 0.017)
    radius = np.hypot(a / 0.848, (z - 0.034) / 0.636)
    locks = 0.5 + 0.5 * np.cos(13 * angle + 1.4 * np.sin(angle) - y * 3.5)
    outer = 0.981 + 0.136 * locks**1.68 + 0.031 * np.cos(5 * angle)
    depth = np.abs((y - 0.026) / 0.526)
    ruff = 0.533 * ((radius / outer) ** 3 + depth**2.56 - 1)
    # Leave the eyes on the original head, with a distinct fur seam.
    return union(head, ruff, 0.052)


def rosettes(p, allowed, size, seed):
    # Choose separated centers on the finished surface. Each ring has its
    # own tilt, three curved lobes and a small gap in the outer pigment.
    rng = np.random.default_rng(seed)
    centers = p[allowed]
    selected = []
    rings = np.zeros(len(p))
    for i in rng.permutation(len(centers)):
        at = centers[i]
        radius = size * rng.uniform(0.75, 1.16)
        if any(np.linalg.norm(at - center) < radius + old + 0.033 for center, old in selected):
            continue
        selected.append((at, radius))
        dif = p - at
        near = np.sum(dif * dif, axis=1) < (1.45 * radius) ** 2
        x, y, z = (dif[near] / radius).T
        angle = np.arctan2(x + 0.87 * y, z - 0.4 * x) + rng.uniform(-np.pi, np.pi)
        dist = np.sqrt(0.97 * x * x + 0.91 * y * y + 1.21 * z * z)
        scallop = dist + 0.084 * np.cos(3 * angle) + 0.058 * np.cos(5 * angle)
        gap = smooth(0.65, 1.0, np.cos(angle)) if len(selected) % 3 else 0.0
        dark = smooth(1.13, 0.82, scallop) * smooth(0.138, 0.493, scallop)
        shade = np.maximum(0.35 * smooth(0.77, 0.1, dist), dark * (1 - 0.88 * gap))
        rings[near] = np.maximum(rings[near], shade)
        if len(selected) >= 48:
            break
    return rings


def body(p, name, d):
    x, y, z = p.T
    a = np.abs(x)
    fur, bib, ink, *_ = d.palette
    breast = smooth(0.047, -0.032, a - 0.311 + 0.392 * np.abs(z - 0.85)) * smooth(-0.263, -0.614, y)
    belly = smooth(0.786, 0.444, z + 0.044 * np.sin(5 * y))
    toes = smooth(0.359, 0.248, z + 0.018 * np.cos(14 * y + 8 * x))
    under = np.maximum.reduce((0.91 * breast, 0.79 * belly, toes))
    coat = blend(fur, bib, under)
    if name == "Sola":
        arc = 4.06 * (1.17 - z) ** 2 + 0.32 * np.sin(6.4 * y + 2 * x)
        phase = 20.42 * y + arc + 0.734 * np.sin(7 * y) + 0.277 * np.sin(13 * z + x * 4)
        stripe = smooth(0.59, 0.893, np.cos(phase))
        stripe *= smooth(0.55, 0.844, z + 0.153 * np.sin(9.11 * y - 0.03))
        # Smaller forked bars traverse the shoulders and thighs.
        forks = smooth(0.79, 0.97, np.cos(phase + 1.67 + 1.93 * (z - 0.662)))
        forks *= smooth(0.646, 0.819, z) * smooth(1.22, 0.876, z)
        cuffs = (
            smooth(0.422, 0.91, np.cos(33 * z + 0.69 * np.sin(8 * x)))
            * smooth(0.753, 0.49, z)
            * smooth(0.32, 0.443, z)
        )
        bands = np.maximum.reduce((stripe, 0.89 * forks, 0.68 * cuffs))
        return blend(coat, ink, bands * (1 - 0.84 * under) * smooth(-0.821, -0.33, y))
    if name == "Lumi":
        spots = rosettes(p, (z > 0.619) & (y > -0.49), 0.112, 4952)
        socks = rosettes(p, (z < 0.568) & (z > 0.314) & (a > 0.279), 0.05, 8385)
        return blend(coat, ink, np.maximum(0.94 * spots, 0.82 * socks))
    # A second, shorter set of locks tapers over the shoulders.
    collar = smooth(-0.073, -0.34, y + 0.046 * np.sin(21 * x + 2 * z)) * smooth(0.717, 1.123, z)
    return blend(coat, rgb("A24426"), collar)


def face(p, name, d):
    x, y, z = p.T
    a = np.abs(x)
    fur, bib, ink, *_ = d.palette
    front = smooth(-0.034, -0.43, y)
    ear = d.ears
    _, r, v, w = bowl(a, y, z, ear, False)
    pinna = smooth(1.091, 0.943, r) * smooth(0.241, 0.393, z) * smooth(0.284, 0.154, np.abs(v))
    cup = pinna * smooth(0.781, 0.543, r) * smooth(0.016, -0.044, v)
    # A pair of whisker cushions and an arcing cream marking over the eyes.
    jowl = smooth(0.043, -0.013, z + 0.193 - 0.137 * a - 0.057 * np.cos(a * 11.9))
    arch = spot(a, y, z, (0.315, -0.511, 0.171), (0.137, 0.191, 0.05))
    cheeks = smooth(0.727, 0.463, a) * smooth(-0.117, -0.217, z)
    tone = blend(fur, bib, front * np.maximum.reduce((jowl, 0.96 * arch, cheeks)))
    if name == "Sola":
        # Three long brow strokes, each with a different length and angle.
        axis = a - 0.094 - 0.246 * z - 0.068 * smooth(0.223, 0.506, z) - 0.027 * np.sin(11 * z)
        bars = smooth(0.026, -0.007, a - 0.057 * smooth(0.18, 0.529, z)) * smooth(0.097, 0.204, z)
        bars = np.maximum(
            bars,
            smooth(0.029, -0.011, np.abs(axis) - 0.053 * smooth(0.274, 0.571, z))
            * smooth(0.168, 0.289, z),
        )
        for rise, start in ((0.089, 0.522), (-0.04, 0.429), (-0.191, 0.379)):
            side = (
                z
                - rise
                - 0.58 * (a - 0.39)
                + 0.032 * np.cos(7 * a)
                + 0.053 * np.cos(11 * y + rise * 7)
            )
            bars = np.maximum(
                bars,
                smooth(0.047, 0.007, np.abs(side) - 0.032 * smooth(start, 0.717, a))
                * smooth(start, start + 0.17, a),
            )
        nape = smooth(0.641, 0.926, np.cos(22 * z + 5 * x * x + 1.61 * np.sin(4 * y)))
        bars = bars * smooth(0.327, 0.037, y) + nape * smooth(0.022, 0.236, y)
        tone = blend(tone, ink, np.minimum(1.0, bars))
    elif name == "Lumi":
        ridge = rosettes(p, (y > -0.269) & (z > -0.46), 0.095, 154)
        # Keep the face clear. Use smaller solid spots at the brow.
        tone = blend(tone, ink, 0.91 * ridge * smooth(-0.413, -0.133, y))
        for u, h, t in (
            (0.0, 0.284, 0.046),
            (0.126, 0.369, 0.053),
            (0.241, 0.285, 0.042),
            (0.326, 0.348, 0.039),
            (0.489, 0.064, 0.048),
            (0.586, -0.019, 0.053),
            (0.511, -0.114, 0.039),
            (0.619, -0.171, 0.062),
        ):
            tone = blend(tone, ink, 0.91 * spot(a, y, z, (u, -0.409, h), (t, 0.327, t * 0.897)))
    else:
        angle = np.arctan2(a, z + 0.017)
        radius = np.hypot(a / 0.692, (z + 0.017) / 0.568)
        flare = 0.5 + 0.5 * np.cos(13 * angle + 1.4 * np.sin(angle) - y * 3.5)
        dark = blend(ink, rgb("C15E29"), 0.232 + 0.458 * flare + 0.265 * smooth(-0.466, 0.471, z))
        edge = radius + 0.032 * np.cos(7 * angle) - 0.021 * np.cos(3 * angle)
        line = smooth(0.742, 0.839, edge)
        dark = blend(rgb("8C3326"), dark, smooth(0.335, 0.883, radius))
        tone = blend(tone, dark, np.maximum(line, smooth(-0.44, -0.369, y)))
    # The tip sits over the same jaw landmark used by the native articulation.
    dy = z + 0.221
    bridge = np.maximum(dy - 0.022 + 4.3 * a * a, 0.73 * a - 0.74 * dy - 0.026)
    tone = blend(tone, rgb("4C242B"), front * smooth(0.011, -0.005, bridge))
    for u, h in ((0.165, -0.216), (0.213, -0.191), (0.214, -0.251)):
        tone = blend(tone, ink, 0.66 * spot(a, y, z, (u, -0.494, h), (0.019, 0.166, 0.019)))
    tone = blend(tone, ink, pinna)
    tone = blend(tone, blend(rgb("CB786A"), rgb("FFC49A"), smooth(-0.638, 0.762, w)), cup)
    if name != "Leo":
        tone = blend(tone, bib, pinna * smooth(0.579, 0.276, r) * smooth(0.026, 0.098, v))
    return tone


def tail(t, name, d):
    fur, bib, ink, *_ = d.palette
    if name == "Leo":
        tuft = blend(ink, rgb("BF5929"), smooth(0.77, 1.0, t) * 0.632)
        return blend(fur, tuft, smooth(0.578, 0.646, t))
    phase = (30 if name == "Lumi" else 40) * t
    tip = smooth(0.893, 0.945, t)
    stripe = smooth(0.073, 0.59, np.cos(phase - 0.327))
    base = blend(fur, bib, smooth(0.44, 0.939, t) * (0.84 if name == "Lumi" else 0.14))
    return blend(base, ink, np.maximum(stripe, tip))

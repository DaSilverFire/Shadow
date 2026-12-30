"""Field Guide companions on Shadow's original paw, jaw and eye tracks.

Each coat has its own proportions. The bind skeleton stays fixed under a new
continuous head surface. Ear motion fades out before reaching the eye lenses.
"""

import struct

import numpy as np
from pigments import blend, rgb, spot
from surface import ball, bowl, closed, normals, smooth, surface_y, union

CAPYS = ("capybara", "chestnutCapybara")
CHINS = ("chinchilla", "violetChinchilla")
HOGS = ("hedgehog", "apricotHedgehog")
STYLES = CAPYS + CHINS + HOGS


def designs(D):
    return {
        "Oat": D(
            "Koda",
            "guineaPig",
            "Golden capybara",
            "D78A43 FFDA94 713C2D 723920 F9DA92 794732",
            (0.05, 0.499, 0.978, 0.865, 0.385),
            (1.035, 0, 0, 0),
            (0.62, (0.053, 0.048, 0.037, 0.021), 0),
            silhouette="capybara",
        ),
        "Clove": D(
            "Koda",
            "guineaPig",
            "Chestnut capybara",
            "A95630 F9BE7C 512635 844426 CBEABB 6B3D33",
            (0.08, 0.528, 1.04, 0.897, 0.407),
            (1.08, 0, 0, 0),
            (0.58, (0.053, 0.048, 0.037, 0.021), 0),
            silhouette="chestnutCapybara",
        ),
        "Nimbus": D(
            "Koda",
            "squirrel",
            "Silver chinchilla",
            "9FA5C0 FFF9EE 49495F 65B7BA D3E5FD 4C5474",
            (0.14, 0.581, 1.031, 0.718, 0.227),
            (0.978, 0, 0, 0),
            (10.19, (0.103, 0.127, 0.177, 0.194, 0.231, 0.24, 0.208, 0.149, 0.082), 0.062),
            silhouette="chinchilla",
        ),
        "Lilac": D(
            "Koda",
            "squirrel",
            "Violet chinchilla",
            "B196D3 FFF0F1 614679 B67438 FAE0FD 6F5681",
            (0.19, 0.539, 0.988, 0.691, 0.224),
            (0.951, 0, 0, 0),
            (9.72, (0.105, 0.129, 0.174, 0.198, 0.224, 0.233, 0.192, 0.151, 0.081), 0.068),
            silhouette="violetChinchilla",
        ),
        "Burr": D(
            "Koda",
            "hamster",
            "Salt and pepper hedgehog",
            "8F6F57 FFE8C5 472D38 6C4A2F F0D2A7 694940",
            (0.08, 0.54, 0.965, 0.876, 0.199),
            (0.92, 0, 0, 0),
            (0.721, (0.054, 0.049, 0.043, 0.027), 0),
            silhouette="hedgehog",
        ),
        "Posy": D(
            "Koda",
            "hamster",
            "Apricot hedgehog",
            "ED9663 FFF0CD A54440 7F4538 FFCBAA A16152",
            (0.10, 0.515, 1.02, 0.846, 0.186),
            (0.963, 0, 0, 0),
            (0.684, (0.061, 0.051, 0.044, 0.032), 0),
            silhouette="apricotHedgehog",
        ),
    }


# x,z centre, half-width, half-height, rotation, sweep and tilt in the
# head frame. The large chinchilla ear is a curved dish with a rolled rim.
EARS = {
    "capybara": (0.453, 0.45, 0.142, 0.161, 0.43, -0.132, 0.018),
    "chestnutCapybara": (0.459, 0.459, 0.142, 0.163, 0.47, -0.141, 0.024),
    "chinchilla": (0.548, 0.526, 0.347, 0.392, 0.613, -0.016, -0.006),
    "violetChinchilla": (0.556, 0.503, 0.351, 0.371, 0.708, -0.023, 0.003),
    "hedgehog": (0.414, 0.146, 0.107, 0.117, 0.463, 0.237, 0.021),
    "apricotHedgehog": (0.436, 0.141, 0.117, 0.125, 0.521, 0.249, 0.019),
}


def ear(a, y, z, style):
    if style not in CHINS:
        return bowl(a, y, z, EARS[style], False)
    ex, ez, span, height, phi, sweep, tilt = EARS[style]
    u = ((a - ex) * np.cos(phi) - (z - ez) * np.sin(phi)) / span
    w = ((a - ex) * np.sin(phi) + (z - ez) * np.cos(phi)) / height
    u /= 1 + 0.129 * w
    r = np.sqrt(u * u + w * w)
    b = y + sweep + 0.136 * u + tilt * w
    # The rim curls toward the viewer. A shallow asymmetric secondary
    # fold meets the helix near the bottom of each ear.
    b -= 0.137 * (1 - np.clip(r, 0, 1) ** 2)
    b += 0.049 * np.exp(-(((r - 0.843) / 0.117) ** 2))
    b += 0.033 * np.exp(-(((u + 0.271 + 0.27 * w) / 0.177) ** 2)) * smooth(0.314, -0.274, w)
    thick = 0.053 + 0.044 * smooth(0.576, 0.917, r)
    f = 0.112 * (np.sqrt(r**3.22 + (b / thick) ** 2) - 1)
    return f, r, b, w


def nostrils(a, z):
    # Long, very slightly tilted openings on the dark upper muzzle.
    q = a - 0.137
    return np.hypot(q, (z - 0.036 - 0.25 * q + 0.009 * np.cos(q * 20.0)) * 1.79)


def capy(x, y, z, style):
    a = abs(x)
    broad = style == "chestnutCapybara"
    # A high cranium with a shallow slope to an almost vertical nose.
    # Carry the full width of the jaw along both sides of the snout.
    drop = smooth(0.045, -0.886, y)
    wall = smooth(-0.586, -0.911, y)
    width = (0.626 if broad else 0.615) - 0.22 * drop + 0.062 * wall
    h = z + 0.019 + 0.047 * drop
    height = np.where(h >= 0, (0.538 if broad else 0.524) - 0.199 * drop, 0.482 - 0.092 * drop)
    front = abs((y + 0.246) / (0.863 if broad else 0.851))
    shape = (abs(x / width) ** 2.613 + front**5.39 + abs(h / height) ** 2.72) ** 0.37
    f = 0.402 * (shape - 1)
    # The short arched ridge over the eye and a low jowl blend smoothly
    # into the cheek. The latter receives the lens on a complete blink.
    ridge = ball(a - 0.318, y + 0.416, z - 0.112, (0.287, 0.308, 0.258))
    f = union(f, ridge, 0.168)
    jowl = ball(a - 0.393, y + 0.288, z + 0.092, (0.269, 0.368, 0.288))
    f = union(f, jowl, 0.133)
    # Keep a shallow, rounded plane under the diagonal lenses where
    # the narrow bridge joins the broad cheeks. Feather the edge into
    # the snout without altering the lower jaw.
    across = 0.845 * (a - 0.408) + 0.534 * (y + 0.739)
    depth = 0.534 * (a - 0.408) - 0.845 * (y + 0.739)
    r = np.hypot(across, z - 0.119)
    socket = depth + 0.935 * r * r
    blendZone = smooth(0.274, 0.149, r) * smooth(-0.271, -0.571, y) * smooth(0.171, 0.254, a)
    f = f + (socket - f) * blendZone
    ridge = nostrils(a, z)
    f += smooth(-0.908, -1.061, y) * (
        0.017 * smooth(0.083, 0.01, ridge) - 0.009 * np.exp(-(((ridge - 0.082) / 0.033) ** 2))
    )
    return f


def guard_hair(p, face=False):
    # Rearward pairs of short rough marks. Parameterise the mantle
    # around the body so they wrap naturally, including over the back.
    x, y, z = p.T
    rng = np.random.default_rng(1719 if face else 158)
    angle = np.arctan2(x, z - (0.004 if face else 0.812))
    arc = (0.506 if face else 0.625) * angle
    ink = np.zeros(len(p))
    size = 0.686 if face else 1.0
    for k in range(86 if face else 134):
        h = rng.uniform(-0.985, 0.985)
        c = rng.uniform(-0.626, 0.536) if face else rng.uniform(-0.827, 0.977)
        slant = h * 0.555 + rng.uniform(-0.196, 0.195)
        length = size * rng.uniform(0.037, 0.116)
        sign = rng.choice([-1, 1])
        width = size * rng.uniform(0.014, 0.031)
        for i in range(1 if k % 3 else 2):
            offset = y - c + i * 0.052
            u = offset / length
            v = abs(arc - h - slant * offset - 0.03 * offset * u - i * 0.057)
            stroke = smooth(1.3, 0.27, abs(u)) * smooth(
                1.11, 0.095, v / (width * np.clip(1 - 0.37 * u, 0.2, 1.45))
            )
            ink += sign * stroke
    return np.clip(ink, -1, 1)


def pelt(p, f):
    # A few short raised guard hairs break the silhouette only around
    # the cheeks and rear crown, leaving the ear rims and face rig clear.
    x, y, z = p.T
    a = abs(x)
    edge = smooth(-0.31, 0.153, y) * smooth(0.357, 0.185, z) + smooth(0.272, 0.392, z) * smooth(
        -0.518, -0.044, y
    )
    slope = smooth(0.295, 0.513, a)
    cheek = smooth(-0.71, -0.502, y) * smooth(0.17, -0.064, y) * smooth(0.076, -0.042, z) * slope
    edge = np.clip(edge + 0.91 * cheek, 0, 1) * smooth(-0.438, -0.273, z)
    raised = 0.001 + 0.0095 * np.maximum(0, guard_hair(p, True))
    return p + normals(p, f) * (edge * raised)[:, None]


def capy_coat(p, d):
    x, y, z = p.T
    a = abs(x)
    main, cream, dark, *_ = d.palette
    # Buff fur changes into a pale pad along the chin and side of the
    # muzzle. Leave the middle of the bridge a richer cinnamon.
    light = smooth(0.02, -0.329, z)
    front = smooth(-0.017, -0.663, y)
    shade = blend(main, cream, 0.49 * light + 0.13 * front)
    shade = blend(shade, dark, 0.134 * smooth(0.214, 0.47, z))
    orbit = np.hypot(0.718 * (y + 0.593), z - 0.118)
    shade = blend(shade, cream, 0.258 * front * smooth(0.264, 0.154, orbit))
    shade = blend(shade, dark, 0.348 * front * smooth(0.171, 0.083, orbit))
    # Soft peach ovals follow the turn of the whisker pads.
    blush = np.hypot((y + 0.594) * 0.63, z + 0.064 + 0.09 * (y + 0.574))
    oval = smooth(0.104, 0.046, blush) * smooth(0.398, 0.505, a)
    shade = blend(shade, rgb("F38368"), 0.641 * oval)
    wall = smooth(-0.756, -1.062, y)
    pad = smooth(-0.301, -0.087, z + 0.029 * np.cos(8 * a))
    nose_tint = rgb("98512F") if d.silhouette == "capybara" else rgb("743524")
    shade = blend(shade, nose_tint, wall * (0.433 + 0.567 * pad))
    shade = blend(shade, cream, 0.536 * wall * smooth(-0.142, -0.403, z - 0.027 * np.cos(11 * a)))
    shade = blend(shade, rgb("69321E"), 0.24 * wall * smooth(0.158, 0.038, abs(z - 0.034)))
    shade = blend(shade, rgb("351C25"), wall * smooth(0.082, 0.042, nostrils(a, z)))
    glints = np.hypot((a - 0.139), z - 0.083)
    shade = blend(shade, cream, 0.28 * wall * smooth(0.067, 0.018, glints))
    for u, v in ((0.209, -0.091), (0.287, -0.081), (0.261, -0.134)):
        shade = blend(shade, cream, 0.468 * smooth(0.032, 0.013, np.hypot(a - u, z - v)) * front)
    stroke = guard_hair(p, True)
    clear = (1 - wall) * smooth(0.19, 0.42, orbit) * (1 - oval)
    shade = blend(shade, cream, 0.198 * clear * np.maximum(stroke - 0.19, 0))
    shade = blend(shade, dark, 0.16 * clear * np.maximum(-stroke - 0.22, 0))
    return shade


def profile(x, y, z, style):
    a = abs(x)
    if style in CAPYS:
        head = capy(x, y, z, style)
    elif style in CHINS:
        # Deep brow, rounded cheeks and just enough taper before the pad.
        wide = style == "chinchilla"
        head = ball(x, y + 0.018, z + 0.032, (0.654 if wide else 0.636, 0.606, 0.525))
        cheek = ball(a - 0.392, y + 0.247, z + 0.197, (0.277, 0.34, 0.234))
        head = union(head, cheek, 0.184)
        pad = ball(a - 0.101, y + 0.612, z + 0.232, (0.205, 0.181 if wide else 0.165, 0.162))
        head = union(head, pad, 0.087)
    else:
        # A tapered facial wedge grows continuously from the brow. Preserve
        # space for the live jaw below the projecting nose.
        along = smooth(0.035, -0.856, y)
        width = (0.531 if style == "hedgehog" else 0.549) - 0.379 * along
        zc = z + 0.056 + 0.155 * along
        height = 0.451 - 0.301 * along
        head = 0.343 * (
            (abs(x / width) ** 2.3 + abs((y + 0.124) / 0.767) ** 2.9 + abs(zc / height) ** 2.11) ** 0.46
            - 1
        )
        head = union(head, ball(a - 0.244, y + 0.363, z + 0.13, (0.201, 0.215, 0.205)), 0.116)
    return union(head, ear(a, y, z, style)[0], 0.045)


def strand(center, radius, depth, sides=10, down=None):
    """Transport a rounded cross section through each curve. Close both ends."""
    n, k, _ = center.shape
    direction = np.gradient(center, axis=1)
    direction /= np.linalg.norm(direction, axis=2, keepdims=True)
    guide = np.array([0.0, 0.0, 1.0]) if down is None else down[:, None, :]
    tangent = np.cross(direction, guide)
    tangent /= np.linalg.norm(tangent, axis=2, keepdims=True)
    up = np.cross(direction, tangent)
    theta = np.arange(sides) * 2 * np.pi / sides
    off = (
        np.cos(theta)[:, None] * (tangent * radius[..., None])[:, :, None, :]
        + np.sin(theta)[:, None] * (up * depth[..., None])[:, :, None, :]
    )
    rings = center[:, :, None, :] + off
    p = np.concatenate([center[:, :1], rings[:, 1:-1].reshape(n, -1, 3), center[:, -1:]], axis=1)
    total = (k - 2) * sides + 2
    old = np.arange(total - 2).reshape(k - 2, sides) + 1
    old = np.vstack((np.zeros(sides, int), old, np.full(sides, total - 1)))
    new = np.roll(old, -1, axis=1)
    tri = np.vstack(
        (
            np.stack([old[1:-1], new[1:-1], new[2:]], axis=-1).reshape(-1, 3),
            np.stack([old[:-2], new[1:-1], old[1:-1]], axis=-1).reshape(-1, 3),
        )
    )
    faces = tri[None, :, :] + np.arange(n)[:, None, None] * total
    return p.reshape(-1, 3), faces.reshape(-1, 3)


def whiskers():
    # The long tactile hairs arch out above the dynamic jaw cut. Three
    # fans per cheek catch a different glint at either side of the snout.
    t = np.linspace(0, 1, 16)[None, :]
    sign = np.repeat([-1.0, 1.0], 3)[:, None]
    j = np.tile([-1.0, 0.0, 1.0], 2)[:, None]
    x = sign * (0.183 + (0.681 - 0.074 * abs(j)) * t)
    y = -0.647 - 0.093 * np.sin(1.24 * np.pi * t) + 0.118 * t * t + 0.021 * j * t
    z = -0.195 + 0.029 * j + 0.091 * np.sin(np.pi * t) + (0.162 * j - 0.021) * t
    p = np.stack([x, y, z], axis=-1)
    r = 0.0098 - 0.0074 * t
    return strand(p, r, r, 6)


def crown(field, d):
    style = d.silhouette
    p, f = closed(field, (-1.024, -1.171, -0.66), (1.024, 0.805, 1.03), step=0.0214)
    if style in CAPYS:
        return pelt(p, f), f
    extra, tri = whiskers() if style in CHINS else hood(p, f, d)
    return np.vstack([p, extra]), np.vstack([f, tri + len(p)])


def ear_weight(p, d):
    x, y, z = p.T
    style = d.silhouette
    _, r, b, _ = ear(abs(x), y, z, style)
    if style in CHINS:
        return smooth(0.186, 0.565, z) * smooth(1.44, 0.963, r) * smooth(0.178, 0.077, abs(b))
    root = smooth(0.224, 0.352, z) * 0.96 if style in CAPYS else smooth(0.044, 0.201, z) * 0.71
    weight = root * smooth(1.44, 0.748, r) * smooth(0.231, 0.082, abs(b))
    if style in HOGS:
        weight[r >= 1.412] = 0
        weight[-HEAD_COUNT * BUNDLE :] = 0
    return weight


def eyes(vertices, centre, new, old, d):
    style = d.silhouette
    sx, sz, wide, up = (
        (1.045, 0.931, 0.408, 0.139)
        if style in CAPYS
        else ((0.946, 1.008, 0.358, 0.048) if style in CHINS else (0.726, 0.777, 0.281, -0.011))
    )
    x, _y, z = (vertices.astype(float) - centre).T.copy()
    u = sx * (x - np.sign(x) * 0.297) + np.sign(x) * wide
    w = sz * (z + 0.015) - 0.015 + up
    if style in CAPYS:
        # Their upper eyes face both outward and forward. Fit each vertex
        # along that diagonal, keeping the original animated lens relief.
        across = sx * (abs(x) - 0.297)
        forward = 0.845
        side = np.sqrt(1 - forward**2)
        u = 0.408 + forward * across
        w = w + 0.007 * (1 - (across / 0.136) ** 2) - 0.133 * across
        v = -0.739 + side * across
        if np.ptp(z) < 0.076:
            # Give just the curved eyelid a darker, rounder arc when the
            # upper lid closes. Keep lens, orbital rim and spiral separate.
            w = 0.117 + 0.81 * (z + 0.004) + 0.022 * (1 - (across / 0.123) ** 2) - 0.094 * across
        low, high = np.full_like(x, -0.279), np.full_like(x, 0.381)
        for _ in range(21):
            t = (low + high) * 0.5
            outer = new(u + side * t, v - forward * t, w) > 0
            high = np.where(outer, t, high)
            low = np.where(outer, low, t)
        relief = surface_y(x, z, old) - _y
        extra = 0.343 * np.maximum(0, relief)
        vertices[:, 0] = np.sign(x) * (u + side * (low + extra)) + centre[0]
        vertices[:, 1] = (
            v
            - forward * (low + extra)
            - 0.542 * np.maximum(0, relief)
            - np.minimum(0, relief)
            + centre[1]
        )
        vertices[:, 2] = w + centre[2]
        return
    vertices[:, 0] = u + centre[0]
    vertices[:, 2] = w + centre[2]
    vertices[:, 1] += surface_y(u, w, new) - surface_y(x, z, old)


def nose(v, indices, d, paint):
    x, y, z = v["co"].astype(float).T
    style = d.silhouette
    if style in CAPYS:
        # Keep the internal bridge used by the animated mouth.
        p = np.column_stack((1.19 * x, -1.51 + 0.354 * (y + 1.46), 1.328 + 0.614 * (z - 1.32)))
        color = np.broadcast_to(d.palette[2], p.shape)
    elif style in CHINS:
        reach = 1.439 if style == "chinchilla" else 1.421
        p = np.column_stack((0.692 * x, -reach + 0.473 * (y + 1.46), 1.32 + 0.594 * (z - 1.32)))
        color = blend(rgb("61384A"), rgb("CE837D"), smooth(1.29, 1.372, p[:, 2]))
    else:
        p = np.column_stack((0.814 * x, -1.537 + 0.886 * (y + 1.46), 1.323 + 0.947 * (z - 1.32)))
        color = blend(rgb("281C2C"), rgb("643746"), smooth(1.31, 1.39, p[:, 2]))
    v["co"] = p
    v["n"] = normals(p, indices)
    paint(v, color)


def grain(x, y, z):
    # Long, broken strokes run over the flanks in the direction of growth.
    u = y + 0.375 * z + 0.053 * np.sin(11 * z + 8 * x)
    v = z - 0.388 * y + 0.025 * np.sin(9 * y + 12 * x)
    return (
        0.57 * np.cos(68 * v + 7 * u) * np.sin(12 * u + 9 * x)
        + 0.29 * np.cos(83 * v + 21 * u)
        + 0.14 * np.sin(105 * v - 14 * u)
    )


def ear_color(shade, p, d):
    x, y, z = p.T
    style = d.silhouette
    a = abs(x)
    _, cream, dark, *_ = d.palette
    _, r, b, w = ear(a, y, z, style)
    if style in CHINS:
        edge = smooth(0.138, 0.362, z)
        rose = blend(rgb("AA6474"), rgb("F9BCA9"), smooth(-0.689, 0.69, w))
        ridge = np.exp(-(((r - 0.835) / 0.066) ** 2))
        rose = blend(rose, rgb("FFE2C4"), 0.49 * ridge)
        shade = blend(shade, dark, 0.234 * edge * smooth(0.187, 0.034, abs(b)))
        rim = blend(dark, cream, 0.303 * smooth(0.831, 1.0, r))
        shell = blend(rim, rose, smooth(0.931, 0.804, r) * smooth(0.014, -0.022, b))
        return blend(shade, shell, edge * smooth(1.12, 0.971, r) * smooth(0.121, 0.088, abs(b)))
    edge = smooth(0.277, 0.389, z) if style in CAPYS else smooth(0.051, 0.139, z)
    mask = edge * smooth(1.16, 0.93, r) * smooth(0.201, 0.137, abs(b))
    rim = blend(dark, cream, 0.31 * smooth(0.81, 1.0, r))
    if style in CAPYS:
        rim = blend(dark, cream, 0.138 + 0.214 * smooth(0.72, 1.0, r))
        leaf = blend(rgb("E28969"), rgb("FFCFAB"), smooth(-0.311, 0.727, w))
        return blend(shade, blend(rim, leaf, smooth(0.791, 0.54, r) * smooth(0.031, -0.042, b)), mask)
    leaf = rgb("F6A58F")
    return blend(shade, blend(rim, leaf, smooth(0.818, 0.554, r) * smooth(0.039, -0.065, b)), mask)


def face(p, d):
    x, y, z = p.T
    a = abs(x)
    main, cream, dark, *_ = d.palette
    style = d.silhouette
    if style in CAPYS:
        shade = capy_coat(p, d)
    elif style in CHINS:
        front = smooth(-0.041, -0.425, y)
        shade = blend(main, dark, 0.434 * smooth(-0.06, 0.534, z))
        saddle = smooth(-0.027, -0.24, z + 0.061 * np.cos(8 * a)) * smooth(0.111, -0.218, y)
        orbit = np.hypot((a - 0.364) * 1.07, z - 0.03)
        shade = blend(shade, cream, np.maximum(saddle, front * smooth(0.271, 0.151, orbit)))
        shade = blend(shade, dark, 0.837 * smooth(0.158, 0.115, orbit) * front)
        shade = blend(
            shade, rgb("E89599"), 0.388 * spot(a, y, z, (0.466, -0.53, -0.169), (0.117, 0.213, 0.078))
        )
        if style == "violetChinchilla":
            blaze = smooth(0.106, 0.016, a - 0.085 * np.sin(7.31 * z) * smooth(0.14, 0.318, z))
            shade = blend(shade, cream, 0.886 * front * blaze * smooth(-0.032, 0.113, z))
        shade *= 1 + 0.012 * grain(a, y, z)[:, None]
        for u, v in ((0.17, -0.213), (0.217, -0.252), (0.147, -0.272)):
            shade = blend(shade, dark, 0.526 * front * smooth(0.025, 0.007, np.hypot(a - u, z - v)))
    else:
        shade = hedgehog_face(p, d)
    shade = ear_color(shade, p, d)
    if style in CHINS:
        n = 6 * (6 * 14 + 2)
        shade[-n:] = blend(dark, cream, 0.26 * smooth(0.17, 0.888, a[-n:]))
    elif style in HOGS:
        shade[-HEAD_COUNT * BUNDLE :] = tips(HEAD_COUNT, d)
    return shade


def body(p, d):
    x, y, z = p.T.copy()
    main, cream, dark, *_ = d.palette
    style = d.silhouette
    a = abs(x)
    neck = smooth(1.012, 1.648, z) * smooth(0.012, -0.342, y)
    p[:, 0] *= 1 - 0.338 * neck
    p[:, 1] += (-0.71 - y) * 0.66 * neck
    p[:, 2] -= 0.184 * neck
    h = smooth(0.176, 0.611, z)
    rear = smooth(-0.341, 0.476, y)
    chest = smooth(-0.374, -0.768, y) * smooth(0.485, 0.231, a)
    under = smooth(0.72, 0.401, z) * smooth(0.553, 0.24, a)
    if style in CAPYS:
        p[:, 0] *= 1 + (0.067 + 0.046 * rear) * h
        p[:, 1] += (0.035 * y + 0.022 * rear) * h
        p[:, 2] -= 0.068 * h * smooth(0.731, 1.416, z)
        p[:, 2] += 0.119 * h * smooth(0.378, 0.038, a) * smooth(0.879, 0.481, z)
        shade = blend(main, cream, 0.527 * np.maximum(chest, under))
        shade = blend(shade, dark, 0.787 * smooth(0.539, 0.197, z))
        shade = blend(shade, rgb("462829"), 0.756 * smooth(0.356, 0.115, z))
        shade = blend(shade, dark, 0.305 * smooth(0.869, 1.359, z))
        hair = guard_hair(p)
        shade = blend(shade, cream, 0.31 * h * np.maximum(0, hair - 0.172))
        shade = blend(shade, dark, 0.241 * h * np.maximum(0, -hair - 0.156))
        p[:, 0] *= 1 + 0.007 * h * hair
        p[:, 2] += 0.005 * h * hair * smooth(0.661, 1.246, z)
        return shade
    if style in CHINS:
        p[:, 0] *= 1 + (0.091 + 0.202 * rear) * h
        p[:, 2] += 0.17 * rear * h * smooth(0.468, 1.299, z)
        p[:, 1] -= 0.055 * y * h
        shade = blend(main, dark, 0.508 * smooth(0.662, 1.392, z))
        bib = np.maximum(chest, smooth(0.718, 0.412, z + 0.116 * y))
        shade = blend(shade, cream, 0.922 * np.maximum(bib, smooth(0.392, 0.149, z)))
        shade *= 1 + 0.032 * grain(x, y, z)[:, None]
        return shade
    return hedgehog_body(p, d, x, y, z, a, h, rear, neck)


def tail(t, d):
    main, cream, dark, *_ = d.palette
    shade = blend(main, dark, 0.755 * smooth(0.143, 0.74, t))
    return blend(shade, cream, smooth(0.749, 0.991, t))


def digits(mesh, d, side, front):
    """Splay the toe rays in the ankle plane. Each paw uses its own bone."""
    style = d.silhouette
    foot = (19 if side > 0 else 22) if front else (26 if side > 0 else 30)
    if style in CAPYS:
        n = 4 if front else 3
        length = 0.389 if front else 0.42
        radius = 0.063 if front else 0.076
        spread = 0.433 if front else 0.508
        tint, tip = "654033", "321D23"
    elif style in CHINS:
        n = 4
        length = 0.301 if front else 0.397
        radius = 0.053 if front else 0.061
        spread = 0.449
        tint, tip = "FFE9DA", "DEA29A"
    else:
        n = 5
        length = 0.308 if front else 0.339
        radius = 0.043
        spread = 0.611
        tint, tip = "F9C295", "A66553"
    yaw = 0.233 if front else 0.592
    x0 = 0.306 * side
    y0 = -0.527 if front else 0.496
    t = np.linspace(0, 1, 13)[None, :]
    ray = np.linspace(-1, 1, n)[:, None]
    theta = side * (yaw + ray * spread)
    reach = t * length * (1 - 0.158 * abs(ray) ** 1.8)
    x = x0 + 0.044 * ray * side + reach * np.sin(theta)
    y = y0 - reach * np.cos(theta)
    z = 0.134 - 0.065 * t + 0.011 * np.sin(t * np.pi) + 0.0 * ray
    w = (
        radius
        * (1 - 0.16 * t + 0.35 * np.sin(np.pi * t) + 0.094 * np.cos(4 * np.pi * t))
        * np.sin(np.pi * t) ** 0.439
    )
    h = (0.072 - 0.036 * t) * np.sin(np.pi * t) ** 0.596
    if style in CHINS:
        w = radius * np.sin(t * np.pi) ** 0.297 * (1 + 0.081 * np.cos(4.5 * np.pi * t))
        h = (0.059 - 0.017 * t) * np.sin(np.pi * t) ** 0.352
    if style in HOGS:
        w = radius * np.sin(t * np.pi) ** 0.366 * (1 + 0.107 * np.cos(4 * np.pi * t))
    parts = []
    for is_web in [False, True] if style in CAPYS else [False]:
        if is_web:
            u = t * 0.8
            along = 0.306 * u
            xx = x0 + along * np.sin(side * yaw)
            yy = y0 - along * np.cos(side * yaw)
            line = np.stack([xx, yy, 0.132 - 0.073 * u], axis=-1)
            ww = (0.156 + 0.132 * u) * np.sin(t * np.pi) ** 0.465
            hh = 0.032 * np.sin(t * np.pi) ** 0.58
            color = rgb("58332B")
        else:
            line = np.stack([x, y, z], axis=-1)
            ww, hh = w, h
            color = blend(rgb(tint), rgb(tip), smooth(0.661, 0.954, t[0]))
        p, f = strand(line, ww, hh, sides=10)
        if is_web:
            color = np.broadcast_to(color, p.shape)
        else:
            path_colors = np.vstack([color[0], np.repeat(color[1:-1], 10, axis=0), color[-1]])
            color = np.tile(path_colors, (n, 1))
        v = mesh(p, f, foot, foot, np.zeros(len(p)), color)
        parts.append((v, f))
    return parts


def details(v, indices, d, mesh):
    pieces = [v]
    faces = [indices]
    offset = len(v)
    extras = []
    for side in (-1, 1):
        for front in (True, False):
            extras.extend(digits(mesh, d, side, front))
    if d.silhouette in HOGS:
        extras.append(mantle(v, mesh, d))
    for pts, f in extras:
        pieces.append(pts)
        faces.append(f + offset)
        offset += len(pts)
    return np.concatenate(pieces), np.vstack(faces)


def carriage(tracks, d, rows):
    # Keep the sole and step clock. Move the standing skeleton above them,
    # dissolving the adjustment smoothly at the keys for rolling and rest.
    style = d.silhouette
    if style in CAPYS:
        hip, chest, head, reach, lead, wide = 0.016, 0.021, 0.103, 0.068, 0.124, 0.036
    elif style in CHINS:
        hip, chest, head, reach, lead, wide = -0.008, 0.063, 0.11, -0.029, 0.087, 0.012
    else:
        hip, chest, head, reach, lead, wide = 0.098, 0.123, 0.452, -0.014, 0.115, 0.014
    upright = smooth(0.59, 0.816, np.minimum(tracks[:, 2], tracks[:, 5])) * smooth(
        0.813, 1.274, tracks[:, 8]
    )
    upright *= smooth(42.0, 9.0, abs((tracks[:, 137] + 180.0) % 360.0 - 180.0))
    tracks[:, 1] += upright * reach
    tracks[:, 4] -= upright * reach
    tracks[:, 7] -= upright * lead
    tracks[:, 2] -= upright * hip
    tracks[:, 5] -= upright * chest
    tracks[:, 8] -= upright * head
    legs = tracks[:, 70:130].reshape(-1, 4, 15)
    for i in range(4):
        sign = -1 if i % 2 else 1
        shift = -1 if i < 2 else 1
        for k, factor in ((0, 0), (6, 0.515 if i < 2 else 0.546), (9, 0.215), (12, 1.0)):
            if k == 9 and i < 2:
                continue
            legs[:, i, k] += sign * upright * wide
            legs[:, i, k + 1] += shift * upright * reach
            legs[:, i, k + 2] -= upright * (chest if i < 2 else hip) * factor

    if style in CAPYS:
        tracks[:, 12] += upright * 3.27
    actions = take_groups(tracks, rows)
    perched(tracks, actions, d)
    ground(actions, d)
    if style in CAPYS:
        # Carry the longer muzzle just above the floor through each low
        # nod. Only the head moves, so the paws still grasp and land on cue.
        for key, start, peak, end, rest, height in (
            ("eat", 0.012, 0.098, 0.696, 0.795, 0.056),
            ("trip", 0.342, 0.434, 0.516, 0.598, 0.056),
            ("huddle", 0.271, 0.347, 0.425, 0.484, 0.049),
            ("copter", 0.59, 0.674, 0.759, 0.859, 0.048),
        ):
            clip = actions[key]
            t = np.linspace(0.0, 1.0, len(clip))
            clip[:, 8] += height * smooth(start, peak, t) * smooth(rest, end, t)


# At desktop size a regular lattice reads like rows of scales. Grow fine
# overlapping, banded locks from the actual skin over a soft undercoat.
HEAD_COUNT = 276
BACK_COUNT = 654
KNOTS = 6
SIDES = 6
BUNDLE = KNOTS * SIDES + 2


def hedgehog_body(p, d, x, y, z, a, h, rear, neck):
    main, cream, dark, *_ = d.palette
    # A sloping neck and rounded hip above the short planted limbs.
    ridge = smooth(0.571, 1.386, z)
    p[:, 2] += ridge * (0.087 + 0.124 * rear) * (1 - neck)
    p[:, 2] += 0.106 * h * smooth(0.432, 0.052, a) * smooth(0.96, 0.517, z)
    p[:, 1] -= 0.046 * h * y
    p[:, 0] *= 1 + h * (0.093 * rear - 0.109 * (1 - rear))
    hood = smooth(0.64, 0.791, z + 0.126 * y) * smooth(-0.793, -0.51, y)
    shade = blend(cream, blend(main, dark, 0.26), hood)
    shade = blend(shade, rgb("EDAA92"), 0.641 * smooth(0.303, 0.109, z))
    return shade * (1 + 0.024 * grain(x, y, z)[:, None])


def hedgehog_face(p, d):
    x, y, z = p.T
    a = abs(x)
    main, cream, dark, *_ = d.palette
    edge = z - 0.279 + 0.29 * (a / 0.587) ** 2 + 0.042 * np.cos(12 * a)
    muzzle = smooth(0.048, -0.055, edge) * smooth(0.17, -0.221, y)
    shade = blend(blend(main, dark, 0.32), cream, muzzle)
    orbit = np.hypot((a - 0.28) * 0.91, z + 0.028)
    mask = 0.47 * smooth(0.224, 0.114, orbit) * smooth(-0.151, -0.407, y)
    shade = blend(shade, dark, mask)
    shade = blend(
        shade, rgb("FF9A7E"), 0.43 * spot(a, y, z, (0.39, -0.469, -0.151), (0.095, 0.183, 0.066))
    )
    shade = blend(shade, dark, 0.386 * smooth(-0.677, -0.86, y))
    return shade * (1 + 0.013 * grain(x, y, z)[:, None])


def scatter(points, count):
    """Fill the available patches without rows. Jitter a little at each root."""
    rng = np.random.default_rng(707)
    bias = rng.uniform(0.617, 1.417, len(points))
    distance = np.full(len(points), 100.0)
    ids = np.empty(count, int)
    for i in range(count):
        j = np.argmax(bias * distance)
        ids[i] = j
        delta = points - points[j]
        distance = np.minimum(distance, np.einsum("ij,ij->i", delta, delta))
    assert np.unique(ids).size == count
    return ids


def locks(roots, n, d, face):
    count = len(roots)
    variation = np.random.default_rng(31 if face else 47)
    # Follow the rounded shell backward. Near the flanks, the blades settle
    # over one another toward the feet, clear of the exposed face and ears.
    tangent = np.zeros_like(roots)
    tangent[:, 1] = 1.0
    tangent[:, 2] = -0.313 - 1.72 * smooth(0.251, 0.978, n[:, 1])
    tangent += variation.uniform(-0.164, 0.164, tangent.shape)
    tangent -= n * np.sum(n * tangent, axis=1, keepdims=True)
    tangent /= np.linalg.norm(tangent, axis=1)[:, None]
    lower = smooth(0.358, -0.131, n[:, 2])
    rim = lower * smooth(0.051, 0.759, n[:, 1]) if face else smooth(1.197, 0.823, roots[:, 2])
    scale = 0.824 if face else 1.0
    width = scale * variation.uniform(0.049, 0.076, count) * (1 - 0.189 * rim)
    length = scale * variation.uniform(0.244, 0.383, count) * (1 - 0.387 * rim)
    lift = scale * variation.uniform(0.089, 0.171, count) * (1 - 0.366 * rim)
    if d.silhouette == "apricotHedgehog":
        lift *= 0.918
    t = np.arange(KNOTS + 2)[None, :] / (KNOTS + 1)
    # The anchor lies at a ring centre, inside the closed lock. Retain
    # this point's original joint weights on every vertex of the lock.
    root = 2 / (KNOTS + 1)
    u = (t - root) / (1 - root)
    sweep = length[:, None] * u
    loft = lift[:, None] * u * (1.416 - 0.416 * u)
    centres = (
        roots[:, None, :] + sweep[:, :, None] * tangent[:, None, :] + loft[:, :, None] * n[:, None, :]
    )
    radius = width[:, None] * np.sin(np.pi * t) ** 0.537 * (1.441 - 1.184 * t)
    return strand(centres, radius, 0.56 * radius, SIDES, n)


def tips(count, d):
    main, cream, dark, *_ = d.palette
    rng = np.random.default_rng(43)
    core = blend(main, dark, rng.uniform(0.006, 0.624, count))
    contrast = blend(main, cream, rng.uniform(0.321, 0.957, count))
    stations = np.r_[0, np.repeat(np.arange(1, KNOTS + 1) / (KNOTS + 1), SIDES), 1]
    u = stations + rng.uniform(-0.066, 0.062, count)[:, None]
    dye = blend(core[:, None, :], dark, 0.586 * smooth(0.498, 0.673, u))
    dye = blend(dye, contrast[:, None, :], smooth(0.681, 0.897, u))
    return dye.reshape(-1, 3)


def hood(p, f, d):
    x, y, z = p.T
    a = abs(x)
    _, r, b, _ = ear(a, y, z, d.silhouette)
    n = normals(p, f)
    head = (r > 1.412) | (abs(b) > 0.25)
    head &= (z > -0.276) & (y > -0.23)
    head |= (z > 0.295) & (y > -0.43) & (a < 0.285)
    head &= n[:, 1] > -0.748
    candidates = np.flatnonzero(head)
    ids = candidates[scatter(p[candidates], HEAD_COUNT)]
    return locks(p[ids], n[ids], d, True)


def mantle(v, mesh, d):
    p = v["co"].astype(float)
    _, y, z = p.T
    n = v["n"].astype(float)
    floor = 0.641 + 0.314 * smooth(0.437, 0.947, y) + 0.269 * smooth(-0.224, -0.671, y)
    coat = (z > floor) & (y > -0.525) & (v["bone"][:, 0] < 4) & (n[:, 2] > -0.473)
    candidates = np.flatnonzero(coat)
    ids = candidates[scatter(p[candidates], BACK_COUNT)]
    points, f = locks(p[ids], n[ids], d, False)
    caps = mesh(points, f, 1, 1, np.zeros(len(points)), tips(BACK_COUNT, d))
    for field in ("bone", "w"):
        caps[field] = np.repeat(v[field][ids], BUNDLE, axis=0)
    return caps, f


# Soft tapered locks start on existing tail sweep rings. Every root is
# rigidly pinned to its ring's index blend so the tip can reverse direction.
TAIL_COUNT = 252


def plume(v, f, d, mesh):
    if d.silhouette not in CHINS:
        return v, f
    p = v["co"].astype(float)
    bands = p[1:-1].reshape(-1, 24, 3)
    middle = bands.mean(axis=1)
    axial = np.gradient(middle, axis=0)
    axial /= np.linalg.norm(axial, axis=1)[:, None]
    rng = np.random.default_rng(643)
    idx = np.arange(TAIL_COUNT)
    ring = (
        7 + np.floor((len(middle) - 11) * (idx + rng.uniform(0.0, 0.86, len(idx))) / TAIL_COUNT)
    ).astype(int)
    sector = np.floor(((idx * 0.618034 + rng.uniform(-0.039, 0.039, len(idx))) % 1) * 24).astype(int)
    ids = 1 + ring * 24 + sector
    root = p[ids]
    t = ring / len(middle)
    n = root - middle[ring]
    n /= np.linalg.norm(n, axis=1)[:, None]
    spread = 0.5 + 0.5 * smooth(0.08, 0.47, t)
    axis = axial[ring]
    w = np.cross(n, axis)
    guide = axis + rng.uniform(-0.22, 0.22, TAIL_COUNT)[:, None] * w
    length = rng.uniform(0.225, 0.333, TAIL_COUNT) * spread
    lift = rng.uniform(0.036, 0.094, TAIL_COUNT) * spread - 0.03 * smooth(0.71, 0.91, t)
    width = rng.uniform(0.046, 0.079, TAIL_COUNT) * spread
    u = (np.arange(KNOTS + 2)[None, :] - 2) / (KNOTS - 1)
    rise = lift[:, None] * u * (1.519 - 0.692 * u)
    centres = (
        root[:, None, :]
        + rise[:, :, None] * n[:, None, :]
        + (length[:, None] * u)[:, :, None] * guide[:, None, :]
    )
    row = np.arange(KNOTS + 2)[None, :] / (KNOTS + 1)
    radii = width[:, None] * np.sin(row * np.pi) ** 0.503 * (1.268 - 0.672 * row)
    points, tri = strand(centres, radii, radii * 0.546, SIDES, n)
    main, cream, *_ = d.palette
    base = tail(t, d)
    hue = blend(base, main, 0.26 * rng.random(len(t)))
    level = (np.r_[0, np.repeat(np.arange(1, KNOTS + 1), SIDES), KNOTS + 1] / (KNOTS + 1))[None, :]
    amount = smooth(0.21, 0.947, level) * rng.uniform(0.05, 0.146, len(t))[:, None]
    dye = blend(hue[:, None, :], cream, amount).reshape(-1, 3)
    caps = mesh(points, tri, 1, 1, np.zeros(len(points)), dye)
    for field in ("bone", "w"):
        caps[field] = np.repeat(v[field][ids], BUNDLE, axis=0)
    return np.concatenate([v, caps]), np.vstack([f, tri + len(v)])


def perched(tracks, actions, d):
    """Settle the two short profiles on all four feet.

    The squirrel family's two-foot sit still suits the chinchillas. The
    others keep their ground plane and shoulder height as the hip settles.
    Preserve the keyed facial, whisker, jaw and ear movements.
    """
    if d.silhouette in CHINS:
        return
    capy = d.silhouette in CAPYS
    # Offset the vertical compensation already applied by GroveMotion to
    # the low walking posture. The seated and standing rigs share all toes.
    pose = tracks[0].copy()
    low = 0.147 if capy else 0.174
    hip = 0.85 * low + (0.123 if capy else 0.058)
    chest = low + (0.007 if capy else -0.015)
    pose[2] -= hip
    pose[5] -= chest
    pose[8] -= low * 1.29 - (0.04 if capy else 0.076)
    pose[7] += 0.057
    for i, limb in enumerate(pose[70:130].reshape(4, 15)):
        limb[14] -= chest if i < 2 else hip
        limb[8] -= 0.515 * chest if i < 2 else 0.546 * hip
        if i >= 2:
            limb[11] -= 0.215 * hip
    rest = actions["sit"][0].copy()
    delta = pose - rest
    for key in (
        "sit",
        "loading",
        "lower",
        "rise",
        "lie",
        "stretch",
        "groom",
        "yawn",
        "scratch",
        "tail",
        "knead",
        "groove",
        "yum",
    ):
        rows = actions[key]
        t = np.linspace(0, 1, len(rows))
        if key in ("sit", "loading", "yawn", "groove", "yum"):
            weight = np.ones_like(t)
        elif key == "lower":
            weight = smooth(0.06, 0.92, t)
        elif key == "rise":
            weight = smooth(0.83, 0.04, t)
        elif key == "lie":
            weight = smooth(0.282, 0.018, t)
        else:
            weight = smooth(0.312, 0.019, t) + smooth(0.726, 0.976, t)
        # Keep the original sit's expressive head turn and blink channels.
        rows[:, :9] += weight[:, None] * delta[:9]
        rows[:, 70:130] += weight[:, None] * delta[70:130]
        rows[:, 12] += weight * 3.9


def take_groups(tracks, rows):
    actions = {}
    for i in range(0, len(rows) - 79, 80):
        word = rows[i : i + 12].rstrip(b"\0").decode()
        count, first = struct.unpack_from("<2I", rows, i + 56)
        actions[word] = tracks[first : first + count]
    return actions


# Profiled floor contacts live in the original rig's offset channel.
# Each tuple is a clamped cubic B-spline in thousandths of one model unit.
# The lowest of each pair defines the shared curve for that species.
# Values were fitted to every vertex, then checked against all 59 actions.
# Keep the action names. No array order or display label controls behaviour.
# fmt: off
CONTACTS = {
    "capybara": {
        "spin": (8, 8, 13, 21, 17, 19, 19, 16, 17, 21, 14, 18, 143, 183, 21, 4, 4, 7, 4, 6, 64, 184, 49, 7, 9),
        "roll": (65, 108, 128, 124, 82, 11, 4, 4, 7, 6, 4, 4, 6, 4, 4, 7, 7, 4, 6, 29, 90, 114, 138, 150, 56),
        "curl": (10, 8, 5, 5, 5, 5, 7, 7, 5, 5, 12, 35, 58, 78, 93, 104, 112, 115, 115, 113, 111, 109, 106, 102, 96),
        "uncurl": (116, 117, 118, 119, 121, 117, 108, 96, 81, 57, 21, 10, 10, 10, 10, 9, 9, 9, 8, 8, 8, 8, 8, 8, 8),
        "belly": (18, 77, 30, 5, 3, 5, 5, 3, 3, 5, 3, 3, 5, 5, 3, 6, 45, 73, 11),
        "eat": (1, 3, 21, 38, 28, 9, 3, 1, 6, 25, 31, 20, 5, 1, 1, 3, 3, 1, 3),
        "trip": (5, 6, 14, 15, 16, 8, 4, 10, 46, 27, 4, 1, 1, 4, 28, 27, 5, 5, 6),
        "teeter": (5, 6, 15, 15, 14, 15, 15, 4, 1, 3, 3, 3, 3, 1, 1, 5, 17, 10, 4),
        "coin": (5, 5, 7, 11, 10, 9, 12, 26, 73, 102, 127, 173, 119, 71, 7, 15, 76, 67, 57, 170, 108, 5, 5, 6, 7),
        "copter": (8,),
        "timber": (5, 5, 7, 12, 10, 13, 9, 5, 5, 7, 10, 8, 10, 83, 185, 71, 4, 36, 76, 128, 165, 22, 4, 5, 7),
        "puff": (7, 11, 12, 14, 27, 42, 54, 66, 80, 93, 80, 25, 4, 6, 6, 6, 5, 5, 5, 5, 5, 5, 5, 5, 5),
        "tiny": (5, 5, 5, 5, 5, 6, 7, 9, 16, 12, 4, 5, 6, 6, 6, 5, 5, 5, 5),
        "rear": (3,),
        "duck": (3,),
        "huddle": (3,),
        "star": (3,),
    },
    "chinchilla": {
        "spin": (8, 9, 13, 18, 15, 16, 16, 14, 14, 19, 18, 21, 109, 103, 10, 4, 4, 7, 4, 6, 34, 67, 31, 8, 8),
        "roll": (46, 101, 153, 179, 155, 122, 150, 154, 46, 33, 16, 6, 4, 7, 4, 4, 40, 147, 151, 131, 156, 167, 162, 135, 39),
        "curl": (10, 8, 5, 5, 5, 5, 7, 7, 5, 5, 12, 36, 61, 83, 104, 121, 136, 147, 154, 158, 162, 164, 163, 163, 162),
        "uncurl": (159, 159, 157, 152, 143, 129, 110, 91, 74, 53, 21, 10, 10, 9, 9, 9, 9, 9, 8, 8, 8, 8, 8, 8, 8),
        "belly": (7, 90, 103, 10, 3, 3, 6, 5, 3, 3, 5, 5, 3, 5, 5, 3, 3, 5, 6, 3, 3, 28, 111, 57, 5),
        "eat": (3, 1, 6, 23, 20, 7, 3, 1, 3, 1, 5, 10, 5, 1, 1, 3, 3, 1, 1),
        "trip": (5, 5, 8, 12, 10, 13, 10, 6, 5, 6, 26, 31, 5, 29, 94, 48, 6, 7, 8, 28, 20, 5, 5, 5, 5),
        "teeter": (5, 6, 11, 12, 13, 11, 23, 26, 31, 24, 7, 9, 22, 59, 34, 5, 17, 11, 4),
        "coin": (10, 37, 23, 6, 9, 9, 10, 12, 25, 33, 106, 187, 130, 111, 126, 119, 103, 99, 119, 179, 89, 5, 5, 6, 6),
        "copter": (18, 37, 13, 3, 1, 1, 3, 3, 3, 4, 5, 8, 18, 15, 33, 44, 12, 4, 6),
        "timber": (10, 37, 23, 7, 9, 11, 8, 5, 5, 6, 9, 7, 6, 68, 180, 124, 115, 124, 111, 170, 146, 12, 5, 6, 7),
        "puff": (7, 11, 12, 18, 32, 44, 54, 64, 75, 84, 78, 33, 4, 6, 6, 6, 5, 5, 5, 5, 5, 5, 5, 5, 5),
        "tiny": (5, 5, 5, 5, 5, 6, 7, 9, 16, 12, 4, 5, 6, 6, 6, 5, 5, 5, 5),
        "rear": (3,),
        "duck": (3,),
        "huddle": (3,),
        "star": (3,),
    },
    "hedgehog": {
        "spin": (8, 9, 13, 18, 15, 17, 16, 14, 14, 16, 15, 10, 41, 183, 335, 252, 289, 256, 259, 300, 296, 72, 7, 8, 12),
        "roll": (26, 77, 131, 97, 27, 22, 76, 135, 86, 45, 22, 8, 38, 159, 168, 112, 113, 159, 100, 60, 44, 95, 131, 108, 19),
        "curl": (10, 8, 5, 5, 7, 5, 5, 7, 7, 5, 7, 17, 42, 64, 81, 95, 105, 111, 111, 106, 98, 87, 74, 59, 42),
        "uncurl": (114, 115, 116, 115, 110, 99, 82, 65, 51, 31, 9, 11, 11, 10, 9, 9, 9, 9, 8, 8, 8, 8, 8, 8, 8),
        "belly": (7, 49, 123, 271, 247, 249, 269, 280, 259, 237, 238, 248, 264, 263, 249, 235, 217, 221, 257, 293, 325, 187, 93, 53, 6),
        "trip": (5, 6, 11, 12, 14, 7, 5, 9, 16, 6, 1, 3, 4, 8, 11, 16, 6, 5, 5),
        "teeter": (5, 6, 12, 12, 12, 15, 15, 4, 1, 3, 3, 3, 3, 1, 1, 5, 17, 10, 4),
        "coin": (5, 5, 7, 10, 9, 8, 11, 12, 23, 42, 94, 128, 51, 72, 123, 93, 43, 31, 50, 120, 74, 5, 5, 6, 6),
        "copter": (6,),
        "timber": (5, 5, 7, 10, 9, 11, 8, 5, 5, 6, 9, 7, 8, 60, 126, 63, 115, 97, 41, 86, 123, 19, 4, 6, 7),
        "puff": (7, 12, 13, 14, 27, 42, 57, 66, 38, 5, 5, 6, 5, 5, 5, 5, 5, 5, 5),
        "tiny": (5, 5, 5, 5, 5, 6, 7, 9, 16, 12, 4, 5, 6, 6, 6, 5, 5, 5, 5),
        "rear": (3,),
        "duck": (3,),
        "huddle": (3,),
        "star": (3,),
    },
}

# fmt: on


def ground(actions, d):
    style = d.silhouette
    family = "capybara" if style in CAPYS else "chinchilla" if style in CHINS else "hedgehog"
    for key, knots in CONTACTS[family].items():
        rows = actions[key]
        controls = np.asarray(knots)
        phase = np.linspace(0, len(controls) - 1, len(rows))
        base = phase.astype(int)
        u = phase - base
        weights = ((1 - u) ** 3, 4 - 6 * u * u + 3 * u**3, 1 + 3 * u + 3 * u * u - 3 * u**3, u**3)
        lift = (
            sum(w * controls[np.clip(base + i - 1, 0, len(controls) - 1)] for i, w in enumerate(weights))
            / 6000.0
        )
        # Whiskers and snouts should clear the food while all four paws
        # stay planted. Rotated poses rest on their flank or coat instead.
        if key == "eat":
            rows[:, 8] += lift
            rows[:, 132] += 0.002
        elif key == "trip" and style in CHINS:
            head = np.maximum(0, lift - 0.032)
            rows[:, 8] += head
            rows[:, 132] += lift - head
        else:
            rows[:, 132] += lift

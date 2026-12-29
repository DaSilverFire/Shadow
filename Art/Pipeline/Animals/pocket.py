"""Species-specific contours and markings for the smaller companions."""

from dataclasses import replace

import numpy as np
from pigments import blend, rgb, spot
from surface import ball, bowl, smooth, union

FAMILIES = ("ferret", "squirrel", "hamster", "guineaPig")
SHIFT = 0.105


def designs(book):
    result = {}
    for name, d in book.items():
        if d.species not in FAMILIES:
            continue
        rx = d.ears[2]
        crown, width = d.head[1:3]
        if d.species == "ferret":
            result[name] = replace(
                d,
                head=(0.051, crown * 0.89, 0.853, 0.846, 0.176),
                trunk=(0.686, 0.053, 0.066, 0),
                ears=(0.456, 0.302, 0.143, 0.146, 0.713, -0.036, 0.041),
                tail=(10.48, (0.121, 0.135, 0.142, 0.143, 0.137, 0.108, 0.078, 0.039), 0.025),
                nose=0.756,
            )
        elif d.species == "squirrel":
            result[name] = replace(
                d,
                head=(0.086, 0.504, width * 0.934, 0.782, 0.167),
                trunk=(0.748, 0.067, 0.214, 0.066),
                ears=(0.414, 0.446, 0.132, 0.178, 0.324, 0.042, 0.017),
                tail=(
                    11.71,
                    (0.101, 0.151, 0.237, 0.312, 0.337, 0.333, 0.287, 0.236, 0.166, 0.108),
                    0.087,
                ),
                silhouette="squirrel",
            )
        elif d.species == "hamster":
            result[name] = replace(
                d,
                head=(0.157, crown * 0.959, 0.909, 0.732, 0.185),
                trunk=(0.95, 0.01, 0.03, 0),
                ears=(0.422, 0.483, rx * 0.87, 0.132, 0.502, 0.099, 0.017),
                tail=(0.873, (0.065, 0.067, 0.059, 0.043), 0),
                nose=0.612,
            )
        else:
            result[name] = replace(
                d,
                head=(0.093, 0.436, 1.041, 0.789, 0.242),
                trunk=(1.047, 0.021, 0.068, 0),
                ears=(0.61, 0.222, rx + 0.04, 0.161, 1.021, 0.028, 0.04),
                nose=0.803,
            )
    return result


def shell_field(a, y, z, style, ear, shape):
    from surface import shell

    if style == "ferret":
        y = y + SHIFT
    f = shell(a, y, z, shape)
    outer = bowl(a, y, z, ear, False)[0]
    if style == "cavy":
        # A broad pad below the eyes, blunt cheek line and heavy folded ear.
        cheek = ball(a - 0.414, y + 0.217, z + 0.185, (0.296, 0.289, 0.248))
        f = union(f, cheek, 0.088)
        f = union(f, ball(a, y + 0.574, z + 0.254, (0.301, 0.222, 0.183)), 0.077)
        fold = ball(
            a - 0.703,
            y + 0.121 + 0.312 * (a - 0.647),
            z - 0.181 + 0.511 * (a - 0.671),
            (0.162, 0.109, 0.127),
        )
        outer = union(outer, fold, 0.024)
    if style == "squirrel":
        # Rounded pinnae, little cheek cushions and a pointed nose.
        f = union(f, ball(a - 0.413, y + 0.261, z + 0.196, (0.224, 0.244, 0.179)), 0.08)
    if style == "hamster":
        # Low, very full cheek pouches. The rims clear the outer eye corners.
        f = union(f, ball(a - 0.446, y + 0.278, z + 0.231, (0.307, 0.301, 0.237)), 0.084)
        f = union(f, ball(a - 0.114, y + 0.544, z + 0.253, (0.176, 0.165, 0.149)), 0.06)
    return union(f, outer, 0.041)


def body(p, shade, d):
    x, y, z = p.T.copy()
    lift = smooth(0.196, 0.739, z)
    rear = smooth(0.031, 0.473, y)
    front = smooth(-0.083, -0.489, y)
    _, bib, dark, *_ = d.palette
    if d.species == "ferret":
        # Carry a long ribcage close to the ground. The line rises at the
        # haunch and the shoulder so standing, walking and sitting all fit.
        p[:, 1] += (0.107 * y - 0.028) * lift
        p[:, 2] -= 0.122 * lift * (1 - 0.76 * front) * (1 - 0.49 * rear)
        p[:, 0] *= 1 - 0.086 * lift * smooth(1.08, 0.59, z)
        return blend(shade, dark, 0.19 * smooth(0.508, 1.192, z))
    if d.species == "squirrel":
        p[:, 0] *= 1 + 0.092 * rear * lift
        p[:, 2] += 0.108 * rear * lift
        p[:, 1] -= 0.068 * y * lift
        return blend(
            shade, bib, 0.86 * smooth(0.631, 0.245, np.abs(x)) * front * smooth(0.414, 0.669, z)
        )
    if d.species == "hamster":
        # Wrap the belly down to the short feet. Keep all original sole vertices.
        tuck = smooth(0.168, 0.5, z)
        p[:, 1] -= 0.122 * y * tuck
        p[:, 0] *= 1 + 0.076 * tuck * smooth(1.112, 0.457, z)
        p[:, 2] -= 0.132 * smooth(0.188, 0.637, z) * (1 - 0.32 * rear)
        return blend(shade, bib, 0.84 * smooth(0.369, 0.19, z))
    # Dense loaf, long and low, with its coat cascading down over the ankles.
    low = smooth(0.18, 0.647, z)
    p[:, 1] += 0.068 * y * low
    p[:, 2] -= (
        low * (0.084 + 0.042 * smooth(1.063, 0.597, z)) * (1 - 0.54 * rear * smooth(1.26, 0.69, z))
    )
    p[:, 0] *= 1 + 0.039 * low * smooth(1.227, 0.565, z)
    return blend(shade, bib, 0.39 * smooth(0.306, 0.187, z))


def face(points, shade, name, d):
    x, y, z = points.T
    if d.species == "ferret":
        y = y + SHIFT
    a = np.abs(x)
    main, cream, dark, *_ = d.palette
    front = smooth(-0.08, -0.462, y)
    _, r, v, h = bowl(a, y, z, d.ears, False)
    edge = smooth(1.126, 0.872, r) * smooth(0.238, 0.139, abs(v)) * smooth(0.078, 0.247, z)
    cup = edge * smooth(0.812, 0.534, r) * smooth(0.039, -0.067, v)
    if d.species == "ferret":
        # Separate the brow crescent, dark eye band and pale muzzle line.
        # White ferrets retain their pearl coat and have a very faint mask.
        face = blend(main, cream, smooth(0.147, -0.339, y))
        sweep = z + 0.058 - 0.161 * (a - 0.18) - 0.034 * np.cos(11 * a)
        patch = smooth(0.226, 0.107, np.hypot((a - 0.314) * 0.413, sweep)) * smooth(
            0.128, -0.208, y
        )
        nose = smooth(0.089, -0.119, z) * smooth(0.224, 0.128, a)
        patch = np.maximum(patch, 0.93 * nose * front)
        face = blend(face, dark, patch * (0.67 if name == "Pearl" else 0.967))
        bridge = (
            smooth(0.023, -0.033, a - 0.042 - 0.304 * (z - 0.039))
            * smooth(-0.149, 0.146, z)
            * front
        )
        face = blend(face, cream, np.maximum(bridge, smooth(-0.529, -0.715, y)))
        shade = face
    elif d.species == "hamster":
        cheeks = smooth(0.018, -0.047, z + 0.174 + 0.096 * np.cos(6.5 * a)) * smooth(
            0.17, -0.184, y
        )
        blush = spot(a, y, z, (0.485, -0.514, -0.195), (0.115, 0.207, 0.066))
        shade = blend(shade, cream, 0.83 * cheeks)
        shade = blend(shade, rgb("E69986"), 0.54 * blush)
    elif d.species == "squirrel":
        orbit = smooth(0.031, 0.003, np.abs(np.hypot((a - 0.296) * 1.13, z + 0.019) - 0.185))
        shade = blend(shade, cream, 0.92 * front * orbit)
        shade = blend(
            shade, cream, smooth(0.016, -0.023, z + 0.148 - 0.057 * np.cos(9 * a)) * front
        )
    else:
        # A folded, rose-shaped flap rolls out over the round inner cup.
        leaf = spot(a, y, z, (0.701, -0.117, 0.154), (0.177, 0.154, 0.151))
        shade = blend(shade, dark, 0.58 * leaf)
        fold = (
            smooth(0.059, 0.011, np.abs(z - 0.191 + 0.529 * (a - 0.667)))
            * smooth(0.551, 0.689, a)
            * smooth(-0.107, -0.183, y)
        )
        shade = blend(shade, rgb("D6847D"), 0.93 * fold)
        cup *= 0.84
        edge *= 0.54
    shade = blend(shade, dark, edge * 0.722)
    shade = blend(shade, rgb("E89388") if d.species != "squirrel" else rgb("AC624C"), cup)
    for u, h in ((0.147, -0.216), (0.189, -0.188), (0.184, -0.252)):
        shade = blend(
            shade, dark, front * 0.42 * spot(a, y, z, (u, -0.58, h), (0.021, 0.271, 0.018))
        )
    return shade


def plume(t, shade, d):
    _, cream, dark, *_ = d.palette
    shade = blend(shade, dark, 0.34 * smooth(0.291, 0.77, t))
    return blend(shade, cream, 0.85 * smooth(0.702, 0.933, t))

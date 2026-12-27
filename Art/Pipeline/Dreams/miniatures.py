"""Original tabletop miniatures for the sleep bubbles. Each unit is 10 cm in the studio."""

from math import cos, pi, sin, sqrt, tau
from random import Random

from shapes import NIGHT, Set, V, curve, tilt

SUBJECTS = ("fish", "yarn", "mouse", "butterfly", "bone", "ball", "disc", "carrot", "berry", "bamboo", "apple")


def bead(s, x, y, z, r, name="Bright eye"):
    s.lens(name, (x, y, z), (r, r * 0.8, r * 1.09), NIGHT, rough=0.215, glint=0.35)
    sign = 1 if y > 0 else -1
    s.lens(
        "Window glint",
        (x - 0.29 * r, y + 0.662 * sign * r, z + 0.36 * r),
        (r * 0.30, r * 0.19, r * 0.30),
        "FFFFFC",
        rough=0.4,
        glint=0.15,
        sides=18,
        steps=14,
    )

    s.lens(
        "Pin glint",
        (x + 0.27 * r, y + 0.694 * sign * r, z - 0.34 * r),
        (r * 0.14, r * 0.16, r * 0.14),
        "E8F4FF",
        rough=0.35,
        glint=0.13,
        sides=14,
        steps=10,
    )


def fish(s, detail):
    def body(u, v, w):
        return u, v * (1 - 0.24 * u), w * (1 - 0.24 * u) + 0.06 * u + 0.06

    orange = "FF741E"
    cream = "FFF5D5"
    tangerine = "F34A1B"

    def color(j, i, n):
        if not detail:
            return orange
        if j in (38, 47, 76, 82):
            return "B42C2B"
        if 38 < j < 47 or 76 < j < 82:
            return cream
        if sin(tau * i / n) < -0.62:
            return "FFAB37"
        return orange

    s.lens(
        "Marigold · striped flanks",
        (-0.34, 0, 0),
        (1.26, 0.62, 0.84),
        color,
        body,
        steps=102,
        sides=56,
        rough=0.38,
        glint=0.32,
    )
    # The two lobes run into a narrow stem that is buried in the body.
    tail = [
        (0.55, -0.16),
        (0.93, -0.25),
        (1.44, -0.73),
        (1.68, -0.65),
        (1.71, -0.27),
        (1.48, 0.04),
        (1.71, 0.49),
        (1.64, 0.79),
        (1.41, 0.82),
        (0.91, 0.34),
        (0.57, 0.29),
    ]
    s.pad("Fan tail", tail, -0.168, 0.168, 0.152, tangerine, group="fin")
    s.pad(
        "Soft dorsal fin",
        [
            (-0.76, 0.64),
            (-0.39, 1.21),
            (0.25, 1.16),
            (0.38, 1.03),
            (0.14, 0.61),
            (-0.12, 0.55),
        ],
        -0.118,
        0.118,
        0.104,
        tangerine,
    )
    s.pad(
        "Ventral fin",
        [(0.08, -0.52), (0.42, -0.88), (0.57, -0.81), (0.43, -0.27), (0.16, -0.23)],
        -0.111,
        0.111,
        0.1,
        tangerine,
    )
    for f in [-1, 1]:
        start = len(s.pieces)
        s.pad(
            "Swimming fin",
            [
                (-0.44, -0.03),
                (-0.24, -0.36),
                (0.28, -0.53),
                (0.37, -0.34),
                (0.19, 0.01),
                (-0.21, 0.09),
            ],
            -0.655,
            -0.403,
            0.119,
            "FF4E1B",
            rough=0.37,
        )
        if detail:
            s.tube(
                "Fin rib",
                list(
                    curve(
                        (-0.28, -0.65, -0.095),
                        (-0.10, -0.674, -0.09),
                        (0.12, -0.677, -0.22),
                        (0.23, -0.637, -0.32),
                    )
                ),
                lambda u: 0.007 + 0.022 * sin(pi * u) ** 0.4,
                "FFA126",
            )
            for h in [-1, 1]:
                s.tube(
                    "Tail ray",
                    list(
                        curve(
                            (0.915, -0.155, 0.05 + 0.092 * h),
                            (1.12, -0.179, 0.08 + 0.12 * h),
                            (1.34, -0.166, 0.09 + 0.20 * h),
                            (1.54, -0.151, 0.09 + 0.415 * h),
                        )
                    ),
                    lambda u: 0.018 + 0.023 * sin(u * pi),
                    "FF9B1F",
                    group="fin",
                )
            s.lens(
                "Eye rim",
                (-1.091, -0.551, 0.136),
                (0.23, 0.074, 0.25),
                "FFD373",
                rough=0.42,
            )
            bead(s, -1.102, -0.607, 0.15, 0.188)
            s.lens("Blush", (-0.936, -0.608, -0.123), (0.127, 0.057, 0.062), "FF7083")
            s.tube(
                "Smile",
                list(
                    curve(
                        (-1.574, -0.146, -0.062),
                        (-1.53, -0.26, -0.174),
                        (-1.464, -0.378, -0.163),
                        (-1.406, -0.43, -0.051),
                    )
                ),
                0.022,
                "6B1C33",
            )
        if f == 1:
            for entry in s.pieces[start:]:
                entry[1][:, 1] *= -1
                entry[2] = [face[::-1] for face in entry[2]]


def yarn(s, detail):
    # Several groups of parallel windings wrap the same ball. Bury the
    # ends below earlier turns. The underside of the ball stays closed.
    s.lens(
        "Berry wool · core",
        (-0.14, 0, 0),
        (1.37, 1.37, 1.37),
        "A32365",
        sides=56,
        steps=54,
        rough=0.91,
    )
    if not detail:
        return
    pal = ("EF3981", "FF5C91", "E53876", "F94D92")
    center = V([-0.14, 0, 0])
    for group, (alpha, start, stop, n, since, until) in enumerate(
        [
            (0.47, -1.30, 1.30, 17, -pi, pi),
            (-0.92, -0.45, 0.45, 6, -1.18, 1.40),
            (0.52, 0.42, 1.13, 5, -0.58, 1.66),
            (0.56, -1.1, -0.55, 4, -1.78, 0.37),
        ]
    ):
        axis = V([cos(alpha), 0, sin(alpha)])
        up = V([-sin(alpha), 0, cos(alpha)])
        f = V([0, -1, 0])
        for i in range(n):
            z = start + (stop - start) * i / (n - 1)
            width = 0.095

            def at(
                t, since=since, until=until, group=group, z=z, axis=axis, up=up, f=f
            ):
                phi = since + (until - since) * t
                offset = z + 0.045 * sin(2.6 * phi + group)
                if not group:
                    offset = z + 0.035 * sin(2 * phi)
                base = (
                    1.36
                    if not group
                    else 1.409 + 0.045 * group - 0.35 * pow(abs(2 * t - 1), 7)
                )
                q = min(abs(offset), base - 0.02) * (1 if offset >= 0 else -1)
                radius = sqrt(base * base - q * q)
                return (
                    center
                    + axis * (radius * sin(phi))
                    + up * q
                    + f * (radius * cos(phi))
                )

            num = 88 if not group else 42
            line = [at(k / num) for k in range(num + (1 if group else 0))]
            s.tube(
                f"Wound wool {group:02d} · {i:02d}",
                line,
                width,
                pal[(group + i) % 4],
                closed=not group,
                side=14,
                rough=0.86,
                glint=0.16,
            )
    tail = list(
        curve(
            (0.44, -0.50, -1.16),
            (0.99, -0.72, -0.88),
            (1.16, -0.62, -1.57),
            (1.52, -0.56, -1.29),
        )
    )
    tail += list(
        curve(
            tail[-1], (1.83, -0.53, -1.09), (1.48, -0.61, -0.86), (1.35, -0.54, -0.94)
        )
    )[1:]
    s.tube(
        "Loose end", tail, lambda t: 0.079 - 0.025 * t, "F53173", side=14, rough=0.81
    )
    s.lens("Yarn tip", tail[-1], (0.054, 0.054, 0.055), "F53173", rough=0.87)


def mouse(s, detail):
    def shape(u, v, w):
        return u, v * (0.91 + 0.42 * u), w * (0.90 + 0.43 * u) + 0.24 * u - 0.14

    s.lens(
        "Pocket mouse · felt body",
        (-0.36, 0, -0.09),
        (1.22, 0.67, 0.83),
        "9982E9",
        shape,
        steps=54,
        sides=50,
        rough=0.82,
    )
    for f in [-1, 1]:
        s.lens(
            "Outer ear",
            (-0.35, f * 0.37, 0.68),
            (0.51, 0.188, 0.565),
            "8663D9",
            lambda a, b, c, f=f: (a * (1 + 0.18 * c), b + c * f * 0.4, c),
            rough=0.78,
        )
        s.lens(
            "Inner ear",
            (-0.36, f * 0.51, 0.71),
            (0.36, 0.10, 0.39),
            "FF88A1",
            lambda a, b, c, f=f: (a * (1 + 0.18 * c), b + c * f * 0.47, c),
            rough=0.53,
        )
        if detail:
            bead(s, -0.976, f * 0.388, -0.039, 0.146)
            s.lens(
                "Felt cheek",
                (-0.849, f * 0.472, -0.232),
                (0.128, 0.06, 0.077),
                "F88FAA",
                rough=0.73,
            )
            for i in [-1, 1]:
                s.tube(
                    "Whisker",
                    list(
                        curve(
                            (-1.27, f * 0.269, -0.287),
                            (-1.34, f * 0.47, -0.292 + 0.05 * i),
                            (-1.09, f * 0.743, -0.317 + 0.12 * i),
                            (-0.829, f * 0.847, -0.317 + 0.145 * i),
                        )
                    ),
                    lambda u: 0.022 - 0.011 * u,
                    "603B7C",
                    side=9,
                )
    s.lens(
        "Raspberry nose", (-1.533, 0, -0.379), (0.19, 0.21, 0.176), "FF416B", rough=0.27
    )
    path = list(
        curve(
            (0.633, 0.05, -0.25),
            (1.37, 0.085, -0.66),
            (2.08, 0.035, -0.174),
            (1.62, 0, 0.376),
        )
    )
    path += list(
        curve(path[-1], (1.33, -0.02, 0.72), (0.99, 0, 0.565), (1.208, 0.0, 0.24))
    )[1:]
    s.tube("Cord tail", path, lambda t: 0.092 - 0.034 * t, "F4448B", side=14)
    s.lens("Knotted end", path[-1], (0.068, 0.073, 0.071), "F4448B")


def butterfly(s, detail):
    for f, group in [(-1, "left"), (1, "right")]:
        start = len(s.pieces)
        top = [
            (0.035, -0.11),
            (0.18, 0.64),
            (0.52, 1.13),
            (1.64, 1.51),
            (1.69, 0.74),
            (1.43, 0.20),
            (0.74, -0.20),
        ]
        under = [
            (0.089, 0.05),
            (1.05, 0.17),
            (1.51, -0.42),
            (1.06, -1.24),
            (0.473, -1.34),
            (0.18, -0.89),
        ]
        for i, pts in enumerate((under, top)):
            s.pad(
                "Velvet wing",
                pts,
                -0.086,
                0.104,
                0.086,
                "44246C",
                rounds=3,
                group=group,
                rough=0.62,
            )
            if detail:

                def reduce(x, z, i=i):
                    return 0.78 * (x - 0.74) + 0.74, 0.78 * (
                        z - 0.47
                    ) + 0.47 if i else 0.71 * (z + 0.368) - 0.368

                s.pad(
                    "Iridescent panel",
                    [reduce(x, z) for x, z in pts],
                    -0.121,
                    0.116,
                    0.058,
                    "1DDAC8" if i else "3785ED",
                    rounds=3,
                    group=group,
                    rough=0.27,
                )
        if detail:
            for x, z, r in [
                (1.348, 1.053, 0.122),
                (1.349, 0.69, 0.085),
                (0.778, -0.913, 0.1),
                (0.405, 0.434, 0.062),
            ]:
                s.lens(
                    "Ivory marking",
                    (x, -0.123, z),
                    (r, 0.037, r * 1.13),
                    "FFF6BF",
                    group=group,
                    sides=18,
                )
            s.lens(
                "Lower marking",
                (0.876, -0.167, -0.578),
                (0.244, 0.044, 0.231),
                "71F4EC",
                group=group,
            )
            s.lens(
                "Eyespot",
                (0.876, -0.210, -0.578),
                (0.133, 0.022, 0.138),
                "433694",
                group=group,
            )
            s.tube(
                "Wing vein",
                list(
                    curve(
                        (0.19, -0.114, -0.08),
                        (0.55, -0.146, 0.18),
                        (0.70, -0.129, 0.44),
                        (1.16, -0.115, 0.92),
                    )
                ),
                lambda u: 0.04 - 0.024 * u,
                "2485CE",
                group=group,
            )
        for entry in s.pieces[start:]:
            v = entry[1]
            v[:, 1] += v[:, 0] * 0.14
            if f < 0:
                v[:, 0] *= -1
                entry[2] = [face[::-1] for face in entry[2]]
    s.lens(
        "Butterfly body",
        (0, -0.13, -0.183),
        (0.172, 0.214, 0.757),
        "361A60",
        lambda a, b, c: (a * (1 + 0.29 * c), b, c),
    )
    s.lens("Butterfly head", (0, -0.222, 0.42), (0.217, 0.229, 0.22), "432276")
    for f in [-1, 1]:
        points = list(
            curve(
                (f * 0.059, -0.15, 0.48),
                (f * 0.071, -0.23, 0.893),
                (f * 0.196, -0.227, 1.14),
                (f * 0.382, -0.224, 1.29),
            )
        )
        s.tube("Feeler", points, 0.038, "432471")
        s.lens("Feeler tip", points[-1], (0.088, 0.077, 0.085), "6132A0")


def bone(s, detail):
    # A double-lobed biscuit cutter, with a toasted outer edge and stamped paw.
    quarter = [
        (0, 0.421),
        (0.79, 0.421),
        (0.952, 0.818),
        (1.279, 0.935),
        (1.70, 0.779),
        (1.826, 0.313),
        (1.533, 0),
    ]
    outline = quarter + [(x, -z) for x, z in quarter[-2::-1]]
    outline += [(-x, z) for x, z in outline[-2:0:-1]]
    s.pad(
        "Honey biscuit", outline, -0.254, 0.283, 0.119, "DD7723", rounds=3, rough=0.83
    )
    if detail:
        s.pad(
            "Baked top",
            [(x * 0.955, z * 0.878) for x, z in outline],
            -0.289,
            -0.147,
            0.052,
            "FFB44D",
            rounds=3,
            rough=0.84,
        )
        s.pad(
            "Paw stamp",
            [
                (0, -0.239),
                (0.165, -0.31),
                (0.313, -0.168),
                (0.181, -0.022),
                (0, 0.095),
                (-0.191, -0.029),
                (-0.307, -0.17),
                (-0.168, -0.309),
            ],
            -0.325,
            -0.21,
            0.028,
            "8B3C1A",
        )
        for i in [-1, 0, 1]:
            s.lens(
                "Paw pad",
                (i * 0.225, -0.279, 0.202 - i * i * 0.08),
                (0.081, 0.047, 0.105),
                "8B3C1A",
            )
        rng = Random(55)
        for f in [-1, 1]:
            for j in range(18):
                x = rng.uniform(0.48, 1.531)
                z = rng.uniform(-1, 1) * (0.248 if x < 0.962 else 0.527)
                r = rng.uniform(0.013, 0.031)
                s.lens(
                    "Crumb",
                    (x * f, -0.287, z),
                    (r, r * 0.584, r),
                    ("E28832", "FFD281", "F29639")[j % 3],
                    sides=8,
                    steps=6,
                    rough=0.82,
                )
            for x in [0.72, 1.18]:
                s.lens(
                    "Pinprick",
                    (f * x, -0.279, -0.011),
                    (0.06, 0.019, 0.06),
                    "B05D20",
                    rough=0.73,
                )
    tilt(s.pieces, 0.106)


def ball(s, detail):
    s.lens(
        "Court ball · lime felt",
        (0, 0, 0),
        (1.49, 1.49, 1.49),
        "BEDD26",
        sides=88,
        steps=64,
        rough=0.92,
        glint=0.11,
    )
    if detail:

        def seam(a):
            p = V([cos(a), -1.54 * cos(2 * a), sin(a)])
            return p / float((p @ p) ** 0.5)

        points = [seam(tau * k / 236) for k in range(236)]
        for offset, r, label, color in [
            (1.351, 0.19, "Groove", "79A11E"),
            (1.471, 0.117, "Ivory seam", "FFFFED"),
        ]:
            s.tube(
                label,
                [p * offset for p in points],
                r,
                color,
                side=18,
                closed=True,
                rough=0.81,
            )
        for _, v, *_ in s.pieces:
            c, d = cos(0.322), sin(0.322)
            v[:, 0], v[:, 2] = c * v[:, 0] - d * v[:, 2], d * v[:, 0] + c * v[:, 2]


def disc(s, detail):
    rings = []
    surface = [
        (0.0, -0.077),
        (1.14, -0.08),
        (1.27, -0.111),
        (1.342, -0.144),
        (1.449, -0.142),
        (1.497, -0.126),
        (1.512, -0.187),
        (1.55, -0.228),
        (1.664, -0.226),
        (1.749, -0.182),
        (1.786, -0.069),
        (1.718, 0.083),
        (1.623, 0.192),
        (1.487, 0.225),
        (1.326, 0.182),
        (1.229, 0.149),
        (1.093, 0.147),
        (1.082, 0.123),
        (0.968, 0.126),
        (0.95, 0.157),
        (0.872, 0.177),
        (0.858, 0.201),
        (0.804, 0.212),
        (0.694, 0.168),
        (0.0, 0.152),
    ]
    for r, z in surface:
        rings.append(
            [
                (r * cos(tau * k / 104), r * sin(tau * k / 104), z)
                for k in range(104 if r else 1)
            ]
        )

    def tint(i, j, n):
        if detail:
            if i in (10, 11):
                return "FF9761"
            if i in (17, 18):
                return "FFDF8D"
            if i < 10:
                return "B71B3E"
        return "FA3541"

    s.lathe("Sunset · flying disc", rings, tint, rough=0.241, glint=0.4)
    if detail:
        icon = []
        for j in range(10):
            a = tau * j / 10 + pi / 2
            r = 0.723 if j % 2 == 0 else 0.397
            icon.append((cos(a) * r, sin(a) * r))
        s.pad("Sunburst", icon, -0.23, -0.139, 0.038, "FFF2AA", rounds=1, rough=0.29)
        tilt(s.pieces[-1:], -pi / 2)
    tilt(s.pieces, 0.4)


def leaves(s, height, branches):
    """Small ribbed leaves curl away from the stem. Keep both sides rounded."""
    for j, (a, spread, up, width) in enumerate(branches):
        def profile(t):
            radius = 0.03 + spread * t
            return radius * cos(a), radius * sin(a), height + up*t + .16*sin(pi*t)
        rings = []
        for k in range(29):
            t = k / 28
            w = sin(pi*t)**.65 * (1 - .095*cos(7*pi*t))
            centre = profile(t)
            count = 1 if k in (0, 28) else 24
            ring = []
            for i in range(count):
                phi = tau*i/count
                dx = width*w*cos(phi)
                depth = .069*w*sin(phi)
                ring.append((
                    centre[0] - dx*sin(a) - up*depth*cos(a),
                    centre[1] + dx*cos(a) - up*depth*sin(a),
                    centre[2] + spread*depth + .066*w*cos(phi)**2,
                ))
            rings.append(ring)
        s.lathe("Curled leaf", rings, ("539B3C","7BBC36","4DA859")[j % 3], rough=.61)
        path = []
        for i in range(18):
            t = .08+.042*i
            x, y, z = profile(t)
            w = sin(pi*t)**.65 * (1-.095*cos(7*pi*t))
            path.append((x-.066*w*up*cos(a),y-.066*w*up*sin(a),z+.066*w*spread))
        s.tube("Leaf vein", path, lambda u: .011+.013*(1-u), "D4E658", side=8)


def carrot(s, detail):
    # The taper and the bend are part of the same surface. Set short, darker
    # grooves in the glaze down the length of the root.
    def radius(t):
        return .615*(.1+.90*t**.76)*min(1., max(0., 1-((max(0,t-.791))/.209)**2)**.52)
    def side(t):
        return -.135*(1-t)**3
    rings = []
    for j in range(85):
        t = j/84
        r = radius(t)
        count = 1 if j in (0,84) else 64
        rings.append([
            (side(t)+r*cos(tau*i/count),r*sin(tau*i/count),-1.8+2.436*t)
            for i in range(count)])
    s.lathe("Sugar carrot", rings, "FF7D21", rough=.419)
    if detail:
        for i, t in enumerate([.213,.331,.489,.626,.747,.834]):
            start = -.92 - .467*(i%3)
            path=[]
            for k in range(19):
                u = t + .009*sin(pi*k/18)
                a = start-.788*k/18
                r = radius(u)-.013
                path.append((side(u)+r*cos(a),r*sin(a),-1.8+2.436*u))
            s.tube("Carrot ridge",path,lambda f: .013+.023*sin(pi*f),"C94914",side=10)
    s.lens("Shoot", (0,0,.534), (.144,.142,.164), "77B225")
    leaves(s,.562,[(-1.85,.388,.79,.202),(-.116,.76,.811,.264),
                   (2.8,.791,.79,.217),(.64,.278,1.112,.256)])
    for _, v, *_ in s.pieces:
        c, d = cos(.69), sin(.69)
        v[:, 0], v[:, 2] = c*v[:,0]+d*v[:,2], -d*v[:,0]+c*v[:,2]


def berry(s, detail):
    # Rounded heart profile with small seeds laid down in offset rings.
    def section(t):
        return 1.19*sqrt(max(0.,1-t*t))*(1+.342*t), 1.354*t-.224
    rings=[]
    for j in range(73):
        t = -cos(pi*j/72)
        r, z = section(t)
        count = 1 if j in (0,72) else 96
        rings.append([(r*cos(tau*i/count),r*sin(tau*i/count),z) for i in range(count)])
    s.lathe("Wild strawberry",rings,"FA3456",rough=.272,glint=.45)
    if detail:
        for j, (t, n) in enumerate([(-.81,5),(-.57,8),(-.266,10),(.038,12),(.337,13),(.623,12)]):
            r,z=section(t)
            for i in range(n):
                a=tau*(i+.29+.43*(j%2))/n
                def shape(x,y,h):
                    u=(r+.012+.044*x)+h*(section(t+.035)[0]-section(t-.035)[0])
                    w=y*.064*(1+.16*h)
                    return u*cos(a)-w*sin(a),u*sin(a)+w*cos(a),h*.095
                s.lens("Golden pip",(0,0,z),(1,1,1),"FFE594",warp=shape,sides=12,steps=9,rough=.45)
    leaves(s,1.053,[(tau*i/6-.373, 1.09 if i%2==0 else 1.18,-.354 if i%2==0 else -.511,.326)
                   for i in range(6)])
    s.tube("Fresh stem",list(curve((0,0,1.01),(0,0,1.34),(.062,.08,1.486),(.28,.06,1.659))),
           lambda t: .115-.04*t,"5C9D38",side=18)
    tilt(s.pieces,.179)
    for _,v,*_ in s.pieces:
        c,d=cos(.23),sin(.23)
        v[:,0],v[:,2]=c*v[:,0]+d*v[:,2],-d*v[:,0]+c*v[:,2]


def bamboo(s, detail):
    """Young culm with ridged nodes, a cut rim and a spray of tender leaves."""
    # The light and dark bands retain their silhouette at the scale of a bite.
    section = [(-1.57,.313),(-1.56,.392),(-1.51,.406),(-1.45,.408),
               (-.78,.386),(-.72,.414),(-.69,.448),(-.63,.444),(-.60,.418),
               (-.56,.389),(.12,.356),(.195,.375),(.23,.405),(.29,.404),
               (.327,.375),(.35,.353),(1.016,.313),(1.06,.308),(1.09,.272),
               (1.09,.238),(1.075,.218),(.935,.198),(.909,.161)]
    rings = []
    for k,(z,r) in enumerate(section):
        ring = []
        for i in range(60):
            a = tau*i/60
            x = r*cos(a)
            ring.append((x, r*sin(a), z + ((-.44*x+.19*r*sin(a)) if k>=16 else 0)))
        rings.append(ring)
    def shade(j,i,n):
        if j in (4,10,15): return "386E35"
        if j in (5,6,7,11,12,13): return "DBEE6A"
        if j in (17,18,19): return "E9F793"
        if j in (20,21,-1): return "719938"
        return "78BD37" if i%20 not in (0,1) else "95D943"
    s.lathe("Hollow bamboo",rings,shade,rough=.42)
    s.tube("Twig",list(curve((-.26,0,.211),(-.54,-.11,.49),(-.58,-.06,.97),
                              (-.76,0,1.14))),lambda u: .085-.047*u,"629F2D",side=14)
    tip = len(s.pieces)
    leaves(s,.941,[(2.78,.712,.26,.226),(1.37,.387,.644,.246),
                   (-2.47,.615,-.378,.199)])
    for _,v,*_ in s.pieces[tip:]:
        v[:,0] -= .638
    for _,v,*_ in s.pieces:
        c,d = cos(.55),sin(.55)
        v[:,0],v[:,2] = c*v[:,0]+d*v[:,2]+.124, -d*v[:,0]+c*v[:,2]-.031


def apple(s, detail):
    """A polished orchard apple with five subtle lobes and a recessed stem."""
    rings = []
    for j in range(89):
        a = pi*j/88
        t, r = -cos(a), sin(a)
        n = 1 if j in (0,88) else 96
        ring = []
        for i in range(n):
            phi = tau*i/n
            f = cos(5*phi+.19)
            u = 1.282*r*(1+.113*t+.026*f)
            z = 1.246*t - .235 + (r*t)*(.056*f+.057*cos(phi))
            z += .205*((1-t)*.5)**21 - .371*((1+t)*.5)**19
            ring.append((u*cos(phi), .97*u*sin(phi), z))
        rings.append(ring)
    s.lathe("Crisp apple", rings, "EF3038", rough=.242, glint=.415)
    s.tube("Apple stem",list(curve((0,0,.55),(.01,.063,1.02),(-.161,.12,1.359),
                                   (-.32,.139,1.554))), lambda u: .095-.027*sin(pi*u),
           "724426",side=18)
    start = len(s.pieces)
    leaves(s,1.194,[(-.49,1.118,.285,.442)])
    for _,v,*_ in s.pieces[start:]:
        v[:,0] -= .104
        v[:,1] += .117
    for _,v,*_ in s.pieces:
        c,d = cos(.182),sin(.182)
        v[:,1],v[:,2] = c*v[:,1]-d*v[:,2], d*v[:,1]+c*v[:,2]


def make(name, detail=True):
    session = Set()
    globals()[name](session, detail)
    return session.pieces


def flex(name, v, group, pose):
    """Swim from the tail stem, or turn each wing on its own hinge."""
    if name == "fish" and group == "fin":
        index = round(pose * 5)
        angle = (0, 0.338, 0.642, 0.947, -0.392, -0.826)[index]
        x, y = (v[:, 0] - 0.656).copy(), v[:, 1].copy()
        v[:, 0] = 0.656 + cos(angle) * x - sin(angle) * y
        v[:, 1] = sin(angle) * x + cos(angle) * y
    if name == "butterfly" and group in ("left", "right"):
        side = 1 if group == "right" else -1
        x, y = (v[:, 0] - 0.061 * side).copy(), v[:, 1].copy()
        angle = -side * pose * 1.174
        v[:, 0] = 0.061 * side + cos(angle) * x - sin(angle) * y
        v[:, 1] = sin(angle) * x + cos(angle) * y

"""Sundown at the breakwater, shared by the Play room and Photo studio."""

from kit import *


def _ring(name, cx, cy, z, rx, ry, cord, finish):
    path = []
    for i in range(48):
        t = i * pi / 24
        path.append((cx + rx * cos(t), cy + ry * sin(t), z))
    rope(name, path, cord, finish, cyclic=True)


def _shore(x):
    return 5.55 + 0.38*sin(x*1.21) + 0.16*cos(x*2.62) + 0.105*sin(x*4.50)


def _sea(night):
    """Each ribbon shares vertices with its neighbors, so the surf has no cracks."""
    sand = 0xCF9E92 if night else 0xFFDBA0
    box("Dune", (0, -1.4, -0.37), (39, 22, 0.74), sand, 0.08)
    crests = 0xBEF1FC if night else 0xFFFEED
    # The colors are mixed with the reflections of the sky by the water shader.
    finishes = [
        0xAD7F92 if night else 0xEAB47C,
        crests,
        crests,
        water(0x8CD6EB if night else 0xB2F4E8),
        water(0x50A0C2 if night else 0x62DAD3),
        water(0x3575A7 if night else 0x39BAC6),
        water(0x455A94 if night else 0x3897B5),
    ]
    edge = []
    for i in range(481):
        x = (i - 240)*0.08
        y = _shore(x)
        edge.append([
            (x, y - 0.72 + 0.16*cos(x), -0.004),
            (x, y - 0.09, 0.03),
            (x, y + 0.09, 0.101),
            (x, y + 0.33 + 0.105*sin(x*8), 0.105),
            (x, y + 0.91 + 0.18*sin(x*1.53), 0.064),
            (x, y + 2.46 + 0.29*cos(x*1.72), 0.087),
            (x, 10.56 + 0.27*cos(x*0.94) + 0.09*sin(x*2.35), 0.065),
            (x, 13.9, 0.058),
        ])
    for n, finish in enumerate(finishes):
        points = [p for row in edge for p in row[n:n+2]]
        quads = [(i, i+2, i+3, i+1) for i in range(0, len(points) - 2, 2)]
        face("Lapping tide %02d" % n, points, quads, finish, smooth=True)

    rng = random.Random(7381)
    for i in range(33):
        x = -16.5 + i + rng.uniform(-0.26, 0.26)
        y = _shore(x)
        r = rng.uniform(0.03, 0.088)
        ball("Foam pearl", (x, y - 0.22, 0.032), (1.2*r, r, r*0.47), crests)
        if i % 3 == 1:
            ball("Foam pearl", (x - 0.19, y - 0.26, 0.035), (0.036, 0.048, 0.02), crests)
    for i in range(66):
        x = rng.uniform(-16.9, 16.9)
        y = rng.uniform(6.77, 13.62)
        if abs(x-2.35) < 0.95 or abs(x+3.62) < 1.25:
            continue
        length = rng.uniform(0.09, 0.41)
        surf = (0x7EC3E4, 0x80BEE4, 0x699ED3) if night else (0xE0F2D8, 0xA3F5E6, 0x77E0DD)
        ball("Little whitecap", (x, y, 0.085), (length, 0.049, 0.031), rng.choice(surf))
    # Narrow the band of reflected light near the horizon.
    for i in range(26):
        y = 13.68 - i*0.26
        radius = rng.uniform(0.18, 0.64)*(0.64+i*0.026)
        shine = (0xF4EDFE, 0x9ACBFF, 0x88DDFF) if night else (0xFFDEA0, 0xFFF3BE, 0xFFD791)
        ball("Tide glint", (2.35 + rng.uniform(-0.36, 0.36), y, 0.097),
             (radius, 0.065, 0.044), glow(rng.choice(shine), 0.88 if night else 1.3))


def _islets(night):
    # There is a distant cape in the wide view and a small outcrop in the narrow view.
    rng = random.Random(5332)
    for x, y, k in [(-11.7, 12.8, 1.30), (-7.2, 13.42, 0.50),
                    (5.64, 13.11, 0.63), (9.56, 12.8, 1.00), (15.3, 12.8, 1.32)]:
        for i in range(5):
            wide = k*rng.uniform(0.68, 1.21)
            height = (1 - 0.16*abs(i-2))*k*rng.uniform(0.72, 1.32)
            ball("Distant headland", (x + (i-2)*k*0.73, y + rng.uniform(-0.36, 0.33), -0.22),
                 (wide, 0.91*k, height), 0x56538C if night else 0x9481A3)
        if k >= 0.9:
            trees = [(-0.83, 1.06), (-0.24, 1.55), (0.13, 1.30), (0.73, 1.01)]
            for i, (dx, rise) in enumerate(trees):
                t = x + (dx + rng.uniform(-0.09, 0.09))*k
                z = (rise + rng.uniform(-0.14, 0.14))*k
                color = [0x394A70, 0x273951][i % 2] if night else [0x54898B, 0x3B6272][i % 2]
                cone("Island pine", (t, y-0.14*i, 0.46*k + z*0.5),
                     0.28*k, 0.035*k, z, color, 0.075)
                cone("Pine crown", (t, y-0.14*i, 0.46*k + z*0.79),
                     0.20*k, 0.03*k, z*0.67, color, 0.055)
    for x, y, scale in [(-1.65, 14.4, 0.34), (-0.83, 14.95, 0.23), (-0.39, 14.36, 0.16)]:
        for sign in [-1, 1]:
            path = [(x + sign*scale*t, y, 0.62 + scale*(1.04*t - 0.80*t*t))
                    for t in (0, 0.25, 0.5, 0.75, 1)]
            rope("Gull wing", path, 0.024, 0xF1E9CE if night else 0x795069)


def _beacon(night):
    x, y = -3.68, 7.75
    warm = 0xFFF1CB
    red = 0xDF493E
    ink = 0x373454
    brass = 0xF8AF56
    light = glow(0xFFCF5F, 4.0 if night else 1.4)
    rng = random.Random(162)
    stone = [0x595476, 0x8A7182, 0x725F7F, 0x615F7C]
    _ring("Breakwater foam", x, y, 0.101, 1.92, 1.05, 0.041, 0xA9E4E9)
    ball("Rock shelf", (x, y, 0.10), (1.81, 1.06, 0.49), stone[1])
    for i in range(13):
        a = i*2*pi/13
        r = rng.uniform(0.32, 0.55)
        ball("Breakwater basalt", (x + 1.41*cos(a), y + 0.73*sin(a), 0.103),
             (r*1.24, r, r*0.97), rng.choice(stone), rot=(0, rng.uniform(-0.3, 0.3), a))
    for dx, z, r in [(-1.14, 0.55, 0.31), (0.94, 0.53, 0.21), (1.17, 0.50, 0.26)]:
        ball("Thrift tuft", (x + dx, y + 0.14, z), (r, 0.77*r, 0.78*r), 0x79A966)
    cone("Lighthouse footing", (x, y, 0.55), 0.89, 0.83, 0.32, ink, 0.056)
    cone("White lime trim", (x, y, 0.72), 0.79, 0.78, 0.095, warm, 0.026)

    # Slightly tapered hand-painted bands follow the same cone.
    levels = [0.75, 1.34, 1.68, 2.08, 2.43, 2.73]
    def radius(z):
        return 0.71 - (z-0.75)*0.133
    for i, (a, b) in enumerate(zip(levels, levels[1:])):
        cone("Vermilion stripe" if i % 2 else "Limestone tower", (x, y, (a+b)/2),
             radius(a), radius(b), b-a, red if i % 2 else warm, 0.015)
    # The door faces slightly toward the water, as does its little latch.
    a = radians(17)
    dx, dy = sin(a), -cos(a)
    box("Beacon door", (x+0.675*dx, y+0.675*dy, 0.934), (0.292, 0.095, 0.417), ink, 0.038,
        rot=(0, 0, a))
    ball("Round door", (x+0.647*dx, y+0.647*dy, 1.122), (0.145, 0.055, 0.155), ink, rot=(0, 0, a))
    ball("Brass latch", (x+0.714*dx+0.082*cos(a), y+0.714*dy+0.082*sin(a), 0.91),
         (0.032, 0.032, 0.032), brass)
    for size, inset, trim in [(0.151, 0.012, ink), (0.101, 0.044, light)]:
        dist = radius(1.87)+inset
        ball("Beacon porthole", (x+dist*dx, y+dist*dy, 1.87),
             (size, 0.036, size), trim, rot=(0, 0, a))
    cone("Gallery bracket", (x, y, 2.75), 0.47, 0.60, 0.124, red, 0.022)
    cone("Gallery floor", (x, y, 2.84), 0.654, 0.654, 0.12, ink, 0.035)
    cone("Lamp housing", (x, y, 2.973), 0.42, 0.413, 0.17, red, 0.037)
    for i in range(9):
        a = i*2*pi/9
        cone("Gallery rail post", (x+0.589*cos(a), y+0.589*sin(a), 3.005),
             0.018, 0.018, 0.253, ink, sides=10)
    _ring("Brass handrail", x, y, 3.127, 0.59, 0.59, 0.027, brass)
    cone("Honey glass", (x, y, 3.253), 0.332, 0.332, 0.432, light, 0.026)
    if night:
        lamp("Evening lantern", (x+0.29, y-0.44, 3.24), 0xFFB453, 6.5, 0.41)
    for i in range(5):
        a = i*2*pi/5
        cone("Lantern mullion", (x+0.344*cos(a), y+0.344*sin(a), 3.255),
             0.026, 0.026, 0.46, ink, sides=12)
    cone("Roof drip edge", (x, y, 3.49), 0.466, 0.467, 0.077, ink, 0.028)
    cone("Scarlet conical roof", (x, y, 3.613), 0.485, 0.058, 0.270, red, 0.047)
    ball("Weather vane finial", (x, y, 3.799), (0.096, 0.096, 0.13), brass)


def _boat(night):
    x, y = 3.69, 7.61
    # Cross sections of the painted wooden dinghy, with upturned ends.
    def plank(name, bot, top, width1, width2, finish):
        v = []
        for z, width in [(bot, width1), (top, width2)]:
            for n in range(32):
                t = n*pi/16
                v.append((x + width*cos(t), y + 0.29*width*sin(t), z + 0.084*cos(t)**4))
        faces = [(i, (i+1)%32, (i+1)%32+32, i+32) for i in range(32)]
        faces += [tuple(reversed(range(32))), tuple(range(32,64))]
        face(name, v, faces, finish, 0.021)
    plank("Dinghy hull", -0.135, 0.298, 0.46, 0.944, 0xD64848)
    plank("Deck edge", 0.292, 0.368, 0.95, 0.984, 0xFFDD95)
    cone("Mast", (x, y, 1.20), 0.038, 0.03, 1.78, 0x734362, 0.013)
    ball("Masthead", (x, y, 2.108), (0.061, 0.061, 0.066), 0xFFD478)
    flag = [(x, y, 2.041), (x-0.406, y-0.05, 1.948), (x, y, 1.839)]
    face("Streaming pennant", flag, [(0, 1, 2)], 0xED4C37)
    for direction, height, fabric in [(1, 1.413, 0xFFF3D3), (-1, 0.957, 0xFFB33B)]:
        # Use curved triangular cloth sections, slightly swept behind the mast.
        v, f = [], []
        steps = 16
        for n in range(steps+1):
            t = n/steps
            for m in range(steps+1):
                u = m/steps
                v.append((x + direction*(0.065+u*(1-t*0.97)*0.731),
                          y-0.16*sin(u*pi)*(1-t*t) + direction*u*0.08,
                          0.492 + t*height+0.045*cos(u*pi)*(1-t)))
                if n < steps and m < steps:
                    i = n*(steps+1)+m
                    q = (i, i+1, i+steps+2, i+steps+1)
                    f.append(q if direction == 1 else q[::-1])
        face("Billowing mainsail" if direction == 1 else "Amber jib", v, f, fabric, smooth=True)
    for i in range(3):
        ball("Bow wave", (x-0.88 + i*0.75, y - 0.312, 0.098),
             (0.38-0.084*i, 0.088, 0.04), 0xFFF5E4)


def _star(x, y, r, angle):
    # Rounded starfish arms blend smoothly into the center.
    shade = 0xED7146
    ball("Starfish center", (x, y, 0.052*r), (0.46*r, 0.46*r, 0.24*r), shade)
    for arm in range(5):
        a = angle+arm*2*pi/5
        dx, dy = cos(a)*r, sin(a)*r
        ball("Starfish arm", (x+0.522*dx, y+0.522*dy, 0.102*r),
             (0.55*r, 0.201*r, 0.175*r), shade, rot=(0, 0.114, a))
        ball("Starfish dot", (x+0.52*dx, y+0.52*dy, 0.284*r),
             (0.062*r, 0.062*r, 0.064*r), 0xFFE7AD)


def _shell(x, y, size, angle):
    for i in range(-3, 4):
        a = angle + i*0.27
        length = (0.50 - 0.018*i*i)*size
        ball("Scallop ridge", (x+length*cos(a), y+length*sin(a), 0.109*size),
             (length+0.11*size, 0.151*size, (0.265-0.018*i*i)*size),
             0xFFF6CD if i % 2 else 0xFDAA87, rot=(0, 0, a))


def _beach_grass(x, y, k):
    # Roll in toward the water only at the ends of the wide landscape.
    drift = 1 if x < 0 else -1
    for j, (dx, dy, r) in enumerate([(-0.43, 0.16, 0.38), (0.14, 0, 0.53), (0.66, -0.26, 0.20)]):
        ball("Sea glass stone", (x+dx*drift*k, y+dy*k, 0.05*k),
             (1.13*r*k, r*k, 0.68*r*k), [0xA7979D, 0x85788A, 0xC2A795][j])
    for i, (turn, height) in enumerate([(-0.68, 0.6), (-0.21, 0.93), (0.27, 1.10),
                                          (0.49, 0.81), (1.01, 0.71)]):
        tilt = turn*drift
        h = height*k
        pt = (x + (0.5*sin(tilt)*h - 0.21*k*drift), y+0.08*k, k*0.14 + 0.5*cos(tilt)*h)
        ball("Windblown dune grass", pt, (0.094*k, 0.059*k, h*0.52),
             [0x7CA488, 0x729873, 0xADC475][i % 3], rot=(0, tilt, 0))


def build(night):
    _sea(night)
    _islets(night)
    _beacon(night)
    _boat(night)
    for outcrop in [(-8.17, 3.39, 0.76), (8.66, 3.52, 0.85),
                    (-14.99, -3.37, 1.48), (15.33, -2.85, 1.34)]:
        _beach_grass(*outcrop)
    for star in [(-3.62, -2.71, 0.47, 0.12), (5.74, 2.16, 0.47, 0.26),
                 (-10.93, 1.29, 0.43, 0.56), (10.29, -3.25, 0.48, 0.19)]:
        _star(*star)
    for shell in [(-5.26, 2.70, 0.53, 4.71), (3.60, -3.14, 0.68, 4.138),
                  (-7.40, -4.05, 0.51, 5.350), (8.184, -1.48, 0.488, 2.577)]:
        _shell(*shell)
    rng = random.Random(228)
    for i in range(41):
        x = rng.uniform(-15.9, 15.9)
        y = rng.uniform(-5.6, 4.23)
        if abs(x) > 3.10:
            r = rng.uniform(0.032, 0.098)
            ball("Beach pebble", (x, y, 0.015), (1.24*r, r, 0.59*r),
                 rng.choice([0xD9A271, 0xF2AD69, 0xFFF6CD]))

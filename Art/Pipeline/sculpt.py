"""Original ring topology for Shadow. No base meshes or imported geometry."""

import math
from math import sin, cos, pi, radians, exp, sqrt, tau
import bpy, body
from anatomy import *
from topology import Mesh


def tail(bank, group):
    m = Mesh()
    path = tail_path(TAIL)
    path.insert(0, path[0] - 0.105 * (path[1] - path[0]).normalized())
    path.append(path[-1] + (path[-1] - path[-2]).normalized() * 0.062)
    names = [f"Tail.{i + 1:02}" for i in range(NTAIL)]
    m.tube(
        path,
        [0, 0.149, 0.138, 0.112, 0.097, 0.087, 0.083, 0.079, 0.074, 0.070, 0.065, 0.061, 0.056, 0.047, 0],
        lambda t: fractions(names, t - 1.5),
        "coat",
        n=20,
        steps=3,
    )
    m.create("03  ·  Inkbrush tail", bank, group, 1)


def spow(x, p):
    return math.copysign(abs(x) ** p, x)


# Continuous head surface shared by the topology, ear placement and facial inlays.
RX = 0.669
RZ = 0.542


def skull(z):
    v = z / RZ
    k = max(0.0, 1 - abs(v) ** 2.27) ** 0.463
    cheek = 1 - 0.052 * v + 0.013 * exp(-(((v + 0.21) / 0.43) ** 2))
    return RX * k * cheek, 0.592 * k, 0.031 * v - 0.009 * exp(-(((v + 0.18) / 0.32) ** 2))


def surface(x, z):
    rx, ry, cy = skull(z)
    return cy - ry * max(0.0, 1 - abs(x / max(rx, 1e-6)) ** 2.25) ** (1 / 2.25)


def head(bank, group):
    m = Mesh()
    # A single cage from the chin to both rounded ear tips. The shared
    # bridge is a shallow arch, with an even bevel through the valley.
    n = 64
    split = 0.182
    for j in range(21):
        z = RZ * sin(-pi / 2 + (pi / 2 + math.asin(split / RZ)) * j / 20)
        rx, ry, cy = skull(z)
        row = []
        for i in range(1 if j == 0 else n):
            a = tau * i / n - pi / 2
            x = rx * spow(cos(a), 2 / 2.25)
            y = cy + ry * spow(sin(a), 2 / 2.25)
            row.append(m.vertex(HEAD + V((x, y, z)), "Head"))
        if j:
            m.seam(row, last, "coat")
        last = row
    bridge = []
    div = 14
    for i in range(1, div):
        t = pi * i / div
        bridge.append(m.vertex(HEAD + V((0, cy + ry * cos(t), split + 0.286 * sin(t))), "Head"))
    shoulders = last
    for s, side in SIDES:
        last = [shoulders[(s * i) % n] for i in range(n // 2 + 1)] + bridge
        # Each half-oval tapers into a soft triangular ear. The outer edges
        # stay full while the inner slope cuts the negative space of the V.
        for z, center, depth, rx, ry, blend in [
            (0.352, 0.351, 0.002, 0.290, 0.382, 0.43),
            (0.473, 0.368, 0.006, 0.260, 0.273, 0.78),
            (0.568, 0.382, 0.010, 0.224, 0.203, 0.96),
            (0.665, 0.393, 0.018, 0.185, 0.179, 1),
            (0.764, 0.401, 0.027, 0.141, 0.139, 1),
            (0.849, 0.408, 0.033, 0.105, 0.114, 1),
            (0.903, 0.412, 0.038, 0.076, 0.080, 1),
            (0.935, 0.414, 0.040, 0.047, 0.055, 1),
            (0.953, 0.416, 0.040, 0, 0, 1),
        ]:
            row = []
            for i in range(len(last) if rx else 1):
                if i <= n // 2:
                    a = (i / (n // 2) - 0.5) * radians(233)
                else:
                    a = radians(116.5 + 127 * (i - n // 2) / div)
                x = rx * cos(a) + center
                y = ry * sin(a) + depth
                target = V((s * x, y, z))
                if blend < 1:
                    seed = m.vertices[([shoulders[(s * j) % n] for j in range(n // 2 + 1)] + bridge)[i]]
                    prev = V(seed) - HEAD
                    target = mix(prev, target, blend)
                    target.z = max(prev.z + 0.058 * blend, prev.z + blend * (z - prev.z) + 0.026)
                w = cubic(clamp((target.z - 0.209) / 0.551))
                row.append(m.vertex(HEAD + target, {"Head": 1 - w, "Ear." + side: w}))
            m.seam(row, last, "coat")
            last = row
    m.create("04  ·  Single crown and listening ears", bank, group, 1)


def primary(bank, group):
    body.create(bank, group)
    tail(bank, group)
    head(bank, group)

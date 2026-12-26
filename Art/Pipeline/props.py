"""Wound yarn and small glints. These meshes are part of the skeletal Actions."""

from math import pi, tau, cos, sin, sqrt
from anatomy import *
from topology import Mesh


def props(bank, group):
    ball = Mesh()
    c = YARN
    r = 0.233
    ball.lens(c, (r, r, r), "Yarn", "wool", n=40, h=22)
    # Several bands cross on different great circles at progressively
    # larger radii, like the last windings on a ball of wool.
    for i, (u, v) in enumerate([(5, 35), (70, -8), (105, 67), (-37, -23), (-62, 68)]):
        angle = M.Rotation(radians(u), 3, "Y") @ M.Rotation(radians(v), 3, "Z")
        for j in range(-3, 4):
            t = j * 0.030
            radius = sqrt((0.228 + i * 0.004) ** 2 - t * t)
            color = "strand" if j % 3 else "wrap"
            for k in range(40):
                a = k * tau / 40
                row = []
                for b in range(8):
                    t0 = tau * b / 8
                    yr = radius + 0.0156 * cos(t0)
                    q = c + angle @ V((t + 0.0156 * sin(t0), yr * cos(a), yr * sin(a)))
                    row.append(ball.vertex(q, "Yarn"))
                if k:
                    ball.seam(row, prev, color)
                else:
                    start = row
                prev = row
            ball.seam(start, prev, color)
    ball.create("Tangerine  ·  yarn", bank, group)
    strand = Mesh()
    pts = [
        (0.018, 0, -0.10),
        (0.142, -0.071, -0.202),
        (0.22, -0.13, -0.229),
        (0.31, -0.161, -0.228),
        (0.426, -0.122, -0.228),
        (0.55, -0.186, -0.23),
        (0.574, -0.159, -0.229),
    ]
    strand.tube(
        [c + V(v) for v in pts],
        [0, 0.019, 0.017, 0.016, 0.015, 0.014, 0],
        "Thread",
        "strand",
        10,
        4,
        ref=UP,
    )
    strand.create("Tangerine  ·  loose end", bank, group)
    for i, center in enumerate(MOTES):
        name = f"Mote.{i + 1:02}"
        m = Mesh()
        for k in range(5):
            z = (0.132, 0.024, 0, -0.024, -0.132)[k]
            row = []
            for j in range(1 if k in (0, 4) else 8):
                a = j * tau / 8
                r = 0 if k in (0, 4) else (0.104 if j % 2 == 0 and k == 2 else 0.033)
                row.append(m.vertex(center + V((r * cos(a), r * sin(a), z)), name))
            if k:
                m.seam(row, last, "star" if i == 1 else "brass")
            last = row
        m.create("Firefly  ·  " + str(i + 1), bank, group)

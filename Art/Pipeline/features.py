"""Amber lens, blink, mouth and dizzy-eye inlays, each bound to the rig."""

from anatomy import *
from sculpt import surface, spow
from topology import Mesh
from math import tau, pi, cos, sin, exp, sqrt


def facepoint(x, z, offset=0.0):
    return HEAD + V((x, surface(x, z) - offset, z))


def almond(
    mesh, x, z, w, h, depth, bone, material, bulge=0, bias=0, uv=False, flash=0, lower=0, n=48, steps=9
):
    # Soft convex patch. Outer edge tucks into the head like an inlaid lens.
    for j in range(steps + 1):
        t = j / steps
        row = []
        for k in range(1 if not j else n):
            a = k * tau / n
            r = t * (1 + flash * (cos(4 * a) - 1) * 0.5)
            u, v = r * cos(a), r * sin(a)
            px = x + u * w * (1 + bias * v)
            pz = z + v * h + lower * u * u
            pt = facepoint(px, pz, depth + bulge * (1 - r * r))
            row.append(mesh.vertex(pt, bone, (0.5 + u * 0.5, 0.5 + v * 0.5) if uv else (0, 0)))
        if j:
            mesh.seam(row, last, material)
        last = row


def eyes(bank, group):
    for s, side in SIDES:
        label = "Eye." + side
        m = Mesh()
        x, z = s * 0.262, -0.055
        # One lens, from the pupil to the dark limbal edge. Inner rings move
        # with the gaze joint while the outer rim remains locked to the socket.
        for j in range(19):
            r = j / 16
            influence = cubic(clamp((1 - r) / 0.535))
            row = []
            for k in range(1 if not j else 56):
                a = k * tau / 56
                u, v = r * cos(a), r * sin(a)
                px = x + u * 0.146
                pz = z + v * 0.148
                depth = 0.039 - 0.027 * r * r if j <= 16 else (0.004 if j == 17 else -0.012)
                pt = facepoint(px, pz, depth)
                row.append(
                    m.vertex(
                        pt,
                        {label: 1 - influence, "Gaze." + side: influence},
                        (0.5 + u * 0.5, 0.5 + v * 0.5),
                    )
                )
            if j:
                m.seam(row, last, "iris" if j <= 16 else "line")
            last = row
        m.create("Honey eye  ·  " + side, bank, group)
        # A spiral of gold uncoils inside the dark pupil during the tumble.
        # Recessing the little tube turns it off without material switching.
        curl = Mesh()
        path, radii = [], []
        for j in range(37):
            a = j / 36
            turn = s * (0.51 + 1.26 * tau * a)
            radius = 0.008 + 0.098 * a
            path.append(facepoint(x + radius * cos(turn), z + radius * sin(turn), -0.124))
            radii.append(0.0145 if 0 < j < 36 else 0.0)
        curl.tube(path, radii, "Swirl." + side, "lid", n=8, steps=1, ref=FWD)
        curl.create("Whirlpool  ·  " + side, bank, group)
        m = Mesh()
        # The gold crescent rolls into place as the iris closes. Hidden in the
        # skull in the neutral pose, so no visibility keyframes are necessary.
        path = [
            facepoint(x + k * 0.139, z - 0.02 + 0.048 * (1 - k * k), -0.135)
            for k in (-1, -0.72, -0.36, 0, 0.36, 0.72, 1)
        ]
        m.tube(path, [0, 0.015, 0.019, 0.020, 0.019, 0.015, 0], "Lid." + side, "lid", n=10, steps=3, ref=UP)
        m.create("Closed eyelid  ·  " + side, bank, group)


def expression(bank, group):
    m = Mesh()
    # Broad bean-shaped open mouth with a small tongue.
    almond(m, 0, -0.281, 0.119, 0.112, -0.087, "Jaw", "mouth", 0.011, bias=0.27, lower=-0.025)
    almond(m, 0, -0.327, 0.084, 0.059, -0.069, "Jaw", "tongue", 0.018, bias=-0.03)
    m.create("Mew", bank, group)


def details(bank, group):
    eyes(bank, group)
    expression(bank, group)

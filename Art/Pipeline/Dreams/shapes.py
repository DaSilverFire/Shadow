"""Parametric solids in the miniature studio. X goes right, Z up, camera toward +Y."""

from collections import Counter
from itertools import pairwise
from math import cos, pi, sin, tau

import numpy as np

V = np.array
NIGHT = "201630"


class Set:
    def __init__(self):
        self.pieces = []

    def put(self, name, points, faces, tones, rough=0.52, glint=0.32, group="body"):
        """Orient closed surfaces outward. Check every edge before handing them to the studio."""
        v = np.asarray(points, dtype=float)
        assert np.isfinite(v).all(), name
        edges = Counter((i, j) for f in faces for i, j in zip(f, f[1:] + f[:1]))
        assert len(set(edges.values())) == 1 and all(
            (j, i) in edges and i != j for i, j in edges
        ), name
        tris = V([(f[0], f[k], f[k + 1]) for f in faces for k in range(1, len(f) - 1)])
        a, b, c = (v[tri] for tri in tris.T)
        normals = np.cross(b - a, c - a)
        assert np.min(np.linalg.norm(normals, axis=1)) > 1.0e-12, name
        volume = np.sum(normals * a) / 6
        assert abs(volume) > 1.0e-8, (name, volume)
        if volume < 0:
            faces = [f[::-1] for f in faces]
        if isinstance(tones, str):
            tones = [tones] * len(faces)
        assert len(tones) == len(faces)
        self.pieces.append([name, v, faces, tones, rough, glint, group])

    def lathe(self, name, rings, color, ends=True, wrap=False, **finish):
        pts, faces, tones = [], [], []
        rows = []
        for ring in rings:
            rows.append(list(range(len(pts), len(pts) + len(ring))))
            pts.extend(ring)
        if wrap:
            rows.append(rows[0])
        for j, (a, b) in enumerate(pairwise(rows)):
            n = max(len(a), len(b))
            for i in range(n):
                k = (i + 1) % n
                if len(a) == 1:
                    face = [a[0], b[k], b[i]]
                elif len(b) == 1:
                    face = [a[i], a[k], b[0]]
                else:
                    face = [a[i], a[k], b[k], b[i]]
                faces.append(face)
                tones.append(color if isinstance(color, str) else color(j, i, n))
        if ends:
            for end in [rows[0][::-1], rows[-1]]:
                if len(end) > 1:
                    faces.append(end)
                    tones.append(
                        color if isinstance(color, str) else color(-1, 0, len(end))
                    )
        self.put(name, pts, faces, tones, **finish)

    def lens(self, name, at, size, tone, warp=None, sides=36, steps=22, **finish):
        rows = []
        for i in range(steps + 1):
            t = -pi / 2 + i * pi / steps
            ring = []
            for j in range(1 if i == 0 or i == steps else sides):
                a = tau * j / sides
                x, y, z = sin(t), cos(t) * cos(a), cos(t) * sin(a)
                if warp:
                    x, y, z = warp(x, y, z)
                ring.append(
                    (at[0] + x * size[0], at[1] + y * size[1], at[2] + z * size[2])
                )
            rows.append(ring)
        self.lathe(name, rows, tone, **finish)

    def tube(self, name, path, radius, color, side=10, closed=False, **finish):
        """Transport an elliptical section along a strand, including the far side."""
        points = V(path)
        rings = []
        prior = None
        for i, pt in enumerate(points):
            n = len(points)
            d = (
                points[(i + 1) % n if closed else min(n - 1, i + 1)]
                - points[(i - 1) % n if closed else max(i - 1, 0)]
            )
            d = d / np.linalg.norm(d)
            if prior is None:
                prior = V((0, 1, 0)) if abs(d[1]) < 0.92 else V((0, 0, 1))
            a = prior - d * np.dot(prior, d)
            a = a / np.linalg.norm(a)
            b = np.cross(d, a)
            prior = a
            r = radius if isinstance(radius, (int, float)) else radius(i / (n - 1))
            rings.append(
                [
                    pt + r * (a * cos(tau * j / side) + b * sin(tau * j / side))
                    for j in range(side)
                ]
            )
        if closed:
            k = min(
                range(side), key=lambda j: np.linalg.norm(rings[0][j] - rings[-1][0])
            )
            rings.append(rings[0][k:] + rings[0][:k])
            # Stitch the seam topologically, including any rotation of the section.
            vertices = np.asarray(rings[:-1]).reshape((-1, 3))
            faces = []
            n = len(rings) - 1
            for i in range(n):

                def index(j, i=i):
                    return ((i + 1) % n) * side + (j + (k if i == n - 1 else 0)) % side

                for j in range(side):
                    faces.append(
                        [
                            i * side + j,
                            i * side + (j + 1) % side,
                            index(j + 1),
                            index(j),
                        ]
                    )
            self.put(name, vertices, faces, color, **finish)
        else:
            self.lathe(name, rings, color, **finish)

    def pad(self, name, points, front, back, bevel, color, rounds=2, **finish):
        """A radiused, solid cutout. The side-wall thickness is independent of its outline."""
        p = V(points, dtype=float)
        if np.sum(p[:, 0] * np.roll(p[:, 1], -1) - p[:, 1] * np.roll(p[:, 0], -1)) < 0:
            p = p[::-1]
        for _ in range(rounds):
            q = np.roll(p, -1, axis=0)
            p = np.stack([0.75 * p + 0.25 * q, 0.25 * p + 0.75 * q], axis=1).reshape(
                (-1, 2)
            )
        d = np.roll(p, -1, axis=0) - np.roll(p, 1, axis=0)
        inward = (
            np.stack([-d[:, 1], d[:, 0]], axis=-1) / np.linalg.norm(d, axis=1)[:, None]
        )
        r = min(bevel, (back - front) * 0.485)
        # Limit the inset near tight bends to avoid self-intersections.
        side = np.roll(p, -1, axis=0) - p
        ds = np.linalg.norm(side, axis=1)
        td = side / ds[:, None]
        bends = np.linalg.norm(td - np.roll(td, 1, axis=0), axis=1)
        radius = np.minimum(r, 0.65 * ds / np.maximum(1.0e-7, bends))
        rings = []
        for flip in (False, True):
            for j in range(6):
                t = (5 - j if flip else j) * pi / 10
                cloud = p + inward * (1 - sin(t)) * radius[:, None]
                y = front + r * (1 - cos(t)) if not flip else back - r * (1 - cos(t))
                rings.append([(x, y, z) for x, z in cloud])
        self.lathe(name, rings, color, **finish)


def curve(a, b, c, d, n=36):
    for i in range(n):
        t = i / (n - 1)
        yield (
            (1 - t) ** 3 * V(a)
            + 3 * t * (1 - t) ** 2 * V(b)
            + 3 * t * t * (1 - t) * V(c)
            + t**3 * V(d)
        )


def tilt(pieces, angle):
    c, s = cos(angle), sin(angle)
    for _, v, *rest in pieces:
        v[:, 1], v[:, 2] = c * v[:, 1] - s * v[:, 2], s * v[:, 1] + c * v[:, 2]

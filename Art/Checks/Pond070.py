"""Offline topology, motion-family and picker checks for the three pond companions.

From the repository root, run python3 -B Art/Checks/Pond070.py Assets/Cats.
Give another Cats path to check staged output against the original Koda rig.
"""

import argparse
import struct
import sys
from pathlib import Path

import numpy as np

sys.dont_write_bytecode = True
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("cats", nargs="?", type=Path, default=Path("Assets/Cats"))
parser.add_argument("--project", type=Path, default=Path.cwd())
args = parser.parse_args()
sys.path.insert(0, str(args.project / "Art/Checks"))
from Wildcats051 import load


def components(points, a, b):
    # Find connected components from real edges. A missing membrane cannot
    # be hidden by adding a detached cap elsewhere in the same draw call.
    roots = np.arange(len(points))
    while True:
        left, right = roots[a], roots[b]
        if np.all(left == right):
            break
        np.minimum.at(roots, np.maximum(left, right), np.minimum(left, right))
        roots = roots[roots]
    return np.unique(roots, return_inverse=True)[1]


def solid(verts, triangles, shells):
    points = verts["co"].astype(float)
    face = triangles.astype(np.int64)
    # Compare both directions on every shared edge, including the shell rim,
    # narrow gill notches and any repeated transitions on a bending tail.
    a = face.ravel()
    b = np.roll(face, -1, axis=1).ravel()
    edges = a * len(points) + b
    assert len(np.unique(edges)) == len(edges)
    assert np.array_equal(np.sort(edges), np.sort(b * len(points) + a))
    assert len(np.unique(a)) == len(points)
    assert len(points) - len(edges) // 2 + len(face) == shells * 2
    x, y, z = points[face].transpose(1, 0, 2)
    area = np.cross(y - x, z - x)
    span = np.linalg.norm(area, axis=1)
    assert span.min() > 1e-8
    groups = components(points, a, b)
    faces = groups[face[:, 0]]
    assert groups.max() + 1 == shells
    vertices_per_shell = np.bincount(groups)
    assert np.array_equal(vertices_per_shell * 2 - 4, np.bincount(faces))
    # Check each constituent volume independently. A reversed small
    # solid would otherwise be masked by an outward main hull.
    volumes = np.bincount(faces, weights=np.sum(area * x, axis=1))
    assert np.all(volumes > 1.0e-9), volumes.min()
    normals = verts["n"].astype(float)
    assert np.max(abs(np.linalg.norm(normals, axis=1) - 1)) < 1e-5
    agreement = np.sum(normals[face].mean(axis=1) * area, axis=1) / span
    assert agreement.min() > 0, (agreement < 0).sum()
    return float(agreement.min())


def check(root, donor, name, family, digits):
    bones, code, part = load(root / (name + ".cat"))
    assert code == family and bones == donor[0]
    body, body_indices = part(0)
    assert not np.array_equal(body_indices, donor[2](0)[1])
    # All four new limbs meet their own hand-shaped palm and rays.
    # The sole inlays retain the original joints, positions and UVs.
    assert np.array_equal(part(-1)[0], donor[2](-1)[0])
    assert np.array_equal(part(-1)[1], donor[2](-1)[1])
    xyz = body["co"]
    groups = components(xyz, body_indices.ravel(), np.roll(body_indices, -1, axis=1).ravel())
    sizes = np.bincount(groups)
    digit = sizes[groups] == 282
    for n, bone in zip(digits, [19, 22, 26, 30]):
        foot = body["bone"][:, 0] == bone
        assert np.count_nonzero(foot & digit) == 282 * n
        assert np.all(body["w"][foot & digit, 0] == 255)
        palm = xyz[foot & ~digit]
        assert 0.003 < palm[:, 2].min() < 0.009
        assert np.ptp(xyz[foot & digit, 0]) > 0.32
    head = part(2)[0]
    if name == "Shelly":
        # Foundation, rolled rim and 13 separately lofted dome plates.
        plates = (groups >= 2) & (groups <= 14)
        assert len(np.unique(groups[plates])) == 13
        assert np.all(body["bone"][plates, 0] == 2)
        assert xyz[plates, 2].max() > 1.89
        assert np.ptp(xyz[groups == 1, 0]) > 1.60
        assert np.min(part(2)[0]["co"][:, 1]) < -1.498
    if name == "Lotus":
        assert set(head["bone"][:, 0]) == {5, 7, 12}
        assert np.ptp(head["co"][:, 0]) > 2.31
        head_tri = part(2)[1]
        head_part = components(head, head_tri.ravel(), np.roll(head_tri, -1, axis=1).ravel())
        assert np.count_nonzero(np.bincount(head_part) == 74) == 72
        skull = head["co"][head_part == 0]
        assert np.ptp(skull[:, 0]) > 2 * np.ptp(skull[:, 2])
        # The two inset glossy lenses stay high on the broad head.
        # Their offsets preserve clearance above the curved lip at rest.
        for lens in (6, 8):
            eye = part(lens)[0]["co"]
            assert 0.45 < abs(eye[:, 0].mean()) < 0.476
            assert 0.29 < np.ptp(eye[:, 0]) < 0.32
            assert eye[:, 2].min() > 1.40
            assert eye[:, 2].max() < 1.72

    if name == "Kiwi":
        assert np.ptp(part(6)[0]["co"][:, 2]) > 0.35
        assert abs(part(6)[0]["co"][:, 0].mean()) > 0.56
    # Trunk, four articulated limbs, digit fans and turtle carapace.
    # Lotus carries a skull and six stems with twelve branches apiece.
    count = 5 + sum(digits) + (14 if name == "Shelly" else 0)
    solids = (count, 1, 79 if name == "Lotus" else 1, 1)
    minima = [solid(*part(i), total) for i, total in enumerate(solids)]
    icon = (root / (name + ".png")).read_bytes()
    assert icon[:8] == b"\x89PNG\r\n\x1a\n"
    assert struct.unpack_from(">II", icon, 16) == (144, 144)
    print(
        name,
        "family",
        code,
        "digits",
        sum(digits),
        "solids",
        sum(solids),
        "minimum face alignment",
        round(min(minima), 4),
        "portrait 144px",
    )


if __name__ == "__main__":
    donor = load(args.project / "Assets/Cats/Koda.cat")
    check(args.cats, donor, "Lotus", 6, (4, 4, 5, 5))
    check(args.cats, donor, "Kiwi", 7, (5, 5, 5, 5))
    check(args.cats, donor, "Shelly", 11, (4, 4, 4, 4))

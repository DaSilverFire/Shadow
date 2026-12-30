"""Verify Playroom models, picker portraits and the articulated quill contacts.

Use python3 -B Art/Checks/Playroom070.py [folder/with/Cats/files] from the project.
"""

import argparse
import struct
from pathlib import Path

import numpy as np
from Wildcats051 import load

LOCK = 38
TOE = 112
HAIR = 86
PETS = {
    "Oat": 11,
    "Clove": 11,
    "Nimbus": 8,
    "Lilac": 8,
    "Burr": 10,
    "Posy": 10,
}


def dot(a, b):
    return np.einsum("ij,ij->i", a, b)


def closed(vertices, triangles):
    """Every triangle must face out and all directed edges must pair up."""
    p = vertices["co"].astype(float)
    f = triangles.astype(np.int64)
    start, end = f.ravel(), np.roll(f, -1, axis=1).ravel()
    forward = start * len(p) + end
    assert np.unique(forward).size == forward.size
    assert np.array_equal(np.sort(forward), np.sort(end * len(p) + start))
    assert np.unique(start).size == len(p)
    assert len(p) - len(start) // 2 + len(f) == 2
    x, y, z = p[f].transpose(1, 0, 2)
    axis = np.cross(y - x, z - x)
    area = np.linalg.norm(axis, axis=1)
    assert area.min() > 1e-8 and dot(x, axis).sum() > 0
    normals = vertices["n"].astype(float)
    assert np.max(np.abs(np.linalg.norm(normals, axis=1) - 1)) < 1e-5
    alignment = dot(normals[f].mean(axis=1), axis) / area
    assert alignment.min() > 0, "normal points into surface"
    return alignment.min()


def inside(surface, triangles, point):
    a, b, c = (surface["co"][triangles].astype(float) - point).transpose(1, 0, 2)
    x, y, z = np.linalg.norm(np.stack((a, b, c)), axis=2)
    determinant = dot(a, np.cross(b, c))
    denominator = x * y * z + dot(a, b) * z + dot(b, c) * x + dot(c, a) * y
    return abs(np.arctan2(determinant, denominator).sum() - 2 * np.pi) < 1e-5


def inspect_part(v, f, shells):
    # Construction order is deterministic. The donor region precedes all
    # decorations, including webbing, digits and individual swept fur locks.
    n = len(v) - sum(shells)
    m = len(f) - sum(2 * k - 4 for k in shells)
    assert n > 0 and m > 0
    assert f[:m].max() < n
    base = v[:n]
    minimum = closed(base, f[:m])
    start, at = n, m
    order = np.argsort(base["co"][:, 0])
    xs = base["co"][order, 0]
    for k in shells:
        shell = v[start : start + k]
        tri = f[at : at + 2 * k - 4].astype(np.int64) - start
        assert tri.min() == 0 and tri.max() == k - 1
        minimum = min(minimum, closed(shell, tri))
        for field in ("bone", "w"):
            assert (shell[field] == shell[0][field]).all()
        if k == LOCK:
            # The second hexagonal cross-section encloses a vertex of
            # the original body, skull or plume carrying the same weights.
            root = shell["co"][7:13].astype(float).mean(axis=0)
            a, b = np.searchsorted(xs, [root[0] - 1.0e-5, root[0] + 1.0e-5])
            picks = order[a:b]
            delta = np.sum((base["co"][picks] - root) ** 2, axis=1)
            j = picks[np.argmin(delta)]
            assert delta.min() < 1.0e-11, "misplaced root"
            for field in ("bone", "w"):
                assert np.array_equal(base[field][j], shell[field][0]), "detached root"
            assert inside(shell, tri, base["co"][j])
        else:
            assert k in (TOE, HAIR)
            root = shell["co"][0]
            assert inside(base, f[:m], root), "detail root outside skin"
        at += 2 * k - 4
        start += k
    return minimum


def check(folder, name, code, donor, mesh_only=False):
    joints, family, part = load(folder / (name + ".cat"))
    assert joints == donor[0] and code == family
    v, f = part(0)
    base, faces = donor[2](0)
    assert np.array_equal(f[: len(faces)], faces)
    soles = base["co"][:, 2] < 0.165
    assert np.array_equal(v[: len(base)]["co"][soles], base["co"][soles])
    assert np.array_equal(part(-1)[0], donor[2](-1)[0])
    front, hind, web = {11: (4, 3, 1), 8: (4, 4, 0), 10: (5, 5, 0)}[code]
    digits = 2 * (front + hind)
    toes = digits + 4 * web
    feet = v[len(base) : len(base) + toes * TOE]["bone"][:, 0]
    for bone, count in zip((19, 22, 26, 30), (front, front, hind, hind)):
        assert np.count_nonzero(feet == bone) == (count + web) * TOE
    arms = [TOE] * toes
    plume = []
    head = []
    if code == 8:
        plume = [LOCK] * 252
        head = [HAIR] * 6
        whiskers = part(2)[0][-6 * HAIR :]["co"]
        nose = part(3)[0]["co"]
        assert whiskers[:, 1].min() - nose[:, 1].min() > 0.055
        assert np.ptp(whiskers[:, 0]) > 1.68
    if code == 10:
        arms += [LOCK] * 654
        head = [LOCK] * 276
    assert len(v) == len(base) + sum(arms)
    desc = (arms, plume, head, [])
    minimum = min(inspect_part(*part(i), row) for i, row in enumerate(desc))
    portrait = folder / (name + ".png")
    if not mesh_only:
        png = portrait.read_bytes()
        assert png[:8] == b"\x89PNG\r\n\x1a\n" and struct.unpack_from(">II", png, 16) == (144, 144)
    print(
        name,
        "family",
        family,
        "closed solids",
        4 + sum(map(len, desc)),
        "digits",
        digits,
        "webs",
        web * 4,
        "whiskers",
        head.count(HAIR),
        "anchored locks",
        arms.count(LOCK) + len(plume) + head.count(LOCK),
        "minimum face alignment",
        round(float(minimum), 4),
        flush=True,
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", nargs="?", type=Path, default=Path("Assets/Cats"))
    parser.add_argument("--project", type=Path, default=Path.cwd())
    parser.add_argument(
        "--mesh-only",
        action="store_true",
        help="Check staged meshes before rendering their picker portraits",
    )
    args = parser.parse_args()
    donor = load(args.project / "Assets/Cats/Koda.cat")
    for name, code in PETS.items():
        check(args.folder, name, code, donor, args.mesh_only)

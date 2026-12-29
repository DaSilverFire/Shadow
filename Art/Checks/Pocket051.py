"""Check the revised small-animal meshes, anchors, timing and icon dimensions."""

import argparse
import struct
import sys
from pathlib import Path

import numpy as np
from Wildcats051 import load, root

sys.path.insert(0, str(root / "Art/Pipeline/Animals"))
from coats import SMALL
from sculpt import SPECIES


def movement(path):
    raw = path.read_bytes()
    start = 128
    return raw[start : start + struct.unpack_from("<I", raw, 108)[0]]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("source", type=Path, nargs="?", default=root / "Assets/Cats")
    ap.add_argument("--previous", type=Path, help="Optional original 0.5.0 .cat files")
    args = ap.parse_args()
    assert len(SMALL) == 18
    ref = load(root / "Assets/Cats/Koda.cat")
    neutral = ref[2](0)[0]
    contact = neutral["co"][:, 2] < 0.165
    for name, d in SMALL.items():
        file = args.source / (name + ".cat")
        bind, family, part = load(file)
        assert family == SPECIES[d.species] and bind == ref[0], name
        assert np.array_equal(part(-1)[0], ref[2](-1)[0])
        trunk = part(0)[0]
        assert len(trunk) == len(neutral)
        assert np.array_equal(trunk["co"][contact], neutral["co"][contact])
        head, tri = part(2)
        edges = np.sort(np.column_stack((tri.ravel(), np.roll(tri, -1, axis=1).ravel())), axis=1)
        assert (np.unique(edges, axis=0, return_counts=True)[1] == 2).all(), name
        assert {5, 7, 12}.issubset(set(head["bone"][:, 0])), name
        width = np.ptp(head["co"][:, 0])
        height = head["co"][:, 2].max()
        size = np.ptp(trunk["co"], axis=0)
        plume = np.ptp(part(1)[0]["co"], axis=0)
        if d.species == "ferret":
            assert width < 1.3 and size[1] > 2.51 and height < 2.00
        if d.species == "squirrel":
            assert 1.19 < width < 1.37 and height < 2.15 and plume[2] > 1.40
        if d.species == "hamster":
            assert width > 1.48 and size[1] < 1.85 and plume[2] < 0.18
        if d.species == "guineaPig":
            assert width > 1.66 and height < 2 and plume.max() < 0.10
        png = file.with_suffix(".png").read_bytes()
        assert png[:8] == b"\x89PNG\r\n\x1a\n" and struct.unpack_from(">II", png, 16) == (144, 144)
        if args.previous:
            prior = args.previous / file.name
            assert movement(file) == movement(prior), name
        print(name, d.breed, "sealed crown, stable paw contacts and correct family")


if __name__ == "__main__":
    main()

"""Offline validation of the three big cat templates and their picker portraits."""

import argparse
import struct
import sys
import zlib
from pathlib import Path

import numpy as np

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / "Art/Pipeline/Animals"))
from sculpt import VERTEX


def load(path):
    raw = path.read_bytes()
    assert raw[:8] == b"SHDWCAT1"
    assert raw[16:48].strip(b"\0").decode() == path.stem
    assert zlib.crc32(raw[128:]) == struct.unpack_from("<I", raw, 12)[0]
    n, takes, lanes, _, nv, ni, npart, _, _, _, *offset = struct.unpack_from("<20I", raw, 48)
    assert (n, takes, lanes) == (48, 59, 139)
    payload = raw[128:]
    joints = payload[: offset[3]]
    family = struct.unpack_from("<I", payload, offset[3] + 76)[0]
    vertices = np.frombuffer(payload, VERTEX, nv, offset[5])
    assert np.isfinite(vertices["co"]).all() and np.isfinite(vertices["n"]).all()
    assert np.all(vertices["w"].sum(axis=1) == 255)
    assert np.max(vertices["bone"]) < n
    indices = np.frombuffer(payload, "<u4", ni, offset[6])
    assert indices.max() < nv
    regions = np.frombuffer(payload, "<u4", npart * 4, offset[7]).reshape(-1, 4)

    def part(index):
        start, size = regions[index, :2]
        group = indices[start : start + size]
        return vertices[group.min() : group.max() + 1], (group - group.min()).reshape(-1, 3)

    return joints, family, part


def check(folder, name, original, portraits):
    joints, family, part = load(folder / (name + ".cat"))
    assert joints == original[0] and family == 0
    body, _ = part(0)
    reference, _ = original[2](0)
    assert len(body) == len(reference)
    sole = reference["co"][:, 2] < 0.165
    assert np.array_equal(body["co"][sole], reference["co"][sole])
    assert np.array_equal(part(-1)[0], original[2](-1)[0])
    crown, faces = part(2)
    edges = np.sort(np.stack((faces.ravel(), np.roll(faces, -1, axis=1).ravel()), axis=1), axis=1)
    assert np.all(np.unique(edges, axis=0, return_counts=True)[1] == 2)
    assert all((crown["bone"][:, 0] == bone).any() for bone in (5, 7, 12))
    half = np.max(np.abs(crown["co"][:, 0]))
    height = np.max(crown["co"][:, 2])
    if name == "Leo":
        assert half > 0.92 and height > 2.19
    if name == "Sola":
        assert 0.78 < half < 0.85 and 2.14 < height < 2.18
    if name == "Lumi":
        assert 0.79 < half < 0.85 and 2.08 < height < 2.14
    if portraits:
        icon = (portraits / (name + ".png")).read_bytes()
        assert icon[:8] == b"\x89PNG\r\n\x1a\n" and struct.unpack_from(">II", icon, 16) == (
            144,
            144,
        )
    print(
        name,
        "family",
        family,
        "closed crown",
        len(faces),
        "triangles",
        int(sole.sum()),
        "planted vertices",
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("source", type=Path, default=root / "Assets/Cats", nargs="?")
    parser.add_argument("--portraits", type=Path)
    args = parser.parse_args()
    reference = load(root / "Assets/Cats/Pebble.cat")
    for name in ("Sola", "Lumi", "Leo"):
        check(args.source, name, reference, args.portraits)

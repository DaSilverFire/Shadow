#!/usr/bin/env python3
"""Validate the approved two-layer furniture renders before bundling them."""
import hashlib
import json
from pathlib import Path
import shutil
import struct
import sys

HERE = Path(__file__).resolve().parent
SOURCE = HERE.parents[1] / "Living"
FILES = {f"{index}-{layer}.png" for index in range(1, 7) for layer in ("back", "front")}


def inventory(folder):
    hashes = {}
    for name in sorted(FILES):
        path = folder / name
        if not path.is_file() or path.is_symlink():
            raise ValueError(f"Missing furniture layer {name}")
        data = path.read_bytes()
        if (data[:16] != b"\x89PNG\r\n\x1a\n\x00\x00\x00\rIHDR" or
                struct.unpack_from(">IIBB", data, 16) != (512, 512, 8, 6)):
            raise ValueError(f"Expected a 512 by 512 RGBA PNG for {name}")
        if any(fragment in data for fragment in (b"/Users/", b"/home/", b"/var/folders/")):
            raise ValueError(f"Remove local paths from {name}")
        hashes[name] = hashlib.sha256(data).hexdigest()
    return hashes


def stage(target):
    approved = json.loads((HERE / "files.json").read_text(encoding="utf-8"))
    if inventory(SOURCE) != approved:
        raise ValueError("Furniture art does not match the render inventory")
    target.mkdir(parents=True, exist_ok=False)
    for name in sorted(FILES):
        shutil.copyfile(SOURCE / name, target / name)
    if inventory(target) != approved:
        raise ValueError("Copied furniture differs from approved renders")
    print("Verified 6 furnishings with separate back and front layers")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("Usage: stage.py FRESH_LIVING_DIR")
    stage(Path(sys.argv[1]))

#!/usr/bin/env python3
"""Validate and copy only the catalogued, self-contained room art into a fresh bundle."""
import hashlib
import json
from pathlib import Path
import shutil
import sys

ROOT = Path(__file__).resolve().parents[2] / "Rooms"
ROLES = dict(sunroom=(3840, 1200), coast=(3840, 1200), orchard=(3840, 1200),
             alpine=(3840, 1200), pond=(3840, 1200), alcove=(1920, 1200), accents=(832, 520))

def expected():
    return {
        f"{key}-{light}." + ("png" if key in ("alcove", "accents") else "jpg"): size
        for key, size in ROLES.items() for light in ("day", "night")
    }

def inventory(folder):
    rows = {}
    for file, size in expected().items():
        path = folder / file
        if path.is_symlink() or not path.is_file():
            raise ValueError(f"Missing room art: {file}")
        data = path.read_bytes()
        if not data.startswith(b"\x89PNG" if file.endswith('.png') else b"\xff\xd8"):
            raise ValueError(f"Wrong image container: {file}")
        if any(tag in data for tag in (b"/Users/", b"/home/", b"/var/folders/")):
            raise ValueError(f"Remove workstation paths from {file}")
        rows[file] = dict(width=size[0], height=size[1], bytes=len(data),
                          sha256=hashlib.sha256(data).hexdigest())
    return rows

def stage(target):
    approved = json.loads((ROOT.parent / "Pipeline/Rooms/files.json").read_text())
    if inventory(ROOT) != approved:
        raise ValueError("Check the render inventory before staging this set")
    target.mkdir(parents=True, exist_ok=False)
    for file in expected():
        shutil.copyfile(ROOT / file, target / file)
    if inventory(target) != approved:
        raise ValueError("Staged rooms differ from approved renders")
    print("Verified",len(approved),"3D renders,",sum(v["bytes"] for v in approved.values()),"bytes")

if __name__=="__main__":
    if len(sys.argv)!=2:
        raise SystemExit("Usage: stage.py FRESH_ROOMS_DIR")
    stage(Path(sys.argv[1]))

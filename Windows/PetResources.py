"""Keep the Windows model and portrait IDs together with older shared packers."""
from pathlib import Path
import struct
import sys


def river_ids(folder, manifest):
    # The shared packer validates SHDWCAT1 and the idle row. Older versions
    # fall back to the rig bit for families introduced after raccoons.
    labels = {}
    for model in folder.glob("*.cat"):
        with model.open("rb") as f:
            f.seek(100)
            table, = struct.unpack("<I", f.read(4))
            f.seek(128 + table + 72)
            rig, family = struct.unpack("<II", f.read(8))
        if rig & 1 and family in (6, 7):
            stem = model.stem.upper()
            labels[f"PET1_{stem}"] = f"PET{family}_{stem}"
    if labels:
        source = manifest.read_text()
        rows = []
        for row in source.splitlines(keepends=True):
            name, rest = row.split(" ", 1)
            rows.append(labels.get(name, name) + " " + rest)
        result = "".join(rows)
        if result != source:
            manifest.write_text(result)


if __name__ == "__main__":
    river_ids(Path(sys.argv[1]), Path(sys.argv[2]))

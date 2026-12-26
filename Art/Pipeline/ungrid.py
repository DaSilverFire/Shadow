"""Unpack orthographic view grids without resampling. Supports partial batches."""

import argparse, json, sys
from pathlib import Path
from PIL import Image
from angles import plates


def extract(src, dst, ready=False, force=False):
    descriptor = (src / "render.json").read_bytes()
    info = json.loads(descriptor)
    if not info.get("grid"):
        raise ValueError("Expected a Blender --grid export")
    dst.mkdir(exist_ok=True, parents=True)
    output = dst / "render.json"
    if output.exists() and output.read_bytes() != descriptor:
        raise ValueError("Use a fresh working directory")
    output.write_bytes(descriptor)
    side = info["renderSide"]
    count = 0
    for clip in info["clips"]:
        key = clip["key"]
        for suffix, headings in plates(clip):
            folders = [dst / key / info["names"][h] for h in headings]
            for path in folders:
                path.mkdir(parents=True, exist_ok=True)
            for i in range(clip["frames"]):
                plate = src / key / f"{i:03d}{suffix}.png"
                name = f"{i:03d}.png"
                if ready and not plate.is_file():
                    continue
                if not force and all((path / name).exists() for path in folders):
                    continue
                with Image.open(plate) as im:
                    assert im.mode == "RGBA" and im.size == (side * 4, side * (len(folders) // 4)), plate
                    for j, path in enumerate(folders):
                        x, y = j % 4 * side, j // 4 * side
                        cell = im.crop((x, y, x + side, y + side))
                        box = cell.getbbox()
                        assert box and min(box[0], box[1], side - box[2], side - box[3]) >= 5, (
                            plate,
                            j,
                            box,
                        )
                        temp = path / "cell.partial"
                        cell.save(temp, "PNG", compress_level=1)
                        temp.replace(path / name)
                        count += 1
        print(key, count, flush=True)


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("source", type=Path)
    p.add_argument("output", type=Path)
    p.add_argument("--ready", action="store_true")
    p.add_argument("--force", action="store_true")
    a = p.parse_args()
    extract(a.source, a.output, a.ready, a.force)

"""Turn finished multi-view plates straight into sprite sheets, several at once.
The pixels are identical to unpacking every cell first with ungrid.py."""

import argparse, io, json, os, sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from PIL import Image
import angles, finish, pack

SIDE = 384


def sheet(job):
    plates, out, index, heading = job
    info = json.loads((plates / "render.json").read_text())
    man = pack.descriptor(info, SIDE)
    clip, c = info["clips"][index], man["clips"][index]
    side = info["renderSide"]
    suffix, hs = next((s, h) for s, h in angles.plates(clip) if heading in h)
    x, y = hs.index(heading) % 4 * side, hs.index(heading) // 4 * side
    canvas = Image.new("RGBA", (SIDE * c["columns"], SIDE * c["rows"]))
    for i in range(c["frames"]):
        with Image.open(plates / c["key"] / f"{i:03d}{suffix}.png") as im:
            assert im.mode == "RGBA" and im.size == (side * 4, side * (len(hs) // 4)), (c["key"], i)
            raw = io.BytesIO()
            im.crop((x, y, x + side, y + side)).save(raw, "PNG", compress_level=0)
        raw.seek(0)
        cell = finish.render(raw, info, clip, heading, i, SIDE)
        canvas.paste(cell, (i % c["columns"] * SIDE, i // c["columns"] * SIDE))
    folder = out / c["key"]
    folder.mkdir(parents=True, exist_ok=True)
    temp = folder / (man["names"][heading] + ".partial")
    canvas.save(temp, "PNG", compress_level=5)
    temp.replace(folder / (man["names"][heading] + ".png"))


def main(argv):
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("plates", type=Path)
    p.add_argument("sheets", type=Path)
    p.add_argument("--header", type=Path)
    p.add_argument("--only", nargs="+")
    p.add_argument("--workers", type=int, default=max(1, min(6, (os.cpu_count() or 2) // 2)))
    a = p.parse_args(argv)
    info = json.loads((a.plates / "render.json").read_text())
    man = pack.descriptor(info, SIDE)
    a.sheets.mkdir(parents=True, exist_ok=True)
    (a.sheets / "clips.json").write_text(json.dumps(man, indent=2) + "\n")
    if a.header:
        pack.header(man, a.header)
    jobs = [
        (a.plates, a.sheets, i, h)
        for i, c in enumerate(info["clips"])
        if not a.only or c["key"] in a.only
        for h in c["headings"]
    ]
    with ProcessPoolExecutor(a.workers) as pool:
        for _ in pool.map(sheet, jobs):
            pass
    print("Built", len(jobs), "sheets")


if __name__ == "__main__":
    main(sys.argv[1:])

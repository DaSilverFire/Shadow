"""Pack transparent Blender renders as PNG sheets and a seekable frame store.

No GIF/video decoder and no texture pages in RAM at runtime. Offsets point to
ordinary lossless PNGs, trimmed to alpha bounds, with a per-cell draw offset.
The standalone sheets retain the entire common tile and the same ground pivot.
"""

import argparse, json, math, struct, sys, os, io, zlib
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from PIL import Image
from finish import render

HEADER = struct.Struct("<8sIIII")
ENTRY = struct.Struct("<IIHHHH")


def descriptor(info, side):
    clips = []
    first = 0
    for row in info["clips"]:
        clip = {k: v for k, v in row.items() if k != "shadows"}
        clip["offset"] = first
        clip["columns"] = min(8, clip["frames"])
        clip["rows"] = (clip["frames"] + clip["columns"] - 1) // clip["columns"]
        first += clip["frames"] * len(clip["headings"])
        clips.append(clip)
    return dict(
        schema=1,
        side=side,
        pivot=info["pivot"],
        elevation=info["elevation"],
        worldWidth=info["worldWidth"],
        names=info["names"],
        cells=first,
        clips=clips,
    )


def signature(man):
    message = json.dumps(man, sort_keys=True, separators=(",", ":")).encode()
    return zlib.crc32(message)


def header(man, path):
    # Stable order for the shared motion controller and both native inspectors.
    lines = [
        "// Generated from the saved Blender actions by Art/Pipeline/pack.py",
        "static constexpr uint32_t manifestChecksum = " + str(signature(man)) + "u;",
        f"static constexpr unsigned tileSide = {man['side']};",
        f"static constexpr unsigned spriteCount = {man['cells']};",
        f"static constexpr double pivotY = {man['pivot'][1]:.12f};",
        "static constexpr SCClipInfo clips[] = {",
    ]
    for c in man["clips"]:
        lines.append(
            '    {"%s", "%s", "%s", %.9f, %d, %d, %d, %d},'
            % (
                c["key"],
                c["title"],
                c["category"],
                c["seconds"],
                c["frames"],
                len(c["headings"]),
                c["offset"],
                int(c["loop"]),
            )
        )
    lines += ["};", ""]
    path.parent.mkdir(exist_ok=True, parents=True)
    path.write_text("\n".join(lines))


def make_sheet(raw, root, info, man, clip, c, h):
    side = man["side"]
    name = man["names"][h]
    folder = root / c["key"]
    folder.mkdir(exist_ok=True, parents=True)
    target = folder / (name + ".png")
    sheet = Image.new("RGBA", (side * c["columns"], side * c["rows"]))
    for j in range(c["frames"]):
        f = raw / c["key"] / name / f"{j:03d}.png"
        if not f.is_file():
            raise FileNotFoundError(str(f))
        cell = render(f, info, clip, h, j, side)
        sheet.paste(cell, ((j % c["columns"]) * side, (j // c["columns"]) * side))
    temp = target.with_suffix(".partial")
    sheet.save(temp, format="PNG", compress_level=5)
    temp.replace(target)


def sprites(args):
    src = args.source.resolve()
    root = args.output.resolve()
    info = json.loads((src / "render.json").read_text())
    man = descriptor(info, args.side)
    root.mkdir(exist_ok=True, parents=True)
    catalog = root / "clips.json"
    if args.resume and catalog.exists() and json.loads(catalog.read_bytes()) != man:
        raise ValueError("Choose a new sheet directory for this set of clips.")
    if args.header:
        header(man, args.header)
    (root / "clips.json").write_text(json.dumps(man, indent=2) + "\n")
    if args.catalog_only:
        return
    for c, clip in zip(man["clips"], info["clips"]):
        if args.only and c["key"] not in args.only:
            continue
        for h in c["headings"]:
            target = root / c["key"] / (man["names"][h] + ".png")
            if args.resume and target.is_file():
                continue
            if args.ready and any(
                not (src / c["key"] / man["names"][h] / f"{j:03d}.png").is_file()
                for j in range(c["frames"])
            ):
                continue
            make_sheet(src, root, info, man, clip, c, h)
        print("Sheets", c["key"], flush=True)


def store_sheet(job):
    """One heading of one clip: trimmed PNGs, their boxes, and how far the art
    itself reaches from the pivot, ignoring the soft shadow under it."""
    path, frames, columns, rows, side, pivot = job
    out, reach = [], [0.0, 0.0, 0.0, 0.0]
    with Image.open(path) as im:
        assert im.mode == "RGBA" and im.size == (columns * side, rows * side), path
        for j in range(frames):
            x, y = (j % columns) * side, (j // columns) * side
            frame = im.crop((x, y, x + side, y + side))
            l, t, r, b = frame.getbbox()
            assert min(l, t, side - r, side - b) > 0, (path, j)
            raw = io.BytesIO()
            frame.crop((l, t, r, b)).save(raw, "PNG", compress_level=4)
            out.append((raw.getvalue(), l, t, r - l, b - t))
            solid = frame.getchannel("A").point(lambda a: 255 if a > 90 else 0).getbbox()
            px, py = pivot[0] * side, pivot[1] * side
            for k, v in enumerate((px - solid[0], py - solid[1], solid[2] - px, solid[3] - py)):
                reach[k] = max(reach[k], v / side)
    return out, reach


def make_store(root, out, edges=None, workers=None):
    man = json.loads((root / "clips.json").read_text())
    n, side = man["cells"], man["side"]
    tmp = out.with_suffix(".partial")
    out.parent.mkdir(exist_ok=True, parents=True)
    jobs = [
        (root / c["key"] / (man["names"][h] + ".png"), c["frames"], c["columns"], c["rows"], side, man["pivot"])
        for c in man["clips"]
        for h in c["headings"]
    ]
    workers = workers or max(1, min(6, (os.cpu_count() or 2) // 2))
    index, reaches = [], {}
    with tmp.open("wb") as stream, ProcessPoolExecutor(workers) as pool:
        stream.write(HEADER.pack(b"SHDWSPR1", n, side, ENTRY.size, signature(man)))
        stream.seek(HEADER.size + n * ENTRY.size)
        sheets = pool.map(store_sheet, jobs)
        for c in man["clips"]:
            assert len(index) == c["offset"]
            for h in c["headings"]:
                frames, reaches[c["key"], h] = next(sheets)
                for data, l, t, w, hh in frames:
                    index.append(ENTRY.pack(stream.tell(), len(data), l, t, w, hh))
                    stream.write(data)
            print("Packed", c["title"], len(index), "frames", flush=True)
        assert len(index) == n
        stream.seek(HEADER.size)
        stream.write(b"".join(index))
    tmp.replace(out)
    if edges:
        write_edges(man, reaches, edges)


def write_edges(man, reaches, path):
    """Left, top, right and bottom reach from the pivot in thousandths of a tile,
    for eight directions. Each covers every drawn angle nearer to it."""
    lines = [
        "// Generated from the packed sprites by Art/Pipeline/pack.py",
        "static constexpr uint16_t edges[SCClipCount][8][4] = {",
    ]
    for c in man["clips"]:
        rows = []
        for d in range(8):
            near = [r for (k, h), r in reaches.items() if k == c["key"] and abs((h - d * 4 + 16) % 32 - 16) <= 2]
            rows.append("{%s}" % ", ".join(str(math.ceil(max(v) * 1000)) for v in zip(*near)))
        lines.append("    {%s}, // %s" % (", ".join(rows), c["key"]))
    lines += ["};", ""]
    path.write_text("\n".join(lines))


def main(argv):
    parser = argparse.ArgumentParser()
    sub = parser.add_subparsers(dest="job", required=True)
    p = sub.add_parser("sheets")
    p.add_argument("source", type=Path)
    p.add_argument("output", type=Path)
    p.add_argument("--header", type=Path)
    p.add_argument("--side", type=int, default=384)
    p.add_argument("--only", nargs="+")
    p.add_argument("--catalog-only", action="store_true")
    p.add_argument("--resume", action="store_true")
    p.add_argument("--ready", action="store_true", help="Skip any incomplete directions")
    q = sub.add_parser("store")
    q.add_argument("sheets", type=Path)
    q.add_argument("output", type=Path)
    q.add_argument("--edges", type=Path, help="Also write each clip's reach for the motion controller")
    q.add_argument("--workers", type=int)
    args = parser.parse_args(argv)
    if args.job == "store":
        make_store(args.sheets, args.output, args.edges, args.workers)
    else:
        sprites(args)


if __name__ == "__main__":
    main(sys.argv[1:])

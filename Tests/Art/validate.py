#!/usr/bin/env python3
"""Check every sheet, coordinate, timeline and length. With --bank, reconstruct
each trimmed sprite into its full cell and compare every visible byte to source.
"""

import argparse, hashlib, io, json, os, sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from PIL import Image
import numpy as np

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "Art" / "Pipeline"))
from pack import signature, ENTRY, HEADER


def compare(data, bank, offset, side, cell):
    off, size, x, y, w, h = ENTRY.unpack(data)
    assert off == offset and size > 64
    assert (x, y, x + w, y + h) == cell.getbbox()
    with Image.open(io.BytesIO(bank.read(size))) as img:
        assert img.size == (w, h) and img.mode == "RGBA"
        assert img.tobytes() == cell.crop((x, y, x + w, y + h)).tobytes()
    return offset + size


def check_sheet(job):
    name, c, side, store, first = job
    key, length = c["key"], c["frames"]
    if store:
        bank = store.open("rb")
        bank.seek(HEADER.size + first * ENTRY.size)
        records = [bank.read(ENTRY.size) for _ in range(length)]
        offset = start = ENTRY.unpack(records[0])[0]
        bank.seek(offset)
    with Image.open(name) as sheet:
        assert sheet.size == (side * c["columns"], side * c["rows"]) and sheet.mode == "RGBA", (name, sheet.size)
        distinct, centers, border = set(), [], side
        for f in range(length):
            x, y = (f % c["columns"]) * side, (f // c["columns"]) * side
            cell = sheet.crop((x, y, x + side, y + side))
            bounds = cell.getbbox()
            assert bounds and min(bounds[0], bounds[1], side - bounds[2], side - bounds[3]) > 0, (name, f, bounds)
            distinct.add(hashlib.sha256(cell.crop(bounds).tobytes() + str(bounds).encode()).digest())
            yy, xx = np.nonzero(np.asarray(cell)[:, :, 3] > 140)
            assert len(xx) > 1350, (name, f, "very small opaque area")
            border = min(border, int(min(xx.min(), yy.min(), side - 1 - xx.max(), side - 1 - yy.max())))
            centers.append((float(xx.mean()), float(yy.mean())))
            if store:
                offset = compare(records[f], bank, offset, side, cell)
    if store:
        bank.close()
    if c["loop"]:
        centers.append(centers[0])
    drift = np.linalg.norm(np.diff(np.array(centers), axis=0), axis=1)
    # A small margin protects the outline. Repeated closing poses are expected
    # for one-shots but a held test pose never passes.
    assert border >= 2, (name, border)
    assert len(distinct) >= length * 0.89, (name, len(distinct), length)
    if key in ("sleep", "spin", "tiptoe", "trot", "canter", "roll", "wake"):
        # The fall may hold its last standing pose for two frames, nothing else.
        assert len(distinct) >= length - (2 if key == "spin" else 0), (name, len(distinct), length)
    assert drift.max() < side * 0.32, (name, drift.argmax(), drift.max())
    if c["loop"]:
        assert drift[-1] < side * 0.18, (name, "loop seam", drift[-1])
    result = {
        "uniqueCells": len(distinct),
        "minBorder": border,
        "maxCenterStepPx": round(float(drift.max()), 2),
        "loopStepPx": round(float(drift[-1]), 2) if c["loop"] else None,
    }
    return result, (start, offset) if store else None


def validate(source, store=None, partial=False, workers=None):
    meta = json.loads((source / "clips.json").read_text())
    assert len(meta["clips"]) == 30 and len(meta["names"]) == 32
    assert meta["cells"] == 17216
    assert abs(meta["pivot"][0] - 0.5) < 1e-6 and abs(meta["pivot"][1] - 0.722778994888) < 1e-6
    side = meta["side"]
    report = {"total": 0, "headings": 0, "bankVerified": bool(store), "minVisibleBorder": side, "clips": {}}
    if store:
        assert not partial
        with store.open("rb") as bank:
            assert HEADER.unpack(bank.read(HEADER.size)) == (
                b"SHDWSPR1",
                meta["cells"],
                side,
                ENTRY.size,
                signature(meta),
            )
    jobs, labels = [], []
    first = 0
    for c in meta["clips"]:
        key = c["key"]
        assert c["offset"] == first
        assert list(range(0, 32, 32 // len(c["headings"]))) == c["headings"]
        if key in ("idle", "run", "walk", "yarn", "tiptoe", "trot", "canter", "left", "right", "both", "grip", "carry"):
            assert len(c["headings"]) == 32
        if key == "spin":
            assert c["frames"] == 180
        if key == "sleep":
            assert c["frames"] == 72
        for heading in c["headings"]:
            face = meta["names"][heading]
            name = source / key / (face + ".png")
            if name.exists() or not partial:
                jobs.append((name, c, side, store, first))
                labels.append((key, face))
            first += c["frames"]
    assert first == meta["cells"]
    end = HEADER.size + meta["cells"] * ENTRY.size
    with ProcessPoolExecutor(workers or max(1, min(6, (os.cpu_count() or 2) // 2))) as pool:
        for (key, face), job, (row, span) in zip(labels, jobs, pool.map(check_sheet, jobs)):
            if span:  # sheets follow one another in the bank without a gap
                assert span[0] == end, (key, face)
                end = span[1]
            report["clips"].setdefault(key, {})[face] = row
            report["minVisibleBorder"] = min(report["minVisibleBorder"], row["minBorder"])
            report["headings"] += 1
            report["total"] += job[1]["frames"]
    if store:
        assert end == store.stat().st_size
    if not partial:
        assert report["total"] == meta["cells"]
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", type=Path, default=ROOT / "Assets" / "Sprites")
    parser.add_argument("--bank", type=Path)
    parser.add_argument("--partial", action="store_true")
    parser.add_argument("--report", type=Path)
    args = parser.parse_args()
    report = validate(args.source, args.bank, args.partial)
    if args.report:
        args.report.write_text(json.dumps(report, indent=2) + "\n")
    print(
        "PASS",
        report["total"],
        "frames in",
        report["headings"],
        "sheets, min border",
        report["minVisibleBorder"],
    )

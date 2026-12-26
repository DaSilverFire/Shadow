#!/usr/bin/env python3
"""Compare independent Blender proofs with the included eight-column sheets.

Run after pipeline.py <stage> --proof --check-source. Use --only with the
same action keys for partial proofs. The default comparison is byte exact.
"""

from pathlib import Path
import json
import argparse

from PIL import Image
import numpy as np

ROOT = Path(__file__).resolve().parents[2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "proof", type=Path, help="Directory containing the transparent proof PNGs"
    )
    parser.add_argument("--only", nargs="+")
    parser.add_argument("--source", type=Path, default=ROOT / "Assets/Sprites")
    parser.add_argument("--report", type=Path)
    args = parser.parse_args()
    manifest = json.loads((args.source / "clips.json").read_text())
    all_clips = {c["key"]: c for c in manifest["clips"]}
    side = manifest["side"]
    keys = args.only or all_clips.keys()
    if set(keys) - all_clips.keys():
        parser.error("Unknown action")
    seen = set()
    differences = []
    for image in sorted(args.proof.glob("*.png")):
        key, angle, frame = image.stem.rsplit("-", 2)
        if key not in keys:
            continue
        clip = all_clips[key]
        h = int(angle)
        heading = manifest["names"][h]
        assert h in clip["headings"] and (key, h) not in seen, image
        seen.add((key, h))
        index = int(frame)
        assert 0 <= index < clip["frames"]
        x, y = (index % clip["columns"]) * side, (index // clip["columns"]) * side
        with (
            Image.open(args.source / key / f"{heading}.png") as sheet,
            Image.open(image) as pose,
        ):
            assert pose.mode == "RGBA" and pose.size == (side, side)
            a = np.asarray(sheet.crop((x, y, x + side, y + side)), dtype=np.int16)
            b = np.asarray(pose, dtype=np.int16)
            delta = np.abs(a - b)
            if delta.max():
                differences.append(
                    {
                        "key": key,
                        "heading": heading,
                        "index": index,
                        "differentPixels": int((delta.max(axis=2) > 0).sum()),
                        "maxChannelError": int(delta.max()),
                        "meanAbsoluteError": float(delta.mean()),
                    }
                )
    required = {(key, h) for key in keys for h in all_clips[key]["headings"]}
    if seen != required:
        raise RuntimeError(f"Missing or unexpected pairs: {required ^ seen}")
    report = {
        "actions": len(keys),
        "comparisons": len(seen),
        "identical": len(seen) - len(differences),
        "differences": differences,
    }
    if args.report:
        args.report.write_text(json.dumps(report, indent=2) + "\n")
    print("Compared", len(seen), "angle proofs from", len(keys), "Actions")
    if differences:
        print(differences[:4])
        raise SystemExit(
            f"{len(differences)} mismatches. Inspect rendering or source changes."
        )
    print("PASS All pixels match the published sheets.")


if __name__ == "__main__":
    main()

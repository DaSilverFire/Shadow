"""Run the same Shadow 0.4.3 file checks against either packaged binary.

Pass a Mac .app, Mac executable or Windows .exe. Optional --out writes the
six reversible costume examples in a fresh directory for visual inspection.
Use a full local collection with all 90 bodies. With --compare, compare the new report to one from the other OS.
"""
import argparse
import json
import subprocess
import tempfile
import unicodedata
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path


FAMILIES = {
    "cat": "Atlas Chai Domino Dumpling Latte Mango Miso Mochi Moss Pebble Pesto Poppy Shadow",
    "dog": "Bean Biscuit Brie Bruno Copper Dash Fifi Flynn Frankie Koda Kodiak Onyx Pepper Pretzel Ranger Schnitzel Skye Sunny Yuzu",
    "fox": "Auburn Birch Cinder Comet Dune Ember Frost Radar Rowan Sage",
    "rabbit": "Button Cloud Clover Freckles Maple Olive Pip Thistle Truffle Velvet",
    "red panda": "Cedar Jun Russet Saffron Sorrel",
    "raccoon": "Ash Bandit Dusk Marsh Nutmeg",
    "otter": "Brook Kelp Reed Ripple Skipper",
    "ferret": "Churro Noodle Pearl Smudge Taffy",
    "squirrel": "Hazel Pecan Soot",
    "skunk": "Mallow Petal Stripe",
    "hamster": "Boba Nibbles Sesame",
    "guinea pig": "Crumble Fudge Wisp",
    "wolf": "Nova Timber Tundra",
    "bear": "Berry Bjorn Honey",
}
NAMES = [
    ("abcdefghijklmnopq🐾", "abcdefghijklmnopq🐾"),
    ("ABCDEFGHIJKLMNO🌿🌿🌿", "ABCDEFGHIJKLMNO🌿🌿🌿"),
    ("E\u0301" * 18, "E\u0301" * 18),
    ("🌌" * 10, "🌌" * 10),
    ("\u3000Chai\u3000", "Chai"),
    ("\u2003Mika\u2003", "Mika"),
    ("🐈‍⬛" * 5, "🐈‍⬛" * 5),
    ("abcdefghijklmnopq🐈‍⬛!", "abcdefghijklmnopq🐈‍⬛"),
    ("👩🏽‍🚀" * 19, "👩🏽‍🚀" * 18),
    ("🇺🇸" * 18, "🇺🇸" * 18),
    ("A\nB", "A B"),
    ("A\u202eB", "A B"),
]
ROOT = Path(__file__).resolve().parents[1]


def same(actual, expected, item):
    if actual != expected:
        raise ValueError(f"{item!r} returned {actual!r}, expected {expected!r}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("app", type=Path)
    parser.add_argument("--out", type=Path)
    parser.add_argument("--compare", type=Path)
    parser.add_argument("--jobs", type=int, choices=range(1, 7), default=2)
    args = parser.parse_args()
    app = args.app.resolve(strict=True)
    if app.is_dir():
        app /= "Contents/MacOS/Shadow"
    if args.out:
        args.out.mkdir(parents=True, exist_ok=False)

    def run(path, *extra):
        result = subprocess.run([str(app), "--check-pet", str(path), *map(str, extra)],
                                capture_output=True, timeout=45)
        if result.returncode:
            raise RuntimeError(f"Could not read {path.name!r} {result.stderr.decode('utf-8','replace')[-420:]}")
        record = json.loads(result.stdout)
        for key, expected in (("valid", True), ("clips", 59), ("bones", 48), ("geometry", "template")):
            same(record[key], expected, (path.name, key))
        record["name"] = unicodedata.normalize("NFC", record["name"])
        return record

    catalog = {name: family for family, group in FAMILIES.items() for name in group.split()}
    same(len(catalog), 90, "templates")
    results = {}
    with tempfile.TemporaryDirectory(prefix="Shadow041-") as work:
        tmp = Path(work)

        def check(pair):
            name, family = pair
            f = tmp / f"{name}-{family}.shadowpet"
            f.write_text(json.dumps(dict(format="shadow.pet", version=1, name="Tide", template=name,
                                         movement=family)), encoding="utf-8")
            r = run(f)
            same((r["name"], r["template"], r["movement"]), ("Tide", name, family), pair)
            return r

        tasks = [(name, movement) for name in catalog for movement in FAMILIES]
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            for pair, record in zip(tasks, pool.map(check, tasks)):
                results["/".join(pair)] = record
        for name in catalog:
            sizes = {(results[name+"/"+m]["vertices"], results[name+"/"+m]["triangles"]) for m in FAMILIES}
            same(len(sizes), 1, name)
        print(f"{len(tasks)} body and movement pairings passed", flush=True)

        for idx, (source, expected) in enumerate(NAMES):
            f = tmp / f"Name-{idx:02}.shadowpet"
            f.write_text(json.dumps(dict(format="shadow.pet", version=1, name=source, template="Shadow",
                                         movement="cat"), ensure_ascii=False), encoding="utf-8")
            record = run(f)
            same(record["name"], unicodedata.normalize("NFC", expected), source)
            results[f"name/{idx}"] = record
        print(f"{len(NAMES)} Unicode and length checks passed", flush=True)

        examples = sorted((ROOT / "Creator/Riverside").glob("*.shadowpet"))
        same(len(examples), 6, "costume files")
        for f in examples:
            original = f.read_bytes()
            recipe = json.loads(original)
            to = (args.out or tmp) / f.stem
            record = run(f, "--out", to)
            same(f.read_bytes(), original, f.name)
            for key in ("template", "name", "movement"):
                same(record[key], recipe[key], (f.name, key))
            reopened = to / "Pet.shadowpet"
            saved = json.loads(reopened.read_bytes())
            for key in ("motion", "name", "template", "movement"):
                same(saved[key], recipe[key], (f.name, key))
            for key in ("memeKey", "keepMemeCoat"):
                same(saved["finish"][key], recipe["finish"][key], (f.name, key))
            same(run(reopened), record, f.name)
            same((to / "Preview.png").read_bytes()[:8], b"\x89PNG\r\n\x1a\n", f.name)
            results["costume/" + f.stem] = record
        print("Six outfits exported and reopened, with their motion and reaction choices", flush=True)
    if args.out:
        (args.out / "Checks.json").write_text(json.dumps(results, indent=2, sort_keys=True, ensure_ascii=False),
                                             encoding="utf-8")
    if args.compare:
        reference = json.loads(args.compare.read_bytes())
        same(sorted(results), sorted(reference), "case list")
        for key, record in results.items():
            same(record, reference[key], key)
        print(f"The two app reports match on all {len(results)} cases")


if __name__ == "__main__":
    main()

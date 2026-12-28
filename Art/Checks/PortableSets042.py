"""Exercise single pieces and complete, mixed and malformed .shadowpet files.

Run with Shadow.app or Shadow.exe, all 90 local bodies and a fresh output directory.
The second platform may use --compare to check the first platform's report.
The individual render checks and native greeting checks live in SetChecks.swift.
"""
import argparse
import json
import subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path


def check(ok, label):
    if not ok:
        raise ValueError(label)


def recipe(name, template, family, pieces):
    return dict(format="shadow.pet", version=1, name=name, template=template, movement=family,
                finish=dict(wear=0, pattern=1, charm=0, fabric=0xe84850, setPieces=pieces))


def cases(creator):
    sets = json.loads((creator / "SetCatalog.json").read_bytes())
    check(len(sets) == 54 and sum(len(s["slots"]) for s in sets) == 130, "set catalog")
    for item in sets:
        key = item["set"]
        all_slots = dict.fromkeys(item["slots"], key)
        for piece in item["slots"]:
            yield key + "-" + piece, recipe("Piece", item["template"], item["species"], {piece: key}), True
        yield key + "-full", recipe("Together", item["template"], item["species"], all_slots), True
        wrong = "dog" if item["species"] == "cat" else "cat"
        yield key + "-foreign", recipe("Mismatch", "Biscuit" if wrong == "dog" else "Shadow",
                                       wrong, all_slots), False
    for path in sorted((creator / "Mixes").glob("*.shadowpet")):
        yield path.stem, json.loads(path.read_bytes()), True
    for i, pieces in enumerate([{}, {"extra": "cheer"}, {"head": "none"}, {"head": "solo"},
                               {"head": "cheer", "clothes": "disco"}, {"action": "cheer"},
                               {"detail": "bongo"}, {"head": 42}, {"neck": "keyboard"}, {"back": "cheer"}]):
        yield "reject-" + str(i), recipe("Invalid", "Shadow", "cat", pieces), False
    dual = recipe("Dual", "Shadow", "cat", {"head": "cheer"})
    dual["finish"]["memeKey"] = "cheer"
    yield "reject-dual", dual, False


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("app", type=Path)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--compare", type=Path)
    parser.add_argument("--jobs", type=int, choices=range(1, 7), default=2)
    args = parser.parse_args()
    app = args.app.resolve(strict=True)
    if app.is_dir():
        app /= "Contents/MacOS/Shadow"
    work = args.out.resolve()
    work.mkdir(parents=True, exist_ok=False)
    sources = work / "Inputs"
    sources.mkdir()
    creator = Path(__file__).resolve().parents[1] / "Creator"
    jobs = list(cases(creator))
    check(len(jobs) == 257 and len({key for key, _, _ in jobs}) == 257, "fixture count")
    results = {}

    def run(job):
        key, original, valid = job
        file = sources / (key + ".shadowpet")
        encoded = json.dumps(original, ensure_ascii=False, sort_keys=True).encode()
        file.write_bytes(encoded)
        folder = work / key
        outcome = subprocess.run([str(app), "--check-pet", str(file), "--out", str(folder)],
                                 capture_output=True, timeout=45)
        check(file.read_bytes() == encoded, (key, "input changed"))
        if not valid:
            check(outcome.returncode == 1 and not folder.exists(), (key, "expected profile rejection", outcome.returncode))
            return {"valid": False}
        check(outcome.returncode == 0, (key, outcome.stderr.decode(errors="replace")[-250:]))
        report = json.loads(outcome.stdout)
        check(report["valid"] and report["bones"] == 48 and report["clips"] == 59, key)
        check((folder / "Preview.png").read_bytes().startswith(b"\x89PNG\r\n\x1a\n"), key)
        saved = folder / "Pet.shadowpet"
        record = json.loads(saved.read_bytes())
        check(record == original, (key, "exported data changed", record))
        reopen = subprocess.run([str(app), "--check-pet", str(saved)], capture_output=True, timeout=45)
        check(reopen.returncode == 0 and json.loads(reopen.stdout) == report, (key, "reopen"))
        return dict(result=report, recipe=record)

    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for job, answer in zip(jobs, pool.map(run, jobs)):
            results[job[0]] = answer
    (work / "Sets.json").write_text(json.dumps(results, indent=2, ensure_ascii=False, sort_keys=True) + "\n",
                                   encoding="utf-8")
    print("130 pieces, 54 full sets and eight mixed designs exported and reopened. 65 invalid combinations rejected.")
    if args.compare:
        other = json.loads(args.compare.read_bytes())
        check(other.keys() == results.keys(), "fixture list")
        for key, answer in results.items():
            check(answer == other[key], (key, "cross-platform difference"))
        print("Both applications agree on all 257 cases.")


if __name__ == "__main__":
    main()

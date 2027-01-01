"""Build the Windows starter resources from the cross-platform pet bundle."""
from collections import Counter
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
PIPELINE = ROOT / "Art/Pipeline/Library/bundle.py"
# Counts follow the SCSpecies order. Keep the old catalog available to the
# desktop compatibility builds without accepting it for a newer preview.
FAMILIES = {
    "0.4.3": (13, 19, 10, 10, 5, 5, 5, 5, 3, 3, 3, 3, 3, 3),
    "0.5.0": (15, 21, 11, 11, 6, 6, 6, 6, 4, 4, 4, 4, 4, 4),
    "0.5.1": (18, 21, 11, 11, 6, 6, 6, 6, 4, 4, 4, 4, 4, 4),
    "0.5.2": (18, 21, 11, 11, 6, 6, 6, 6, 4, 4, 4, 4, 4, 4),
    "0.6.0": (18, 21, 11, 11, 6, 6, 6, 6, 4, 4, 4, 4, 4, 4),
    "0.6.1": (18, 21, 11, 11, 6, 6, 6, 6, 4, 4, 4, 4, 4, 4),
    "0.7.0": (18, 21, 11, 11, 6, 6, 7, 7, 6, 4, 6, 7, 4, 4),
    "0.7.1": (18, 21, 11, 11, 6, 6, 7, 7, 6, 4, 6, 7, 4, 4),
}
PLAYROOM = {"Lotus": 6, "Kiwi": 7, "Shelly": 11, "Oat": 11, "Clove": 11,
            "Nimbus": 8, "Lilac": 8, "Burr": 10, "Posy": 10}


def main(source, dest, preview=False):
    header = (ROOT / "Windows/Version.h").read_text().splitlines()
    key = "SHADOW_PLAYROOM_PET_VERSION" if preview else "SHADOW_PET_VERSION"
    version = json.loads(next(s.split(maxsplit=2)[2] for s in header if s.startswith(f"#define {key} ")))
    if preview and version != "0.7.0":
        raise ValueError("The Playroom preview requires the 0.7.0 collection")
    flags = ["--playroom"] if preview else []
    starters = {0: 6, 1: 6}
    if preview:
        starters.update(Counter(PLAYROOM.values()))
    dest.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="library-", dir=dest.parent) as work:
        shared = os.getenv("SHADOW_PETS_BUNDLE")
        folder = Path(shared).resolve() if shared else Path(work) / "Library"
        if not shared:
            subprocess.run([sys.executable, "-B", PIPELINE, "make", source, folder, version, *flags], check=True)
        cats = folder / "Cats"
        catalog = cats / "PetCatalog.json"
        index = json.loads(catalog.read_bytes())
        if index["version"] != version or index["filename"] != f"Shadow-Pets-{version}.shadowpack":
            raise ValueError("Pet bundle does not match the pinned catalog version")
        entries = index["pets"]
        names = [e["name"] for e in entries]
        if (
            Counter(e["species"] for e in entries) != dict(enumerate(FAMILIES[version]))
            or Counter(e["species"] for e in entries if e["included"]) != starters
            or (version in ("0.7.0", "0.7.1") and {e["name"]: e["species"] for e in entries
                if e["name"] in PLAYROOM and e["included"] == preview} != PLAYROOM)
            or names != sorted(p.stem for p in source.glob("*.cat"))
            or len(set(name.upper() for name in names)) != len(names)
        ):
            raise ValueError(f"Expected the complete {version} library with {sum(starters.values())} included pets")
        # A supplied pack must be for these exact models. Validate bytes
        # before embedding any metadata that the client will trust.
        if shared:
            subprocess.run([sys.executable, "-B", PIPELINE, "check", source, folder, version, *flags], check=True)
        rows, actors = [], []
        def add(key, kind, file):
            target = dest / file.name
            shutil.copyfile(file, target)
            rows.append(f'{key} {kind} "{target.resolve()}"\n')
        add("LIBRARY", "PETLIST", catalog)
        add("LOOKS", "FACE", cats / "Looks.png")
        for item in entries:
            name, family = item["name"], item["species"]
            key = f"PET{family}_{name.upper()}"
            add(key, "FACE", cats / (name + ".png"))
            if item["included"]:
                add(key, "CAT", cats / (name + ".cat"))
            elif (actor := cats / (name + ".actor")).exists():
                add(key, "ACTOR", actor)
                actors.append(family)
        if sorted(actors) != list(range(2, len(FAMILIES[version]))) or len(rows) != 2 + len(entries) + sum(starters.values()) + len(actors):
            raise ValueError("Incomplete starter or movement resources")
        pack = folder / index["filename"]
        # Keep the exact packed page color available to the library even
        # when the body is not on this machine. Order is the signed index's.
        swatches = dest / "Pages.rgb"
        with pack.open("rb") as archive, swatches.open("wb") as colors:
            for item in entries:
                if item["included"]:
                    with (cats / (item["name"] + ".cat")).open("rb") as body:
                        header = body.read(28)
                else:
                    archive.seek(item["offset"])
                    header = archive.read(28)
                if not header.startswith(b"SHDWPACK") or len(header) != 28:
                    raise ValueError("Invalid packed header")
                colors.write(header[16:28])
        rows.append(f'LIBRARY PAGECOLORS "{swatches.resolve()}"\n')
        output = dest.parent / pack.name
        if pack.resolve() != output.resolve():
            shutil.copyfile(pack, output)
        (dest / "Cats.rc").write_text("".join(rows))
        print("Library", len(entries), "pets,", sum(starters.values()), "included, 14 offline movement families.", output)


if __name__ == "__main__":
    if len(sys.argv) not in (3,4) or (len(sys.argv)==4 and sys.argv[-1]!="--playroom"):
        raise SystemExit("Usage: PetResources.py source dest [--playroom]")
    main(Path(sys.argv[1]),Path(sys.argv[2]),len(sys.argv)==4)

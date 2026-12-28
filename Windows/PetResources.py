"""Build the Windows starter resources from the cross-platform pet bundle."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
PIPELINE = ROOT / "Art/Pipeline/Library/bundle.py"


def main(source, dest):
    version = ".".join(next(line.split()[-1] for line in (ROOT / "Windows/Version.h").read_text().splitlines()
                            if line.startswith("#define SHADOW_" + part + " ")) for part in ("MAJOR", "MINOR", "PATCH"))
    dest.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="library-", dir=dest.parent) as work:
        shared = os.getenv("SHADOW_PETS_BUNDLE")
        folder = Path(shared).resolve() if shared else Path(work) / "Library"
        if not shared:
            subprocess.run([sys.executable, "-B", PIPELINE, "make", source, folder, version], check=True)
        cats = folder / "Cats"
        catalog = cats / "PetCatalog.json"
        index = json.loads(catalog.read_bytes())
        if index["version"] != version or index["filename"] != f"Shadow-Pets-{version}.shadowpack":
            raise ValueError("Pet bundle and Windows version differ")
        entries = index["pets"]
        if len(entries) != 90 or sum(e["included"] for e in entries) != 12 or sorted(e["name"] for e in entries) != sorted(p.stem for p in source.glob("*.cat")):
            raise ValueError("Use the complete 0.4.3 pet library")
        # A supplied pack must be for these exact models. Validate bytes
        # before embedding any metadata that the client will trust.
        if shared:
            subprocess.run([sys.executable, "-B", PIPELINE, "check", source, folder, version], check=True)
        rows = []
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
        if len(rows) != 116 or len({row.split("_")[0] for row in rows if " ACTOR " in row}) != 12:
            raise ValueError("Missing movement resources")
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
        print("Library", len(entries), "pets, 12 included, 14 offline movement families.", output)


if __name__ == "__main__":
    main(*map(Path, sys.argv[1:]))

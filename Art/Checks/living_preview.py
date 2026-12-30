#!/usr/bin/env python3
"""Build the local Mac Living preview without launching or installing it.

    python3 -B Art/Checks/living_preview.py SCRATCH [FRESH_OUTPUT]
    python3 -B Art/Checks/living_preview.py SCRATCH --check-inputs

Use SCRATCH/Collection from Library/bundle.py make and check for 0.7.0
with --playroom to include all nine new pets. The complete release-mode
Shadow executable, compiled for this Mac, uses its separate preview ID.
"""

import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import plistlib
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
TITLE = "Shadow Playroom Preview"
ID = "local.shadowcat.playroom135.preview070"
PACK = "Shadow-Pets-0.7.0.shadowpack"
CATALOG_HASH = "592da74f11bc04e5102111f1809051e3bd700bf7f089e8ea7b016f61cab32b62"
PACK_HASH = "665db163a7db6fa858ef55ff60b9f23bb1ac6c8a600e2486a1b76327c34ef47e"
RIGS_HASH = "39dbdcf5f4b59fc510fa348ccffc791a68e11ec8b912e6b37c36bd5c3bca24ed"
RECIPES = {"CustomStudio": 4, "WildStudio": 3, "Workshop": 3, "Faces": 3, "Details": 4}


def require(ok, message):
    if not ok:
        raise SystemExit(message)


def run(*args):
    subprocess.run(args, cwd=ROOT, check=True)


def read(*args):
    return subprocess.check_output(args, cwd=ROOT, text=True).strip()


def sha(path):
    require(path.is_file() and not path.is_symlink(), f"Expected a regular file at {path}")
    digest = hashlib.sha256()
    with path.open("rb") as fp:
        for block in iter(lambda: fp.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def collection(cats, pack):
    index = cats / "PetCatalog.json"
    require(sha(index) == CATALOG_HASH, "Use the verified 118-pet catalog for this preview.")
    catalog = json.loads(index.read_text(encoding="utf-8"))
    require(pack.name == catalog["filename"] and pack.stat().st_size == catalog["size"]
            and sha(pack) == PACK_HASH, "The offline pet pack changed.")
    included = {entry["name"] for entry in catalog["pets"] if entry["included"]}
    require(len(catalog["pets"]) == 118 and len(included) == 21 and
            {"Lotus", "Kiwi", "Shelly", "Oat", "Clove", "Nimbus", "Lilac", "Burr", "Posy"} <= included,
            "Missing a Playroom starter pet.")
    files = [index, cats / "Looks.png"]
    for entry in catalog["pets"]:
        name = entry["name"]
        files.append(cats / (name + ".png"))
        if entry["included"]:
            model = cats / (name + ".cat")
            require(sha(model) == entry["sha256"], f"Starter changed: {name}")
            files.append(model)
    for image in (p for p in files if p.suffix == ".png"):
        require(sha(image) == sha(ROOT / "Assets/Cats" / image.name), f"Portrait changed: {image.name}")
    rigs = hashlib.sha256()
    for rig in sorted(cats.glob("*.actor")):
        require(rig.is_file() and not rig.is_symlink(), f"Not a regular actor: {rig.name}")
        rigs.update(rig.name.encode() + b"\0")
        rigs.update(rig.read_bytes())
        files.append(rig)
    require(rigs.hexdigest() == RIGS_HASH, "The movement rigs changed.")
    return files


def recipes():
    paths = []
    for group, count in RECIPES.items():
        selected = sorted((ROOT / "Art/Creator" / group).glob("*.shadowpet"))
        require(len(selected) == count, f"Expected {count} examples from {group}")
        for path in selected:
            require(path.is_file() and not path.is_symlink(), f"Invalid recipe: {path.name}")
            data = json.loads(path.read_text(encoding="utf-8"))
            require(data.get("format") == "shadow.pet" and data.get("version") in (1, 2, 3, 4),
                    f"Invalid example: {path.name}")
        paths.extend(selected)
    require(len({p.name.casefold() for p in paths}) == len(paths), "Duplicate example names")
    return paths


def swift_product(build):
    require(not build.is_symlink(), "Choose a private SwiftPM scratch directory.")
    jobs = str(max(1, min(8, int(os.environ.get("SHADOW_JOBS", "3")))))
    command = ["xcrun", "swift", "build", "-c", "release", "--product", "Shadow",
               "--scratch-path", build, "-j", jobs]
    run(*command)
    # Swift Build may report the target triple but put the product under
    # out/Products/Release, with a release symlink in the scratch directory.
    reported = Path(read(*command, "--show-bin-path"))
    locations = (reported, build / "release", build / "out/Products/Release")
    candidates = {(folder / "Shadow").resolve() for folder in locations if (folder / "Shadow").is_file()}
    require(len(candidates) == 1, "Could not identify one release product. Check the SwiftPM scratch folder.")
    executable = candidates.pop()
    require(build.resolve() in executable.parents and os.access(executable, os.X_OK),
            "Release executable is outside the preview build.")
    require(platform.machine() in read("xcrun", "lipo", "-archs", executable).split(),
            "Release product does not support this Mac.")
    require("sparkle" not in read("xcrun", "otool", "-L", executable).lower(),
            "Use the SwiftPM product without the Sparkle framework.")
    return executable


def assemble(product, folder, cat_files, pack, samples):
    app = folder / (TITLE + ".app")
    contents = app / "Contents"
    resources = contents / "Resources"
    binary = contents / "MacOS" / TITLE
    binary.parent.mkdir(parents=True)
    shutil.copyfile(product, binary)
    binary.chmod(0o755)
    run("xcrun", "strip", "-S", "-x", binary)
    info = plistlib.loads((ROOT / "script/Info.plist").read_bytes())
    require(not any(key.startswith("SU") for key in info), "Preview must not contain updater settings.")
    info.update(CFBundleIdentifier=ID, CFBundleExecutable=TITLE, CFBundleDisplayName=TITLE,
                CFBundleName=TITLE, CFBundleVersion="139", CFBundleShortVersionString="0.7.0")
    plist = contents / "Info.plist"
    plist.write_bytes(plistlib.dumps(info))
    run("/usr/bin/plutil", "-lint", plist)

    (resources / "Cats").mkdir(parents=True)
    for file in cat_files:
        shutil.copyfile(file, resources / "Cats" / file.name)
    shutil.copyfile(pack, folder / PACK)
    collection(resources / "Cats", folder / PACK)
    for name in ("Shadow.icns", "Tangerine.png", "Sounds/meow.wav", "Sounds/purr.wav"):
        dest = resources / name
        dest.parent.mkdir(exist_ok=True)
        source = ROOT / "Assets" / name
        shutil.copyfile(source, dest)
        require(sha(dest) == sha(source), f"Changed resource: {name}")
    for stage, target in (("Audio", "Sounds"), ("Rooms", "Rooms"), ("Living", "Living")):
        run(sys.executable, "-B", ROOT / "Art/Pipeline" / stage / "stage.py", resources / target)

    examples = folder / "Examples"
    examples.mkdir()
    for recipe in samples:
        dest = examples / recipe.name
        shutil.copyfile(recipe, dest)
        require(sha(dest) == sha(recipe), f"Changed example: {recipe.name}")

    # Never sign the installed app or the SwiftPM binary. Only the fresh copy.
    for asset in list(app.rglob("*")) + list(examples.iterdir()):
        if asset.is_file():
            data = asset.read_bytes()
            require(not any(fragment in data for fragment in (b"/Users/", b"/home/", b"/var/folders/")),
                    f"Remove workstation paths from {asset.name}")
    run("/usr/bin/codesign", "--force", "--sign", "-", "--timestamp=none", app)
    run("/usr/bin/codesign", "--verify", "--deep", "--strict", "--verbose=2", app)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("scratch", type=Path)
    parser.add_argument("output", type=Path, nargs="?")
    parser.add_argument("--check-inputs", action="store_true", help="Check collection and examples without building")
    options = parser.parse_args()
    work = options.scratch.resolve(strict=True)
    build = work / "PlayroomBuild139"
    output = (options.output or work / "PlayroomPreview139").absolute()
    assets = work / "Collection"
    pack = assets / PACK
    files = collection(assets / "Cats", pack)
    samples = recipes()
    print(f"Verified {len(files)} catalog files, offline pack and {len(samples)} examples", flush=True)
    if options.check_inputs:
        return
    require(not output.exists() and not output.is_symlink() and output.suffix.lower() not in (".app", ".dmg"),
            "Choose a fresh output folder, not an app or disk image.")
    require(build != output.resolve() and build not in output.resolve().parents, "Keep the app outside SwiftPM scratch.")
    product = swift_product(build)
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output.parent, prefix=".Playroom139.") as temp:
        folder = Path(temp) / "Preview"
        assemble(product, folder, files, pack, samples)
        require(not output.exists() and not output.is_symlink(), "Output is already occupied.")
        folder.rename(output)
    app = output / (TITLE + ".app")
    run("/usr/bin/codesign", "--verify", "--deep", "--strict", app)
    print(f"Local ad hoc preview ready at {app}")


if __name__ == "__main__":
    main()

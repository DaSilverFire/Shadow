"""Offline Blender → the live cat, and plates → sprites → verified native bank.

Run this file using ordinary Python with requirements.txt, outside Blender.
Use one output folder per revision. Never saves over a supplied .blend.
The app draws the live cat, which `--cat` packs by itself in a few seconds. The
sheets take hours, and only the Windows adapter plays them.
"""

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]


def blender_path():
    name = os.environ.get("BLENDER") or shutil.which("blender")
    if name:
        return str(name)
    if sys.platform == "darwin":
        return "/Applications/Blender.app/Contents/MacOS/Blender"
    if sys.platform == "win32":
        root = Path(os.getenv("ProgramFiles", "C:/Program Files")) / "Blender Foundation"
        apps = sorted(root.glob("Blender */blender.exe"))
        if apps:
            return str(apps[-1])
    return "blender"


def digest(file):
    with file.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def run(*args):
    command = list(map(str, args))
    print("Running", subprocess.list2cmdline(command), flush=True)
    subprocess.run(command, check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stage", type=Path, help="New project-specific render directory")
    parser.add_argument("--blender", default=blender_path())
    source = parser.add_mutually_exclusive_group()
    source.add_argument("--blend", type=Path, default=ROOT / "Art/Blender/Shadow.blend")
    source.add_argument(
        "--rebuild", action="store_true", help="Generate a separate editable scene in the new directory"
    )
    parser.add_argument("--threads", type=int, default=4)
    parser.add_argument("--device", choices=["CPU", "METAL", "OPTIX", "CUDA", "HIP"], default="CPU")
    parser.add_argument(
        "--proof", action="store_true", help="One pose per action, every direction, no native bank"
    )
    parser.add_argument("--only", nargs="+", help="Clip keys for a proof, for example sleep spin")
    parser.add_argument("--cat", action="store_true", help="Only the live cat, no sprites")
    parser.add_argument(
        "--check-source", action="store_true", help="Compare the saved rig to the procedural key poses"
    )
    parser.add_argument(
        "--install",
        action="store_true",
        help="Copy the validated bank, sheets and C++ catalog to this project",
    )
    args = parser.parse_args()
    if args.only and not args.proof:
        parser.error("--only requires --proof")
    if args.install and args.proof:
        parser.error("Only complete builds can be installed")
    if args.cat and args.proof:
        parser.error("Choose either --cat or --proof")
    if args.threads < 1:
        parser.error("Choose at least one CPU thread")
    dest = args.stage.expanduser().resolve()
    if dest in (ROOT, ROOT / "Assets", ROOT / "Art") or ROOT / "Assets" in dest.parents:
        parser.error("Stage into a fresh render directory outside the project's asset folders")
    dest.mkdir(parents=True, exist_ok=True)
    py = sys.executable

    def blender(script, *options):
        run(
            args.blender,
            "--background",
            "--factory-startup",
            "--python-exit-code",
            "1",
            "--python",
            HERE / script,
            "--",
            *options,
        )

    blend = args.blend.expanduser().resolve()
    if args.rebuild:
        blend = dest / "Authoring/Blender/Shadow.blend"
        if not blend.exists():
            blender("build.py", dest / "Authoring")
        else:
            print("Resuming the existing scene in", blend)
    if not blend.is_file():
        parser.error(f"Missing scene {blend}")
    # Stop a resumed build from accidentally using stale plates or finishing
    # effects. The manifest also protects the camera, sampling and pose tracks.
    identity = {
        "scene": digest(blend),
        "device": args.device,
        "scripts": {p.name: digest(p) for p in sorted(HERE.glob("*.py"))},
    }
    mark = dest / "recipe.json"
    if mark.exists() and json.loads(mark.read_text()) != identity:
        parser.error("Use a new render folder after editing the model, shading, scripts or device")
    mark.write_text(json.dumps(identity, indent=2) + "\n")
    if args.check_source or args.rebuild:
        blender("check_file.py", blend, dest / "Reports")
    cat = dest / "Assets/Cats" / (blend.stem + ".cat")
    if not args.proof:
        blender("live.py", blend, cat, "--name", blend.stem)

    def install(paths):
        """Copy only project-owned generated files, the last of them last."""
        for path in paths:
            final = ROOT / path.relative_to(dest)
            final.parent.mkdir(parents=True, exist_ok=True)
            temp = final.with_suffix(final.suffix + ".partial")
            shutil.copyfile(path, temp)
            temp.replace(final)

    if args.cat:
        if args.install:
            install([cat])
            print("Installed", ROOT / cat.relative_to(dest), "- rebuild the app.")
        print("The live cat is in", cat)
        return
    plates = dest / "Plates"
    cells = dest / "Frames"
    assets = dest / "Assets"
    cpp = dest / "Sources/ShadowCore/Clips.inc"
    options = [
        "--grid",
        "--resolution",
        "512",
        "--samples",
        "8",
        "--device",
        args.device,
        "--threads",
        str(args.threads),
    ]
    if args.proof:
        options.append("--proof")
        if args.only:
            options.extend(["--only", *args.only])
    blender("export.py", blend, plates, *options)
    if args.proof:
        run(py, HERE / "ungrid.py", plates, cells, "--ready")
        run(py, HERE / "finish.py", cells, dest / "Proof")
        print("Inspect the transparent proofs in", dest / "Proof")
        return
    sheets = assets / "Sprites"
    bank = assets / "Shadow.spr"
    run(py, HERE / "assemble.py", plates, sheets, "--header", cpp)
    run(py, HERE / "pack.py", "store", sheets, bank)
    run(
        py,
        ROOT / "Tests/Art/validate.py",
        "--source",
        sheets,
        "--bank",
        bank,
        "--report",
        dest / "Sprite-check.json",
    )
    if args.install:
        install([cat, *sorted(sheets.rglob("*.png")), sheets / "clips.json", cpp, bank])
        shutil.copyfile(dest / "Sprite-check.json", ROOT / "Docs/Sprite-check.json")
        print("Installed generated resources. Rebuild the desktop applications.")
    print("Complete verified resources in", assets)


if __name__ == "__main__":
    main()

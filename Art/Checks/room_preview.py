#!/usr/bin/env python3
"""Build a separate, local UI preview using a starter application’s existing resources."""
import os
import platform
import json
import plistlib
import subprocess
import sys
import tempfile
from pathlib import Path


def run(*parts):
    subprocess.run(parts, check=True)


def main():
    if len(sys.argv) != 3:
        raise SystemExit("Usage: SHADOW_COLLECTION=/path/to/Collection python3 Art/Checks/room_preview.py STARTER.app FRESH_OUTPUT.dmg")
    root = Path(__file__).resolve().parents[2]
    resources = Path(sys.argv[1]).resolve() / "Contents" / "Resources"
    dest = Path(sys.argv[2]).absolute()
    if dest.exists() or dest.is_symlink() or dest.suffix not in (".app", ".dmg"):
        raise SystemExit("Choose a new .app or .dmg path.")
    if not os.getenv("SHADOW_COLLECTION"):
        raise SystemExit("Set SHADOW_COLLECTION to the folder created by bundle.py make.")
    collection = Path(os.environ["SHADOW_COLLECTION"]).resolve()
    catalog = json.loads((collection / "Cats" / "PetCatalog.json").read_text())
    if catalog["version"] != "0.5.1" or len(catalog["pets"]) != 109:
        raise SystemExit("Point SHADOW_COLLECTION at the verified 0.5.1 pack and Cats folder.")
    pack = collection / "Shadow-Pets-0.5.1.shadowpack"
    if pack.stat().st_size != catalog["size"]:
        raise SystemExit("Use the verified 0.5.1 pet pack.")
    os.chdir(root)
    with tempfile.TemporaryDirectory(prefix="ShadowRoomBuild.") as temp:
        staging = Path(temp)
        build = Path(os.getenv("SHADOW_SCRATCH", temp)) / "pages" / "build"
        run("xcrun", "swift", "build", "--build-tests", "--scratch-path", build,
            "-j", os.getenv("SHADOW_JOBS", "3"))
        product = build / "out" / "Products" / "Debug"
        volume = staging / "Volume"
        app = volume / "Shadow Faces Preview.app"
        contents = app / "Contents"
        (contents / "MacOS").mkdir(parents=True)
        (contents / "Resources").mkdir()
        run(sys.executable, "-B", root / "Art/Pipeline/Rooms/stage.py", contents / "Resources/Rooms")
        run("ditto", "--norsrc", "--noextattr", collection / "Cats", contents / "Resources" / "Cats")
        run("ditto", "--norsrc", "--noextattr", pack, volume / pack.name)
        # The classic 32 kHz meow and fallback purr live beside the bank.
        (contents / "Resources/Sounds").mkdir()
        for name in ["meow.wav", "purr.wav"]:
            run("ditto", "--norsrc", "--noextattr", root / "Assets/Sounds" / name, contents / "Resources/Sounds" / name)
        for item in ["Shadow.icns", "Tangerine.png"]:
            run("ditto", "--norsrc", "--noextattr", resources / item, contents / "Resources" / item)
        run(sys.executable, "-B", root / "Art/Pipeline/Audio/stage.py", contents / "Resources/Sounds")
        title = "Shadow Faces Preview"
        with (contents / "Info.plist").open("wb") as fp:
            plistlib.dump(dict(CFBundleIdentifier="local.shadowcat.faces89.preview052",
                               CFBundleExecutable=title, CFBundleDisplayName=title, CFBundleName=title,
                               CFBundlePackageType="APPL", CFBundleIconFile="Shadow.icns",
                               CFBundleVersion="89", CFBundleShortVersionString="0.5.2",
                               NSAudioCaptureUsageDescription="Shadow can follow the selected game locally without saving audio or using the microphone.",
                               NSHighResolutionCapable=True, LSMinimumSystemVersion="14.0",
                               LSApplicationCategoryType="public.app-category.utilities"), fp)
        executable = contents / "MacOS" / title
        module = staging / "ShadowCore"
        module.mkdir()
        header = root / "Sources" / "ShadowCore" / "include" / "ShadowCore.h"
        (module / "module.modulemap").write_text('module ShadowCore { header "' + str(header) + '" export * }\n')
        objects = list((product / "ExecutableModules").glob("ShadowMac-*-testable.o"))
        if len(objects) != 1:
            raise SystemExit("Expected one testable ShadowMac module in the Swift scratch directory.")
        run("xcrun", "swiftc", "-enable-testing", "-parse-as-library", "-target",
            platform.machine() + "-apple-macos14.0", "-I", module, "-I", product,
            "-o", executable, "Art/Checks/PreviewRoom.swift", objects[0], product / "ShadowCore.o", "-lc++")
        run("xcrun", "strip", "-x", executable)
        run("codesign", "--force", "--sign", "-", "--timestamp=none", app)
        run("codesign", "--verify", "--deep", "--strict", app)
        run(executable, "--verify-window")
        dest.parent.mkdir(exist_ok=True, parents=True)
        if dest.suffix == ".dmg":
            samples = sorted((root / "Art/Creator/CustomStudio").glob("*.shadowpet")) + sorted((root / "Art/Creator/WildStudio").glob("*.shadowpet"))
            samples += sorted((root / "Art/Creator/Workshop").glob("*.shadowpet"))
            samples += sorted((root / "Art/Creator/Faces").glob("*.shadowpet"))
            if len(samples) != 13:
                raise SystemExit("Missing Custom Studio recipes")
            (volume / "Examples").mkdir()
            for recipe in samples:
                target = volume / "Examples" / recipe.name
                target.write_bytes(recipe.read_bytes())
                if target.read_bytes() != recipe.read_bytes():
                    raise SystemExit("Recipe copy changed")
            (volume / "Read me.txt").write_text(
                "Shadow Faces Preview 0.5.2\n\n"
                "Open Shadow Faces Preview here. No installation is needed.\n"
                "Use the house in the menu bar to try the compact panel.\n"
                "Choose File → Import Pet and open Solstice from Examples. Click Workshop → Face → Custom face.\n"
                "Try Eyes → Draw, or select Mouth → Voice and loop the frames. Try moves previews automatic actions. Right-drag to turn, scroll to zoom and Shift-drag to pan.\n"
                "Choose Apply to return to the editor, then Create to keep your copy. Export shares an editable .shadowpet.\n"
                "The three Workshop examples need a 0.5.2 app. In the library, get Clover before importing Stardust.\n"
                "Settings → Cursor → Cursor only previews six themes. This preview leaves the desktop pointer alone.\n"
                "Scroll through Colors to mix the coat, face, ears, markings, paws and tail.\n"
                "Choose Toe beans or Show paw pads to see the new one-paw pose.\n"
                "Choose Settings → Reactions → Drawing tools. Draw on the practice pad and switch tools.\n"
                "This separate preview demonstrates the controls inside Shadow, without tracking other apps.\n"
                "Sound starts off. Enable Sounds in Settings → Reactions and choose a comfortable level.\n"
                "Choose Studio to play tricks, save a look or make a postcard.\n"
                "Switch rooms and day or night in Play. See the view change in Pets.\n"
                "Play now includes Moon Bells, Star Catch and Paw Post.\n"
                "Choose Pet library → New to meet Sola, Lumi and Leo.\n"
                "The adjacent pet pack supplies all optional pets offline.\n\n"
                "The preview uses separate pets and settings. It leaves the desktop cursor and installed "
                "copy alone. Automatic installation is unavailable in this preview. "
                "Close the window to quit, then eject the disk.\n\n"
                "Built locally for this Mac. Keep this development copy on this Mac.\n", encoding="utf-8")
            image = staging / "Shadow Faces Preview.dmg"
            run("hdiutil", "create", "-volname", "Shadow Faces Preview", "-fs", "HFS+",
                "-format", "UDZO", "-srcfolder", volume, image)
            run("ditto", "--norsrc", "--noextattr", image, dest)
            run("hdiutil", "verify", dest)
        else:
            dest.mkdir()
            run("ditto", "--noextattr", "--norsrc", app, dest)
            run("codesign", "--verify", "--deep", "--strict", dest)
        print(dest)


if __name__ == "__main__":
    main()

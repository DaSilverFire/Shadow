#!/usr/bin/env python3
"""Build a separate, local UI preview using a starter application’s existing resources."""
import os
import platform
import plistlib
import subprocess
import sys
import tempfile
from pathlib import Path


def run(*parts):
    subprocess.run(parts, check=True)


def main():
    if len(sys.argv) != 3:
        raise SystemExit("Usage: python3 Art/Checks/room_preview.py STARTER.app FRESH_OUTPUT.dmg")
    root = Path(__file__).resolve().parents[2]
    resources = Path(sys.argv[1]).resolve() / "Contents" / "Resources"
    dest = Path(sys.argv[2]).absolute()
    if dest.exists() or dest.is_symlink() or dest.suffix not in (".app", ".dmg"):
        raise SystemExit("Choose a new .app or .dmg path.")
    if not (resources / "Cats" / "PetCatalog.json").is_file():
        raise SystemExit("The starter app needs the pet catalog.")
    os.chdir(root)
    with tempfile.TemporaryDirectory(prefix="ShadowRoomBuild.") as temp:
        staging = Path(temp)
        build = Path(os.getenv("SHADOW_SCRATCH", temp)) / "pages" / "build"
        run("xcrun", "swift", "build", "--build-tests", "--scratch-path", build,
            "-j", os.getenv("SHADOW_JOBS", "3"))
        product = build / "out" / "Products" / "Debug"
        volume = staging / "Volume"
        app = volume / "Shadow Room Preview.app"
        contents = app / "Contents"
        (contents / "MacOS").mkdir(parents=True)
        (contents / "Resources").mkdir()
        for item in ["Cats", "Sounds", "Shadow.icns", "Tangerine.png"]:
            run("ditto", "--norsrc", "--noextattr", resources / item, contents / "Resources" / item)
        title = "Shadow Room Preview"
        with (contents / "Info.plist").open("wb") as fp:
            plistlib.dump(dict(CFBundleIdentifier="local.shadowcat.room.preview",
                               CFBundleExecutable=title, CFBundleDisplayName=title, CFBundleName=title,
                               CFBundlePackageType="APPL", CFBundleIconFile="Shadow.icns",
                               CFBundleVersion="1", CFBundleShortVersionString="0.4.4",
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
            (volume / "Read me.txt").write_text(
                "Shadow Room Preview 0.4.4\n\n"
                "Open Shadow Room Preview here. No installation is needed.\n"
                "Use the house in the menu bar to try the compact panel.\n"
                "Change the room in Play, then visit Pets or Customize.\n\n"
                "The preview uses separate pets and settings. It leaves the desktop cursor and installed "
                "copy alone. Automatic installation is unavailable in this preview. "
                "Close the window to quit, then eject the disk.\n\n"
                "Built locally for this Mac. Keep this development copy on this Mac.\n", encoding="utf-8")
            image = staging / "Shadow Room Preview.dmg"
            run("hdiutil", "create", "-volname", "Shadow Room Preview", "-fs", "HFS+",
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

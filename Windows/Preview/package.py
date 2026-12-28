"""Package the isolated Windows UI preview. Keep it distinct from a signed updater ZIP."""

import hashlib
from pathlib import Path
import struct
import sys
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "Windows/Updates"))
from feed import FILES

BUILD = int(
    next(
        line.split()[-1]
        for line in (ROOT / "Windows/Version.h").read_text().splitlines()
        if line.startswith("#define SHADOW_BUILD ")
    )
)
NAME = "Shadow Room Preview"
EXE = NAME + ".exe"
SUFFIX = "0.4.4-Windows-x64.zip"


def require(condition, message):
    if not condition:
        raise ValueError(message)


def make(app, out):
    data = app.read_bytes()
    require(
        data[:2] == b"MZ"
        and data[struct.unpack_from("<I", data, 60)[0] :][:6] == b"PE\0\0\x64\x86",
        "Expected Windows x64",
    )
    for text in (
        EXE,
        "0.4.4",
        "ShadowRoomPreviewWindow",
        "RoomPreview044",
        "Shadow Room Preview 0.4.4",
    ):
        require(
            (text + "\0").encode("utf-16le") in data, f"Missing preview identity {text}"
        )
    require(
        struct.pack("<6I", 0xFEEF04BD, 0x10000, 4, 4 << 16 | BUILD, 4, 4 << 16 | BUILD)
        in data,
        f"Expected preview build {BUILD}",
    )
    for old in (r"Software\ShadowCat\Companion", r"Local\ShadowCatCompanion"):
        require(
            old.encode("utf-16le") not in data,
            "The desktop profile or singleton was linked",
        )
    # The preview draws a sample pointer over its own windows. It must have
    # no imports for desktop cursor replacement, raw input or helper launches.
    for name in (
        "SetSystemCursor",
        "RegisterRawInputDevices",
        "GetRawInputData",
        "CreateProcessW",
    ):
        require(
            name.encode("ascii") + b"\0" not in data,
            f"Desktop-only import found in the preview ({name})",
        )
    files = {
        EXE: data,
        "Readme.txt": Path(__file__)
        .with_name("Readme.txt")
        .read_text()
        .replace("\n", "\r\n")
        .encode(),
    }
    for item in FILES:
        if item.startswith("Creator/"):
            path = ROOT / (
                "Windows/Creator.md" if item.endswith("README.md") else "Art/" + item
            )
        elif item.startswith("Licenses/"):
            path = ROOT / "Windows" / item
        else:
            continue
        files[item] = path.read_bytes()
    require(len(files) == 14 and all(files.values()), "Expected 14 preview files")
    out.mkdir(parents=True, exist_ok=True)
    archive = out / ("Shadow-Room-Preview-" + SUFFIX)
    with ZipFile(archive, "x", compression=ZIP_DEFLATED) as z:
        for name, payload in files.items():
            entry = ZipInfo(f"{NAME}/{name}", (2026, 12, 28, 0, 0, 0))
            entry.create_system = 3
            entry.external_attr = (0o100755 if name == EXE else 0o100644) << 16
            entry.compress_type = ZIP_DEFLATED
            z.writestr(entry, payload)
    with ZipFile(archive) as z:
        require(
            z.namelist() == [f"{NAME}/{n}" for n in files], "Unexpected preview files"
        )
        for name, data in files.items():
            require(z.read(f"{NAME}/{name}") == data, name)
    print("PASS", len(files), "verified preview files")
    print(hashlib.sha256(archive.read_bytes()).hexdigest(), archive.name)


if __name__ == "__main__":
    make(*map(Path, sys.argv[1:]))

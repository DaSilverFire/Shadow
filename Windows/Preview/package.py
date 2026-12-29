"""Package the isolated Windows UI preview. Keep it distinct from a signed updater ZIP."""

import hashlib
import json
from pathlib import Path
import shutil
import struct
import sys
import unicodedata
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED, ZIP_STORED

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
NAME = "Shadow 0.5.1 Preview"
EXE = "Shadow 0.5.1 Preview.exe"
SUFFIX = "0.5.1-Windows-x64.zip"
PACK = "Shadow-Pets-0.5.1.shadowpack"


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(stream):
    h = hashlib.sha256()
    for block in iter(lambda: stream.read(1024 * 1024), b""):
        h.update(block)
    return h.hexdigest()


def check_rooms(app):
    """Catch a stale linked resource after a new Blender export."""
    for room in ("sunroom", "orchard", "coast", "alpine", "pond", "alcove", "accents"):
        extension = "png" if room in ("alcove", "accents") else "jpg"
        for light in ("day", "night"):
            name = f"{room}-{light}.{extension}"
            raw = (ROOT / "Art/Rooms" / name).read_bytes()
            require(raw and raw in app, f"Missing or outdated 3D room in the preview: {name}")


def check_pack(app, data):
    raw = (app.parent / "pets/PetCatalog.json").read_bytes()
    require(raw in data, "Catalog differs from the one built into the preview")
    index = json.loads(raw)
    require(index["version"] == "0.5.1" and index["filename"] == PACK, "Wrong pack")
    require(len(index["pets"]) == 109, "Expected the full 0.5.1 catalog")
    path = app.parent / PACK
    require(path.is_file() and not path.is_symlink(), "Missing offline pack")
    count = 0
    h = hashlib.sha256()
    with path.open("rb") as stream:
        magic = stream.read(8)
        require(magic == b"SHDWLIB1", "Invalid pet pack header")
        h.update(magic)
        for pet in index["pets"]:
            if pet["included"]:
                continue
            require(stream.tell() == pet["offset"], "Unexpected offset")
            block = stream.read(pet["length"])
            require(len(block) == pet["length"] and hashlib.sha256(block).hexdigest() == pet["sha256"], pet["name"])
            h.update(block)
            count += 1
        require(count == 97 and index["size"] == stream.tell() and not stream.read(1), "Incomplete pack")
    return path, h.hexdigest()


def make(app, out):
    data = app.read_bytes()
    require(
        data[:2] == b"MZ"
        and data[struct.unpack_from("<I", data, 60)[0] :][:6] == b"PE\0\0\x64\x86",
        "Expected Windows x64",
    )
    for text in (
        EXE,
        "0.5.1",
        "ShadowPreviewWindow084",
        "Preview084",
        "Shadow 0.5.1 Preview (84)",
    ):
        require(
            (text + "\0").encode("utf-16le") in data, f"Missing preview identity {text}"
        )
    require(
        struct.pack("<6I", 0xFEEF04BD, 0x10000, 5, 0x10000 | BUILD, 5, 0x10000 | BUILD)
        in data,
        f"Expected preview build {BUILD}",
    )
    for old in (r"Software\ShadowCat\Companion", r"Local\ShadowCatCompanion", "RoomPreview044", "RoomPreview050",
                "ShadowRoomPreview050", "Shadow Room Preview 0.4.4", "Shadow Room Preview 0.5.0",
                "RoomPreview3D050", "ShadowRooms3D050", "Shadow 3D Rooms 0.5.0",
                "SoundPreview050", "ShadowSoundPreview050", "Shadow Sound Preview 0.5.0",
                "ArtStudioPreview050", "ShadowArtStudioPreview050", "ShadowArtStudioPreviewWindow050",
                "ShadowArtStudioPreviewPanel050", "ArtStudioPreview072", "ShadowArtStudioPreviewWindow072",
                "ShadowArtStudioPreviewPanel072", "Shadow Art Studio Preview 0.5.0 (72)",
                "CustomStudioPreview074", "ShadowCustomStudioPreviewWindow074",
                "Shadow Custom Studio Preview 0.5.0 (74)"):
        require(
            old.encode("utf-16le") not in data,
            "An existing profile or singleton was linked",
        )
    # The preview draws a sample pointer over its own windows. It must have
    # no imports for desktop cursor replacement, raw input or helper launches.
    for name in (
        "SetSystemCursor",
        "RegisterRawInputDevices",
        "GetRawInputData",
        "CreateProcessW",
        "WinHttpOpen",
        "WinHttpSendRequest",
    ):
        require(
            name.encode("ascii") + b"\0" not in data,
            f"Desktop-only import found in the preview ({name})",
        )
    bank = (ROOT / "Art/Audio/Companion.sfx").read_bytes()
    index = json.loads((ROOT / "Art/Audio/Companion.json").read_bytes())
    require(len(bank) == index["bytes"] and hashlib.sha256(bank).hexdigest() == index["sha256"]
            and bank[:8] == b"SHDWSFX1" and index["rate"] == 24000 and len(index["sounds"]) == 145,
            "The sound bank does not match its inventory")
    require(bank in data, "Missing or stale preview sound bank")
    check_rooms(data)
    pack, pack_hash = check_pack(app, data)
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
        if item == "Creator/README.md":
            guide = path.read_text().replace(r".\Shadow.exe", '& ".\\Shadow 0.5.1 Preview.exe"')
            files[item] = guide.replace("containing Shadow.exe", "containing Shadow 0.5.1 Preview.exe").encode()
        else:
            files[item] = path.read_bytes()
    require(len(files) == 14 and all(files.values()), "Expected 14 preview files")
    samples = ROOT / "Art/Creator/Lookbook"
    recipes = sorted(samples.glob("*.shadowpet"))
    require(len(recipes) == 12, "Expected all 12 Lookbook examples")
    starters = {
        pet["name"] for pet in json.loads((app.parent / "pets/PetCatalog.json").read_bytes())["pets"]
        if pet["included"]
    }
    for path in recipes:
        recipe = path.read_bytes()
        item = json.loads(recipe)
        name = unicodedata.normalize("NFC", path.stem)
        require(item["name"] == name and item["template"] in starters, "Invalid starter look")
        files[f"Creator/Lookbook/{name}.shadowpet"] = recipe
    files["Creator/Lookbook/Lookbook.png"] = (samples / "Lookbook.png").read_bytes()
    custom = ROOT / "Art/Creator/CustomStudio"
    names = {"Tea Cake", "Sea Glass", "Night Sky", "Honey Bun"}
    require({p.stem for p in custom.glob("*.shadowpet")} == names, "Custom Studio examples incomplete")
    for name in sorted(names):
        path = custom / (name + ".shadowpet")
        raw = path.read_bytes()
        sample = json.loads(raw)
        require(sample["format"] == "shadow.pet" and sample["version"] == 1
                and sample["name"] == name and sample["template"] in starters
                and (sample["finish"].get("regions") or sample["finish"].get("proportions")),
                "Expected a starter Custom Studio example")
        files["Creator/CustomStudio/" + path.name] = raw
    wild = ROOT / "Art/Creator/WildStudio"
    examples = {"Sprout": "Shadow", "Campfire": "Biscuit", "Orbit": "Atlas"}
    require({p.stem for p in wild.glob("*.shadowpet")} == set(examples), "Wild Studio examples incomplete")
    for name, body in examples.items():
        path = wild / (name + ".shadowpet")
        raw = path.read_bytes()
        sample = json.loads(raw)
        require(sample["format"] == "shadow.pet" and sample["version"] == 1
                and sample["name"] == name and sample["template"] in starters
                and sample["template"] == body and sample["finish"]["groom"]["fluff"] > 0,
                "Invalid Wild Studio pet")
        files["Creator/WildStudio/" + path.name] = raw
    require(len(files) == 34 and all(files.values()), "Missing or duplicate example")
    out.mkdir(parents=True, exist_ok=True)
    archive = out / ("Shadow-Preview-" + SUFFIX)
    with ZipFile(archive, "x", compression=ZIP_DEFLATED) as z:
        for name, payload in files.items():
            entry = ZipInfo(f"{NAME}/{name}", (2026, 12, 29, 0, 0, 0))
            entry.create_system = 3
            entry.external_attr = (0o100755 if name == EXE else 0o100644) << 16
            entry.compress_type = ZIP_DEFLATED
            z.writestr(entry, payload)
        # Optional pets are already compressed. Stream them into the portable
        # preview so the whole package works with the network disconnected.
        entry = ZipInfo(f"{NAME}/{PACK}", (2026, 12, 29, 0, 0, 0))
        entry.create_system = 3
        entry.external_attr = 0o100644 << 16
        entry.compress_type = ZIP_STORED
        with pack.open("rb") as source, z.open(entry, "w") as target:
            shutil.copyfileobj(source, target, 1024 * 1024)
    with ZipFile(archive) as z:
        require(
            z.namelist() == [f"{NAME}/{n}" for n in (*files, PACK)], "Unexpected preview files"
        )
        for name, data in files.items():
            require(z.read(f"{NAME}/{name}") == data, name)
        with z.open(f"{NAME}/{PACK}") as stream:
            require(digest(stream) == pack_hash, "Offline pack changed during packaging")
    print("PASS", len(files) + 1, "verified preview files, 97 offline pets, 12 starters, 14 room images and 145 sounds")
    print(pack_hash, PACK)
    with archive.open("rb") as stream:
        print(digest(stream), archive.name)


if __name__ == "__main__":
    make(*map(Path, sys.argv[1:]))

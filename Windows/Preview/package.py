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
NAME = "Shadow Playroom Preview"
EXE = "Shadow Playroom Preview.exe"
SUFFIX = f"0.7.0-Windows-x64-{BUILD}.zip"
PET_VERSION = json.loads(next(line.split(maxsplit=2)[2] for line in
                              (ROOT / "Windows/Version.h").read_text().splitlines()
                              if line.startswith("#define SHADOW_PLAYROOM_PET_VERSION ")))
PACK = f"Shadow-Pets-{PET_VERSION}.shadowpack"


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(stream):
    h = hashlib.sha256()
    for block in iter(lambda: stream.read(1024 * 1024), b""):
        h.update(block)
    return h.hexdigest()


def imported_names(data):
    """Exact PE32+ import names keep GetClipCursor distinct from ClipCursor."""
    def read(fmt, offset):
        return struct.unpack_from("<" + fmt, data, offset)
    pe = read("I", 60)[0]
    sections = read("H", pe + 6)[0]
    table = pe + 24 + read("H", pe + 20)[0]
    require(0 < sections <= 96 and read("H", pe + 24)[0] == 0x20B, "Expected PE32+ sections")
    parts = [read("IIII", table + 40 * i + 8) for i in range(sections)]

    def offset(rva):
        for _, start, size, raw in parts:
            if start <= rva < start + size:
                return raw + rva - start
        raise ValueError("Import outside raw section")

    names = set()
    directory, length = read("II", pe + 24 + 112 + 8)
    start = offset(directory)
    for row in range(start, start + length, 20):
        first, _, _, dll, iat = read("IIIII", row)
        if not dll:
            break
        names.add(data[offset(dll):offset(dll)+128].split(b"\0", 1)[0].decode("ascii").lower())
        index = offset(first or iat)
        while (entry := read("Q", index)[0]):
            index += 8
            if not entry & (1 << 63):
                pos = offset(entry) + 2
                names.add(data[pos:data.index(b"\0", pos, pos + 512)].decode("ascii"))
    return names


def check_rooms(app):
    """Catch a stale linked resource after a new Blender export."""
    for room in ("sunroom", "orchard", "coast", "alpine", "pond", "alcove", "accents"):
        extension = "png" if room in ("alcove", "accents") else "jpg"
        for light in ("day", "night"):
            name = f"{room}-{light}.{extension}"
            raw = (ROOT / "Art/Rooms" / name).read_bytes()
            require(raw and raw in app, f"Missing or outdated 3D room in the preview: {name}")
    inventory = json.loads((ROOT / "Art/Pipeline/Living/files.json").read_bytes())
    expected = {f"{n}-{layer}.png" for n in range(1, 7) for layer in ("back", "front")}
    require(set(inventory) == expected, "Incomplete furniture inventory")
    for name, expected_hash in inventory.items():
        raw = (ROOT / "Art/Living" / name).read_bytes()
        require(hashlib.sha256(raw).hexdigest() == expected_hash and raw in app
                and struct.unpack_from(">II", raw, 16) == (512, 512), f"Invalid furniture layer {name}")


def check_pack(app, data):
    raw = (app.parent / "pets/PetCatalog.json").read_bytes()
    require(raw in data, "Catalog differs from the one built into the preview")
    index = json.loads(raw)
    require(index["version"] == PET_VERSION and index["filename"] == PACK, "Wrong pack")
    require(len(index["pets"]) == 118, "Expected the full 118-pet catalog")
    included = {p["name"]: p["species"] for p in index["pets"] if p["included"]}
    require(len(included)==21 and all(included.get(name)==family for name,family in
            (("Lotus",6),("Kiwi",7),("Shelly",11),("Oat",11),("Clove",11),
             ("Nimbus",8),("Lilac",8),("Burr",10),("Posy",10))), "Missing Playroom preview pets")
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
        "0.7.0",
        "ShadowPlayroomPanel134",
        r"Local\ShadowPlayroomPreview134",
        "ShadowPlayroomWindow134",
        "PlayroomPreview134",
        # Keep the original profile folder and expose the current build title.
        "Shadow Playroom Preview 0.7.0 (134)",
        f"Shadow Playroom Preview 0.7.0 ({BUILD})",
    ):
        require(
            (text + "\0").encode("utf-16le") in data, f"Missing preview identity {text}"
        )
    require(
        struct.pack("<6I", 0xFEEF04BD, 0x10000, 7, BUILD, 7, BUILD)
        in data,
        f"Expected preview build {BUILD}",
    )
    for old in (r"Software\ShadowCat\HabitatsPreview132", "ShadowHabitatsWindow132",
                "ShadowHabitatsPanel132", "Shadow Habitats Preview 0.7.0 (132)",
                r"Software\ShadowCat\DragPreview116", "ShadowDragWindow116",
                "ShadowDragPanel116", "Shadow Drag Preview 0.6.0 (116)",
                r"Software\ShadowCat\SoundLibraryPreview106", "ShadowSoundLibraryWindow106",
                "ShadowSoundLibraryPanel106", "Shadow Sound Library Preview 0.6.0 (106)",
                r"Software\ShadowCat\LiftPreview104", "ShadowLiftWindow104",
                "ShadowLiftPanel104", "Shadow Lift Preview 0.6.0 (104)",
                r"Software\ShadowCat\ImprintPreview102", "ShadowImprintWindow102",
                "ShadowImprintPanel102", "Shadow Imprint Preview 0.6.0 (102)",
                r"Software\ShadowCat\UndercoverPreview100", "ShadowUndercoverWindow100",
                "ShadowUndercoverPanel100", "Shadow Undercover Preview 0.6.0 (100)",
                r"Software\ShadowCat\TrailPreview098", "ShadowTrailWindow098",
                "ShadowTrailPanel098", "Shadow Paper Trail Preview 0.6.0 (98)",
                r"Software\ShadowCat\WallpaperPreview096", "ShadowWallpaperWindow096",
                "ShadowWallpaperPanel096", "Shadow Wallpaper Preview 0.6.0 (96)",
                r"Software\ShadowCat\LivingPreview094", "ShadowLivingWindow094", "ShadowLivingPanel094",
                "Shadow Living Desktop Preview 0.6.0 (94)", r"Software\ShadowCat\Companion", "FacesPreview088", "ShadowFacesWindow088", "ShadowFacesPanel088", "Shadow Faces Preview 0.5.2 (88)", "RoomPreview044", "RoomPreview050",
                "ShadowRoomPreview050", "Shadow Room Preview 0.4.4", "Shadow Room Preview 0.5.0",
                "RoomPreview3D050", "ShadowRooms3D050", "Shadow 3D Rooms 0.5.0",
                "SoundPreview050", "ShadowSoundPreview050", "Shadow Sound Preview 0.5.0",
                "ArtStudioPreview050", "ShadowArtStudioPreview050", "ShadowArtStudioPreviewWindow050",
                "ShadowArtStudioPreviewPanel050", "ArtStudioPreview072", "ShadowArtStudioPreviewWindow072",
                "ShadowArtStudioPreviewPanel072", "Shadow Art Studio Preview 0.5.0 (72)",
                "CustomStudioPreview074", "ShadowCustomStudioPreviewWindow074",
                "Shadow Custom Studio Preview 0.5.0 (74)",
                "Shadow 0.5.1 Preview (78)", "Shadow 0.5.1 Preview (84)", "Preview078", "Preview084",
                "ShadowPreviewWindow078", "ShadowPreviewWindow084", "ShadowPreviewPanel078", "ShadowPreviewPanel084",
                "Preview080", "Preview082", "CreatorPreview086", "ShadowCreatorWindow086",
                "ShadowCreatorPanel086", "Shadow Creator Preview 0.5.2 (86)"):
        require(
            old.encode("utf-16le") not in data,
            "An existing profile or singleton was linked",
        )
    # Observe the installed app's mutex, but never create or wait on it.
    # The preview keeps a normal pointer on the desktop, even when active.
    imports = imported_names(data)
    require("RegisterHotKey" in imports and "UnregisterHotKey" in imports and
            all((arg + "\0").encode("utf-16le") in data
                for arg in ("--hide-pet", "--show-pet", "--toggle-pet", "--check-library", "--check-moves", "--check-playroom")),
            "Missing shortcut, sound or movement checks")
    require("OpenMutexW" in imports and all((key + "\0").encode("utf-16le") in data for key in
            (r"Local\ShadowCatCompanion", r"Local\ShadowLivingPreview094", r"Local\ShadowWallpaperPreview096",
             r"Local\ShadowTrailPreview098", r"Local\ShadowUndercoverPreview100", r"Local\ShadowImprintPreview102", r"Local\ShadowLiftPreview104", r"Local\ShadowSoundLibraryPreview106", r"Local\ShadowDragPreview116", r"Local\ShadowHabitatsPreview132")),
            "Missing simultaneous-launch interlock")
    for name in (
        "SetSystemCursor",
        "SetCursorPos",
        "SetPhysicalCursorPos",
        "SendInput",
        "mouse_event",
        "SetWindowsHookExW",
        "SetWindowsHookExA",
        "ClipCursor",
        "RegisterRawInputDevices",
        "GetRawInputData",
        "CreateProcessW",
        "WinHttpOpen",
        "WinHttpSendRequest",
        "winhttp.dll",
    ):
        require(
            name not in imports,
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
            guide = path.read_text().replace(r".\Shadow.exe", '& ".\\Shadow Playroom Preview.exe"')
            guide = guide.replace("containing Shadow.exe", "containing Shadow Playroom Preview.exe")
            guide = guide.replace("Shadow-Pets-0.6.1.shadowpack", PACK)
            guide = guide.replace("The starter includes six cats and six dogs.",
                                  "The preview includes six cats, six dogs and nine new neighbors.")
            guide = guide.replace("For all 109 pets, sets and animations, use Shadow 0.5.1 or later on both computers.",
                                  "For the new animals, use the matching 0.7.0 Playroom preview on both computers.")
            files[item] = guide.encode()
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
    studio = ROOT / "Art/Creator/Workshop"
    workshop = {"Eclipse": "Shadow", "Valentine": "Biscuit", "Stardust": "Clover"}
    require({p.stem for p in studio.glob("*.shadowpet")} == set(workshop), "Workshop samples incomplete")
    for name, body in workshop.items():
        sample = studio / (name + ".shadowpet")
        raw = sample.read_bytes()
        record = json.loads(raw)
        edit = record["finish"]["creator"]
        require(record["format"] == "shadow.pet" and record["version"] == 2 and record["template"] == body
                and record["name"] == name and bool(edit["dabs"]) and len(edit["topology"]) == 16
                and bool(edit["face"]) and bool(edit["parts"]) and "mesh" not in record,
                "Invalid editable Workshop design")
        files["Creator/Workshop/" + sample.name] = raw
    files["Creator/Workshop/README.md"] = (studio / "README.md").read_bytes()
    faces = ROOT / "Art/Creator/Faces"
    designs = {"Solstice": "Shadow", "Truffle": "Biscuit", "Sorbet": "Mochi"}
    require({p.stem for p in faces.glob("*.shadowpet")} == set(designs), "Faces examples incomplete")
    for name, base in designs.items():
        sample = faces / (name + ".shadowpet")
        raw = sample.read_bytes()
        obj = json.loads(raw)
        require(obj["format"] == "shadow.pet" and obj["version"] == 3 and obj["name"] == name
                and "mesh" not in obj and obj["template"] == base and base in starters, "Invalid Faces pet")
        art = obj["finish"]["creator"]["expressions"]
        for key, sequence in (("eyes", "eyeFrames"), ("nose", "noseFrames"), ("mouth", "mouthFrames")):
            require(art[key] in {-1, 1, 2, 3}, "Expected a customized feature")
            if art[key] == -1:
                frames = art[sequence]
                require(1 <= len(frames) <= 48 and any(f["track"] == -1 for f in frames),
                        "Missing neutral face drawing")
        files["Creator/Faces/" + sample.name] = raw
    files["Creator/Faces/README.md"] = Path(__file__).with_name("FacesGuide.md").read_bytes()
    files["Creator/AGENTS.md"] = Path(__file__).with_name("CreatorGuide.md").read_bytes()
    require(len(files) == 43 and all(files.values()), "Incomplete previous templates")
    details = ROOT / "Art/Creator/Details"
    models = {"Bramley": "Biscuit", "Juliet": "Mochi", "Maple tea": "Latte", "Nova": "Shadow"}
    require({p.stem for p in details.glob("*.shadowpet")} == set(models), "Missing v4 examples")
    for name, body in models.items():
        sample = details / (name + ".shadowpet")
        raw = sample.read_bytes()
        obj = json.loads(raw)
        detail = obj["finish"]["creator"]["detail"]
        require(obj["format"] == "shadow.pet" and obj["version"] == 4 and obj["name"] == name
                and obj["template"] == body and body in starters and "mesh" not in obj
                and 0 < len(detail["decals"]) <= 32, f"Unexpected detail recipe {name}")
        files["Creator/Details/" + sample.name] = raw
    files["Creator/Details/README.md"] = Path(__file__).with_name("DetailsGuide.md").read_bytes()
    require(len(files) == 48 and all(files.values()), "Incomplete Windows Playroom preview")
    out.mkdir(parents=True, exist_ok=True)
    archive = out / ("Shadow-Playroom-Preview-" + SUFFIX)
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
    print("PASS", len(files) + 1, "verified files, 97 offline pets, 21 starters, 14 room images, 12 furniture layers, 4 detail recipes and 145 sounds")
    print(pack_hash, PACK)
    with archive.open("rb") as stream:
        print(digest(stream), archive.name)


if __name__ == "__main__":
    make(*map(Path, sys.argv[1:]))

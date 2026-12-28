#!/usr/bin/env python3
"""Prepare an ordinary Windows ZIP and optionally sign its Windows update record. No upload."""
import argparse
import base64
from hashlib import sha256
import json
from pathlib import Path
import re
import struct
import subprocess
import tempfile
import zipfile

DOMAIN = b"Shadow Desktop Windows x64 update 1\n"
ACCOUNT = "local.shadowcat.companion.Sparkle"
PUBLIC = Path(__file__).resolve().parents[2] / "Art/Pipeline/Updates/Shadow.pub"
FEED = "Shadow-Windows.json"
FILES = (
    "Creator/Acorn.glb", "Creator/Acorn.shadowpet", "Creator/Fig.shadowpet", "Creator/README.md",
    "Licenses/AUTHORS", "Licenses/GCC-runtime.txt", "Licenses/GPL-3.0.txt", "Licenses/JSON.txt",
    "Licenses/MinGW-w64.txt", "Licenses/Monocypher.txt", "Licenses/Nunito.txt", "Licenses/winpthreads.txt",
    "Readme.txt", "Restore Cursor.cmd", "Start with a log.cmd", "Shadow.exe",
)


def need(test, what):
    if not test:
        raise ValueError(what)


def parts(text):
    need(re.fullmatch(r"(0|[1-9][0-9]{0,4})(\.(0|[1-9][0-9]{0,4})){1,3}", text), "Bad version")
    numbers = [int(n) for n in text.split(".")]
    need(max(numbers) <= 65535, "Version component out of range")
    if len(numbers) == 4:
        need(numbers[0] == 1 or (numbers[0] == 0 and numbers[1] >= 4 and numbers[3] > 0),
             "Expected a stable release or a nonzero point fix in the preview series")
    return numbers + [0] * (4 - len(numbers))


def key_check(tools):
    public = subprocess.check_output([tools / "generate_keys", "--account", ACCOUNT, "-p"], text=True).strip()
    need(public == PUBLIC.read_text().strip(), "Unexpected public key")
    src = Path(__file__).resolve().parents[1] / "App/UpdateCatalog.cpp"
    need('decode<32>("' + public + '")' in src.read_text(), "Windows verification key differs from Shadow.pub")


def signature(tools, payload):
    key_check(tools)
    tool = [tools / "sign_update", "--account", ACCOUNT]
    with tempfile.TemporaryDirectory(prefix="shadow-windows-") as d:
        msg = Path(d) / "release.bin"
        msg.write_bytes(DOMAIN + payload)
        sig = subprocess.check_output([*tool, "-p", msg], text=True).strip()
        need(len(base64.b64decode(sig, validate=True)) == 64, "Unexpected signature")
        subprocess.run([*tool, "--verify", msg, sig], check=True)
        return sig


def canonical(obj):
    return json.dumps(obj, sort_keys=True, separators=(",", ":"), ensure_ascii=False).encode("utf-8")


def check_exe(data, version, build):
    a, b, c, _ = parts(version)
    if a == 0 or version.count(".") == 3:
        need((version + "\0").encode("utf-16le") in data, "Missing literal display version")
    need(0 < build <= 65535 and data[:2] == b"MZ" and len(data) >= 64, "Invalid build or executable")
    offset, = struct.unpack_from("<I", data, 60)
    need(data[offset:offset+6] == b"PE\0\0\x64\x86", "Expected a Windows x64 executable")
    fixed = struct.pack("<6I", 0xfeef04bd, 0x10000, a << 16 | b, c << 16 | build, a << 16 | b, c << 16 | build)
    need(fixed in data and "Shadow.exe".encode("utf-16le") in data, "Executable version does not match this release")


def package(folder, archive, version, build):
    actual = {f.relative_to(folder).as_posix() for f in folder.rglob("*") if f.is_file() and f.name != ".DS_Store"}
    need(set(FILES) == actual and not any(f.is_symlink() for f in folder.rglob("*")), "Unexpected files in portable release")
    with zipfile.ZipFile(archive, "x", compression=zipfile.ZIP_STORED) as out:
        for name in FILES:
            data = (folder / name).read_bytes()
            need(data, name + " is empty")
            if name == "Shadow.exe":
                check_exe(data, version, build)
            entry = zipfile.ZipInfo("Shadow for Windows/" + name, (2026, 12, 26, 0, 0, 0))
            entry.create_system = 3
            entry.external_attr = (0o100755 if name.endswith((".exe", ".cmd")) else 0o100644) << 16
            out.writestr(entry, data)
    need(archive.stat().st_size <= 512 * 1024 * 1024, "Package is too large")


def index(folder, archive):
    table = []
    with archive.open("rb") as source, zipfile.ZipFile(archive) as zipped:
        need(zipped.namelist() == ["Shadow for Windows/" + n for n in FILES], "Unexpected ZIP inventory")
        for name, item in zip(FILES, zipped.infolist()):
            need(item.compress_type == zipfile.ZIP_STORED and item.flag_bits == 0, "Use a stored Windows ZIP")
            source.seek(item.header_offset)
            header = source.read(30)
            need(header[:4] == b"PK\x03\x04", "Missing file header")
            name_len, extra_len = struct.unpack_from("<HH", header, 26)
            offset = item.header_offset + 30 + name_len + extra_len
            source.seek(offset)
            data = source.read(item.file_size)
            need(data == zipped.read(item) == (folder / name).read_bytes(), "ZIP readback failed for " + name)
            table.append(dict(name=name, offset=offset, size=len(data), sha256=sha256(data).hexdigest()))
    return table


def manifest(folder, archive, version, build, tag, notes):
    need(tag.startswith("v") and parts(tag[1:]), "Expected a numeric v tag")
    need(len(notes.encode("utf-8")) <= 1024 and "\0" not in notes, "Use a short release note")
    table = index(folder, archive)
    return canonical(dict(format=1, product="local.shadowcat.companion", platform="windows-x64",
                          version=version, build=build, tag=tag, notes=notes, file=archive.name,
                          size=archive.stat().st_size, sha256=sha256(archive.read_bytes()).hexdigest(), files=table))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("destination", type=Path)
    parser.add_argument("version")
    parser.add_argument("build", type=int)
    parser.add_argument("--tag", help="GitHub tag, which may differ from the Windows version")
    parser.add_argument("--notes", type=Path)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--package-only", action="store_true", help="Make a portable ZIP without opening Keychain")
    mode.add_argument("--tools", type=Path, help="Sparkle bin directory on the release Mac")
    args = parser.parse_args()
    parts(args.version)
    out = args.destination
    out.mkdir(exist_ok=True, parents=True)
    archive = out / ("Shadow-" + args.version + "-Windows-x64.zip")
    update = out / FEED
    need(not update.exists() and not archive.exists(), "Use a fresh destination")
    package(args.folder, archive, args.version, args.build)
    notes = args.notes.read_text(encoding="utf-8").strip() if args.notes else ""
    payload = manifest(args.folder, archive, args.version, args.build, args.tag or "v" + args.version, notes)
    if args.tools:
        sig = signature(args.tools, payload)
        with update.open("xb") as f:
            f.write(canonical(dict(payload=payload.decode("utf-8"), signature=sig)) + b"\n")
        print("Verified the Windows update signature in", update)
    print(sha256(archive.read_bytes()).hexdigest(), archive)


if __name__ == "__main__":
    main()

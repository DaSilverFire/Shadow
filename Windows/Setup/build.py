"""Make a per-user setup from the already verified, extracted portable folder.
The Windows Installer database has standard tables only. No custom actions,
drivers, services, elevated processes, scripts, downloads or machine registry.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re

import struct
import subprocess
import sys
import uuid

HERE = Path(__file__).resolve().parent
PROJECT = HERE.parents[1]
PREVIEW = "Shadow Playroom Preview"
SHIPPING = "Shadow"
NAMESPACE = uuid.UUID("95595165-0647-4570-bcb7-2aa7c9add560")
BLOCK = 32768


def check(ok, text):
    if not ok:
        raise ValueError(text)


def sha(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def guid(name):
    return "{" + str(uuid.uuid5(NAMESPACE, name)).upper() + "}"


def win(path):
    path = path.resolve()
    return str(path) if os.name == "nt" else "Z:" + str(path).replace("/", "\\")


def short(name, index):
    # Long names remain authoritative. Every legacy short name is unique.
    extension = name.rpartition(".")[2] if "." in name else ""
    extension = re.sub("[^a-zA-Z0-9]", "", extension)[:3].upper()
    return f"S{index:07d}" + ("." + extension if extension else "") + "|" + name


def table(root, name, columns, types, primary, entries):
    fields, formats = columns.split(), types.split()
    check(len(fields) == len(formats), name)
    lines = [fields, formats, [name] + primary.split()]
    for entry in entries:
        row = [str(n) if n is not None else "" for n in entry]
        check(len(row) == len(fields), f"Column count in {name}")
        check(all(not any(c in value for c in "\t\r\n\0") for value in row), name)
        lines.append(row)
    (root / (name + ".idt")).write_bytes(
        "".join("\t".join(row) + "\r\n" for row in lines).encode("ascii"))


def cabinet(root, files):
    # One uncompressed cabinet with independent 32 KiB blocks. Setup is
    # offline and the optional pack itself is already compressed.
    entries = bytearray()
    size = 0
    for row in files:
        n = row["size"]
        entries += struct.pack("<IIHHHH", n, size, 0, 0x5a21, 0, 32)
        entries += row["key"].encode("ascii") + b"\0"
        size += n
    blocks = (size + BLOCK - 1) // BLOCK
    check(0 < blocks <= 65535 and len(files) < 32767, "Cabinet exceeds MSI limits")
    head = 44 + len(entries)
    length = head + size + 8 * blocks
    with (root / "Shadow.cab").open("xb") as dest:
        dest.write(struct.pack("<4sIIIIIBBHHHHH", b"MSCF", 0, length, 0, 44, 0,
                               3, 1, 1, len(files), 0, 0x5348, 0))
        dest.write(struct.pack("<IHH", head, blocks, 0))
        dest.write(entries)
        pending = bytearray()
        for entry in files:
            with entry["file"].open("rb") as src:
                while block := src.read(BLOCK - len(pending)):
                    pending.extend(block)
                    if len(pending) == BLOCK:
                        dest.write(struct.pack("<IHH", 0, BLOCK, BLOCK))
                        dest.write(pending)
                        pending.clear()
        if pending:
            dest.write(struct.pack("<IHH", 0, len(pending), len(pending)))
            dest.write(pending)
        check(dest.tell() == length, "Cabinet input changed")


def gather(folder, label):
    check(folder.is_dir() and not folder.is_symlink(), "Choose an extracted package")
    paths = sorted(folder.rglob("*"))
    records, known = [], set()
    for p in paths:
        if p.name == ".DS_Store":
            continue
        check(not p.is_symlink(), "Refuse links in the payload")
        if p.is_dir():
            continue
        name = p.relative_to(folder).as_posix()
        check(p.is_file() and p.stat().st_size < 2**31 and name.lower() not in known, name)
        check(len(name) < 160 and all(t[0].isalnum() and all(c.isalnum() or c in "_. ()+-" for c in t) and
                                     t[-1] not in ". " for t in name.split("/")), "Unsafe name " + name)
        check(p.parent.relative_to(folder).as_posix().isascii() and
              name.encode("cp1252").decode("cp1252") == name, "Unsupported installer path")
        known.add(name.lower())
        records.append({"name": name, "file": p, "key": f"F{len(records) + 1:04d}",
                        "size": p.stat().st_size, "sha256": sha(p)})
    expected = label + ".exe"
    check([f["name"] for f in records if f["name"].lower().endswith(".exe")] == [expected],
          "Wrong application identity")
    return records


def database(root, files, label, version, build):
    leaf = label + ".exe"
    # This identifier is shared by the Playroom series so 136 can upgrade
    # 134. The product code includes the build and remains unique.
    identity = "preview-134" if label == PREVIEW else "desktop"
    product = guid(f"{identity}:{version}:{build}")
    upgrade = guid(identity)
    fingerprint = "\n".join(r["sha256"] + " " + r["name"] for r in files)
    package = guid(product + fingerprint)
    major, minor, patch, *_ = map(int, version.split("."))
    check(0 <= major < 256 and 0 <= minor < 256 and 0 <= patch <= 65535 and 0 < build <= 65535,
          "Unsupported package version")
    # The first three fields are the public version. Windows Installer
    # ignores the fourth during upgrade detection. The launcher checks
    # the actual app's monotonically increasing file build independently.
    release = f"{major}.{minor}.{patch}"
    numeric = release + "." + str(build)
    properties = dict(ProductName=label, Manufacturer="DaSilverFire", ProductLanguage=1033,
                      ProductCode=product, ProductVersion=numeric, UpgradeCode=upgrade,
                      ARPNOMODIFY=1, ARPNOREPAIR=1, ARPCOMMENTS=f"Shadow {version} (build {build})",
                      SecureCustomProperties="SHADOWOLDER;SHADOWNEWER", INSTALLLEVEL=1,
                      MSIRESTARTMANAGERCONTROL="Disable", REBOOT="ReallySuppress")
    table(root, "Property", "Property Value", "s72 l0", "Property", properties.items())
    table(root, "Upgrade", "UpgradeCode VersionMin VersionMax Language Attributes Remove ActionProperty",
          "s38 S20 S20 S255 i4 S255 s72", "UpgradeCode VersionMin VersionMax Language Attributes", [
              (upgrade, None, release, None, 512, None, "SHADOWOLDER"),
              (upgrade, release, None, None, 2, None, "SHADOWNEWER")])
    table(root, "LaunchCondition", "Condition Description", "s255 l255", "Condition", [
        ("NOT ALLUSERS", "Shadow installs only for the current user."),
        ("Installed OR NOT SHADOWNEWER", "A newer version of Shadow is already installed.")])
    directories = [
        ("TARGETDIR", None, "SourceDir"), ("LocalAppDataFolder", "TARGETDIR", "."),
        ("ProgramMenuFolder", "TARGETDIR", "."), ("StartupFolder", "TARGETDIR", "."),
        ("USERPROGRAMS", "LocalAppDataFolder", "Programs"),
        ("INSTALLDIR", "USERPROGRAMS", short(label, 90001))]
    ids = {".": "INSTALLDIR"}
    rootIds = sorted({p.as_posix() for f in files for p in Path(f["name"]).parents if p.as_posix() != "."})
    for i, path in enumerate(rootIds):
        d = Path(path)
        ids[path] = f"D{i:04d}"
        directories.append((ids[path], ids[d.parent.as_posix()], short(d.name, 91000 + i)))
    table(root, "Directory", "Directory Directory_Parent DefaultDir", "s72 S72 l255", "Directory", directories)
    component, registry, associations, rows, names = [], [], [], [], []
    main = None
    for i, r in enumerate(files, 1):
        rel = Path(r["name"])
        comp, reg = f"C{i:04d}", f"R{i:04d}"
        # Each file uses its own per-user key path. A normal Start menu
        # launch cannot trigger a repair over the signed in-app updater.
        component.append((comp, guid(identity + "/" + r["name"]), ids[rel.parent.as_posix()], 260, None, reg))
        associations.append(("Companion", comp))
        registry.append((reg, 1, "Software\\ShadowCat\\Setup\\" + identity, r["key"], numeric, comp))
        app = r["name"] == leaf
        filename = short(rel.name, i)
        if not filename.isascii():
            # Avoid depending on the builder's ANSI locale. The final file
            # name is bound as a UTF-16 value in Database.cpp.
            names.extend([r["key"], filename])
            filename = f"Part{i:04d}"
        rows.append((r["key"], comp, filename, r["size"], numeric if app else None,
                     None, 16384, i))
        if app:
            main = r["key"], comp
    table(root, "Component", "Component ComponentId Directory_ Attributes Condition KeyPath",
          "s72 S38 s72 i2 S255 S72", "Component", component)
    table(root, "Registry", "Registry Root Key Name Value Component_",
          "s72 i2 l255 L255 L0 s72", "Registry", registry)
    table(root, "Feature", "Feature Feature_Parent Title Description Display Level Directory_ Attributes",
          "s38 S38 L64 L255 I2 i2 S72 i2", "Feature",
          [("Companion", None, "Shadow", "Shadow for this user", 1, 1, "INSTALLDIR", 0)])
    table(root, "FeatureComponents", "Feature_ Component_", "s38 s72", "Feature_ Component_", associations)
    table(root, "File", "File Component_ FileName FileSize Version Language Attributes Sequence",
          "s72 s72 l255 i4 S72 S20 I2 i2", "File", rows)
    table(root, "Media", "DiskId LastSequence DiskPrompt Cabinet VolumeLabel Source",
          "i2 i4 L64 S255 S32 S72", "DiskId", [(1, len(files), None, "#Shadow.cab", None, None)])
    fileId, mainComp = main
    table(root, "Shortcut", "Shortcut Directory_ Name Component_ Target Arguments Description Hotkey Icon_ IconIndex ShowCmd WkDir",
          "s72 s72 l128 s72 s72 S255 L255 I2 S72 I2 I2 S72", "Shortcut",
          [("StartMenu", "ProgramMenuFolder", short(label, 90002), mainComp, f"[#{fileId}]",
            None, label, None, None, None, 1, "INSTALLDIR")])
    # Startup is opt-in through Setup or Settings. Uninstall removes this
    # product's shortcut even when enabled later from the app.
    table(root, "RemoveFile", "FileKey Component_ FileName DirProperty InstallMode",
          "s72 s72 L255 s72 i2", "FileKey",
          [("OwnStartup", mainComp, short(label + ".lnk", 90003), "StartupFolder", 2)])
    actions = [
        ("FindRelatedProducts", "NOT Installed", 25), ("LaunchConditions", None, 100),
        ("CostInitialize", None, 800), ("FileCost", None, 900), ("CostFinalize", None, 1000),
        ("InstallValidate", None, 1400), ("InstallInitialize", None, 1500),
        ("RemoveExistingProducts", "SHADOWOLDER", 1510), ("ProcessComponents", None, 1600),
        ("UnpublishFeatures", None, 1800), ("RemoveShortcuts", None, 3200),
        ("RemoveRegistryValues", None, 3300), ("RemoveFiles", None, 3500),
        ("RemoveFolders", None, 3600), ("CreateFolders", None, 3700),
        ("InstallFiles", None, 4000), ("CreateShortcuts", None, 4500),
        ("WriteRegistryValues", None, 5000), ("RegisterUser", None, 6000),
        ("RegisterProduct", None, 6100), ("PublishFeatures", None, 6300),
        ("PublishProduct", None, 6400), ("InstallFinalize", None, 6600)]
    table(root, "InstallExecuteSequence", "Action Condition Sequence", "s72 S255 I2", "Action", actions)
    cabinet(root, files)
    return dict(product=product, upgrade=upgrade, package=package, label=label, names=names,
                version=version, build=build, numeric=numeric)


def generate(builder, folder, output, version, build, preview, fixture=False):
    label = PREVIEW if preview else SHIPPING
    files = gather(folder, label)
    if not fixture:
        if preview:
            check(len(files) == 49 and sum(f["name"].endswith(".shadowpack") for f in files) == 1,
                  "Supply the complete extracted preview")
        else:
            sys.path.insert(0, str(PROJECT / "Windows/Updates"))
            from feed import FILES
            check({row["name"] for row in files} == set(FILES), "Supply the exact release updater file set")
        exe = (folder / (label + ".exe")).read_bytes()
        numeric = tuple(map(int, version.split(".")[:3]))
        check(len(numeric) == 3 and struct.pack("<4I", 0xfeef04bd, 0x10000,
              numeric[0] * 65536 + numeric[1], numeric[2] * 65536 + build) in exe and
              (label + ".exe\0").encode("utf-16-le") in exe, "Version resource does not match this package")
    output.mkdir(parents=True, exist_ok=False)
    root = output / "Tables"
    root.mkdir()
    info = database(root, files, label, version, build)
    target = output / "Shadow.msi"
    prefix = [] if os.name == "nt" else [os.environ.get("WINE", "wine")]
    subprocess.run(prefix + [str(builder), win(root), win(target), info["package"], label] +
                   info.pop("names"), check=True)
    info["msi"] = {"size": target.stat().st_size, "sha256": sha(target)}
    info["files"] = [{k: v for k, v in f.items() if k != "file"} for f in files]
    (output / "Package.json").write_text(json.dumps(info, indent=2) + "\n")
    return info


def header(root, info):
    def literal(s):
        return "L" + json.dumps(s, ensure_ascii=True)

    n = [int(x) for x in info["numeric"].split(".")]
    text = ["#pragma once", "namespace shadowSetup {"]
    for key, value in (("title", info["label"]), ("version", info["version"]),
                       ("executable", info["label"] + ".exe"),
                       ("productCode", info["product"]), ("upgradeCode", info["upgrade"])):
        text.append(f"inline constexpr wchar_t {key}[] = {literal(value)};")
    text.extend([
        "inline constexpr bool preview = " + ("true;" if info["label"] == PREVIEW else "false;"),
        f"inline constexpr unsigned versionHigh = {n[0] * 65536 + n[1]}u, versionLow = {n[2] * 65536 + n[3]}u;",
        f"inline constexpr unsigned packageBytes = {info['msi']['size']}u;",
        'inline constexpr char packageSHA[] = "' + info["msi"]["sha256"] + '";',
        "struct File { const wchar_t *name; unsigned bytes; const char *sha; };",
        "inline constexpr File files[]{"])
    for f in info["files"]:
        name = literal(f["name"].replace("/", "\\"))
        text.append(f'    {{{name}, {f["size"]}u, "{f["sha256"]}"}},')
    (root / "PackageInfo.hpp").write_text("\n".join(text + ["};", "}", ""]))
    fields = ",".join(map(str, n))
    # windres accepts forward slashes on native Windows and cross builds.
    for path in (HERE / "Setup.manifest", PROJECT / "Assets/Shadow.ico"):
        check(path.is_file(), "Missing setup resources")
    (root / "Setup.rc").write_text(f'''#include <windows.h>
1 ICON "{(PROJECT / "Assets/Shadow.ico").as_posix()}"
1 24 "{(HERE / "Setup.manifest").as_posix()}"
201 RCDATA "Shadow.msi"
1 VERSIONINFO
FILEVERSION {fields}
PRODUCTVERSION {fields}
FILEOS VOS_NT_WINDOWS32
FILETYPE VFT_APP
BEGIN
 BLOCK "StringFileInfo"
 BEGIN
  BLOCK "040904b0"
  BEGIN
   VALUE "CompanyName", "DaSilverFire"
   VALUE "FileDescription", "Shadow Setup"
   VALUE "ProductName", "{info["label"]}"
   VALUE "ProductVersion", "{info["version"]}"
   VALUE "FileVersion", "{info["numeric"]}"
  END
 END
 BLOCK "VarFileInfo"
 BEGIN
  VALUE "Translation", 0x409, 1200
 END
END
''')


def launcher(root, info, cxx="x86_64-w64-mingw32-g++", rc="x86_64-w64-mingw32-windres"):
    header(root, info)
    binary = "Shadow-" + ("Playroom-Preview-" if info["label"] == PREVIEW else "")
    binary += f"{info['version']}-Windows-x64"
    binary += f"-{info['build']}-Setup.exe" if info["label"] == PREVIEW else "-Setup.exe"
    subprocess.run([rc, "-O", "coff", "Setup.rc", "-o", "Setup.res"], cwd=root, check=True)
    subprocess.run([cxx, "-std=c++20", "-O2", "-Wall", "-Wextra", "-static", "-s", "-municode",
                    "-mwindows", "-DUNICODE", "-D_UNICODE", "-I.", str(HERE / "Launcher.cpp"), "Setup.res",
                    "-lole32", "-luuid", "-lshell32", "-lcomctl32", "-lmsi", "-lbcrypt", "-lversion",
                    "-o", binary], cwd=root, check=True)
    exe = root / binary
    prefix = [] if os.name == "nt" else [os.environ.get("WINE", "wine")]
    subprocess.run(prefix + [str(exe), "--verify-only"], check=True)
    result = dict(file=binary, bytes=exe.stat().st_size, sha256=sha(exe))
    (root / "Setup.json").write_text(json.dumps(result, indent=2) + "\n")
    print("PASS", result["sha256"], binary)
    return exe


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path, help="exact, extracted portable folder")
    p.add_argument("output", type=Path, help="new scratch folder, never the live app or the input folder")
    p.add_argument("--preview", action="store_true")
    p.add_argument("--version", required=True)
    p.add_argument("--build", type=int, required=True)
    p.add_argument("--cxx", default="x86_64-w64-mingw32-g++")
    p.add_argument("--rc", default="x86_64-w64-mingw32-windres")
    args = p.parse_args()
    check(re.fullmatch(r"(?:0|[1-9][0-9]{0,4})(?:\.(?:0|[1-9][0-9]{0,4})){2,3}", args.version), "Bad version")
    root = args.output.resolve()
    check(not root.is_relative_to(args.folder.resolve()) and not root.exists(), "Use a new setup directory")
    root.mkdir(parents=True)
    builder = root / "Database.exe"
    subprocess.run([args.cxx, "-std=c++20", "-DUNICODE", "-D_UNICODE", "-municode", "-static", "-s",
                    "-Wall", "-Wextra", "-O1", str(HERE / "Database.cpp"), "-o", str(builder),
                    "-lmsi", "-lole32"], check=True)
    info = generate(builder, args.folder.resolve(), root / "Product", args.version, args.build, args.preview)
    launcher(root / "Product", info, args.cxx, args.rc)


if __name__ == "__main__":
    main()

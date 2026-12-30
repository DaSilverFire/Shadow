#!/bin/bash
# Build or check a native, current-user installer without running it.
# See macos_setup.md for examples and the separate public signing workflow.
set -eu
export PATH=/usr/bin:/bin:/usr/sbin:/sbin
umask 077
exec /usr/bin/python3 -I -B - "$@" <<'PY'
import argparse
import hashlib
import json
import os
from pathlib import Path
import plistlib
import re
import shutil
import stat
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as XML


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def run(*args):
    p = subprocess.run([str(x) for x in args], stdout=subprocess.PIPE,
                       stderr=subprocess.STDOUT, text=True)
    if p.returncode:
        raise ValueError(p.stdout.strip() or f"{args[0]} returned {p.returncode}")
    return p.stdout.strip()


def digest(path):
    h = hashlib.sha256()
    with path.open("rb") as src:
        for block in iter(lambda: src.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def contents(app):
    """Capture bytes, modes and internal links, including nested update helpers."""
    entries = {}
    for path in [app, *sorted(app.rglob("*"))]:
        relative = path.relative_to(app).as_posix()
        mode = path.lstat().st_mode
        if stat.S_ISLNK(mode):
            link = os.readlink(path)
            require(not os.path.isabs(link) and app in path.resolve(strict=True).parents,
                    f"Link leaves the bundle: {relative}")
            value = ("link", link)
        elif stat.S_ISREG(mode):
            require(path.suffix.lower() != ".shadowpack", "The offline pet pack belongs beside the installer")
            value = ("file", stat.S_IMODE(mode), digest(path))
        else:
            require(stat.S_ISDIR(mode), f"Unsupported item: {relative}")
            value = ("folder", stat.S_IMODE(mode))
        entries[relative] = value
    return entries


def signature(app):
    run("codesign", "--verify", "--strict", "--deep", "--all-architectures", app)
    info = run("codesign", "--display", "--verbose=3", app)
    identity = dict(line.split("=", 1) for line in info.splitlines() if "=" in line)
    return {k: identity[k] for k in ("Identifier", "TeamIdentifier", "CDHash")}


def match(app, expected, signed):
    require(contents(app) == expected, f"Bundle tree or bytes changed in {app.name}")
    require(signature(app) == signed, f"Signing identity changed in {app.name}")


def field(info, key, pattern):
    value = info.get(key)
    require(isinstance(value, str) and re.fullmatch(pattern, value), f"Invalid {key}")
    return value


def metadata(app):
    require(app.is_dir() and app.suffix == ".app" and
            re.fullmatch(r"Shadow(?: [A-Za-z0-9][A-Za-z0-9 ._()-]*)?", app.stem),
            "Use a built Shadow.app or named Shadow preview")
    with (app / "Contents/Info.plist").open("rb") as src:
        info = plistlib.load(src)
    require(info.get("CFBundlePackageType") == "APPL", "The supplied bundle is not an app")
    identifier = field(info, "CFBundleIdentifier", r"[A-Za-z0-9-]+(?:\.[A-Za-z0-9-]+)+")
    build = field(info, "CFBundleVersion", r"[1-9][0-9]*(?:\.[0-9]+){0,2}")
    version = field(info, "CFBundleShortVersionString", r"[0-9]+(?:\.[0-9]+){0,3}")
    minimum = field(info, "LSMinimumSystemVersion", r"[0-9]+(?:\.[0-9]+){0,2}")
    executable = field(info, "CFBundleExecutable", r"[^/\x00]+")
    binary = app / "Contents/MacOS" / executable
    require(binary.is_file() and os.access(binary, os.X_OK), "Missing app executable")
    arches = run("lipo", "-archs", binary).split()
    require(arches and set(arches) <= {"arm64", "x86_64"}, "Unsupported executable architecture")
    return identifier, build, version, minimum, ",".join(arches)


def copy_pages(resources, app, version, build):
    # Native Installer renders these documents locally. No HTML or external links.
    title = app.stem
    pages = {
        "Welcome.rtf": [
            (True, title),
            (False, f"Version {version}  (build {build})"),
            (True, "Only for your account"),
            (False, "Quit this copy of Shadow before continuing. Installer will place "
                    f"{app.name} in your home Applications folder."),
            (False, "The optional pet pack and examples stay separate. "
                    "Your login settings stay as they are.")],
        "Finish.rtf": [
            (True, "Open Shadow"),
            (False, f"Press Command-Space and search for {title}."),
            (False, "If Spotlight is still indexing, open Finder and press "
                    "Shift-Command-G. Enter ~/Applications and open " + app.name + "."),
            (True, "Find your companion"),
            (False, "Use the Shadow icon in the menu bar to open settings.")],
    }
    if int(build.split(".")[0]) >= 109:
        pages["Finish.rtf"].append((False, "In Shadow, choose Settings > Apps > Open at login "
                                           "to start quietly in the menu bar."))
    for name, paragraphs in pages.items():
        text = r"{\rtf1\ansi\deff0{\fonttbl{\f0\fnil Helvetica Neue;}}\f0 "
        for heading, paragraph in paragraphs:
            style = r"\b\fs32 " if heading else r"\b0\fs26 "
            text += r"\pard\sa220 " + style + paragraph + r"\par "
        (resources / name).write_text(text + "}", encoding="ascii")


def build_setup(tmp, app, package, info, expected, signed):
    identifier, build, version, minimum, arch = info
    component = identifier + ".pkg"
    payload, pages = tmp / "Root", tmp / "Pages"
    payload.mkdir(mode=0o755)
    payload.chmod(0o755)
    pages.mkdir()
    copy_pages(pages, app, version, build)
    stage = payload / app.name
    run("ditto", "--noextattr", app, stage)
    match(stage, expected, signed)
    rules = [dict(RootRelativeBundlePath=app.name, BundleIsRelocatable=False,
                  BundleHasStrictIdentifier=True, BundleIsVersionChecked=True,
                  BundleOverwriteAction="upgrade")]
    components = tmp / "Rules.plist"
    components.write_bytes(plistlib.dumps(rules))
    raw, part = tmp / "Unsigned.pkg", tmp / "Part"
    run("pkgbuild", "--root", payload, "--component-plist", components,
        "--identifier", component, "--version", build, "--ownership", "recommended",
        "--install-location", "/Applications", "--min-os-version", minimum, raw)

    # pkgbuild defaults to auth=root, even for a home-only product. Set the
    # unsigned component policy before assembly. Never edit the signed app.
    run("pkgutil", "--expand", raw, part)
    record = XML.parse(part / "PackageInfo")
    record.getroot().set("auth", "none")
    # The existing Applications folder belongs to the user. Preserve its mode.
    record.getroot().set("overwrite-permissions", "false")
    record.write(part / "PackageInfo", encoding="utf-8", xml_declaration=True)
    run("pkgutil", "--flatten", part, tmp / "Application.pkg")

    doc = XML.Element("installer-gui-script", minSpecVersion="2")
    add = XML.SubElement
    add(doc, "title").text = app.stem
    add(doc, "welcome", file="Welcome.rtf")
    add(doc, "conclusion", file="Finish.rtf")
    add(doc, "domains", enable_currentUserHome="true", enable_localSystem="false",
        enable_anywhere="false")
    add(doc, "options", customize="never", hostArchitectures=arch, **{"require-scripts": "false"})
    add(add(add(doc, "volume-check"), "allowed-os-versions"), "os-version", min=minimum)
    add(add(doc, "choices-outline"), "line", choice="shadow")
    add(add(doc, "choice", id="shadow", visible="false"), "pkg-ref", id=component)
    add(doc, "pkg-ref", id=component, version=build, auth="none",
        onConclusion="none").text = "Application.pkg"
    distribution = tmp / "Distribution.xml"
    XML.ElementTree(doc).write(distribution, encoding="utf-8", xml_declaration=True)
    run("productbuild", "--distribution", distribution, "--package-path", tmp,
        "--resources", pages, "--identifier", identifier + ".installer",
        "--version", build, package)


def verify(tmp, app, package, info, expected, signed):
    identifier, build, version, minimum, arch = info
    component = identifier + ".pkg"
    expanded = tmp / "Expanded"
    run("pkgutil", "--expand-full", package, expanded)
    require({p.name for p in expanded.iterdir()} == {"Distribution", "Resources", "Application.pkg"},
            "Unexpected item in installer")
    resources = expanded / "Resources"
    reference = tmp / "Reference"
    reference.mkdir()
    copy_pages(reference, app, version, build)
    require({p.name for p in resources.iterdir()} == {"Welcome.rtf", "Finish.rtf"} and
            all(not p.is_symlink() and p.read_bytes() == (reference / p.name).read_bytes()
                for p in resources.iterdir()), "Unexpected installer resources")
    dist = XML.parse(expanded / "Distribution").getroot()
    require(dist.findtext("title") == app.stem and
            dist.find("welcome").get("file") == "Welcome.rtf" and
            dist.find("conclusion").get("file") == "Finish.rtf", "Unexpected introduction")
    elements = {"installer-gui-script", "title", "welcome", "conclusion", "domains",
                "options", "volume-check", "allowed-os-versions", "os-version", "choices-outline",
                "line", "choice", "pkg-ref", "bundle-version", "bundle", "product"}
    require(all(n.tag in elements for n in dist.iter()), "Unexpected installer logic")
    require(all(n.get("id") == component for n in dist.findall(".//pkg-ref")) and
            len(dist.findall("choice")) == 1 and dist.find("choice").attrib ==
            {"id": "shadow", "visible": "false"}, "Unexpected installer choices")
    domains = dist.findall("domains")
    require(len(domains) == 1 and domains[0].attrib == dict(enable_currentUserHome="true",
            enable_localSystem="false", enable_anywhere="false"), "Unexpected installation domains")
    options = dist.find("options")
    require(options is not None and options.get("require-scripts") == "false" and
            options.get("hostArchitectures") == arch and dist.find(".//script") is None,
            "Unexpected package requirements")
    require(dist.find("volume-check/allowed-os-versions/os-version").get("min") == minimum,
            "Wrong minimum macOS version")
    target = dist.find("product")
    require(target.get("id") == identifier + ".installer" and target.get("version") == build,
            "Wrong product identity")
    refs = [node for node in dist.findall(".//pkg-ref") if (node.text or "").strip()]
    require(len(refs) == 1 and refs[0].text == "#Application.pkg" and
            refs[0].get("id") == component and refs[0].get("version") == build and
            refs[0].get("auth") == "none" and refs[0].get("onConclusion") == "none",
            "Unexpected package reference")
    part = expanded / "Application.pkg"
    require({p.name for p in part.iterdir()} == {"Bom", "PackageInfo", "Payload"},
            "Scripts or unexpected component files")
    pi = XML.parse(part / "PackageInfo").getroot()
    flags = {"auth": "none", "identifier": component, "version": build,
             "install-location": "/Applications", "postinstall-action": "none",
             "overwrite-permissions": "false"}
    require(all(pi.get(k) == v for k, v in flags.items()), "Wrong component policy")
    require(pi.get("relocatable", "false") == "false" and pi.find("relocate/bundle") is None and
            pi.find("scripts") is None, "The app must remain at its fixed location")
    for tag in ("bundle-version", "upgrade-bundle", "strict-identifier"):
        require([n.get("id") for n in pi.findall(tag + "/bundle")] == [identifier],
                f"Missing {tag} rule")
    bundles = pi.findall("bundle")
    require(len(bundles) == 1 and bundles[0].get("id") == identifier and
            bundles[0].get("path") == "./" + app.name and bundles[0].get("CFBundleVersion") == build
            and bundles[0].get("CFBundleShortVersionString") == version, "Wrong app in component")
    root = part / "Payload"
    require([p.name for p in root.iterdir()] == [app.name], "Expected exactly one app")
    match(root / app.name, expected, signed)
    match(app, expected, signed)


def main():
    p = argparse.ArgumentParser(prog="macos_setup.sh")
    p.add_argument("--verify-only", action="store_true", help="Check a previously built package")
    p.add_argument("app", type=Path)
    p.add_argument("package", type=Path)
    args = p.parse_args()
    require(sys.platform == "darwin", "Run on macOS with Xcode command line tools")
    require(not args.app.is_symlink() and not args.package.is_symlink(), "Use real local paths")
    app = args.app.resolve(strict=True)
    package = args.package.parent.resolve(strict=True) / args.package.name
    require(package.suffix.lower() == ".pkg", "Provide an output name ending in .pkg")
    require(app not in package.parents and not any(p.suffix == ".app" for p in package.parents),
            "Keep the installer outside application bundles")
    for root in (Path("/Applications"), Path.home() / "Applications", Path("/System")):
        require(root not in app.parents and root not in package.parents, "Use a private build directory")
    if args.verify_only:
        require(package.is_file(), "Package not found")
    else:
        require(not package.exists(), "Output exists. Choose a fresh filename or use --verify-only")
    expected, signed, info = contents(app), signature(app), metadata(app)
    require(signed["Identifier"] == info[0], "The signature and Info.plist identifiers differ")

    base = Path(tempfile.gettempdir()).resolve(strict=True)
    require(app != base and app not in base.parents, "Use a temporary location outside the app")
    with tempfile.TemporaryDirectory(prefix="ShadowSetup-") as workspace:
        tmp = Path(workspace).resolve(strict=True)
        # productbuild searches its current directory for components, so only
        # the component created inside this new directory can be selected.
        os.chdir(tmp)
        source = package if args.verify_only else tmp / "Result.pkg"
        if not args.verify_only:
            build_setup(tmp, app, source, info, expected, signed)
        verify(tmp, app, source, info, expected, signed)
        sha = digest(source)
        if not args.verify_only:
            # Do not replace other builds, including a file that appeared
            # between the initial existence check and export.
            with source.open("rb") as src, package.open("xb") as dest:
                shutil.copyfileobj(src, dest, 1 << 20)
            require(digest(package) == sha, "Installer copy failed verification")
        os.chdir(tmp.parent)
    print(json.dumps(dict(app=app.name, bundleID=info[0], version=info[2], build=info[1],
        minimumMacOS=info[3], architectures=info[4].split(","), package=package.name,
        domain="CurrentUserHomeDirectory", destination="~/Applications/" + app.name,
        authentication="none", scripts=0, relocatable=False, versionChecked=True,
        strictIdentifier=True, signing=signed, entries=len(expected),
        files=sum(x[0] == "file" for x in expected.values()),
        links=sum(x[0] == "link" for x in expected.values()),
        bytes=package.stat().st_size, sha256=sha), ensure_ascii=False, indent=2))


try:
    main()
except (OSError, ValueError, KeyError, AttributeError, RuntimeError, XML.ParseError, plistlib.InvalidFileException) as err:
    sys.exit(f"Shadow package check failed: {err}")
PY

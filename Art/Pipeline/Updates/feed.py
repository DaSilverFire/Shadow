#!/usr/bin/env python3
"""Create a signed GitHub release feed next to a notarized Shadow DMG.

No network write. The signing tool reads a dedicated Keychain item. Never
pass the private signing key as an argument or store it in the project.
"""
import argparse
import datetime
import email.utils
from pathlib import Path
import re
import subprocess
from xml.etree import ElementTree as ET

NAMESPACE = "http://www.andymatuschak.org/xml-namespaces/sparkle"
IDENTIFIER = "local.shadowcat.companion"
ACCOUNT = IDENTIFIER + ".Sparkle"
FEED = "Shadow-macOS.xml"


def document(bundle, version, build, source, archive, signature, notes):
    ET.register_namespace("sparkle", NAMESPACE)
    def sparkle(field):
        return "{" + NAMESPACE + "}" + field
    root = ET.Element("rss", version="2.0")
    channel = ET.SubElement(root, "channel")
    ET.SubElement(channel, "title").text = "Shadow for Mac"
    ET.SubElement(channel, sparkle("bundleIdentifier")).text = bundle
    item = ET.SubElement(channel, "item")
    ET.SubElement(item, "title").text = "Shadow " + version
    ET.SubElement(item, sparkle("version")).text = str(build)
    ET.SubElement(item, sparkle("shortVersionString")).text = version
    ET.SubElement(item, sparkle("minimumSystemVersion")).text = "14.0"
    ET.SubElement(item, "pubDate").text = email.utils.format_datetime(
        datetime.datetime.now(datetime.timezone.utc), usegmt=True)
    ET.SubElement(item, "description", {sparkle("format"): "plain-text"}).text = notes
    ET.SubElement(item, "enclosure", {"url": source, "length": str(archive.stat().st_size),
                                     "type": "application/octet-stream", sparkle("edSignature"): signature})
    ET.indent(root)
    return ET.tostring(root, encoding="utf-8", xml_declaration=True) + b"\n"


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("tools", type=Path, help="bin directory from fetch.sh")
    ap.add_argument("archive", type=Path, help="Shadow-X.Y-macOS-universal.dmg")
    ap.add_argument("build", type=int, help="CFBundleVersion inside the disk image")
    ap.add_argument("notes", type=Path, help="short plain-text Mac release notes")
    args = ap.parse_args()
    archive = args.archive.resolve()
    match = re.fullmatch(r"Shadow-([0-9]{1,6}(?:\.[0-9]{1,6}){1,3})-macOS-universal\.dmg",archive.name)
    if not match or not archive.is_file() or args.build <= 0:
        ap.error("Specify a versioned Shadow Mac disk image and positive build number.")
    target = archive.with_name(FEED)
    if target.exists():
        ap.error("Choose a directory without an existing feed.")
    notes = args.notes.read_text(encoding="utf8").strip()
    if not notes or len(notes) > 4096: ap.error("Supply 1 to 4096 characters of plain text.")
    version = match.group(1)
    link = f"https://github.com/DaSilverFire/Shadow/releases/download/v{version}/{archive.name}"
    key = subprocess.check_output([args.tools/"generate_keys","--account",ACCOUNT,"-p"],text=True).strip()
    if key != Path(__file__).with_name("Shadow.pub").read_text().strip():
        ap.error("The public verification key differs from the distribution key.")
    tool = [args.tools/"sign_update","--account",ACCOUNT]
    signature = subprocess.check_output([*tool,"-p",archive],text=True).strip()
    if not re.fullmatch(r"[A-Za-z0-9+/]{86}==", signature):
        ap.error("Signature was not generated.")
    temporary = target.with_name("Unpublished-Shadow.xml")
    with temporary.open("xb") as f:
        f.write(document(IDENTIFIER,version,args.build,link,archive,signature,notes))
    try:
        subprocess.run([*tool,temporary],check=True)
        subprocess.run([*tool,"--verify",archive,signature],check=True)
        subprocess.run([*tool,"--verify",temporary],check=True)
        temporary.rename(target)
    finally:
        temporary.unlink(missing_ok=True)
    print("Verified",target.name,"and",archive.name)


if __name__ == "__main__":
    main()

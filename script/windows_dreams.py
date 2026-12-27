#!/usr/bin/env python3
"""Bundle the 21 miniatures from DreamTiles.swift as individual Windows PNG resources.

Normal builds need only Python. On a Mac, --ink also exports the five tiny decorations from
DreamInk.swift. Those are checked in with Signs and Toys so a Windows build needs no Swift.
"""
import base64
import re
import subprocess
import sys
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parent.parent
mac = root / "Sources/ShadowMac"
art = root / "Windows/Art"
kinds = {"fish": 6, "yarn": 1, "mouse": 1, "butterfly": 6, "bone": 1, "ball": 1, "disc": 1,
         "carrot": 1, "berry": 1, "bamboo": 1, "apple": 1}
ink = ("pearl", "cloud", "breath", "glint", "droplet")


def decorations():
    # Keep the exact Mac definition of each subject without bringing in the AppKit player.
    source = (mac / "Dreams.swift").read_text()
    kind = re.search(r"^enum DreamKind:.*?^\}", source, re.M | re.S)
    if not kind:
        sys.exit("DreamKind changed")
    with tempfile.TemporaryDirectory() as build:
        main = Path(build) / "main.swift"
        main.write_text("import Foundation\nimport ImageIO\nenum PetSpecies { case cat, dog, fox, rabbit, redPanda, raccoon }\n" + kind[0] + r"""
let folder = URL(fileURLWithPath: CommandLine.arguments[1])
var written = Set<String>()
for cut in DreamInk.pieces(for: .fish) where cut.part != .subject {
    let key = String(describing: cut.part)
    if !written.insert(key).inserted { continue }
    let url = folder.appendingPathComponent("Dream-" + key + ".png")
    let dst = CGImageDestinationCreateWithURL(url as CFURL, "public.png" as CFString, 1, nil)!
    CGImageDestinationAddImage(dst, cut.image, nil)
    precondition(CGImageDestinationFinalize(dst))
}
precondition(written.count == 5)
""")
        tool = Path(build) / "ink"
        subprocess.run(["xcrun", "swiftc", main, mac / "DreamInk.swift", mac / "DreamTiles.swift", "-o", tool], check=True)
        subprocess.run([tool, art], check=True)


def bundle(out):
    out.mkdir(parents=True, exist_ok=True)
    src = (mac / "DreamTiles.swift").read_text()
    found = dict(re.findall(r"case \.(\w+):\s*art = \[(.*?)\]", src, re.S))
    if set(found) != set(kinds):
        sys.exit("DreamTiles.swift has a different list of subjects")
    files = {key: art / ("Dream-" + key + ".png") for key in ink}
    for key, required in kinds.items():
        cuts = re.findall('"""(.*?)"""', found[key], re.S)
        if len(cuts) != required:
            sys.exit(f"Expected {required} frames for {key}, got {len(cuts)}")
        for n, png in enumerate(cuts):
            data = base64.b64decode("".join(png.split()), validate=True)
            if data[:8] != b"\x89PNG\r\n\x1a\n" or data[16:24] != b"\0\0\0\xc0\0\0\0\xc0":
                sys.exit(f"Invalid miniature {key} {n}")
            name = key + str(n)
            files[name] = path = out / (name + ".png")
            path.write_bytes(data)
    lines = []
    for name, path in files.items():
        if not path.is_file():
            sys.exit(f"Missing art {path}")
        lines.append(f'DREAM_{name.upper()} PNG "{path.resolve().as_posix()}"\n')
    (out / "Dreams.rc").write_text("".join(lines))


if __name__ == "__main__":
    if sys.argv[1:] == ["--ink"]:
        decorations()
    elif len(sys.argv) == 2:
        bundle(Path(sys.argv[1]))
    else:
        sys.exit("windows_dreams.py [--ink | output-directory]")

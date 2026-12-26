"""The letters of the Windows app: five weights of Nunito, with what Western Europe writes with.

    python letters.py <Nunito[wght].ttf> <folder>

SF Pro Rounded, which the Mac app uses, may only be used on Apple's systems. Nunito is under the
SIL Open Font License (Windows/Licenses/Nunito.txt). One file for each weight, as older versions
of Windows don't understand a font that has them all.
"""

import sys
from pathlib import Path
from fontTools import subset
from fontTools.ttLib import TTFont
from fontTools.varLib import instancer

NAMES = {500: "Medium", 600: "SemiBold", 700: "Bold", 800: "ExtraBold", 900: "Black"}
source, folder = sys.argv[1], Path(sys.argv[2])
folder.mkdir(parents=True, exist_ok=True)
for weight, name in NAMES.items():
    font = instancer.instantiateVariableFont(TTFont(source), {"wght": weight})
    options = subset.Options()
    options.layout_features = ["kern", "mark", "liga", "tnum", "lnum", "case"]
    options.name_IDs = ["*"]
    options.hinting = False
    cut = subset.Subsetter(options)
    cut.populate(unicodes=[*range(0x20, 0x7F), *range(0xA0, 0x180), 0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2026, 0x20AC, 0x2122, 0x00D7])
    cut.subset(font)
    table = font["name"]
    table.names = [n for n in table.names if n.nameID in (0, 5, 13, 14)]
    for i, text in {1: "Nunito", 2: name, 3: f"Nunito {name}", 4: f"Nunito {name}", 6: f"Nunito-{name}"}.items():
        table.setName(text, i, 3, 1, 0x409)
    font["OS/2"].usWeightClass = weight
    font["OS/2"].fsSelection = font["OS/2"].fsSelection & ~0x61 | (0x20 if weight == 700 else 0x40)
    font["head"].macStyle = int(weight == 700)
    path = folder / f"Nunito-{weight}.ttf"
    font.save(path)
    print(path.name, path.stat().st_size, len(font.getGlyphOrder()), "glyphs")

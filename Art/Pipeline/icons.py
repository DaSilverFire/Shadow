"""The icons of the Windows app.

    python icons.py <Shadow.iconset> <folder from Signs.swift> <Shadow.ico> <folder for the heads>

Large pictures are kept as PNG, and the small ones as plain bitmaps, which everything can read.
"""

import io
import struct
import sys
from pathlib import Path
from PIL import Image


def write(path, images):
    blobs = []
    for im in images:
        im = im.convert("RGBA")
        w, h = im.size
        if w >= 128:
            out = io.BytesIO()
            im.save(out, "PNG", optimize=True)
            blobs.append((w, h, out.getvalue()))
            continue
        px = im.tobytes("raw", "BGRA")
        rows = b"".join(px[y * w * 4 : (y + 1) * w * 4] for y in range(h - 1, -1, -1))
        mask = b"\0" * (((w + 31) // 32 * 4) * h)
        size = len(rows) + len(mask)
        blobs.append((w, h, struct.pack("<IiiHHIIiiII", 40, w, h * 2, 1, 32, 0, size, 0, 0, 0, 0) + rows + mask))
    head, body = struct.pack("<HHH", 0, 1, len(blobs)), b""
    start = 6 + 16 * len(blobs)
    for w, h, b in blobs:
        head += struct.pack("<BBBBHHII", w % 256, h % 256, 0, 0, 1, 32, len(b), start + len(body))
        body += b
    Path(path).write_bytes(head + body)


iconset, signs, icon, heads = map(Path, sys.argv[1:5])
big = Image.open(iconset / "icon_512x512@2x.png").convert("RGBA")
# Windows leaves no room around its icons, so neither does this one.
left, top, right, bottom = big.getbbox()
x, y, r = (left + right) / 2, (top + bottom) / 2, max(right - left, bottom - top) / 2 * 1.02
cut = big.crop((int(x - r), int(y - r), int(x + r), int(y + r)))
write(icon, [cut.resize((s, s), Image.LANCZOS) for s in (16, 20, 24, 32, 40, 48, 64, 128, 256)])
for tone in ("light", "dark"):
    sizes = (16, 20, 24, 28, 32, 40, 48, 64)
    for kind in ("head", "dog", "fox", "rabbit", "panda", "raccoon"):
        write(heads / f"{kind.title()}-{tone}.ico", [Image.open(signs / f"{kind}-{tone}-{s}.png") for s in sizes])

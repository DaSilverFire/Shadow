"""Sprite compositing pass. Keep one scale and one projected ground pivot.

Shadows come from the animated bone positions stored by export.py. A narrow
translucent keyline separates very dark fur from dark menu bars and wallpaper.
This pass is transparent RGBA and has no dependency on a desktop background.
"""

from pathlib import Path
import math
from PIL import Image, ImageFilter
import numpy as np
import accents


def ground(info, clip, heading, frame, side):
    u = side / info["worldWidth"]
    a = math.pi * heading / (len(info["names"]) / 2)
    ca, sa = math.cos(a), math.sin(a)
    px, py = (v * side for v in info["pivot"])
    sine = math.sin(math.radians(info["elevation"]))
    field = np.zeros((side, side), np.float32)
    for x, y, z, radius, weight in clip["shadows"][frame]:
        gap = max(0.0, z - radius * 0.83)
        amp = weight * math.exp(-gap * 1.82)
        if amp < 0.006:
            continue
        cx = px + u * (x * ca + y * sa + 0.046 * z)
        cy = py - u * (y * ca - x * sa - 0.055 * z) * sine
        sx = u * (radius * 0.88 + 0.18 * gap)
        sy = u * (radius * 0.375 + 0.119 * gap)
        x0, x1 = max(2, int(cx - 2.3 * sx)), min(side - 2, int(cx + 2.3 * sx) + 1)
        y0, y1 = max(2, int(cy - 2.3 * sy)), min(side - 2, int(cy + 2.3 * sy) + 1)
        if x1 <= x0 or y1 <= y0:
            continue
        xs = ((np.arange(x0, x1, dtype=np.float32) + 0.5 - cx) / sx) ** 2
        ys = ((np.arange(y0, y1, dtype=np.float32) + 0.5 - cy) / sy) ** 2
        field[y0:y1, x0:x1] += amp * np.exp(-ys[:, None] - xs[None, :])
    shade = Image.new("RGBA", (side, side), (25, 15, 30, 0))
    shade.putalpha(Image.fromarray((255 * np.minimum(field, 0.33)).astype("uint8")))
    return shade


def render(source, info, clip, heading, frame, side, outline=True):
    with Image.open(source) as original:
        assert original.mode == "RGBA" and original.size == (info["renderSide"],) * 2, source
        raw = original.getbbox()
        assert raw and min(raw[0], raw[1], original.width - raw[2], original.height - raw[3]) >= 5, (
            source,
            raw,
        )
        # RGBA resampling is premultiplied inside Pillow. Bicubic prevents
        # soft transparent halos around the fine edges and individual tips.
        tile = original.resize((side, side), Image.Resampling.BICUBIC)
    base = ground(info, clip, heading, frame, side)
    if outline:
        alpha = tile.getchannel("A")
        trim = alpha.filter(ImageFilter.MaxFilter(9)).filter(ImageFilter.GaussianBlur(0.68))
        line = Image.new("RGBA", tile.size, (255, 248, 229, 0))
        line.putalpha(trim.point(lambda n: round(n * 0.83)))
        base.alpha_composite(line)
    base.alpha_composite(tile)
    accents.add(base, info, clip, heading, frame)
    bbox = base.getbbox()
    assert bbox and min(bbox[0], bbox[1], side - bbox[2], side - bbox[3]) >= 1, (source, bbox)
    return base


if __name__ == "__main__":
    import sys, json

    d = Path(sys.argv[1])
    info = json.loads((d / "render.json").read_text())
    out = Path(sys.argv[2])
    out.mkdir(exist_ok=True, parents=True)
    for file in sorted(d.glob("*/*/[0-9]*.png")):
        key = file.parent.parent.name
        h = info["names"].index(file.parent.name)
        clip = next(c for c in info["clips"] if c["key"] == key)
        img = render(file, info, clip, h, int(file.stem), 384)
        img.save(out / f"{key}-{h:02}-{file.stem}.png", compress_level=6)

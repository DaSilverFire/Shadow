"""A ten-pose model card, from the same RGBA cells used on the desktop."""

import json
from pathlib import Path
from PIL import Image

root = Path(__file__).resolve().parents[2]
source = root / "Assets/Sprites"
info = json.loads((source / "clips.json").read_text())
shots = [
    ("idle", 0.11, "S"),
    ("idle", 0.08, "SW"),
    ("idle", 0.20, "W"),
    ("idle", 0.20, "N"),
    ("sit", 0.12, "SW"),
    ("left", 0.32, "S"),
    ("meow", 0.35, "S"),
    ("sleep", 0.35, "S"),
    ("run", 0.407, "W"),
    ("yarn", 0.41, "SW"),
]
out = Image.new("RGB", (1330, 548), "#ebeae9")
side = info["side"]
for i, (k, t, view) in enumerate(shots):
    c = next(row for row in info["clips"] if row["key"] == k)
    frame = round(t * (c["frames"] - (0 if c["loop"] else 1)))
    x, y = (frame % c["columns"]) * side, (frame // c["columns"]) * side
    with Image.open(source / k / (view + ".png")) as sheet:
        image = sheet.crop((x, y, x + side, y + side)).resize((296, 296), Image.Resampling.LANCZOS)
        out.paste(image, (266 * (i % 5) - 15 - (26 if i == 4 else 0), 274 * (i // 5) - 8), image)
out.save(root / "Docs/Turnaround.png")

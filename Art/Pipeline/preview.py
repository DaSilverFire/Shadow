"""Silent three-angle motion proof, reading the same PNGs as the desktop bank."""

from PIL import Image
import json, sys, subprocess
from pathlib import Path


def movie(src, key, out):
    cat = json.loads((src / "clips.json").read_text())
    clip = next(c for c in cat["clips"] if c["key"] == key)
    side = cat["side"]
    views = ["S", "SW", "E"] if key != "sleep" else ["SW", "S", "W"]
    sheets = [Image.open(src / key / (view + ".png")).convert("RGBA") for view in views]
    fps = clip["frames"] / clip["seconds"]
    cmd = [
        "ffmpeg",
        "-y",
        "-v",
        "error",
        "-f",
        "rawvideo",
        "-pixel_format",
        "rgb24",
        "-video_size",
        f"{side * 3}x{side}",
        "-framerate",
        f"{fps:.9f}",
        "-i",
        "-",
        "-an",
        "-vcodec",
        "libx264",
        "-threads",
        "2",
        "-pix_fmt",
        "yuv420p",
        "-crf",
        "14",
        "-movflags",
        "+faststart",
        str(out),
    ]
    encoder = subprocess.Popen(cmd, stdin=subprocess.PIPE)
    for i in range(clip["frames"]):
        row = Image.new("RGB", (side * 3, side), "#ecebea")
        x = (i % clip["columns"]) * side
        y = (i // clip["columns"]) * side
        for col, sheet in enumerate(sheets):
            tile = sheet.crop((x, y, x + side, y + side))
            row.paste(tile, (col * side, 0), tile)
        encoder.stdin.write(row.tobytes())
    encoder.stdin.close()
    if encoder.wait():
        raise SystemExit("FFmpeg did not complete the video")


if __name__ == "__main__":
    movie(Path(sys.argv[1]), sys.argv[2], Path(sys.argv[3]))

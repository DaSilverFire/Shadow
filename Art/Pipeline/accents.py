"""Tiny, screen-facing action marks. All motion of the cat is skeletal.
These effects are composited once in the offline exporter, never at runtime.
"""

import math
from PIL import Image, ImageDraw


INK, PAPER, GOLD = (37, 32, 43), (255, 248, 229), (255, 187, 63)


def smooth(a, b, t):
    t = min(1.0, max(0.0, (t - a) / (b - a)))
    return t * t * (3 - 2 * t)


def stars(tile, size, hx, hy, t):
    """Five stars circle the crown while Shadow is flat out. Far ones pass behind."""
    grown = smooth(0.575, 0.640, t) * (1 - smooth(0.838, 0.878, t))
    if grown < 0.03:
        return
    behind = Image.new("RGBA", tile.size)
    front = Image.new("RGBA", tile.size)
    for n in range(5):
        a = math.tau * (n / 5 + 2.6 * t)
        depth = math.sin(a)
        px = size * (hx + 0.158 * math.cos(a))
        py = size * (hy - 0.232 + 0.036 * depth)
        r = size * grown * (0.0285 + 0.0045 * depth)
        k = max(6, round(r * 2.9))
        art = Image.new("RGBA", (160, 160))
        pen = ImageDraw.Draw(art)
        tilt = 0.5 * math.sin(a * 2 + n)
        points = []
        for m in range(10):
            b = math.pi * m / 5 - math.pi / 2 + tilt
            q = 55 if m % 2 == 0 else 25
            points.append((80 + q * math.cos(b), 80 + q * math.sin(b)))
        pen.line(points + points[:2], fill=(*PAPER, 236), width=30, joint="curve")
        pen.polygon(points, fill=(*GOLD, 255))
        pen.line(points + points[:2], fill=(*GOLD, 255), width=9, joint="curve")
        layer = front if depth > -0.15 else behind
        x, y = round(px - k / 2), round(py - k / 2)
        if min(x, y, size - x - k, size - y - k) < 2:
            continue
        layer.alpha_composite(art.resize((k, k), Image.Resampling.LANCZOS), (x, y))
    behind.alpha_composite(tile)
    behind.alpha_composite(front)
    tile.paste(behind)


def spinner(tile, info, size, head, a, e, t, seconds):
    """A classic wait wheel on the forehead, one turn a second, seen from any side."""
    x, y, z = head
    u = info["worldWidth"]
    # On the forehead of a head that is tipped back to look at it.
    y, z = y - 0.245, z + 0.520
    px = size * (0.5 + (x * math.cos(a) + y * math.sin(a)) / u)
    py = size * (info["pivot"][1] - (z * math.cos(e) + (y * math.cos(a) - x * math.sin(a)) * math.sin(e)) / u)
    k = round(size * 0.100)
    art = Image.new("RGBA", (256, 256))
    pen = ImageDraw.Draw(art)
    turn = t * round(seconds)
    for n in range(9):
        age = (n / 9 - turn) % 1.0
        b = math.tau * n / 9 - math.pi / 2
        c, s = math.cos(b), math.sin(b)
        tone = round(70 + 185 * age**1.5)
        line = [(128 + 58 * c, 128 + 58 * s), (128 + 100 * c, 128 + 100 * s)]
        pen.line(line, fill=(tone, tone, min(255, tone + 3), 255), width=25)
        for q in line:
            pen.ellipse((q[0] - 12, q[1] - 12, q[0] + 12, q[1] + 12), fill=(tone, tone, min(255, tone + 3), 255))
    tile.alpha_composite(art.resize((k, k), Image.Resampling.LANCZOS), (round(px - k / 2), round(py - k / 2)))


def add(tile, info, clip, heading, i):
    key = clip["key"]
    if key not in ("lie", "sleep", "wake", "quick", "purr", "spin", "loading"):
        return
    t = i / (clip["frames"] if clip["loop"] else clip["frames"] - 1)
    fade = 1.0
    if key == "lie":
        fade = min(1.0, max(0.0, (t - 0.839) / 0.161))
    if key in ("wake", "quick"):
        fade = min(1.0, max(0.0, 1 - t / (0.092 if key == "wake" else 0.226)))
    if not fade:
        return
    size = tile.width
    a = 2 * math.pi * heading / len(info["names"])
    e = math.radians(info["elevation"])
    x, y, z = clip["shadows"][i][2][:3]
    u = info["worldWidth"]
    hx = 0.5 + (x * math.cos(a) + y * math.sin(a)) / u
    hy = (
        info["pivot"][1]
        - (z * math.cos(e) + (y * math.cos(a) - x * math.sin(a)) * math.sin(e)) / u
    )
    if key == "spin":
        stars(tile, size, hx, hy, t)
        return
    if key == "loading":
        spinner(tile, info, size, clip["shadows"][i][2][:3], a, e, t, clip["seconds"])
        return
    if key == "purr":
        # Paired strokes follow the pulse in the shoulders. Render them on
        # the far side of the silhouette so no stroke crosses the face.
        power = math.sin(math.pi * t) ** 0.58 * (0.8 + 0.2 * math.cos(18 * math.pi * t))
        if power > 0.02:
            vibration = Image.new("RGBA", (size * 2, size * 2))
            pen = ImageDraw.Draw(vibration)
            for sign in (-1, 1):
                for k in (0, 1):
                    points = []
                    for m in range(19):
                        f = m / 18 - 0.5
                        reach = (
                            0.272
                            + k * 0.032
                            + 0.017 * math.cos(math.pi * f * 1.58)
                            + 0.011 * math.sin(18 * math.pi * t + k)
                        )
                        points.append(
                            (
                                (0.5 + sign * reach) * size * 2,
                                (0.514 + 0.18 * f) * size * 2,
                            )
                        )
                    pen.line(points, fill=(255, 248, 228, round(power * 226)), width=10)
                    pen.line(points, fill=(37, 27, 39, round(power * 188)), width=5)
            back = vibration.resize((size, size), Image.Resampling.LANCZOS)
            back.alpha_composite(tile)
            tile.paste(back)
        for j in range(5):
            age = (t - 0.150 - 0.128 * j) / 0.300
            if not 0 < age < 1:
                continue
            radius = 0.047 * size * math.sin(math.pi * age) ** 0.42
            px = size * (hx + (1 if j % 2 else -1) * (0.140 + 0.062 * age))
            py = size * (hy - 0.118 - 0.158 * age)
            if min(px, py, size - px, size - py) < radius + 5:
                continue
            side = 84
            shape = Image.new("RGBA", (side, side))
            stroke = ImageDraw.Draw(shape)
            path = []
            for n in range(60):
                theta = math.tau * n / 60
                x = 16 * math.sin(theta) ** 3
                y = (
                    13 * math.cos(theta)
                    - 5 * math.cos(theta * 2)
                    - 2 * math.cos(theta * 3)
                    - math.cos(theta * 4)
                )
                path.append((42 + x * 2.0, 39 - y * 2.0))
            stroke.polygon(
                path, fill=(255, 187, 63, 246), outline=(255, 248, 222, 232), width=4
            )
            n = max(2, int(radius * 2.5))
            tile.alpha_composite(
                shape.resize((n, n), Image.Resampling.LANCZOS),
                (round(px - n / 2), round(py - n / 2)),
            )
        return
    # Three staggered little sleep marks drift up from the head. Offset phase at
    # either end using the same pose clock, so the join into wake-up is seamless.
    cycles = {"lie": 124 / 60, "sleep": 4.4, "quick": 58 / 60, "wake": 2.8}
    clock = (t if key != "lie" else t - 1) * round(cycles[key], 8) / 2.2
    clock += 0.115 * math.sin(math.pi * clock + 0.389)
    for j in (0, 1 / 3, 2 / 3):
        age = (clock + j + 0.24) % 1.0
        visibility = math.sin(math.pi * age) ** 0.55 * fade
        radius = round(size * (0.027 + 0.026 * age))
        if radius < 3 or visibility < 0.018:
            continue
        px = round(size * (hx + 0.166 + 0.034 * age + 0.017 * math.sin(math.pi * age)))
        py = round(size * (hy - 0.127 - 0.221 * age))
        k = 2 * radius
        if min(px, py, size - px, size - py) < radius + 4:
            continue
        mark = Image.new("RGBA", (128, 128))
        draw = ImageDraw.Draw(mark)
        points = [(25, 37), (80, 25), (46, 100), (105, 86)]
        for width, color in [
            (34, (255, 248, 229, round(215 * visibility))),
            (16, (37, 32, 43, round(249 * visibility))),
        ]:
            draw.line(points, fill=color, width=width, joint="curve")
            for xx, yy in points:
                draw.ellipse(
                    (xx - width / 2, yy - width / 2, xx + width / 2, yy + width / 2),
                    fill=color,
                )
        tile.alpha_composite(
            mark.resize((k, k), Image.Resampling.LANCZOS), (px - radius, py - radius)
        )

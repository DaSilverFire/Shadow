"""Sample the seven costume fabrics on the unposed control mesh.

Colours are display RGB in the same units as the painted Coat layer.
The studio softens very small seams to the spacing of the body vertices.
The desktop shader in CatRenderer.swift draws them at pixel resolution.
"""
import numpy as np


def rgb(value):
    return np.array([value >> 16, value >> 8 & 255, value & 255], np.float32) / 255.


def ramp(a, b, v):
    t = np.clip((v - a) / (b - a), 0., 1.)
    return t * t * (3 - 2 * t)


def tint(first, second, amount):
    return first + (second - first) * amount[:, None]


def stripe(x, halfwidth):
    return 1 - ramp(halfwidth - .012, halfwidth + .012, np.abs(x))


def space_coat(dog, fur):
    # Both aliens keep a two-tone pattern, even on floppy ears and tails.
    level = fur @ np.array([.30, .55, .15])
    base = rgb(0x6be397 if dog else 0x88ed59)
    green = tint(rgb(0x26614f), base, ramp(.06, .55, level))
    return tint(green, rgb(0xb8ffbd), .56 * ramp(.69, .98, level))


def costume(code, points, fur):
    if code == 17:  # Toast is a frame. The bib can show through.
        return fur
    px, y, z = points.T
    x = np.abs(px)
    cream = rgb(0xfff6dd)
    slope = z - .774 - .73 * (y + .93) - .17 * x * x
    if code in (18, 19, 21):
        # Geeble's collar, Doge's spotted bandana and the snack scout's scarf.
        width = .079 if code == 18 else .105
        drape = 0. if code == 18 else .30 * np.clip(1 - x / .42, 0., 1.) * ramp(.56, .76, -y)
        edge = np.minimum(width - slope, slope + width + drape)
        cloth = rgb({18: 0x7240bf, 19: 0x287a95, 21: 0xe13531}[code])
        if code == 19:
            v = 4.2 * slope + .5
            u = np.arctan2(px, -.5 - y) * 3.1831 + np.floor(v) * .5
            distance = np.hypot((u % 1 - .5) * .145, (v % 1 - .5) * .22)
            thread = 1 - ramp(.016, .039, distance)
        else:
            thread = stripe(edge - .039, .013)
        fabric = tint(cloth, cream, .9 * thread)
    else:
        cuff = z - (.445 if code == 16 else .392)
        end = .45 - y + .102 * (z - .9)
        hem = np.minimum(end, cuff + (z - .71 - cuff) * ramp(.18, .42, y))
        neck = .146 - slope
        edge = np.minimum(hem, neck)
        front = ramp(.60, .87, -y)
        if code == 14:
            # Alternating rows of warm and ivory five-point stars.
            v = (z + .81 * x) * 3.21
            u = (y - .28 * z) * 3.38 + .5 * np.floor(v)
            a, b = u % 1 - .5, v % 1 - .5
            radius = .24 + .079 * np.cos(5 * np.arctan2(a, b))
            star = 1 - ramp(radius - .038, radius + .044, np.hypot(a, b))
            thread = tint(cream, rgb(0xffce63), np.floor(v) % 2)
            fabric = tint(rgb(0x6347cc), thread, star)
            fabric = tint(fabric, cream, np.maximum(stripe(neck - .045, .022), stripe(hem - .046, .024)))
        elif code == 15:
            stripe_y = np.sin(20 * (-y + z * .50) + .8)
            knit = rgb(0x38bddf)
            fabric = tint(knit, cream, .91 * ramp(.33, .63, stripe_y))
            fabric = tint(.85 * knit, fabric, ramp(.09, .113, edge))
        elif code == 16:
            yellow = rgb(0xffce29)
            fabric = tint(yellow, .64 * yellow, front * stripe(x, .018))
            piping = np.maximum(stripe(end - .13, .045), stripe(cuff - .10, .027) * ramp(.26, .53, -y))
            fabric = tint(fabric, cream, piping)
            stud = np.hypot(px - .049, ((z + .027) * 6 % 1 - .5) / 6)
            fabric = tint(fabric, rgb(0x2e293d), front * (1 - ramp(.02, .043, stud)))
        else:
            assert code == 20
            blue = rgb(0x275fc8)
            jacket = tint(cream, blue, ramp(.70, .91, z - .06 * front))
            fabric = tint(blue, jacket, ramp(.095, .113, edge))
            rib = np.maximum(stripe(hem - .049, .017), stripe(neck - .064, .017))
            badge = 1 - ramp(.08, .107, np.hypot(px + .215, z - .716))
            fabric = tint(fabric, cream, np.maximum(rib, front * np.maximum(stripe(x, .028), badge)))
    fabric *= (.8 + .2 * ramp(.00, .039, edge))[:, None]
    return tint(fur, fabric, ramp(-.012, .012, edge))

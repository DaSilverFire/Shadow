"""Shadow's anatomical landmarks. Coordinates are in rig space, facing -Y.
One unit represents ten centimeters. The ground anchor remains at (0,0,0).
"""

import math
from math import sin, cos, pi, radians
from mathutils import Vector as V, Matrix as M, Quaternion as Q

UP = V((0, 0, 1))
RIGHT = V((1, 0, 0))
FWD = V((0, -1, 0))
SIDES = ((1, "L"), (-1, "R"))
ORIGIN = V((0, 0, 0))
HIP = V((0, 0.48, 0.895))
BACK = V((0, 0.035, 0.919))
CHEST = V((0, -0.415, 0.943))
NECK = V((0, -0.493, 1.035))
HEAD = V((0, -0.664, 1.484))
TAIL = V((0, 0.809, 1.012))
YARN = V((0, -1.535, 0.248))
MOTES = [V((0.39 * (i - 1), -0.40, 2.882)) for i in range(3)]
NTAIL = 12
TAIL_STEP = 0.172
# The tip folds back, leaving an open hook in its silhouette.
TAIL_PITCH = (11, 16, 25, 37, 46, 56, 65, 76, 89, 115, 149, 181)
TAIL_SWEEP = (42, 54, 61, 64, 68, 72, 74, 73, 38, -15, -31, -38)


def tail_path(base, pitch=TAIL_PITCH, sweep=TAIL_SWEEP, step=TAIL_STEP):
    pts = [base.copy()]
    for el, az in zip(pitch, sweep):
        a, b = radians(el), radians(az)
        pts.append(pts[-1] + V((sin(b) * cos(a), cos(b) * cos(a), sin(a))) * step)
    return pts


def legs(s):
    """Foreleg and rear leg through the wrist/ankle. L is the cat's left."""
    return (
        [V((s * 0.282, -0.431, 0.924)), V((s * 0.300, -0.342, 0.556)), V((s * 0.307, -0.502, 0.169))],
        [
            V((s * 0.262, 0.500, 0.897)),
            V((s * 0.320, 0.312, 0.571)),
            V((s * 0.314, 0.642, 0.326)),
            V((s * 0.311, 0.529, 0.164)),
        ],
    )


def ear(s):
    return HEAD + V((s * 0.326, 0.000, 0.296))


def eye(s):
    return HEAD + V((s * 0.262, -0.554, -0.055))


def bones():
    # name, parent, head, tail, collection
    yield "Root", None, ORIGIN, V((0, 0.4, 0)), "Body"
    yield "Pelvis", "Root", HIP, BACK, "Body"
    yield "Spine", "Pelvis", BACK, CHEST, "Body"
    yield "Chest", "Spine", CHEST, NECK, "Body"
    yield "Neck", "Chest", NECK, HEAD, "Body"
    yield "Head", "Neck", HEAD, HEAD + UP * 0.48, "Body"
    mouth = HEAD + V((0, -0.699, -0.184))
    yield "Jaw", "Head", mouth, mouth - UP * 0.16, "Face"
    for s, suf in SIDES:
        for name, p, org, v in [
            ("Ear", "Head", ear(s), V((s * 0.09, 0.037, 0.648))),
            ("Eye", "Head", eye(s), UP * 0.204),
            ("Gaze", "Eye", eye(s) - FWD * (-0.044), UP * 0.104),
            ("Swirl", "Head", eye(s), UP * 0.106),
            ("Lid", "Head", eye(s) + FWD * 0.09, UP * 0.063),
        ]:
            yield name + "." + suf, p if p == "Head" else p + "." + suf, org, org + v, "Face"
        for limb, names, par in zip(
            legs(s), (("Arm", "Forearm", "Hand"), ("Thigh", "Shin", "Hock", "Foot")), ("Chest", "Pelvis")
        ):
            for i, name in enumerate(names):
                tip = limb[i + 1] if i + 1 < len(limb) else limb[i] + V((0, -0.238, -0.028))
                label = name + "." + suf
                yield label, par, limb[i], tip, "Paws"
                par = label
    yield "Yarn", "Root", YARN, YARN + UP * 0.162, "Props"
    yield "Thread", "Root", YARN, YARN + RIGHT * 0.213, "Props"
    for i, m in enumerate(MOTES):
        yield f"Mote.{i + 1:02}", "Root", m, m + UP * 0.12, "Props"
    ts = tail_path(TAIL)
    for i in range(NTAIL):
        yield f"Tail.{i + 1:02}", "Pelvis" if not i else f"Tail.{i:02}", ts[i], ts[i + 1], "Tail"


def clamp(x, a=0, b=1):
    return max(a, min(b, x))


def cubic(t):
    return t * t * (3 - 2 * t)


def mix(a, b, f):
    return a * (1 - f) + b * f


def curve(values, t):
    """Centrally differenced cardinal curve in index space, interpolates landmarks."""
    i = max(0, min(len(values) - 2, math.floor(t)))
    u = clamp(t - i)
    a, b, c, d = values[max(0, i - 1)], values[i], values[i + 1], values[min(len(values) - 1, i + 2)]
    return b + (c - b) * cubic(u) + ((c - a) * (1 - u) - (d - b) * u) * (0.5 * u * (1 - u))


def fractions(names, t):
    j = min(len(names) - 2, max(0, math.floor(t)))
    v = clamp(t - j)
    return {k: f for k, f in ((names[j], 1 - v), (names[j + 1], v)) if f > 1e-5}

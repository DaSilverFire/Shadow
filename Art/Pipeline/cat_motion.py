"""Acting notes for the feline variants, in the live puppet's rig space.

Each starts with the original performance. A key keeps its duration, click
contact, stance clock and effect cues. The gestures, transfer of weight and
shape of the tail belong to the individual. All of this runs at export time.
"""

from dataclasses import dataclass
from itertools import pairwise
from math import atan2, cos, hypot, pi, radians, sin, tau

from anatomy import NTAIL, SIDES, V, clamp, mix
from extras import CHASED
from keyposes import seated, sleeping, stand
from motions import CLIPS, beat, pulse, steady
from performance import around, back_foot, finish, follow_through, whirl_clock, wrist
from pose import TEMPLATES, bezier_path, ease


@dataclass(frozen=True)
class Manner:
    hand: int  # preferred side, +1 is the cat's left
    spring: float  # height of the free step
    flick: float  # how far the tail tip travels
    clearance: float  # room for the fur when the brush rests
    tail: tuple


def curve(*points):
    return tuple(bezier_path([(0, 0, 0), *points]))


# The shape at rest is also the pose the animator returns to after a trick.
# Domino signs a question mark. Latte holds a long, tapering flag. Mango
# and Poppy show the rings in profile. The thick tails get a wider curve.
DOMINO = Manner(
    1,
    1.04,
    0.176,
    0.115,
    curve(
        (0.143, 0.325, 0.139),
        (0.298, 0.550, 0.438),
        (0.34, 0.731, 0.867),
        (0.302, 0.757, 1.313),
        (0.054, 0.616, 1.566),
        (-0.182, 0.402, 1.473),
    ),
)
LATTE = Manner(
    -1,
    1.13,
    0.214,
    0.097,
    curve(
        (-0.188, 0.309, 0.125),
        (-0.369, 0.491, 0.439),
        (-0.481, 0.653, 0.839),
        (-0.523, 0.694, 1.212),
        (-0.636, 0.617, 1.517),
        (-0.891, 0.451, 1.562),
    ),
)
MANGO = Manner(
    1,
    1.22,
    0.248,
    0.160,
    curve(
        (0.222, 0.270, 0.112),
        (0.477, 0.481, 0.315),
        (0.679, 0.625, 0.686),
        (0.712, 0.709, 1.095),
        (0.563, 0.666, 1.375),
        (0.278, 0.502, 1.443),
    ),
)
MOCHI = Manner(
    -1,
    0.91,
    0.135,
    0.243,
    curve(
        (0.213, 0.29, 0.130),
        (0.452, 0.491, 0.392),
        (0.675, 0.524, 0.718),
        (0.767, 0.477, 1.089),
        (0.642, 0.293, 1.389),
        (0.415, 0.067, 1.397),
    ),
)
PEBBLE = Manner(
    1,
    0.79,
    0.118,
    0.184,
    curve(
        (0.182, 0.33, 0.107),
        (0.458, 0.543, 0.267),
        (0.677, 0.693, 0.531),
        (0.742, 0.788, 0.862),
        (0.605, 0.783, 1.192),
        (0.323, 0.703, 1.286),
    ),
)
POPPY = Manner(
    -1,
    1.17,
    0.222,
    0.151,
    curve(
        (0.198, 0.264, 0.148),
        (0.427, 0.516, 0.447),
        (0.425, 0.641, 0.790),
        (0.363, 0.723, 1.148),
        (0.492, 0.659, 1.429),
        (0.788, 0.496, 1.484),
    ),
)

# Long fur travels on a broader arc. Leave the tapered Bengal tip
# plenty of room for the quicker second flick.
ATLAS = Manner(
    -1,
    0.945,
    0.152,
    0.249,
    curve(
        (0.179, 0.313, 0.131),
        (0.406, 0.518, 0.419),
        (0.552, 0.625, 0.787),
        (0.718, 0.568, 1.123),
        (0.903, 0.376, 1.321),
        (1.066, 0.093, 1.319),
    ),
)
DUMPLING = Manner(
    1,
    0.739,
    0.109,
    0.208,
    curve(
        (0.158, 0.334, 0.101),
        (0.426, 0.626, 0.191),
        (0.774, 0.741, 0.319),
        (0.967, 0.681, 0.616),
        (0.928, 0.506, 0.926),
        (0.663, 0.381, 1.084),
    ),
)
CHAI = Manner(
    -1,
    1.279,
    0.238,
    0.157,
    curve(
        (0.281, 0.238, 0.101),
        (0.574, 0.413, 0.299),
        (0.818, 0.551, 0.643),
        (0.827, 0.603, 1.003),
        (0.729, 0.503, 1.296),
        (0.841, 0.235, 1.409),
    ),
)
MISO = Manner(
    1,
    0.862,
    0.146,
    0.239,
    curve(
        (0.188, 0.285, 0.134),
        (0.421, 0.479, 0.377),
        (0.681, 0.613, 0.681),
        (0.835, 0.642, 1.013),
        (0.772, 0.495, 1.366),
        (0.514, 0.291, 1.481),
    ),
)

SHADOW = Manner(1, 1.0, 0.183, 0.11, tuple(TEMPLATES["flag"]))

CATS = {
    "Shadow": SHADOW,
    "Domino": DOMINO,
    "Latte": LATTE,
    "Mango": MANGO,
    "Mochi": MOCHI,
    "Pebble": PEBBLE,
    "Poppy": POPPY,
    "Atlas": ATLAS,
    "Dumpling": DUMPLING,
    "Chai": CHAI,
    "Miso": MISO,
}
GAITS = ("tiptoe", "walk", "trot", "canter", "run")
FALLS = ("spin", "trip", "teeter", "coin", "copter", "timber")
HANDS = ("puff", "tiny", "rear", "duck", "huddle", "star", "boop", "wonder")


def weight(p, chest, hip):
    """Carry the shoulders and thighs while the toes keep their support."""
    p.chest += chest
    p.hip += hip
    for s, _ in SIDES:
        p.shoulders[s] += chest
        p.elbows[s] += chest * 0.515
        p.thighs[s] += hip
        p.knees[s] += hip * 0.546
        p.hocks[s] += hip * 0.215


def lift(p, hand, by, angle):
    p.paws[hand, 0] += by
    p.elbows[hand] += by * 0.495
    p.toes[hand, 0].x += angle


def twitch(p, hand, amount):
    p.ears[hand] += V((11, 17 * hand, -14 * hand)) * amount


def shift(a, b, amount):
    return [mix(v, w, amount) for v, w in zip(a, b)]


def flick(p, amplitude, phase):
    """A flick starts two thirds of the way up, never at the root."""
    p.tail = [
        q
        + V((sin(phase - 2.3 * u), 0.47 * cos(phase - 1.7 * u), 0.33 * sin(phase - 2.7 * u)))
        * (amplitude * u**3)
        for i, q in enumerate(p.tail)
        for u in (i / NTAIL,)
    ]


# These paths suit a long brush seen from above. Trailing the feet in a
# leap leaves room over the ears, even with the tallest Siamese.
AIR = curve(
    (0.18, 0.31, 0.02),
    (0.47, 0.587, 0.056),
    (0.80, 0.776, 0.127),
    (1.114, 0.802, 0.219),
    (1.326, 0.66, 0.438),
    (1.439, 0.42, 0.699),
)
# A soft S behind the legs when the front paws are high. Keep the
# tip below the reaching hands, even in the straight-on view.
COUNTER = curve(
    (0.111, 0.257, -0.201),
    (0.316, 0.492, -0.386),
    (0.640, 0.664, -0.528),
    (0.983, 0.755, -0.586),
    (1.291, 0.704, -0.549),
    (1.465, 0.518, -0.323),
)
BESIDE = curve(
    (0.218, 0.198, 0.031),
    (0.575, 0.274, 0.088),
    (0.881, 0.119, 0.107),
    (1.042, -0.251, 0.073),
    (1.016, -0.585, 0.043),
    (0.884, -0.806, 0.035),
)

DROWSY = curve(
    (0.126, 0.268, -0.072),
    (0.324, 0.539, -0.162),
    (0.593, 0.706, -0.203),
    (0.918, 0.710, -0.144),
    (1.227, 0.591, -0.041),
    (1.396, 0.412, 0.172),
)

FLANK = curve(
    (0.171, 0.227, -0.114),
    (0.451, 0.367, -0.195),
    (0.742, 0.367, -0.231),
    (1.007, 0.186, -0.239),
    (1.154, -0.089, -0.198),
    (1.171, -0.376, -0.119),
    (1.049, -0.598, -0.052),
)
TUCK = curve(
    (0.135, 0.062, -0.213),
    (0.244, -0.126, -0.437),
    (0.202, -0.431, -0.477),
    (0.092, -0.827, -0.459),
    (-0.004, -1.087, -0.28),
)
SWEEP = curve(
    (0.214, 0.28, 0.117),
    (0.546, 0.443, 0.132),
    (0.88, 0.458, 0.218),
    (1.168, 0.332, 0.279),
    (1.303, 0.075, 0.279),
    (1.264, -0.245, 0.183),
)


# The larger plumes lie to one side during a roll, leaving the nose clear.
FOLDED = curve(
    (0.15, 0.061, -0.19),
    (0.378, -0.097, -0.336),
    (0.46, -0.401, -0.421),
    (0.531, -0.696, -0.375),
    (0.536, -0.964, -0.215),
)


def tuck(cat, amount):
    # Sweep around the hip on the way down so that opposing joints
    # don't collapse when the whole tail inverts for a roll.
    direction = -1 if cat.tail[2].x < 0 else 1
    folded = FOLDED if cat in (ATLAS, DUMPLING, CHAI, MISO) else TUCK
    wrap = [V((v.x * direction, v.y, v.z)) for v in folded]
    crossed = shift(cat.tail, wrap, amount)
    side = [V((v.x * direction, v.y, v.z)) for v in SWEEP]
    return shift(crossed, side, 1.63 * amount * (1 - amount))


def clear_floor(p, cat):
    """The thick fur needs space above the floor. Lift in one curve all
    the way out from the hip so the brush moves as a single flexible arc."""
    # A long tail crosses in front of the flank when the haunch rests.
    # Curl the last few joints inward before the tip begins flicking.
    wrapped = (1 - ease(0.611, 0.788, p.hip.z)) * ease(1.06, 1.37, p.tail[-1].x)
    if wrapped:
        p.tail = [v - V((0.189, 0.237, 0)) * (wrapped * (i / NTAIL) ** 2) for i, v in enumerate(p.tail)]
    base = p.hip.z + p.tailRoot.z + p.offset.z
    # The first centimetre is sheltered by the haunch. The free brush
    # relaxes into its new height over the next four joints.
    room = max(cat.clearance - (base + point.z) for point in p.tail[3:])
    if room > 0:
        p.tail = [v + V((0, 0, room * ease(0, 3, i))) for i, v in enumerate(p.tail)]


def uncurl(amount):
    """Unwind the tail along the floor as the cat rolls onto its back.

    Interpolate the direction of each segment through the full turn so
    the tucked sweep can't fold back into the straightening tail.
    """
    path = [V((0, 0, 0))]
    bend = ease(0.44, 0.80, amount)
    for (a, b), (c, d) in zip(pairwise(TEMPLATES["curl"]), pairwise(TEMPLATES["flat"])):
        u, v = b - a, d - c
        angle = mix(atan2(u.x, u.y) % tau, atan2(v.x, v.y), amount)
        angle += 0.99 * bend * (len(path) / NTAIL) ** 1.4
        reach = mix(hypot(u.x, u.y), hypot(v.x, v.y), amount) * (1 - 0.072 * bend)
        path.append(path[-1] + V((reach * sin(angle), reach * cos(angle), mix(u.z, v.z, amount))))
    return path


def respace(path):
    """Keep bone lengths even as two curves cross during a shape change.

    Only a closing gap needs correction. Move the joints along the arc,
    leaving both the root and the tip exactly on their intended paths.
    """
    lengths = [(b - a).length for a, b in pairwise(path)]
    full = 1 - ease(0.078, 0.128, min(lengths))
    if full <= 0:
        return path
    points = [path[0]]
    for a, b, c in zip(path, path[1:], path[2:]):
        turn = (b - a).normalized().dot((c - b).normalized())
        stress = full * (1 - ease(0.28, 0.93, turn))
        points.append(mix(b, (a + c) * 0.5, 0.39 * stress))
    points.append(path[-1])
    distance = [0.0]
    for a, b in pairwise(points):
        distance.append(distance[-1] + (b - a).length)
    result = [points[0]]
    j = 1
    for i in range(1, NTAIL):
        target = mix(distance[i], distance[-1] * i / NTAIL, full)
        while j < NTAIL and distance[j] < target:
            j += 1
        f = (target - distance[j - 1]) / max(1.0e-6, distance[j] - distance[j - 1])
        result.append(mix(points[j - 1], points[j], f))
    return result + [points[-1]]


def tail(p, cat, key, t):
    w = tau * t
    if key == "idle":
        p.tail = list(cat.tail)
        flick(p, cat.flick * beat(t, 0, 0.147, 0.782, 1), w * 2.0 - cat.hand * 0.38)
    elif key in GAITS:
        fast = key in ("run", "canter")
        # Free the tip to curl with the upward stroke.
        base = [V((0.80 * v.x, 0.883 * v.y, v.z)) for v in p.tail] if fast else p.tail
        p.tail = shift(base, cat.tail, 0.076 if fast else 0.61)
        flick(p, cat.flick, w + 1.07 * cat.hand)
    elif key in ("wake", "quick"):
        long = key == "wake"
        open_ = ease(0.056, 0.391 if long else 0.418, t)
        side = shift(TEMPLATES["curl"], BESIDE, open_)
        sweep = ease(0.227, 0.514 if long else 0.644, t)
        p.tail = shift(side, TEMPLATES["swish"], sweep)
        high = ease(0.331 if long else 0.393, 0.752 if long else 0.952, t)
        p.tail = shift(p.tail, cat.tail, high)
        flick(p, cat.flick * pulse(t, 0.441, 0.738, 1), w * 1.58)
    elif key == "dream":
        first = pulse(t, 0.092, 0.219, 0.371)
        second = pulse(t, 0.504, 0.641, 0.789)
        p.tail = [
            v + V((0.107 * cat.hand, -0.042, 0.211)) * ((first + 0.72 * second) * (i / NTAIL) ** 3)
            for i, v in enumerate(TEMPLATES["curl"])
        ]
    elif key in ("groom", "scratch", "knead"):
        fold = beat(t, 0.017, 0.267, 0.697, 0.982)
        p.tail = shift(TEMPLATES["sit"], FLANK, fold)
        flick(p, cat.flick * 0.47 * fold, w * (2.71 if key == "knead" else 1.89))
    elif key == "tail":
        turn = beat(t, 0.051, 0.199, 0.759, 0.967)
        a = pulse(t, 0.019, 0.052, 0.091) + 0.79 * pulse(t, 0.071, 0.113, 0.154)
        reach = beat(t, 0.204, 0.347, 0.674, 0.833)
        p.tail = [
            v + V((0, -0.228 * reach, 0.28 * a + 0.093 * reach * sin(3 * w))) * (i / NTAIL) ** 3
            for i, v in enumerate(shift(TEMPLATES["sit"], CHASED, turn))
        ]
        flick(p, cat.flick * turn, w * 4.66)
    elif key == "resettle":
        rise = beat(t, 0.021, 0.187, 0.773, 0.966)
        lift = beat(t, 0.106, 0.286, 0.638, 0.882)
        p.tail = shift(shift(TEMPLATES["curl"], BESIDE, rise), DROWSY, lift)
        flick(p, 0.65 * cat.flick * lift, 2 * w - cat.hand)
        p.tail = shift(p.tail, follow_through(p.tail), lift)
    elif key == "belly":
        # Unwind along the floor before the shoulders start to roll.
        # The nose is on the paws again before the plume settles back.
        over = 0.65 * beat(t * 9, 0, 0.569, 8.41, 9) + 0.35 * beat(t * 9, 0.269, 1.171, 7.681, 8.814)
        p.tail = uncurl(over)
        flick(p, 0.55 * cat.flick * over, 2 * w)
    elif key in ("roll", "curl", "uncurl"):
        fold = ease(0, 1, t) if key == "curl" else 1 - ease(0, 0.83, t) if key == "uncurl" else 1
        p.tail = tuck(cat, fold)
    elif key == "purr":
        up = beat(t, 0.033, 0.218, 0.831, 1)
        follow = beat(t, 0.196, 0.397, 0.646, 0.860)
        path = shift(HOOK, TRAIL, follow)
        p.tail = shift(cat.tail, path, 0.82 * up)
        flick(p, 0.62 * cat.flick * up, 2.2 * w - 0.74 * cat.hand)
        # Let each stroke run to the very tip after the chin has turned.
        for j in range(1, NTAIL + 1):
            u = j / NTAIL
            sweep = pulse(t, 0.107 + 0.051 * u, 0.214 + 0.084 * u, 0.391 + 0.073 * u)
            sweep -= 0.91 * pulse(t, 0.704 + 0.052 * u, 0.827 + 0.063 * u, 0.931 + 0.066 * u)
            p.tail[j] += V((0.190 * cat.hand, -0.047, 0.081)) * (u**2 * sweep)
        p.tail = shift(p.tail, follow_through(p.tail), ease(0.07, 0.362, up))
    elif key in ("left", "right", "both", "meow"):
        # These are added over a moving pose. A flick up stays within
        # reach even at the full extension of a gallop.
        amount = cat.flick * beat(t, 0.01, 0.234, 0.693, 0.995)
        p.tail = [
            v + V((0.20 * cat.hand, 0, sin(1.7 * w - i / NTAIL))) * (amount * (i / NTAIL) ** 2)
            for i, v in enumerate(cat.tail)
        ]
    elif key in ("star", "rear"):
        sec = CLIPS[key].duration * t
        high = ease(0, 0.735, sec) * (1 - ease(0.891, 1.307, sec))
        shape = [
            V((-cat.hand * v.x, v.y, v.z + (0.132 if key == "star" else 0) * (i / NTAIL) ** 2))
            for i, v in enumerate(COUNTER)
        ]
        side = [V((-cat.hand * v.x, v.y, v.z)) for v in TEMPLATES["swish"]]
        p.tail = shift(shift(cat.tail, shape, high), side, 1.47 * high * (1 - high))
        flick(p, 0.45 * cat.flick * high, w * 2.0)
    elif key == "duck":
        crouch = beat(CLIPS[key].duration * t, 0, 0.671, 1.601, 2.366)
        p.tail = shift(cat.tail, BESIDE, crouch)
        flick(p, 0.48 * cat.flick * crouch, w * 2.0)
    elif key in ("perk", "leap", "huddle", "tiny"):
        if key == "huddle":
            fold = clamp(t * 2.1 / 0.8) * (1 - ease(0.39, 0.531, t))
            p.tail = tuck(cat, fold)
        elif key == "tiny":
            fold = clamp(t * 1.9 / 0.8) * (1 - ease(0.417, 0.552, t))
            p.tail = shift(cat.tail, SWEEP, 0.93 * fold)
        elif key == "leap":
            p.tail = shift(
                shift(p.tail, cat.tail, ease(0.09, 0.241, t)), AIR, beat(t, 0.11, 0.33, 0.57, 0.762)
            )
        else:
            p.tail = shift(cat.tail, AIR, beat(t, 0.084, 0.246, 0.365, 0.56))
            flick(p, cat.flick * beat(t, 0.52, 0.62, 0.87, 1), w * 4.0)
    elif key in ("grip", "carry", "yarn", "stalk"):
        p.tail = shift(p.tail, cat.tail, 0.43)
        flick(p, cat.flick * 0.77, w + cat.hand * 0.63)
    elif key in ("lower", "rise"):
        down = ease(0.077, 0.911, t) if key == "lower" else 1 - ease(0.049, 0.852, t)
        base = shift(cat.tail, TEMPLATES["sit"], down)
        p.tail = shift(base, TEMPLATES["swish"], 1.37 * down * (1 - down))
        flick(p, 0.41 * cat.flick * sin(pi * down), w - 0.44)
    elif key in ("sit", "loading", "groove", "type"):
        if key == "sit":
            p.tail = [
                v + V((0, 0.058 * sin(0.5) * cos(w), 0)) * (i / NTAIL) ** 3 for i, v in enumerate(p.tail)
            ]

        swing = beat(t, 0.083, 0.269, 0.693, 0.897)
        if key in ("groove", "type"):
            swing = (1 - cos(2 * w)) * 0.5
        flick(p, cat.flick * swing, 2 * w - cat.hand * 0.74)
    elif key in FALLS:
        if key in ("coin", "timber"):
            straight = beat(t, 0.283, 0.383, 0.729, 0.826)
            p.tail = [v * (1 - 0.062 * straight * i / NTAIL) for i, v in enumerate(p.tail)]
        if key != "copter":
            # The white tip and plumed tail come back just after the feet.
            flying = beat(t, 0.013, 0.17, 0.232, 0.343)
            p.tail = [V((v.x * (1 - 0.083 * flying), v.y * (1 - 0.094 * flying), v.z)) for v in p.tail]
        ends = 1 - beat(t, 0, 0.071, 0.884, 1)
        p.tail = shift(p.tail, cat.tail, ends)
    else:
        c = CLIPS[key]
        if c.start == "Stand":
            p.tail = shift(cat.tail, p.tail, ease(0.0, 0.164, t))
        if c.end == "Stand":
            p.tail = shift(p.tail, cat.tail, ease(0.784, 1, t))
        if key in ("yawn", "yum"):
            flick(p, cat.flick * beat(t, 0.066, 0.231, 0.746, 0.943), w * 1.7)
    if not getattr(p, "ground", False):
        clear_floor(p, cat)
    p.tail = respace(p.tail)


def listen(p, cat, key, t):
    """The first look comes early enough to see before the automatic sit."""
    seated_now = key == "sit"
    s = cat.hand
    w = t * tau
    # The ears hear it, then the eyes find it, then the weight follows.
    ear = pulse(t, 0.023, 0.076, 0.183)
    first = beat(t, 0.044, 0.127, 0.204, 0.316)
    turn = beat(t, 0.068, 0.177, 0.324, 0.50)
    again = beat(t, 0.611, 0.714, 0.806, 0.931)
    twitch(p, s, (0.51 + 0.32 * cat.spring) * ear)
    p.gaze.x += 0.45 * s * first
    p.gaze.z += 0.51 * first

    if cat is SHADOW:
        # A moth. Ear, then eyes, then one tentative paw. A second dart
        # catches him looking the wrong way and he pretends not to care.
        moth = beat(t, 0.031, 0.103, 0.239, 0.391)
        track = beat(t, 0.074, 0.169, 0.261, 0.369)
        arc = pulse(t, 0.16, 0.237, 0.32)
        catch = pulse(t, 0.248, 0.297, 0.378)
        blink = pulse(t, 0.338, 0.364, 0.413)
        look = pulse(t, 0.67, 0.763, 0.894)
        side = -1 if key == "sit" else 1
        p.gaze.x += 0.61 * side * moth - 0.94 * look
        p.gaze.y += 0.67 * moth - 0.41 * catch
        p.gaze.z += 0.76 * arc + 0.48 * look
        p.head += V(
            (side * (0.093 * track + 0.059 * catch), -0.088 * catch, 0.045 * track - 0.103 * catch)
        )
        p.face += V(
            (9 * catch - 8 * track, side * (11 * arc - 7 * catch), side * (10 * track + 7 * catch))
        )
        p.ears[-side] += V((-16, -19 * side, 21)) * pulse(t, 0.101, 0.182, 0.315)
        p.lids(max(p.blink[1], 0.57 * blink))
        p.squeeze += 0.031 * catch
        p.face.z -= 12 * again
        p.head.x -= 0.081 * again
        if key == "idle":
            stalk = beat(t, 0.077, 0.217, 0.252, 0.395)
            weight(p, V((0.067, -0.081, -0.057)) * stalk, V((-0.026, 0.029, 0.056)) * stalk)
            p.back.z -= 0.042 * stalk
        elif key == "sit":
            paw = beat(t, 0.115, 0.224, 0.249, 0.399)
            lift(
                p,
                side,
                V((side * (0.122 * paw + 0.031 * catch), -0.243 * catch, 0.437 * paw)),
                -57 * paw + 27 * catch,
            )
            weight(
                p,
                V((-0.069 * side * paw, -0.053 * catch, -0.046 * catch)),
                V((-0.054 * side, 0, 0.033)) * paw,
            )
        else:
            p.face.y -= 6 * first
            p.back.z += 0.045 * again
    elif cat is DOMINO:
        # A little bow with a white glove to the shirtfront.
        paw = beat(t, 0.095, 0.196, 0.295, 0.431) if seated_now else 0
        p.head += V((-0.062 * turn, -0.076 * first, -0.076 * first + 0.062 * turn))
        p.face += V((10 * first - 7 * turn, -9 * turn, 7 * again))
        p.lids(max(p.blink[s], 0.78 * pulse(t, 0.075, 0.118, 0.199)))
        lift(p, s, V((0.093, -0.143, 0.50)) * paw, -54 * paw)
        weight(p, V((-0.067, 0, 0.043)) * paw, V((-0.033, 0, 0)) * paw)
    elif cat is LATTE:
        # Each ear searches separately. Just as one decides, the other hears it.
        second = pulse(t, 0.174, 0.245, 0.321)
        p.ears[s] += V((-14 * turn, 21 * s * turn, 8 * first))
        p.ears[-s] += V((12, 18 * s, -21)) * (second - 0.65 * again)
        p.face += V((-8 * turn, s * (15 * turn - 11 * again), s * (18 * first - 17 * again)))
        p.head += V((s * 0.096 * (turn - again), -0.095 * first, 0.063 * turn))
        p.gaze.y += 0.65 * first
        weight(p, V((0.046 * s, -0.041, 0.062)) * turn, V((0, 0, 0)))
    elif cat is MANGO:
        # A scent in the air. Sample twice, taste it, sit a little taller.
        nose = pulse(t, 0.057, 0.122, 0.186) + 0.85 * pulse(t, 0.174, 0.236, 0.307)
        p.head += V((0.063 * turn, -0.097 * nose, 0.082 * nose - 0.041 * turn))
        p.face += V((-12 * nose, 11 * turn, 6 * first))
        p.jaw = max(p.jaw, 0.56 * pulse(t, 0.263, 0.312, 0.372))
        weight(p, V((0, -0.061, 0.057)) * nose, V((0.034, 0, 0)) * turn)
        twitch(p, -s, 0.74 * pulse(t, 0.264, 0.316, 0.42))
    elif cat is MOCHI:
        # Nestle into the ruff and give a slow blink.
        nestle = beat(t, 0.11, 0.277, 0.393, 0.56)
        p.head += V((-0.106 * nestle, 0.038 * nestle, -0.087 * nestle))
        p.face += V((6 * nestle, -15 * nestle, 11 * nestle))
        p.lids(max(p.blink[s], beat(t, 0.137, 0.228, 0.302, 0.389)))
        p.ears[s].y -= s * 16 * nestle
        p.chest.z += 0.039 * nestle
        p.squeeze += 0.024 * nestle
    elif cat is PEBBLE:
        # Almost nod off, then catch it. The cheeks arrive after the ears.
        drift = pulse(t, 0.047, 0.237, 0.302)
        perk = pulse(t, 0.225, 0.303, 0.435)
        dip = 0.107 * drift - 0.103 * perk
        p.head.z -= dip
        p.face += V((12 * drift - 8 * perk, 9 * drift, 4 * perk))
        p.lids(max(p.blink[s], 0.83 * drift))
        p.gaze.z += 0.82 * perk
        p.squeeze += 0.047 * drift - 0.031 * perk
        weight(p, V((0, -0.034 * drift, -0.55 * dip)), V((0, 0, -0.019 * drift)))
        twitch(p, -s, pulse(t, 0.272, 0.329, 0.401))
    elif cat is POPPY:
        # A crooked head, an apricot mitten, a wink behind it.
        mitten = beat(t, 0.061, 0.151, 0.248, 0.377) if seated_now or key == "listen" else 0
        wave = sin(3 * w - 0.4) * mitten
        p.face += V((-4 * turn, -16 * first + 8 * again, -14 * first))
        p.head += V((-0.091 * first, 0, 0.067 * turn))
        p.blink[s] = max(p.blink[s], beat(t, 0.141, 0.179, 0.219, 0.271))
        lift(p, s, V((-0.41 * mitten + 0.087 * wave, -0.232 * mitten, 0.574 * mitten)), -75 * mitten)
        p.toes[s, 0].z += 20 * wave
        weight(p, V((0.073, 0, 0.036)) * mitten, V((0.039, 0, 0)) * mitten)
    elif cat is ATLAS:
        # The tufts catch the sound. Sit tall and turn to inspect it.
        sniff = pulse(t, 0.058, 0.157, 0.234)
        p.chest.z += 0.077 * turn
        p.head += V((-0.132 * turn, 0.042 * first, 0.126 * turn + 0.027 * sniff))
        p.face += V((-12 * first, -7 * turn, -24 * turn + 14 * again))
        p.ears[-1].z += 31 * first
        p.ears[1].z -= 27 * pulse(t, 0.219, 0.336, 0.472)
        p.lids(max(p.blink[s], beat(t, 0.445, 0.488, 0.53, 0.619)))
        if seated_now:
            lift(p, s, V((-0.201, -0.082, 0.298)) * again, -45 * again)
    elif cat is DUMPLING:
        # A big sleepy blink and a little cheek rub with the back of a paw.
        rub = beat(t, 0.062, 0.177, 0.289, 0.416)
        late = pulse(t, 0.308, 0.395, 0.499)
        p.head += V((0.118 * rub, -0.042 * first, -0.117 * rub + 0.043 * late))
        p.face += V((5 * rub - 8 * late, 16 * rub, -8 * rub))
        p.lids(max(p.blink[s], beat(t, 0.085, 0.158, 0.301, 0.392)))
        p.squeeze += 0.047 * rub
        if seated_now:
            lift(p, 1, V((0.436, -0.337, 1.014)) * rub, -69 * rub)
            p.elbows[1].x += 0.131 * rub
            weight(p, V((-0.086, 0, 0)) * rub, V((-0.048, 0, 0)) * rub)
        twitch(p, -1, late)
    elif cat is CHAI:
        # Spot something low on the floor. The eyes dart first. Draw a paw
        # back and hesitate before putting it down again.
        wait = beat(t, 0.075, 0.153, 0.342, 0.54)
        spot = pulse(t, 0.053, 0.112, 0.294)
        p.head += V((-0.098 * first, -0.127 * wait, -0.127 * wait))
        p.face += V((11 * wait, 6.5 * first, -19 * spot + 9 * again))
        p.gaze += V((-0.91 * first, -0.72 * wait, 0.5 * wait))
        weight(p, V((0.048, -0.104, -0.093)) * wait, V((0.028, 0, 0.039)) * wait)
        if seated_now or key == "listen":
            lift(p, -1, V((-0.147, 0.033, 0.321)) * wait, -47 * wait)
        twitch(p, 1, pulse(t, 0.151, 0.198, 0.24))
    elif cat is MISO:
        # Lean way over to the side and let the glove hang loose.
        drift = beat(t, 0.056, 0.198, 0.301, 0.482)
        settle = pulse(t, 0.325, 0.44, 0.556)
        p.head += V((-0.147 * drift, 0.048 * drift, -0.059 * settle))
        p.face += V((-7.5 * first, -24 * drift + 5 * settle, 6 * turn))
        p.lids(max(p.blink[s], 0.86 * pulse(t, 0.241, 0.31, 0.418)))
        weight(p, V((-0.095, 0, 0)) * drift, V((0.053, 0, 0)) * drift)
        if seated_now:
            lift(p, 1, V((0.262, -0.28, 0.548)) * drift, 42 * drift)
            p.toes[1, 0].y += 17 * settle
        twitch(p, 1, -0.92 * pulse(t, 0.265, 0.39, 0.493))
    if key == "listen":
        # A second, smaller answer travelling across the head.
        p.face.z -= 15 * again
        twitch(p, -s, -0.94 * pulse(t, 0.666, 0.743, 0.867))


def locomotion(p, cat, key, t):
    """Alter the swing and the weight over it, preserving planted feet."""
    w = t * tau
    fast = key in ("canter", "run")
    cycle = w - 2.19 if fast else 2 * w - 0.79
    spring = cat.spring
    bias = 0.57 if key == "tiptoe" else 1
    # On a gallop the chest surges forward. In a walk the back rolls
    # under the shoulders almost without disturbing the head.
    bounce = (spring - 0.867) * (0.128 if fast else 0.083) * bias
    travel = cos(cycle)
    side = sin(w - 0.51)
    step = V((0.018 * side, -0.049 * spring * travel, bounce * travel))
    weight(p, step, V((-0.023 * side, 0, -0.69 * step.z)))
    p.back.z += 0.036 * sin(cycle - 0.69) * spring
    p.head += V((0.026 * side, -0.035 * spring, bounce * cos(cycle - 0.45) + (spring - 1) * 0.195))
    p.face += V((-3.2 * spring * cos(cycle - 0.55), 1.71 * side, 1.76 * cos(w)))
    if key == "tiptoe":
        p.head.z -= 0.087
        p.gaze.z = 0.64 + 0.15 * travel
        p.face.x += 6
    for s, _ in SIDES:
        flicker = sin(cycle - 1.02 + 0.41 * s)
        p.ears[s] += V((6.3, 3.9 * s, -2.7 * s)) * (flicker * spring * bias)


def settle(p, cat, key, t):
    # The ears lead the wake-up, the head follows, the tip catches up last.
    s = cat.hand
    spring = cat.spring
    if key in ("lower", "rise"):
        down = key == "lower"
        nod = pulse(t, 0.644, 0.807, 1) if down else pulse(t, 0.083, 0.299, 0.631)
        sway = beat(t, 0.013, 0.325, 0.627, 0.966)
        p.head += V((0.046 * s * sway, 0, -0.064 * nod / spring))
        p.face.y += 7 * s * sway
        p.lids((0.81 if down else 0.35) * nod)
        twitch(p, -s, pulse(t, 0.70, 0.854, 1) if down else pulse(t, 0.043, 0.159, 0.367))
    elif key == "lie":
        nest = pulse(t, 0.465, 0.598, 0.733) + 0.67 * pulse(t, 0.71, 0.804, 0.924)
        p.face += V((5, 7 * s, 0)) * nest
        p.head.y -= 0.066 * nest
        p.paws[s, 0].y -= spring * 0.094 * nest
        p.squeeze += 0.024 * nest
        twitch(p, s, -0.71 * pulse(t, 0.516, 0.622, 0.744))
    elif key == "sleep":
        # A sigh, just once between the two breaths. Keep it small enough
        # for the desktop to let this play on its own.
        sigh = pulse(t, 0.26, 0.475, 0.729)
        p.head.x += 0.036 * s * sigh
        p.face.y += s * 3.05 * sigh
        p.chest.z += 0.016 / spring * sigh
        twitch(p, s, 0.59 * pulse(t, 0.14, 0.162 + 0.043 * spring, 0.276))
    elif key in ("wake", "quick"):
        early = pulse(t, 0.013, 0.089, 0.211)
        rise = pulse(t, 0.26, 0.357, 0.539) if key == "wake" else pulse(t, 0.152, 0.31, 0.464)
        twitch(p, s, -0.89 * early)
        p.head += V((s * 0.071, 0, 0.076 * spring)) * rise
        p.face += V((-6, s * 11, 7 * s)) * rise
        p.blink[-s] = max(p.blink[-s], 0.86 * early)
        if key == "wake":
            stretch = beat(t, 0.418, 0.513, 0.563, 0.658)
            for side, _ in SIDES:
                p.toes[side, 0].z += side * 11 * stretch
                p.paws[side, 0].x += side * 0.057 * stretch
    elif key in ("dream", "resettle"):
        # The revolving steps and the incomplete breath of the source
        # return to the same folded toes as sleep. Preserve the full turn.
        turn = p.turn.copy()
        p.blend(sleeping(), 1 - beat(t, 0, 0.097, 0.868, 1))
        p.turn = turn
        if key == "dream":
            chase = beat(t, 0.221, 0.304, 0.459, 0.542)
            tap = (0.5 + 0.5 * sin(tau * 9 * t)) * chase
            lift(p, s, V((0.067 * s, -0.106, 0.10 * spring)) * tap, -20 * tap)
            # The pads rotate onto their toes, including on the return.
            for foot, angle in p.toes.items():
                p.paws[foot].z += 0.0028 * max(0, angle.x) * beat(t, 0.08, 0.18, 0.84, 0.968)
            p.jaw = max(p.jaw, 0.41 * pulse(t, 0.624, 0.697, 0.758))
        else:
            pad = beat(t, 0.196, 0.299, 0.558, 0.707)
            p.head.y -= 0.091 * cat.spring * pad
            p.face.y += 8 * s * pad * sin(tau * 2.3 * t)
            p.back.z += 0.048 * pad * cat.spring
            twitch(p, s, 0.84 * pulse(t, 0.782, 0.852, 0.928))
    elif key == "belly":
        # The pads uncurl in the air. A hind paw starts to follow the
        # front one, then remembers it is asleep.
        reach = beat(t, 0.264, 0.322, 0.364, 0.441)
        late = pulse(t, 0.341, 0.394, 0.471)
        lift(p, s, V((0.099 * s, -0.127, -0.229)) * (spring * reach), -31 * reach)
        p.paws[-s, 1].z -= 0.131 * late
        p.toes[-s, 1].x -= 14 * late
        p.face.y += 6 * s * late


def habits(p, cat, key, t):
    s = cat.hand
    if key == "yawn":
        # One extended glove and a sleepy head shake.
        reach = beat(t, 0.113, 0.34, 0.591, 0.828)
        foot = pulse(t, 0.113, 0.23, 0.354) + 0.67 * pulse(t, 0.603, 0.72, 0.842)
        lift(p, s, V((0.087 * s * reach, -0.29 * reach, 0.157 * foot)), -23 * foot)
        p.face.y -= 9 * s * reach
        p.head.x -= 0.055 * s * reach
        twitch(p, s, -0.68 * pulse(t, 0.738, 0.782, 0.873))
    elif key == "groom":
        polish = pulse(t, 0.429, 0.553, 0.687) + pulse(t, 0.638, 0.733, 0.831)
        p.head.x += 0.071 * polish
        p.face.y += 8.7 * polish
        p.toes[1, 0].z += 16 * polish
        twitch(p, 1, 0.96 * pulse(t, 0.704, 0.804, 0.901))
        p.jaw = max(p.jaw, 0.42 * cat.spring * pulse(t, 0.807, 0.878, 0.936))
    elif key == "tail":
        turn = p.turn.copy()
        p.blend(seated(), 1 - beat(t, 0, 0.091, 0.83, 1))
        p.turn = turn
        chase = beat(t, 0.169, 0.261, 0.595, 0.677)
        # Lean the back and the face, keeping the outside paw on the floor.
        p.bodyTwist += p.turn.y
        p.face.y += p.turn.y
        p.turn.y = 0
        p.attach()
        p.jaw = 0.58 * chase
        twitch(p, s, pulse(t, 0.753, 0.813, 0.899))
    elif key == "knead":
        work = beat(t, 0.086, 0.206, 0.796, 0.944)
        stroke = sin(tau * 7 * t)
        # Let the shoulder over the pressing wrist take the weight.
        weight(
            p,
            V((-0.107 * stroke, -0.056, -0.053 * stroke**2)) * work,
            V((0.055 * stroke, 0, 0.012)) * work,
        )
        p.face.y -= 9 * stroke * work
        twitch(p, s, pulse(t, 0.336, 0.397, 0.484))
    elif key == "stretch":
        deep = beat(t, 0.322, 0.516, 0.62, 0.767)
        arch = pulse(t, 0.695, 0.797, 0.898)
        p.back.z += 0.073 * arch / cat.spring
        p.head.y -= 0.074 * deep
        p.face.y += s * 9 * arch
        for side, _ in SIDES:
            p.paws[side, 0].x += 0.092 * side * deep
            p.toes[side, 0].z += 9 * side * deep
            twitch(p, side, -0.73 * arch)


# A soft hook on the inhale. Carry the curve behind the head as the
# paws start moving and let the last two joints finish the caress.
HOOK = curve(
    (0.142, 0.284, 0.128),
    (0.321, 0.498, 0.397),
    (0.418, 0.606, 0.772),
    (0.392, 0.606, 1.137),
    (0.191, 0.516, 1.386),
    (-0.091, 0.438, 1.392),
    (-0.266, 0.371, 1.213),
)
TRAIL = curve(
    (0.156, 0.288, 0.111),
    (0.374, 0.486, 0.249),
    (0.677, 0.641, 0.438),
    (0.932, 0.661, 0.700),
    (1.037, 0.569, 1.014),
    (0.896, 0.398, 1.231),
    (0.656, 0.272, 1.244),
)


def nuzzle(cat, t):
    """Put a cheek under the hand. Push up into the scratch, step round
    with the chin leading and come back for the other side.

    This is a 2.6 second phrase. The two peaks come at .224 and .846.
    The purr lives in the throat, not in a shaking of the whole head.
    """
    p = stand()
    hand = cat.hand
    lively = cat.spring
    w = tau * t
    lean = pulse(t, 0.008, 0.097, 0.19)
    rub = beat(t, 0.051, 0.134, 0.178, 0.313)
    chin = pulse(t, 0.101, 0.224, 0.377)
    return_ = beat(t, 0.647, 0.751, 0.787, 0.905)
    again = pulse(t, 0.715, 0.846, 0.967)
    settle = pulse(t, 0.883, 0.934, 1)
    warmth = beat(t, 0.023, 0.156, 0.838, 0.989)
    travel = beat(t, 0.148, 0.324, 0.651, 0.827)
    progress = steady(t, 0.137, 0.707, 0.149)
    progress += 0.0082 * sin(2 * tau * progress) * sin(pi * progress) ** 2
    p.turn.z = 360 * progress
    weight = sin(tau * (5 * progress - 0.165)) * travel
    inhale = sin(w * 2 - 0.923) * warmth
    purr = sin(w * 18 + 0.59 * sin(2 * w)) * (0.7 + 0.3 * inhale) * warmth
    # The second cheek comes to rest a little lower than the first.
    touch = rub + 0.84 * return_
    rise = chin + 0.88 * again
    lean_side = hand * (-0.145 * rub + 0.119 * chin + 0.154 * return_ - 0.132 * again)
    p.hip += V(
        (
            -0.042 * weight - 0.31 * lean_side,
            -0.032 * touch,
            0.044 * rise + 0.022 * inhale - 0.032 * settle,
        )
    )
    p.chest += V(
        (
            0.041 * weight + 0.61 * lean_side,
            -0.169 * touch - 0.042 * rise,
            -0.102 * lean
            - 0.066 * return_
            + (0.093 + 0.044 * (lively - 1)) * rise
            + 0.038 * inhale
            - 0.031 * settle
            + 0.006 * purr,
        )
    )
    p.back.z += 0.082 * warmth + 0.023 * inhale
    p.bodyTwist = 4.4 * weight + hand * (6 * rub - 4 * return_)
    p.haunchTwist = -3.1 * weight
    p.head += V(
        (
            lean_side + 0.114 * travel,
            -0.258 * touch - 0.066 * rise + 0.008 * purr,
            -0.189 * lean
            - 0.128 * return_
            + (0.092 + 0.076 * lively) * rise
            + 0.028 * inhale
            - 0.051 * settle
            + 0.004 * purr,
        )
    )
    p.face += V(
        (
            9 * lean + 4 * return_ - 19 * rise - 6 * travel + 0.37 * purr,
            hand * (17 * rub - 10 * chin - 19 * return_ + 12 * again) - 5 * travel,
            hand * (16 * rub - 8 * chin - 14 * return_ + 11 * again) + 19 * travel,
        )
    )
    p.gaze = V((0.48 * hand * lean + 0.73 * travel, -0.46 * lean + 0.64 * rise, 0.55 * warmth))
    p.squeeze = 0.046 * touch - 0.034 * rise - 0.017 * inhale + 0.022 * settle
    # The leading eye finds the hand as he comes round. A glimpse
    # between two closed-eye rubs reads even in the three-quarter view.
    peek = pulse(t, 0.547, 0.666, 0.75)
    p.head.x += 0.043 * peek
    p.face.z += 18 * peek
    p.gaze.y += 0.45 * peek
    p.attach()
    soften = 0.352 * beat(t, 0.017, 0.073, 0.861, 0.978)
    close = beat(t, 0.06, 0.133, 0.241, 0.334) + beat(t, 0.607, 0.716, 0.858, 0.957)
    p.lids(mix(soften, 1, close))
    p.blink[1] *= 1 - 0.65 * peek
    p.blink[-1] *= 1 - 0.35 * peek
    for s, _ in SIDES:
        late = 0.014 if s == hand else 0
        p.ears[s] += V((7 * warmth - 13 * rise, s * (13 * warmth + 5 * touch), -s * 11 * warmth))
        twitch(p, s, 0.71 * pulse(t, 0.18 + late, 0.257 + late, 0.355 + late))
        twitch(p, s, -0.52 * pulse(t, 0.787 + late, 0.848 + late, 0.906 + late))
        if s == hand:
            twitch(p, s, 0.87 * pulse(t, 0.889, 0.938, 0.98) - 0.24 * pulse(t, 0.959, 0.98, 1))
        ready = ease(0.042 + late, 0.134 + late, t)
        finish = ease(0.847 + late, 0.943 + late, t)
        work = beat(t, 0, 0.064, 0.954, 1)
        height = 0.76 + 0.24 * lively
        wrist(p, s, *around(p, s, True, ready, finish, height), work, walking=True)
        back_foot(p, s, *around(p, s, False, ready, finish, height), work)
    # Who asks for one more rub, and who would rather doze off?
    if cat is SHADOW:
        p.head.x -= 0.054 * again
        p.face.y -= 8 * again
    elif cat in (DOMINO, POPPY):
        p.blink[hand] = max(p.blink[hand], 0.97 * pulse(t, 0.831, 0.903, 0.973))
        p.face.y += 4 * hand * again
    elif cat in (MANGO, CHAI):
        sniff = pulse(t, 0.607, 0.701, 0.786)
        p.head.y -= 0.057 * sniff
        p.face.x += 7 * sniff
        p.ears[-hand].z += 16 * hand * sniff
    elif cat in (LATTE, ATLAS):
        p.ears[hand].z -= 23 * hand * pulse(t, 0.027, 0.103, 0.197)
        p.ears[-hand].x -= 9 * again
    elif cat in (DUMPLING, PEBBLE, MOCHI, MISO):
        drift = pulse(t, 0.762, 0.896, 0.99)
        p.head.z -= 0.048 * drift
        p.squeeze += 0.036 * drift
        p.face.y += 7 * hand * drift
        p.lids(max(p.blink[1], 0.99 * drift))
    return p


def answers(p, cat, key, t):
    s = cat.hand
    w = tau * t
    if key == "meow":
        sing = beat(t, 0.056, 0.198, 0.662, 0.846)
        scoop = pulse(t, 0.348, 0.516, 0.738)
        p.head.x += s * (0.106 * sing - 0.176 * scoop)
        p.head.z += (cat.spring - 1.0) * 0.227 * sing
        p.face += V((-6 * scoop, s * (11 * sing - 14 * scoop), 7 * s * sing))
        p.jaw *= 1 - (0.31 if cat is LATTE else 0.109) * pulse(t, 0.304, 0.41, 0.58)
        twitch(p, s, pulse(t, 0.676, 0.748, 0.827))
    elif key == "wobble":
        catch = sin(2.61 * w - 1.5) * beat(t, 0.053, 0.19, 0.488, 1)
        p.head.x += 0.083 * catch
        p.face.y += 8 * catch / cat.spring
        twitch(p, s, -catch)
    elif key == "type":
        # The engine blends these two lifts in time with the typing count.
        for side, q in ((1, pulse(t, 0, 0.25, 0.50)), (-1, pulse(t, 0.5, 0.75, 1))):
            lift(p, side, V((side * 0.084, 0, 0.103 * cat.spring)) * q, -22 * q)
            p.gaze.x += 0.66 * side * q
            p.face.y -= 4 * side * q
            twitch(p, side, -0.79 * q)
    elif key == "groove":
        side = sin(w - 0.6)
        p.head.x += 0.103 * side
        p.face.y += 9 * side
        p.jaw = cat.spring * (0.26 + 0.24 * sin(2 * w))
        for hand, _ in SIDES:
            tap = max(0, -hand * sin(w)) ** 1.51
            lift(p, hand, V((hand * 0.103, -0.084, 0.192)) * tap, -31 * tap)
            twitch(p, hand, -0.84 * sin(2 * w - 1.63))
    elif key in ("yarn", "grip", "carry", "stalk"):
        # Follow the toy with the eyes first. A tiny rebalance above the
        # wrists leaves the real grip and the held pointer in place.
        p.gaze.x += 0.39 * sin(w + 0.68)
        p.face.y += 6.9 * cos(w - 0.10)
        p.head.x += 0.065 * sin(w)
        p.head.z += 0.057 * cat.spring * sin(2 * w - 0.38)
        twitch(p, s, 0.83 * (0.5 - 0.5 * cos(2 * w)))
    elif key in ("pounce", "perk", "leap"):
        take = beat(t, 0.129, 0.263, 0.308, 0.448) if key == "perk" else beat(t, 0.138, 0.32, 0.46, 0.656)
        land_at = {"perk": 0.472, "pounce": 0.645, "leap": 0.734}[key]
        land = pulse(t, land_at - 0.079, land_at, land_at + 0.107)
        p.squeeze += 0.024 * land / cat.spring
        p.head.z += (0.032 if key == "pounce" else -0.069) * take
        p.face.y += 9 * s * take
        p.jaw = max(p.jaw, 0.47 * take)
        for side, _ in SIDES:
            ahead = 1 if side == s else -1
            lift(p, side, V((0.071 * side, -0.073 * ahead, 0.105 * ahead)) * take, -17 * take)
            p.ears[side] += V((-19 * take + 14 * land, 16 * side * take, 0))
    elif key == "eat":
        chew = 0.5 + 0.5 * sin(2 * w - 0.53)
        p.head += V((0.046 * sin(w), 0, 0.044 * cat.spring * chew))
        p.lids(max(p.blink[s], 0.81 * pulse(t, 0.513, 0.656, 0.824)))
        twitch(p, s, -0.83 * chew)
    elif key == "yum":
        lick = beat(t, 0.074, 0.22, 0.601, 0.805)
        p.head.x += s * 0.092 * sin(1.5 * w) * lick
        p.face.x -= 5.3 * lick
        p.jaw *= 1.32
        twitch(p, s, 0.84 * pulse(t, 0.592, 0.711, 0.813))
    elif key == "peek":
        high = pulse(t, 0.267, 0.356, 0.449) + pulse(t, 0.565, 0.663, 0.773)
        p.face.y += 12 * s * high
        p.head.z += cat.spring * 0.078 * high
        twitch(p, s, 0.75 * pulse(t, 0.023, 0.092, 0.135))
        lift(p, s, V((s * 0.156, 0, 0.241)) * high, -33 * high)


def fingers(p, cat, key, t):
    # The six held poses are scrubbed by the fingers as far as 0.8 s.
    # Each flourish follows that same progress, including on reversal.
    s = cat.hand
    sec = CLIPS[key].duration * t
    amount = clamp(sec / 0.8)
    if key == "puff":
        full = amount * (1 - ease(0.857, 1.104, sec))
        flop = pulse(sec, 0.862, 1.142, 1.657)
        p.face.y += 11 * s * full
        p.head.x += 0.094 * s * full
        p.jaw = max(p.jaw, 0.71 * flop)
        twitch(p, s, flop)
    elif key in ("tiny", "huddle"):
        small = amount * (1 - ease(0.827, 1.02, sec))
        spring = beat(sec, 0.901, 1.004, 1.069, 1.222)
        p.face.y += s * (10 * small - 9 * spring)
        p.head.x += s * 0.103 * small
        p.head.z -= 0.056 * spring
        for hand, _ in SIDES:
            lift(p, hand, V((hand * 0.153, -0.064, 0.134)) * spring, -24 * spring)
            p.ears[hand].x -= 15 * spring
    elif key in ("star", "rear"):
        wide = amount * (1 - ease(0.894, 1.116, sec))
        p.face.y -= 10 * s * wide
        p.head.x -= 0.074 * s * wide
        p.jaw = max(p.jaw, 0.71 * wide)
        for hand, _ in SIDES:
            lift(p, hand, V((0, -0.096, 0.112 * hand * s)) * wide, -19 * wide)
            p.ears[hand] += V((-12, 8 * hand, 4 * hand)) * wide
    elif key == "duck":
        cover = ease(0.38, 1, amount) * (1 - ease(1.55, 1.801, sec))
        peek = beat(sec, 1.018, 1.194, 1.535, 1.862)
        p.face.y += 9 * s * peek
        p.face.x -= 11 * cover
        p.head.x += 0.06 * s * peek
        p.head.z += 0.115 * cover
        # Fold the paws in from the sides of the cheeks. One ear
        # and then the other escapes as he peeks through the gap.
        down = ease(0, 0.7, amount * (1 - ease(1.72, 2.15, sec)))
        for hand, _ in SIDES:
            open_ = peek if hand > 0 else beat(sec, 1.328, 1.478, 1.594, 1.829)
            base = mix(V((hand * 0.307, -0.502, 0.169)), V((hand * 0.366, -0.819, 0.169)), down)
            high = p.head + V(
                (hand * (0.302 + 0.305 * open_), -0.706 + 0.143 * open_, -0.113 + 0.184 * open_)
            )
            tip = mix(base, high, cover) + V((hand * 0.286, -0.102, 0.114)) * sin(pi * cover)
            elbow = mix(V((hand * 0.30, -0.342, 0.556)), V((hand * 0.41, -0.365, 0.251)), down)
            p.plant(
                hand,
                True,
                tip,
                V((-75 - 6 * open_, -11 * hand, -21 * hand)) * cover,
                mix(elbow, V((hand * 0.573, -1.127, 0.261)), cover),
            )
            twitch(p, hand, -0.56 * peek)
    elif key == "boop":
        tap = pulse(sec, 0.382, 0.455, 0.619)
        late = pulse(sec, 0.84, 0.979, 1.2)
        p.face += V((7 * tap, 13 * s * late, 0))
        p.head.x += 0.065 * s * late
        p.jaw = 0.51 * late
        twitch(p, s, -tap)
    elif key == "wonder":
        second = beat(sec, 0.889, 1.236, 1.461, 1.784)
        lift(p, 1, V((0.148, -0.085, 0.166)) * second, -15 * second)
        p.face.z += 13 * second * s
        p.ears[-s].z += 19 * second * s
        p.blink[s] = max(p.blink[s], pulse(sec, 0.356, 0.447, 0.601))


def rotor(p, cat, sec):
    """A lift at the root first. Open the tip only once the stem is up.

    Account for the turn of the body underneath the fan. At full speed
    the tip still needs several frames to cross the silhouette.
    """
    stem = beat(sec, 0.137, 0.298, 1.708, 2.073)
    fan = beat(sec, 0.346, 0.701, 1.361, 1.716)
    paddle = fan
    # Decelerate to a stop while he hangs there. The short outer arc
    # leaves a clear gap between the blade and the back of his head.
    coast = clamp((sec - 1.24) / 0.48)
    elapsed = clamp(sec - 0.31, 0, 0.93) + 0.48 * (coast - 0.5 * coast**2)
    angle = radians(p.turn.z) - 3.62 * tau * elapsed + 0.638
    path = [V((0, 0, 0))]
    for j in range(NTAIL):
        a = angle - j * (0.091 + 0.12 * cat.flick)
        lean = (1.49 * fan + 1.85 * (1 - fan) * coast) * ease(3.27, 7.39, j)
        span = 0.157 - 0.081 * ease(3.0, 7.0, j)
        path.append(path[-1] + V((sin(a) * sin(lean), cos(a) * sin(lean), cos(lean))) * span)
    p.tail = shift(p.tail, path, stem)
    high = beat(sec, 0.537, 0.862, 1.878, 2.083)
    p.head.z -= 0.122 * high
    for hand, _ in SIDES:
        p.ears[hand] += V((-19, 16 * hand, 0)) * high
        p.toes[hand, 0].x -= 17 * paddle * sin(24 * sec + hand)


def tumble(p, cat, key, t):
    """Keep the six impact clocks in step with the dust and stars."""
    sec = t * CLIPS[key].duration
    whirl_clock(p, key, sec)
    s = cat.hand
    stop = {"spin": 1.32, "trip": 1.10, "teeter": 1.10, "coin": 1.24, "copter": 1.42, "timber": 1.12}[key]
    quick = beat(sec, 0.154, 0.306, stop - 0.227, stop)
    if key == "copter":
        quick *= 1 - ease(0.561, 0.822, sec)
    if quick:
        for hand, _ in SIDES:
            twitch(p, hand, -0.56 * quick * sin(18 * sec - hand))
    if key == "copter":
        rotor(p, cat, sec)
    elif key == "trip":
        for hand, _ in SIDES:
            p.paws[hand, 1].x -= hand * 0.05 * (1 - beat(t, 0, 0.093, 0.859, 1))
        # His back is still on its way along after the chin has stopped.
        late = pulse(sec, 1.799, 1.965, 2.273)
        p.back.z += 0.11 * late
        p.toes[s, 1].x += 31 * late
        twitch(p, -s, pulse(sec, 2.501, 2.607, 2.737))
    elif key == "teeter":
        row = beat(sec, 2.426, 2.581, 2.774, 2.909)
        paddle = sin(tau * 4.89 * (sec - 2.549)) * row
        lift(p, 1, V((0.11 * row, 0.14 * paddle, 0.127 * row)), -21 * paddle)
        p.ears[-1].z += s * 19 * paddle
    elif key == "coin":
        rattle = sin(tau * 5.45 * (sec - 1.9)) * beat(sec, 1.776, 1.923, 2.123, 2.355)
        p.toes[1, 1].x += cat.spring * 23 * rattle
        p.ears[1].z -= 21 * rattle
    elif key == "timber":
        # First the ear gives way and then he goes with it.
        falter = pulse(sec, 1.39, 1.653, 1.936)
        twitch(p, s, 1.17 * falter)
        p.face.y += 7 * s * falter
        p.toes[1, 0].x -= cat.spring * 24 * pulse(sec, 2.47, 2.586, 2.761)


def drowsy(key, t):
    """Keep the same chin clearance in all entrances to the sleeping coil."""
    if key in ("sleep", "dream"):
        return 1.0
    if key == "lie":
        return ease(0.54, 0.98, t)
    if key in ("wake", "quick"):
        return 1 - ease(0.019, 0.25, t)
    if key == "belly":
        return 1 - beat(t, 0.023, 0.127, 0.851, 0.970)
    if key == "resettle":
        return 1 - beat(t, 0.037, 0.181, 0.698, 0.931)
    return 0


def details(p, cat, key, t):
    """Response of the longer coat, the folded ears, and the sprinter's back."""
    w = t * tau
    if cat is ATLAS or cat is MISO:
        # Keep the eyes visible above the thick foreground plume.
        coil = drowsy(key, t)
        if coil:
            p.head.z += (0.083 if cat is MISO else 0.056) * coil
            p.face.x -= 5.7 * coil
            p.tail = [
                v - V((0, 0.092 * coil * sin(pi * i / NTAIL) ** 2, 0)) for i, v in enumerate(p.tail)
            ]
    if cat is ATLAS:
        if key in GAITS:
            # The ruff sways a little later than the shoulder.
            step = w - 2.1 if key in ("run", "canter") else 2 * w - 0.45
            p.head += V((0.053 * sin(w - 1.1), 0, 0.044 * cos(step - 1.36)))
            for s, _ in SIDES:
                p.ears[s].z += 9 * s * cos(step - 2.12)
        elif key == "timber":
            brace = beat(t, 0.548, 0.612, 0.743, 0.827)
            p.paws[-1, 0].x -= 0.074 * brace
            p.elbows[-1].x -= 0.042 * brace
        elif key == "meow":
            p.face.x -= 12 * beat(t, 0.253, 0.467, 0.60, 0.80)
            p.jaw = max(p.jaw, 0.91 * pulse(t, 0.388, 0.516, 0.709))
        elif key in ("knead", "stretch", "purr"):
            lean = beat(t, 0.196, 0.406, 0.587, 0.794)
            p.back.z += 0.067 * lean
            p.face.y += 6 * lean
            for s, _ in SIDES:
                p.elbows[s].x += 0.063 * s * lean
    elif cat is DUMPLING:
        # Keep the tips folded against the soft crown, even on a twitch.
        for hand, _ in SIDES:
            p.ears[hand] = V((p.ears[hand].x * 0.68, p.ears[hand].y * 0.71, p.ears[hand].z * 0.79))
        if key in GAITS:
            forward = 2 * w - 1.14
            p.head.z -= 0.044 * sin(forward)
            p.face.y += 4 * sin(w)
            p.squeeze -= 0.024 * sin(forward)
        elif key in ("lie", "lower"):
            sigh = pulse(t, 0.681, 0.808, 0.963)
            p.squeeze += 0.046 * sigh
            p.face.y -= 11 * sigh
        elif key in ("left", "right", "both"):
            p.squeeze += 0.034 * pulse(t, 0.361, 0.444, 0.613)
    elif cat is CHAI:
        if key in GAITS:
            fast = key in ("canter", "run")
            p.back.z -= (0.083 if fast else 0.027) * cos(w - 2.10)
            p.head.y -= 0.073
            p.gaze.z += 0.45
            for paw, _ in SIDES:
                p.ears[paw].x -= 9 * cos(w - 0.753) if fast else 3 * sin(2 * w)
        elif key in ("stalk", "grip", "yarn"):
            p.head.z -= 0.056 * (1 - cos(w))
            p.gaze.z += 0.27 * sin(2 * w)
            flick(p, 0.11, 3 * w)
        elif key == "pounce":
            out = beat(t, 0.152, 0.3, 0.471, 0.608)
            for paw, _ in SIDES:
                lift(p, paw, V((0, -0.109, 0.084)) * out, -11 * out)
    elif cat is MISO:
        if key in GAITS:
            swing = sin(w - 0.915)
            p.head.x += 0.045 * swing
            p.face.y += 5 * swing
            p.ears[-1].z -= 9 * sin(2 * w - 0.371)
        elif key in ("type", "groove"):
            p.face.y += 7 * sin(w)
            p.head.z += 0.035 * (1 - cos(2 * w))
        elif key in ("rear", "star", "perk"):
            high = beat(t, 0.15, 0.29, 0.30, 0.44) if key == "perk" else beat(t, 0.155, 0.289, 0.41, 0.56)
            for paw, _ in SIDES:
                p.toes[paw, 0].y += 25 * high * paw
                p.paws[paw, 0].z -= 0.082 * high


def play(p, name, key, t):
    """Give a named cat its own performance before the skin contact pass."""
    cat = CATS.get(name)
    if cat is None:
        return p
    if key in ("idle", "sit", "listen"):
        listen(p, cat, key, t)
    elif key in GAITS:
        locomotion(p, cat, key, t)
    elif key in ("lower", "rise", "sleep", "lie", "dream", "belly", "resettle", "wake", "quick"):
        settle(p, cat, key, t)
    elif key == "purr":
        p = nuzzle(cat, t)
    elif key in ("groom", "yawn", "scratch", "tail", "knead", "stretch"):
        habits(p, cat, key, t)
    elif key in FALLS:
        tumble(p, cat, key, t)
    elif key in HANDS:
        fingers(p, cat, key, t)
    else:
        answers(p, cat, key, t)
    tail(p, cat, key, t)
    if cat in (ATLAS, DUMPLING, CHAI, MISO):
        details(p, cat, key, t)
    p = finish(p, name, key, t, cat.spring, cat.hand)
    if key == "pounce" and t < 0.122:
        poised = play(CLIPS["stalk"].pose(0), name, "stalk", 0)
        p.blend(poised, 1 - ease(0, 0.122, t))
    return p

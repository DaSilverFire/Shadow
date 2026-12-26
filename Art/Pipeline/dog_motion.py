"""Dog performances for the 48-bone puppet, baked into Actions and live tracks.

The shared clip key determines timing, contact points and the desktop's cues.
The silhouette, gestures and follow-through belong to the dog. Everything is
authored here in rig space, so none of the following runs on the desktop.
"""

from dataclasses import dataclass, replace
from itertools import pairwise
from math import atan2, cos, hypot, pi, radians, sin, tau

import timing
from anatomy import NTAIL, SIDES, TAIL_STEP, V, clamp, mix
from extras import CHASED
from keyposes import seated, sleeping, stand
from motions import CLIPS, CURL_END, OPEN_AT, beat, pulse
from performance import back_foot, finish, whirl_clock, wrist
from pose import bezier_path, ease, rot


@dataclass(frozen=True)
class Breed:
    pitch: tuple  # successive joint elevations along a relaxed tail
    wags: int  # full beats in a four-second idle
    sweep: float
    spring: float
    floppy: bool


# Biscuit's pom ends at the fourth joint, so it does much of its acting
# from the base. Koda carries a white-tipped curl up and over the back.
CORGI = Breed((27, 41, 58, 70, 79, 84, 89, 96, 102, 109, 115, 119), 7, 0.91, 0.87, False)
GOLDEN = Breed((4, 5, 8, 13, 18, 26, 33, 45, 58, 70, 81, 91), 5, 0.72, 1.08, True)
HUSKY = Breed((18, 42, 64, 88, 109, 128, 149, 170, 189, 210, 233, 250), 4, 0.53, 0.92, False)
SPOTTED = Breed((8, 12, 18, 25, 35, 43, 54, 65, 78, 92, 104, 112), 6, 0.83, 1.17, True)
PIT_BULL = Breed((4, 8, 16, 25, 34, 42, 48, 56, 64, 71, 78, 86), 4, 0.82, 0.78, False)
DACHSHUND = Breed((7, 12, 18, 28, 42, 57, 69, 79, 91, 103, 118, 136), 6, 0.62, 0.95, True)
BREEDS = {
    "corgi": CORGI,
    "retriever": GOLDEN,
    "husky": HUSKY,
    "dalmatian": SPOTTED,
    "pitbull": PIT_BULL,
    "dachshund": DACHSHUND,
}


# A compatible clip key lets the existing event engine play a different
# performance for a puppy. Everything here is in skeleton space.
NAMES = {
    "meow": "Bark",
    "purr": "Play bow",
    "knead": "Dig",
    "groom": "Shake off",
    "stalk": "Sniff",
    "listen": "Head tilt",
    "left": "Give left paw",
    "right": "Give right paw",
    "both": "High five",
    "stretch": "Puppy stretch",
    "type": "Tap along",
    "pounce": "Fetch",
    "sleep": "Chin on paws",
    "wake": "Up and shake",
    "walk": "Puppy trot",
    "run": "Bound",
    "idle": "Watch and wag",
    "loading": "Wait and wag",
    "roll": "Roll over",
    "yarn": "Chase ball",
    "sit": "Sit and stay",
    "grip": "Tug",
    "resettle": "Find a spot",
    "dream": "Dream chase",
    "puff": "Stand tall",
    "rear": "Sit up and beg",
    "duck": "Chin down",
    "star": "Puppy leap",
    "boop": "Wet nose",
    "wonder": "Curious ears",
}


def action(clip, breed):
    def sample(t):
        return play(clip.pose(t), breed, clip.key, t)

    return replace(
        clip,
        pose=sample,
        title=NAMES.get(clip.key, clip.title),
        ticks=round(timing.LENGTHS.get(clip.key, clip.duration) * 60),
    )


def offset(p, chest, hips):
    """Transfer weight above the planted feet, preserving the elbows and hocks."""
    p.chest += chest
    p.hip += hips
    for s, _ in SIDES:
        p.shoulders[s] += chest
        p.thighs[s] += hips
        p.elbows[s] += chest * 0.515
        p.knees[s] += hips * 0.546
        p.hocks[s] += hips * 0.215


def blend_tail(a, b, f):
    return [mix(v, w, f) for v, w in zip(a, b)]


def wag(dog, phase=0, swing=0, flying=0):
    """The flick starts at the sacrum. It takes longer to reach a soft tip.

    Tilt a curl around the spine, but swing an outstretched brush in yaw.
    Integrating directions keeps the brush full even on a broad reversal.
    """
    path = [V((0, 0, 0))]
    curl = dog is HUSKY
    for j, pitch in enumerate(dog.pitch):
        u = j / (NTAIL - 1)
        a = phase - (1.42 if dog.floppy else 1.09) * u
        wave = (sin(a) + 0.113 * sin(2 * a - 0.37)) * swing
        sweep = dog.sweep * wave
        # Carry the brush to one side in a front view. Trail it behind
        # the spine on a run, opening into a broad arc on the upstroke.
        bias = 0.88 * (1 - 0.76 * swing) * (1 - flying) if dog.floppy else 0
        if dog is PIT_BULL:
            bias = 0.49 * (1 - 0.62 * swing) * (1 - flying)
        tilt = 0.41 + sweep if curl else 0.23 * sweep + 0.44 * bias
        yaw = 0.24 if curl else 0.08 + sweep + bias
        pitch = radians(mix(pitch, 6 + 2.9 * j, flying))
        pitch += (0.079 + 0.043 * u) * swing * sin(2 * a + 0.73)
        x, y, z = sin(yaw) * cos(pitch), cos(yaw) * cos(pitch), sin(pitch)
        direction = V((x * cos(tilt) + z * sin(tilt), y, z * cos(tilt) - x * sin(tilt)))
        path.append(path[-1] + direction * TAIL_STEP * (0.948 - 0.18 * flying))
    return path


# Clearance over the floor depends on the thickness of the fur.
# Keep a continuous arc over the full length of the resting tail.
def resting(dog, phase=0, swing=0, tap=0, tucked=0):
    drop = {HUSKY: 0.092, GOLDEN: 0.092, CORGI: 0.146, SPOTTED: 0.231, PIT_BULL: 0.179, DACHSHUND: 0.214}[
        dog
    ]
    path = []
    for i in range(NTAIL + 1):
        u = i / NTAIL
        theta = 0.47 + 1.51 * u + 0.26 * sin(phase - 1.4 * u) * swing
        radius = 0.156 * i
        x = radius * sin(theta)
        y = radius * cos(theta) + 0.83 * u * u
        if dog is CORGI:
            x += 0.295 * sin(phase - u) * swing * min(u * 3, 1)
        z = -drop * (1 - (1 - u) ** 5)
        z += (0.182 if dog is CORGI else 0.127) * tap * min(1, u * (3 if dog is CORGI else 1.35)) ** 2
        # The back half of the brush curls toward the outstretched toes.
        bed = V((0.925 * sin(2.5 * u), 0.322 * sin(5.32 * u) - 0.98 * u * u, -0.134 * (1 - (1 - u) ** 5)))
        path.append(mix(V((x, y, z)), bed, tucked))
    return path


def unwind(low, flat, amount):
    """Change the angle of every tail segment on the way onto the back.
    Two points following a straight line would squash the curling tip.
    """
    path = [V((0, 0, 0))]
    for (a, b), (c, d) in zip(pairwise(low), pairwise(flat)):
        u, v = b - a, d - c
        turn = atan2(u.x, u.y)
        if turn < -0.1:
            turn += tau
        angle = mix(turn, atan2(v.x, v.y), amount)
        length = mix(hypot(u.x, u.y), hypot(v.x, v.y), amount)
        path.append(path[-1] + V((length * sin(angle), length * cos(angle), mix(u.z, v.z, amount))))
    return path


def brush(p, dog, key, t):
    """Breed silhouette in ordinary poses, expression in a trick.

    At each end of a transition the very same shape is used as in the
    neighbouring pose. This matters on the desktop, which layers poses too.
    """
    w = tau * t
    if key == "idle":
        # Two moments of attention. Wags slow and soften in between.
        interest = (0.57 + 0.43 * cos(w - 0.70) ** 2) * beat(t, 0, 0.059, 0.93, 1)
        phase = dog.wags * w + 0.34 * sin(2 * w - 0.60)
        p.tail = wag(dog, phase, interest)
        sway = 0.046 if dog is CORGI else 0.021
        offset(p, V((0, 0, 0)), V((sway * interest * sin(phase + 0.52), 0, 0)))
    elif key in GAITS:
        sprint = 0.71 if key == "run" else 0.42 if key == "canter" else 0
        if dog is HUSKY:
            sprint *= 0.37
        p.tail = wag(dog, w - 1.12, 0.68 - sprint * 0.41, sprint)
    elif key in ("grip", "carry", "yarn", "stalk", "eat"):
        p.tail = wag(dog, w * (2 if key in ("stalk", "yarn") else 1), 0.85)
    elif key in ("sit", "loading", "groove", "type"):
        # Type is sampled at 0, 1/4 and 3/4 for the two raised paws.
        phase = w * (1 if key in ("type", "groove") else dog.wags)
        tap = (1 - cos(2 * phase)) * 0.5
        amount = 0.52 if key == "type" else 0.92 * beat(t, 0, 0.075, 0.92, 1)
        p.tail = resting(dog, phase, amount, tap)
    elif key == "tail":
        up = beat(t, 0.046, 0.135, 0.82, 0.97)
        over = beat(t, 0.109, 0.233, 0.704, 0.83)
        twitch = beat(t, 0.016, 0.097, 0.837, 0.998)
        low = resting(dog, 5 * w, 0.83 * twitch, 0.77 * twitch)
        high = wag(dog, 6 * w, 0.44 * up)
        caught = 0.53 if dog in (CORGI, HUSKY) else 0.913
        p.tail = blend_tail(blend_tail(low, high, up), CHASED, caught * over)
    elif key in ("lower", "rise", "stretch", "knead"):
        up = {
            "lower": 1 - ease(0.146, 0.95, t),
            "rise": ease(0.063, 0.88, t),
            "stretch": beat(t, 0.045, 0.254, 0.792, 0.972),
            "knead": beat(t, 0.034, 0.172, 0.826, 0.982),
        }[key]
        moving = beat(t, 0, 0.22, 0.75, 1)
        sweep = 0.49 if key in ("lower", "rise") else 0.94
        high = wag(dog, w * (1 if key in ("lower", "rise") else 6), sweep * moving)
        p.tail = blend_tail(resting(dog, w, moving, moving), high, up)
    elif key == "groom":
        up = beat(t, 0.054, 0.237, 0.749, 0.961)
        p.tail = blend_tail(resting(dog), wag(dog, 4.71 * w - 2.23, 0.592 * up), up)
    elif key in ("yawn", "scratch", "yum"):
        moving = beat(t, 0.04, 0.23, 0.77, 0.99)
        rhythm = w * {"yawn": 1, "scratch": 6, "yum": 3}[key]
        pat = 0.5 * (1 - cos(2 * rhythm))
        p.tail = resting(dog, rhythm - 0.81, moving, moving * pat)
    elif key in ("sleep", "dream", "lie", "quick", "wake", "resettle", "belly"):
        bed = resting(dog, tucked=1)
        if key == "lie":
            p.tail = blend_tail(resting(dog), bed, ease(0.064, 0.713, t))
        elif key in ("wake", "quick"):
            quick = key == "quick"
            # Open the tuck alongside the hip before lifting it. The
            # fast wake-up allows one sweep, never a frantic wag.
            opened = ease(0.043, 0.497 if quick else 0.36, t)
            up = ease(0.276, 0.954 if quick else 0.687, t)
            phase = w * (0.44 if quick else 4.0)
            swing = (0.42 if quick else 0.69) * beat(t, 0.291, 0.535, 0.62 if quick else 0.874, 1)
            low = blend_tail(bed, resting(dog), opened)
            p.tail = blend_tail(low, wag(dog, phase, swing), up)
        elif key == "resettle":
            open_ = beat(t, 0.02, 0.173, 0.801, 0.97)
            up = beat(t, 0.117, 0.282, 0.606, 0.847)
            low = blend_tail(bed, resting(dog), open_)
            p.tail = blend_tail(low, wag(dog, 3 * w, 0.392), 0.767 * up)
        elif key == "belly":
            roll = beat(t, 0.026, 0.128, 0.859, 0.97)
            # Sweep around the hip on the way over. Straight interpolation
            # through the body would reverse the direction of the last joint.
            mid = resting(dog)
            out = blend_tail(bed, mid, ease(0, 0.58, roll))
            flat = [
                V((0.08 * sin(w * 2 - i / 11), i * 0.134, 0.21 * sin(i / 6))) for i in range(NTAIL + 1)
            ]
            flat[0] = V((0, 0, 0))
            p.tail = unwind(out, flat, ease(0.57, 1, roll))
        else:
            pat = pulse(t, 0.352, 0.453, 0.592)
            if key == "dream":
                pat = (1 - cos(9 * w)) * beat(t, 0.10, 0.215, 0.659, 0.799)
            p.tail = [v + V((0, 0, 0.134 * pat * (j / NTAIL) ** 2)) for j, v in enumerate(bed)]
    elif key in (
        "left",
        "right",
        "both",
        "meow",
        "listen",
        "purr",
        "perk",
        "pounce",
        "leap",
        "boop",
        "wonder",
        "wobble",
    ):
        turns, swing = {
            "left": (1, 0.28),
            "right": (1, 0.28),
            "both": (1, 0.34),
            "meow": (3, 0.28),
            "purr": (6, 1.04),
            "listen": (3, 0.56),
            "perk": (4, 0.87),
            "pounce": (1, 0.62),
            "leap": (1, 0.53),
            "boop": (4, 0.84),
            "wonder": (3, 0.45),
            "wobble": (3, 0.78),
        }[key]
        flying = 0.82 * beat(t, 0.11, 0.267, 0.46, 0.66) if key == "pounce" else 0
        if dog is HUSKY:
            flying *= 0.51
        active = beat(t, 0, 0.173, 0.733, 1)
        if dog.floppy and key in ("left", "right", "both", "meow"):
            # Clicks and barks are additive. Flick just the tip so a
            # second wag cannot extend an already outstretched tail.
            p.tail = [
                v
                + V((0.023 * sin(w * turns), 0, 0.19 * cos(w * turns - 1.4 * i / NTAIL)))
                * (active * (i / NTAIL) ** 1.5)
                for i, v in enumerate(wag(dog))
            ]
        else:
            p.tail = wag(dog, w * turns, swing * active, flying)
    # Grounded rolls, falls and trackpad tricks choreograph their own tails.


def bark(t, dog):
    p = stand()
    # Two short yaps. The second is smaller, with a longer ear follow-through.
    gulp = pulse(t, 0, 0.092, 0.184) + 0.8 * pulse(t, 0.32, 0.414, 0.513)
    bark = pulse(t, 0.09, 0.196, 0.337) + 0.87 * pulse(t, 0.411, 0.526, 0.716)
    ring = pulse(t, 0.166, 0.256, 0.408) + 0.8 * pulse(t, 0.515, 0.633, 0.848)
    settle = pulse(t, 0.664, 0.774, 0.95)
    lunge = 1.14 if dog is CORGI else 1
    p.chest += V((0, -0.054 * bark, 0.10 * bark - 0.075 * gulp - 0.033 * settle))
    p.hip.z += 0.028 * bark - 0.051 * gulp
    p.head += (
        V(
            (
                0.038 * ring,
                -0.104 * bark + 0.064 * gulp,
                0.164 * bark - 0.12 * gulp + 0.023 * ring - 0.055 * settle,
            )
        )
        * lunge
    )
    p.face += V((-23 * bark + 8 * gulp, 7 * bark - 6 * ring, 6 * settle))
    p.squeeze = 0.085 * gulp - 0.049 * bark + 0.037 * settle
    p.jaw = clamp(beat(t, 0.104, 0.161, 0.245, 0.332) + 0.96 * beat(t, 0.435, 0.491, 0.59, 0.715))
    if dog is HUSKY:
        # A longer, head-high second call.
        howl = beat(t, 0.459, 0.562, 0.666, 0.79)
        p.face.x -= 16 * howl
        p.jaw = max(p.jaw, 0.74 * howl)
    elif dog is SPOTTED:
        p.face.y -= 14 * pulse(t, 0.431, 0.585, 0.854)
    elif dog is GOLDEN:
        p.head.x += 0.125 * pulse(t, 0.498, 0.635, 0.813)
    p.lids(0.84 * pulse(t, 0.122, 0.208, 0.290) + 0.65 * pulse(t, 0.475, 0.540, 0.622))
    p.attach()
    for s, _ in SIDES:
        p.ears[s] += V((-22 * bark + 15 * ring, s * (21 * ring - 6 * gulp), 9 * s * ring))
    return p


def invitation(t, dog):
    """Throw the front feet out, drop onto the elbows and invite a chase.

    One paw feints, the other stamps, then the shoulders spring back up.
    Both back feet brace through the two hops. No rotation at the root.
    """
    p = stand()
    lead = -1 if dog in (PIT_BULL, GOLDEN, SPOTTED) else 1
    spring = dog.spring
    crouch = pulse(t, 0.0, 0.045, 0.094)
    first = pulse(t, 0.036, 0.107, 0.188)
    down = beat(t, 0.097, 0.226, 0.666, 0.823)
    bounce = pulse(t, 0.172, 0.237, 0.318)
    wait = beat(t, 0.267, 0.355, 0.411, 0.54)
    stamp = pulse(t, 0.491, 0.576, 0.699)
    second = pulse(t, 0.714, 0.799, 0.891)
    land = pulse(t, 0.833, 0.895, 0.998)
    wag_ = beat(t, 0.174, 0.305, 0.707, 0.85)
    waggle = sin(tau * 6 * t + 0.63) * wag_
    hop = first + 0.91 * second
    lean = lead * (wait - 0.74 * stamp)
    p.chest += V(
        (
            -0.093 * lean,
            -0.112 * down,
            0.127 * hop - 0.307 * down - 0.071 * bounce - 0.08 * crouch - 0.079 * land,
        )
    )
    p.hip += V(
        (
            (0.141 if dog is CORGI else 0.101) * waggle,
            0.034 * down,
            0.118 * down + 0.019 * hop - 0.065 * crouch - 0.047 * land,
        )
    )
    p.back.z += -0.073 * down + 0.045 * crouch
    p.head += V(
        (
            -0.094 * lean + 0.04 * waggle,
            -0.204 * down - 0.059 * stamp + 0.082 * first,
            0.151 * spring * hop
            - 0.502 * down
            - 0.073 * bounce
            + 0.087 * wait
            - 0.062 * stamp
            - 0.134 * crouch
            - 0.131 * land,
        )
    )
    p.face += V((-12 * down - 9 * hop + 6 * stamp + 5 * land, -15 * lean + 3 * waggle, 13 * lean))
    p.jaw = (0.82 + 0.084 * cos(tau * 6 * t)) * beat(t, 0.067, 0.156, 0.763, 0.957)
    p.gaze = V((0.502 * lean, 0.839 * down, 0.961 * down))
    p.lids(max(0.67 * bounce, 0.863 * land))
    p.squeeze = 0.053 * bounce - 0.045 * hop + 0.069 * land
    p.bodyTwist = 8.5 * lean
    p.haunchTwist = 6.8 * waggle
    p.attach()
    for s, _ in SIDES:
        delay = 0.016 if s != lead else 0
        # Start extending only once the weights have come off the paws.
        reach = beat(t, 0.084 + delay, 0.181 + delay, 0.713 + delay, 0.831 + delay)
        feint = beat(t, 0.274, 0.352, 0.386, 0.458) if s == lead else pulse(t, 0.459, 0.506, 0.563)
        air = pulse(t, 0.05 + delay, 0.123 + delay, 0.204 + delay) + pulse(
            t, 0.681 + delay, 0.778 + delay, 0.875 + delay
        )
        tip = p.paws[s, 0] + V(
            (
                s * (0.119 * reach + 0.059 * air + 0.056 * feint),
                -0.667 * reach - 0.072 * feint,
                (0.332 * air + 0.188 * feint) * spring,
            )
        )
        toe = V((-38 * air - 23 * feint, -9 * s * air, 9 * s * reach))
        p.shoulders[s].y -= 0.105 * reach
        amount = beat(t, 0, 0.046, 0.931, 1)
        wrist(p, s, tip, toe, amount)
        back_foot(p, s, p.paws[s, 1], p.toes[s, 1], amount)
        lag = pulse(t, 0.103, 0.153 + delay, 0.24) + pulse(t, 0.786, 0.847 + delay, 0.923)
        p.ears[s] += V((19 * hop - 17 * lag, s * (8 * down + 12 * lag), 15 * s * feint))
    return p


def dig(t):
    """Plant the back paws. Scoop in alternating arcs, pause to sniff, then one last scrape."""
    p = seated()
    start = beat(t, 0.008, 0.161, 0.836, 0.991)
    p.blend(stand(), start)
    work = beat(t, 0.146, 0.201, 0.562, 0.628) + beat(t, 0.69, 0.734, 0.808, 0.855)
    sniff = pulse(t, 0.558, 0.655, 0.751)
    w = t * tau * 8
    p.chest += V((-0.089 * sin(w) * work, -0.071 * start, -0.223 * start + 0.069 * work * cos(2 * w)))
    p.hip.z += 0.105 * start
    p.hip.x += 0.042 * sin(7 * tau * t + 0.4) * start
    p.head += V(
        (
            -0.079 * sin(w) * work,
            -0.186 * start,
            -0.339 * start + 0.058 * work * cos(2 * w - 0.59) - 0.241 * sniff,
        )
    )
    p.face += V((17 * start + 14 * sniff, 6 * sin(w) * work, 9 * work * sin(w - 0.24)))
    p.lids(0.54 * sniff)
    p.back.z += 0.08 * start
    p.jaw = 0.42 * work
    p.attach()
    for s, _ in SIDES:
        p.ears[s] += V((9 * cos(2 * w - 0.74), s * 11 * sin(w), 0)) * work
    return p


def shake_coat(t):
    p = seated()
    urge = beat(t, 0.042, 0.20, 0.716, 0.934)
    start = pulse(t, 0.008, 0.108, 0.211)
    w = tau * (4.5 * t + 0.55 * t * t)
    flick = sin(w) * urge
    p.head += V((0.117 * flick, 0.094 * start, -0.133 * start + 0.039 * urge * cos(2 * w)))
    p.face += V((11 * start, 19 * sin(w + 0.56) * urge, 32 * flick))
    p.bodyTwist = 12 * sin(w - 0.84) * urge
    p.chest.x += 0.096 * urge * sin(w - 1.17)
    p.hip.x += 0.046 * urge * sin(w - 1.91)
    p.lids(beat(t, 0.082, 0.159, 0.769, 0.918))
    p.attach()
    for s, _ in SIDES:
        p.ears[s] += V((18 * cos(w) * s, 26 * cos(w - 0.33), 24 * sin(w - 0.6))) * urge
    return p


def bed(p, amount):
    """An outstretched pair of front paws with the chin nestled between them."""
    if not amount:
        return p
    p.head += V((0.065, -0.148, -0.033)) * amount
    p.chest.y -= 0.062 * amount
    p.face += V((-6, 9, -23)) * amount
    p.turn.z += 9 * amount
    p.attach()
    for s, _ in SIDES:
        paw = V((s * 0.284 - 0.069, -1.094 + 0.052 * s, 0.174))
        p.plant(
            s,
            True,
            mix(p.paws[s, 0], paw, amount),
            mix(p.toes[s, 0], V((0, 0, 6 * s)), amount),
            mix(p.elbows[s], V((s * 0.32 - 0.045, -0.501, 0.255)), amount),
        )
    return p


def head_tilt(t):
    p = stand()
    wonder = beat(t, 0.02, 0.19, 0.802, 0.988)
    side = beat(t, 0.044, 0.23, 0.414, 0.594) - 0.75 * beat(t, 0.438, 0.60, 0.755, 0.929)
    prick = pulse(t, 0.088, 0.194, 0.33) + pulse(t, 0.462, 0.585, 0.72)
    p.head += V((0.121 * side, -0.094 * wonder, 0.079 * prick))
    p.face += V((-12 * wonder, 27 * side, 8 * side))
    p.gaze.z = 0.98 * wonder
    p.lids(pulse(t, 0.386, 0.439, 0.501))
    p.chest.z += 0.054 * prick
    p.attach()
    for s, _ in SIDES:
        p.ears[s] += V((-16 * prick + 13 * s * side, -8 * prick * s + 11 * side, 6 * prick))
        tip = p.paws[s, 0]
        lift = 0.303 * max(0, side * s)
        p.plant(s, True, tip + V((0, 0.23 * lift, lift)), (96 * lift, 0, 0))
    return p


GAITS = ("walk", "trot", "tiptoe", "run", "canter")


def gait(p, dog, key, t):
    """An outward paddle of the forefeet and the heel tucked up behind.

    Do nothing to a planted foot. The rig's usual stance length, contact
    phase and step distance still match the moving pointer.
    """
    w = t * tau
    run = key in ("run", "canter")
    spring = dog.spring * (0.53 if key == "tiptoe" else 1)
    k = cos(w - tau * 0.382) if run else -cos(2 * w - 0.8)
    bob = k * spring
    chest = V((0.016 * sin(w), -0.027 * (k + 1), 0.063 * bob + 0.019))
    offset(p, chest, V((-0.026 * sin(w + 0.36), 0, -0.042 * bob + 0.01)))
    p.head += V((0.027 * sin(w), -0.065 + 0.027 * k, 0.062 * bob + 0.045))
    p.face += V((-4.3 - 2.7 * bob, 2.6 * sin(w - 0.3), 1.2 * cos(w)))
    p.back.z += 0.036 * k
    p.jaw = (0.64 if run else 0.36) + 0.105 * sin(2 * w - 1.2)
    if key == "tiptoe":
        p.jaw = 0
        p.head.z -= 0.057 + 0.037 * cos(2 * w)
        p.face.x += 7.8 + 3.2 * sin(2 * w)
    for s, _ in SIDES:
        # Soft ears lag each upward stroke, then fly back and float out
        # when the chest drops. Pointed ears flick in towards the sound.
        lift = sin((w - 2.2 if run else 2 * w - 1.04) + 0.31 * s)
        if dog.floppy:
            flap = (14.5 if run else 7.1) * lift
            p.ears[s] += V((flap + (14 if run else 8), s * (-11.0 - flap), s * (5.3 - 0.35 * flap)))
        else:
            flick = (6.8 if run else 4.4) * lift
            p.ears[s] += V((flick, 0.59 * s * flick, 0.45 * flick))
    return p


def watch(p, dog, key, t):
    w = tau * t
    if key == "idle":
        # A sharp scent and a second, smaller sample. The nose leads.
        tip = beat(t, 0.16, 0.245, 0.383, 0.503)
        nose = pulse(t, 0.624, 0.678, 0.727) + 0.73 * pulse(t, 0.703, 0.74, 0.794)
        p.head += V((0.065 * tip, -0.074 * nose, 0.04 * tip - 0.113 * nose))
        p.face += V((9 * nose - 4 * tip, (16 if dog is CORGI else 12) * tip, 5 * tip))
        p.chest.z -= 0.045 * nose
        p.gaze.y -= 0.47 * nose
        p.attach()
    elif key in ("sit", "loading"):
        lean = beat(t, 0.21, 0.315, 0.44, 0.561)
        p.head += V((-0.068 * lean, -0.077 * lean, 0.056 * lean))
        p.face.y -= 14 * lean
        if key == "loading":
            # The impatient little paw comes up twice, with the second
            # attempt cut short when the ears catch a sound.
            ask = pulse(t, 0.143, 0.241, 0.359) + 0.63 * pulse(t, 0.638, 0.709, 0.794)
            p.paws[1, 0] += V((0.149, -0.211, 0.393)) * ask
            p.toes[1, 0].x -= 47 * ask
            p.elbows[1] += V((0.091, 0, 0.111)) * ask
            p.face.y += 7 * ask
            offset(p, V((-0.093, 0, 0.03)) * ask, V((-0.043, 0, 0)) * ask)
    else:
        down = key == "lower"
        settle = pulse(t, 0.679, 0.826, 1) if down else pulse(t, 0.054, 0.292, 0.546)
        turn = beat(t, 0.037, 0.374, 0.603, 0.958)
        p.face += V((4 * settle, (8 if down else -9) * turn, 5 * turn))
        p.head.x += 0.053 * turn
        p.head.z -= 0.068 * settle
        p.lids((0.91 if down else 0.37) * settle)
        for s, _ in SIDES:
            ear = pulse(t, 0.682, 0.868, 1) if down else pulse(t, 0.169, 0.412, 0.734)
            p.ears[s] += V((11 * settle, -s * 15 * ear, 0))
        return
    for s, _ in SIDES:
        twitch = pulse(t, 0.148, 0.210, 0.346) if s > 0 else pulse(t, 0.658, 0.737, 0.853)
        p.ears[s] += V(
            (2.2 * (sin(3 * w + 0.38 * s) - cos(w) * sin(0.38 * s)), -s * 12 * twitch, 5 * s * twitch)
        )
    # Part the jaw to pant in little groups. Close it fully before sniffing.
    if key != "loading":
        breath = 0.5 + 0.5 * cos(2 * w - 0.8)
        p.jaw = (0.595 + 0.157 * sin(7 * w)) * min(1, breath * 1.52) ** 2 * beat(t, 0, 0.06, 0.91, 1)
        if key == "idle":
            p.jaw *= 1 - beat(t, 0.512, 0.61, 0.793, 0.851)


def nap(p, dog, key, t):
    """Wake, lie and turn all meet the same chin-on-paws pose."""
    w = tau * t
    amount = 1.0
    if key == "lie":
        amount = ease(0.56, 0.995, t)
    elif key in ("wake", "quick"):
        amount = 1 - ease(0.016, 0.234, t)
    elif key in ("resettle", "belly"):
        amount = 1 - beat(t, 0.001, 0.142, 0.817, 0.999)
    if key in ("dream", "resettle"):
        # Pattering paws and an unfinished breath in the shared source
        # would otherwise leave the return a fraction out of position.
        turn = p.turn.copy()
        p.blend(sleeping(), 1 - beat(t, 0, 0.083, 0.867, 1))
        p.turn = turn
    bed(p, amount)
    if key == "sleep":
        # The chin slides down between the paws on the deeper exhale.
        nuzzle = pulse(t, 0.307, 0.491, 0.661)
        p.head += V((-0.036, -0.052, -0.021)) * nuzzle
        p.face += V((3.2, -4.3, -3.1)) * nuzzle
        twitch = 0.19 + 0.017 * (dog.wags - 4)
        p.ears[1] += V((8, -9, 5)) * pulse(t, twitch, twitch + 0.038, twitch + 0.126)
        p.paws[1, 0].y -= 0.060 * dog.spring * nuzzle
    elif key == "lie":
        # Two low sniffs, a shuffle forward and then the weight arrives.
        nose = pulse(t, 0.354, 0.414, 0.511) + 0.82 * pulse(t, 0.457, 0.541, 0.635)
        p.head.y -= 0.078 * nose
        p.face.x += 5.4 * nose
        p.gaze.x -= 0.51 * nose
        for s, _ in SIDES:
            pull = pulse(t, 0.262, 0.443 + s * 0.064, 0.645)
            p.paws[s, 0].y -= 0.092 * pull
            p.ears[s].x += 12 * pulse(t, 0.41, 0.535, 0.679)
    elif key == "wake":
        shake = beat(t, 0.724, 0.777, 0.894, 0.978)
        r = tau * 11 * t
        p.face += V((0, 16 * sin(r), 22 * cos(r))) * shake
        for s, _ in SIDES:
            p.ears[s] += V((19 * s * cos(r - 0.34), 23 * sin(r - 0.61), 12 * cos(r))) * shake
        wriggle = beat(t, 0.538, 0.705, 0.902, 1)
        offset(p, V((0, 0, 0)), V((0.062 * sin(w * 5 + 0.4) * wriggle, 0, 0)))
    elif key == "quick":
        up = pulse(t, 0.067, 0.267, 0.557)
        p.head += V((-0.085, -0.073, 0.069)) * up
        p.face += V((0, -15, -8)) * up
        p.jaw = 0.64 * beat(t, 0.363, 0.541, 0.793, 0.967)
        for s, _ in SIDES:
            p.ears[s] += V((16, -10 * s, 0)) * up
    elif key == "dream":
        # Two bursts of dream-running, interrupted by an almost-bark.
        chase = beat(t, 0.12, 0.23, 0.357, 0.477) + beat(t, 0.459, 0.537, 0.697, 0.844)
        for s, _ in SIDES:
            step = max(0, s * sin(w * (8 + 0.42 * dog.wags))) * chase
            p.paws[s, 0] += V((s * 0.052, 0.161, 0.151)) * step
            p.elbows[s] += V((s * 0.069, 0.047, 0.056)) * step
            p.toes[s, 0].x -= 24 * step
        almost = pulse(t, 0.36, 0.423, 0.512)
        p.jaw = max(p.jaw, 0.59 * almost)
        p.head.z += 0.084 * almost
        p.face.x -= 8 * almost
    elif key == "resettle":
        find = beat(t, 0.09, 0.231, 0.574, 0.763)
        nose = (0.5 + 0.5 * cos(5 * w)) * find
        p.head += V((-0.093 * find, -0.061 * find, -0.093 * nose))
        p.face += V((11 * nose, -8 * find, -14 * find))
        p.lids(1 - 0.78 * find)
        p.squeeze += 0.036 * pulse(t, 0.779, 0.864, 0.948)
    elif key == "belly":
        # The paws paddle after whatever went by, each pair a little late.
        chase = beat(t, 0.364, 0.409, 0.487, 0.542) + 0.72 * beat(t, 0.616, 0.658, 0.701, 0.776)
        p.jaw = max(p.jaw, 0.55 * chase)
        p.face.y += 8.5 * sin(w * 2) * chase
        for s, _ in SIDES:
            arc = w * 21 + (0 if s > 0 else pi)
            p.paws[s, 0] += V((s * 0.039, 0.125 * cos(arc), 0.144 * sin(arc))) * chase
            p.paws[s, 1] += V((s * 0.056, 0.147 * cos(arc + 2.16), 0.117 * sin(arc + 2.16))) * chase
            p.toes[s, 0].x += 23 * cos(arc + 0.53) * chase
            p.ears[s].y -= 12 * s * chase


def comforts(p, dog, key, t):
    w = tau * t
    if key == "stretch":
        much = beat(t, 0.261, 0.40, 0.684, 0.792)
        p.face.x -= 11 * much
        p.head.z += 0.074 * much
        shift = 0.108 * sin(5 * w) * much
        offset(p, V((-0.061 * shift, 0, 0)), V((shift, 0, 0)))
        for s, _ in SIDES:
            toes = pulse(t, 0.379, 0.499 + 0.058 * s, 0.674)
            p.paws[s, 0].x += 0.071 * s * toes
            p.toes[s, 0].z += 11 * s * toes
            p.ears[s].y += s * 9 * toes
    elif key == "yawn":
        # One sleepy paw, a stretch through the shoulder and a nose lick.
        reach = beat(t, 0.078, 0.294, 0.61, 0.837)
        paw = pulse(t, 0.091, 0.199, 0.307) + 0.62 * pulse(t, 0.61, 0.708, 0.822)
        p.paws[1, 0] += V((0.156 * reach, -0.449 * reach, 0.222 * paw))
        p.elbows[1] += V((0.089 * reach, -0.181 * reach, 0.133 * paw))
        p.toes[1, 0].x -= 33 * paw
        p.head.x -= 0.069 * reach
        p.face.y -= 11 * reach
        lick = pulse(t, 0.757, 0.836, 0.909)
        p.jaw = max(p.jaw, 0.73 * lick)
        p.head.z -= 0.076 * lick
    elif key == "tail":
        # Fold the knees and toes into the sitting pose at both ends.
        turn = p.turn.copy()
        p.blend(seated(), 1 - beat(t, 0, 0.091, 0.83, 1))
        p.turn = turn
        chase = beat(t, 0.167, 0.243, 0.593, 0.691)
        pant = beat(t, 0.668, 0.739, 0.913, 0.984)
        p.jaw = 0.68 * chase + (0.67 + 0.14 * sin(14 * w)) * pant
        p.face.x -= 8 * pant
        p.head.z += 0.083 * pant
        p.ears[1].y += 19 * pulse(t, 0.071, 0.123, 0.204)
        # The inner feet stay down on the fast corner. Lean the upper
        # body rather than driving the outside paw through the floor.
        p.bodyTwist += p.turn.y
        p.face.y += p.turn.y
        p.turn.y = 0
        p.attach()
        if dog is CORGI:
            p.face.z += 14 * chase
            p.head.x += 0.058 * chase


def desktop(p, dog, key, t):
    w = t * tau
    if key == "type":
        # The two taps hit exactly where the shared keyboard expects.
        # Left-up and right-up are blended independently while typing.
        for s, _ in SIDES:
            tap = pulse(t, 0, 0.25, 0.5) if s == 1 else pulse(t, 0.5, 0.75, 1)
            p.paws[s, 0] += V((0.098 * s, -0.047, 0.093 * dog.spring)) * tap
            p.elbows[s] += V((0.061 * s, 0, 0.062)) * tap
            p.toes[s, 0].x -= 24 * tap
            p.ears[s] += V((11, -12 * s, 7 * s)) * tap
            p.head += V((-0.036 * s, -0.048, 0.043)) * tap
            p.gaze.x += 0.62 * s * tap
            p.face.z += 9 * s * tap
            p.jaw += 0.33 * tap
    elif key == "groove":
        # Ears clap on the offbeat, one paw comes up on each downbeat.
        p.head += V((0.081 * sin(w - 0.55), 0, 0.068 * sin(2 * w - 0.87)))
        p.face.y += 8 * sin(w)
        p.jaw = 0.5 + 0.21 * sin(2 * w - 0.87)
        for s, _ in SIDES:
            lift = max(0, -s * sin(w)) ** 1.5
            p.ears[s] += V((10, -14 * s, 0)) * sin(2 * w - 1.53)
            p.paws[s, 0] += V((0.117 * s, -0.119, 0.209)) * lift
            p.toes[s, 0].x -= 29 * lift
            p.elbows[s].z += 0.087 * lift
    elif key in ("grip", "carry", "yarn"):
        # A firm tug and a side-to-side pull without moving the contact.
        pull = sin(w - 0.2)
        tug = (0.5 - 0.5 * cos(2 * w)) ** 1.32
        p.head += V((0.078 * pull, 0.075 * tug, 0.077 * tug))
        p.face += V((-6 * tug, 8 * pull, 4 * pull))
        p.jaw = 0.49 + 0.142 * tug
        offset(p, V((0.035 * pull, 0.044 * tug, 0.035 * tug)), V((-0.07 * pull, 0, 0)))
        for s, _ in SIDES:
            p.ears[s] += V((-8 * tug, s * 11 * sin(2 * w - 0.78), s * 8 * pull))
    elif key == "stalk":
        # The ears are still while the nose tracks a scent along the ground.
        sniff = 0.5 - 0.5 * cos(2 * w)
        p.head += V((0.108 * sin(w), -0.088, -0.108 * sniff))
        p.face += V((10.5 * sniff, 5 * sin(2 * w), 11 * sin(w)))
        p.gaze += V((0.72 * sin(w + 0.29), -0.68 * sniff, 0))
        p.ears[1].y -= 14 * sniff
        for s, _ in SIDES:
            p.elbows[s].x += s * 0.071 * sniff
    elif key == "wobble":
        shake = sin(w * 4) * beat(t, 0.01, 0.19, 0.651, 0.94)
        p.face += V((2, 9, 13)) * shake
        p.jaw = 0.59 * beat(t, 0.137, 0.292, 0.438, 0.742)
        for s, _ in SIDES:
            p.ears[s].y -= 15 * shake


def bounce(p, dog, key, t):
    """Keep the game's takeoff and landing times and give each jump its own pose."""
    if key == "pounce":
        fly = beat(t, 0.130, 0.30, 0.44, 0.62)
        land = pulse(t, 0.523, 0.657, 0.828)
        p.head.y -= 0.088 * (1 - ease(0, 0.214, t))
        p.face.y += 8 * fly
        p.chest.z += 0.048 * pulse(t, 0, 0.115, 0.229)
        p.jaw = 0.78 * beat(t, 0.129, 0.27, 0.467, 0.605)
        p.lids(0.76 * pulse(t, 0.567, 0.633, 0.725))
        for s, _ in SIDES:
            p.paws[s, 0] += V((0.098 * s, -0.074 * s, 0.082)) * fly
            p.paws[s, 1] += V((0.079 * s, 0.093, 0.092)) * fly
            p.ears[s] += V((13 * fly - 14 * land, 11 * s * land, 0))
    elif key == "perk":
        fly = beat(t, 0.15, 0.29, 0.3, 0.44)
        land = pulse(t, 0.406, 0.485, 0.608)
        p.offset.z -= 0.074 * fly
        p.head.z -= 0.064 * fly
        p.face.y += 12 * fly
        p.jaw = max(p.jaw, 0.81 * fly)
        p.bodyTwist -= 11 * fly
        p.attach()
        for s, _ in SIDES:
            p.paws[s, 0] += V((0.219 * s, -0.083, (0.233 + 0.119 * s) * dog.spring)) * fly
            p.toes[s, 0].x -= 24 * fly
            p.elbows[s] += V((0.142 * s, 0, 0.122)) * fly
            p.ears[s] += V((-26 * fly + 19 * land, s * 17 * fly, 6 * s * land))
    elif key == "leap":
        fly = beat(t, 0.13, 0.34, 0.46, 0.68)
        land = pulse(t, 0.64, 0.74, 0.90)
        p.jaw = 0.79 * beat(t, 0.156, 0.26, 0.409, 0.526)
        p.face.z -= 7 * fly
        p.head.z -= 0.064 * fly
        p.offset.z -= 0.065 * fly
        p.lids(0.84 * land)
        for s, _ in SIDES:
            p.ears[s] += V((-12 * fly + 19 * land, s * 14 * fly, 0))
            p.paws[s, 1] += V((0.081 * s, 0.144, 0.109 + s * 0.081)) * fly
            p.hocks[s] += V((0, 0.084, 0.041)) * fly


def treats(p, dog, key, t):
    w = tau * t
    if key == "eat":
        # A long muzzle needs room over the bowl. A lap and a crunch.
        lap = (0.5 + 0.5 * sin(2 * w - 0.72)) ** 1.8
        p.head += V((0.047 * sin(w), -0.054 * lap, 0.108 - 0.061 * lap))
        p.jaw = max(p.jaw, 0.823 * lap)
        p.face.x += 4 * lap
        p.ears[1].z -= 14 * sin(2 * w)
        p.ears[-1].z += 11 * sin(2 * w - 0.62)
        p.lids(0.20 + 0.58 * pulse(t, 0.587, 0.692, 0.778))
    elif key == "yum":
        lick = pulse(t, 0.118, 0.202, 0.30) + pulse(t, 0.32, 0.405, 0.48)
        swallow = pulse(t, 0.547, 0.655, 0.787)
        p.jaw = max(p.jaw, 0.82 * lick)
        p.face += V((-10 * lick + 12 * swallow, 7 * swallow, -6 * lick))
        p.head += V((0, 0.071, 0.076)) * (lick - swallow)
        p.chest.z += 0.067 * swallow
        for s, _ in SIDES:
            p.ears[s].y += s * 15 * swallow
    elif key == "peek":
        # Nose above the lip. One paw lifts, the other stays hooked on.
        up = beat(t, 0.224, 0.316, 0.722, 0.793)
        nose = pulse(t, 0.296, 0.338, 0.39) + 0.72 * pulse(t, 0.37, 0.411, 0.441)
        p.head.z += 0.084 * nose
        p.face.x -= 11 * nose
        p.face.y += 13 * sin(2 * w - 1.46) * up
        p.jaw = 0.60 * beat(t, 0.536, 0.603, 0.737, 0.849)
        lift = pulse(t, 0.577, 0.661, 0.773)
        p.paws[-1, 0] += V((-0.168, -0.083, 0.208)) * (lift * dog.spring)
        if dog in (GOLDEN, HUSKY):
            # A thick brush fits inside the box with the tip just off the floor.
            p.tail = [v + V((0, 0, 0.046 * (i / NTAIL))) for i, v in enumerate(p.tail)]
        p.toes[-1, 0].x -= 42 * lift
        for s, _ in SIDES:
            p.ears[s].y -= s * 16 * nose


# A tuck travels around the hip instead of going through it. This also
# avoids flattening the plume as two opposed tail tangents cross.
TUCKED = bezier_path(
    [
        (0, 0, 0),
        (0.12, 0.028, -0.223),
        (0.22, -0.188, -0.408),
        (0.213, -0.509, -0.435),
        (0.164, -0.783, -0.37),
        (0.135, -1.017, -0.223),
    ]
)


def tuck(dog, amount):
    high = wag(dog)
    side = resting(dog)
    out = 1.44 * amount * (1 - amount)
    return blend_tail(blend_tail(high, TUCKED, amount), side, out)


# Keep the brush clear of the rolling shoulders. The short tail stops
# earlier on the same curve, at the end of its own coat.
TRAILING = bezier_path(
    [
        (0, 0, 0),
        (0.061, 0.236, 0.038),
        (0.164, 0.529, 0.083),
        (0.256, 0.817, 0.14),
        (0.185, 1.128, 0.159),
        (0.083, 1.338, 0.072),
        (-0.149, 1.388, -0.012),
    ]
)


def roll(p, dog, key, t):
    phase = t
    amount = 1
    if key == "curl":
        phase = CURL_END * t**1.35
        amount = ease(0, 0.94, t)
    elif key == "uncurl":
        phase = OPEN_AT + (1 - OPEN_AT) * ease(0, 0.52, t)
        amount = 1 - ease(0.03, 0.795, t)
    tail = [
        v + V((0.173 * sin(tau * phase - u), -0.029, 0.079 * cos(tau * phase - u))) * u**2
        for i, v in enumerate(TRAILING)
        for u in (i / NTAIL,)
    ]
    if dog is HUSKY:
        # Fold the whole curl over. Straightening individual links would
        # drive the tip back into the base on the way down.
        fold = rot(-53 * amount, -9 * amount * sin(tau * phase), 0)
        p.tail = [fold @ v for v in wag(dog)]
    else:
        p.tail = blend_tail(wag(dog), tail, amount)


# The effects clock in Companion.cpp is shared. Keep all six windups,
# impacts and recoveries on their existing frames.
FALLS = ("spin", "trip", "coin", "timber", "copter", "teeter")
GESTURES = ("puff", "tiny", "duck", "huddle", "rear", "star", "boop", "wonder")


def whirl(p, dog, key, seconds):
    """The ears trail the turn. Long ears have time to fly out."""
    end = {"spin": 1.32, "trip": 1.10, "teeter": 1.10, "coin": 1.24, "copter": 1.42, "timber": 1.12}[key]
    run = beat(seconds, 0.157, 0.312, end - 0.22, end)
    wind = pulse(seconds, 0, 0.145, 0.315)
    if key == "copter":
        run *= 1 - ease(0.574, 0.817, seconds)
    if not (run or wind):
        return
    p.head.x -= 0.073 * wind
    p.face.y += 9 * wind
    p.gaze.x -= 0.76 * wind
    p.jaw = max(p.jaw, 0.46 * run)
    for s, _ in SIDES:
        if dog.floppy:
            p.ears[s] += V(((7 - s * 28) * run, -s * 47 * run, -20 * run))
        else:
            p.ears[s] += V((10 * s * run - 18 * wind, 12 * s * wind, -13 * run))


def rotor(p, dog, seconds):
    """Raise the brush first, then unfurl it. The pom makes a short, fast fan."""
    mast = beat(seconds, 0.129, 0.301, 1.745, 2.034)
    if not mast:
        return
    spin = beat(seconds, 0.348, 0.721, 1.42, 1.731)
    angle = radians(-1380 * (seconds - 0.3) * (1 - 0.184 * ease(1.3, 1.793, seconds)) + p.turn.z)
    short = dog is CORGI
    path = [V((0, 0, 0))]
    for j in range(NTAIL):
        fan = ease(0.57 if short else 2.5, 2.94 if short else 6.38, j) * spin
        angle_ = angle - 0.124 * j
        lean = fan * 1.51
        length = 0.269 if short and j < 4 else 0.139 if j < 10 else 0.082
        x, y = sin(angle_) * sin(lean), cos(angle_) * sin(lean)
        path.append(path[-1] + V((x, y, cos(lean))) * length)
    p.tail = blend_tail(p.tail, path, mast)
    # Both ears float in the wash. They stream up when the rotor stalls.
    rise = beat(seconds, 0.61, 0.825, 1.881, 2.036)
    p.head.z -= 0.082 * rise
    p.jaw = max(p.jaw, 0.65 * spin)
    for s, _ in SIDES:
        p.ears[s] += V((rise * (18 if dog.floppy else -22), s * rise * (-22 if dog.floppy else 19), 0))
        p.toes[s, 0].x += 23 * sin(21 * seconds + s) * spin


def tumble(p, dog, key, t):
    sec = CLIPS[key].duration * t
    whirl_clock(p, key, sec)
    whirl(p, dog, key, sec)
    # At the windup and recovery retain the breed silhouette.
    bookends = 1 - beat(t, 0, 0.081, 0.846, 1)
    if bookends:
        happy = pulse(t, 0.864, 0.932, 1)
        p.tail = blend_tail(p.tail, wag(dog, 8 * tau * t, 0.76 * happy), bookends)
    if key == "trip":
        # Open the stance as the whirl starts and tuck it back on recovery.
        for s, _ in SIDES:
            p.paws[s, 1].x -= s * 0.05 * (1 - beat(t, 0, 0.081, 0.846, 1))
        # For an instant the rear feet keep running after the nose has stopped.
        scramble = beat(sec, 1.743, 1.90, 2.225, 2.38)
        p.jaw = max(p.jaw, 0.61 * scramble)
        for s, _ in SIDES:
            lift = max(0, s * sin((sec - 1.741) * tau * 4.18)) * scramble
            p.paws[s, 1] += V((0.071 * s, 0.144, 0.201)) * lift
            p.hocks[s] += V((0.023 * s, 0.102, 0.116)) * lift
            p.toes[s, 1].x += 31 * lift
            p.ears[s] += V((13, 8 * s, 0)) * pulse(sec, 1.691, 1.793, 1.926)
    elif key == "teeter":
        # The upright paw tries once, twice, then the other one saves him.
        row = beat(sec, 2.376, 2.56, 2.791, 2.921)
        phase = tau * 5.35 * (sec - 2.409)
        p.paws[1, 0] += V((0.115, -0.124, 0.181 * cos(phase))) * row
        p.toes[1, 0].x -= (24 + 19 * sin(phase)) * row
        p.ears[-1].z -= 18 * row * cos(phase - 0.51)
        p.face.y -= 7 * pulse(sec, 2.922, 3.003, 3.212)
    elif key == "copter":
        rotor(p, dog, sec)
        # Last valiant kick before the landing.
        paddle = pulse(sec, 1.735, 1.835, 1.94)
        p.paws[1, 0] += V((0.176, -0.237, 0.127)) * paddle
        p.toes[1, 0].x -= 24 * paddle
        p.ears[1].y -= 18 * pulse(sec, 2.416, 2.536, 2.696)
    elif key in ("coin", "timber"):
        if dog.floppy:
            # The low ear folds into the cheek and springs out again.
            p.ears[-1] += V((2, -19, 7)) * ease(30, 78, -p.turn.y)
        if key == "coin":
            wobble = beat(sec, 1.230, 1.44, 2.01, 2.235)
            p.jaw = max(p.jaw, 0.51 * wobble)
            twist = sin(tau * (sec - 1.38) * 4.75) * wobble
            p.ears[1].z += 26 * twist
            p.toes[1, 1].x -= 23 * twist
        else:
            proud = beat(sec, 1.145, 1.281, 1.487, 1.745)
            p.jaw = max(p.jaw, 0.71 * proud)
            p.face.y -= 10 * proud
            flick = pulse(sec, 2.498, 2.591, 2.765)
            p.ears[1] += V((-17, 19, 9)) * flick
            p.paws[1, 0] += V((0.051, -0.119, 0.089)) * flick
            p.toes[1, 0].x -= 27 * flick


def gesture(p, dog, key, t):
    """During the first 0.8 s a gesture may reverse, pause or let go."""
    sec = CLIPS[key].duration * t
    hold = clamp(sec / 0.8)
    if key == "puff":
        inflate = hold * (1 - ease(0.873, 1.067, sec))
        deflate = beat(sec, 0.879, 1.048, 1.305, 1.664)
        p.head.x += 0.091 * inflate
        p.face.y -= 10 * inflate
        p.gaze.x -= 0.73 * inflate
        p.jaw = max(p.jaw, 0.75 * pulse(sec, 0.868, 1.047, 1.393))
        big = blend_tail(wag(dog), p.tail, 0.72 * inflate)
        p.tail = blend_tail(big, resting(dog, 4 * tau * t, deflate), 0.86 * deflate)
        for s, _ in SIDES:
            p.ears[s] += V((16 * deflate, -14 * s * deflate, 10 * s * inflate))
    elif key in ("tiny", "huddle"):
        tiny = key == "tiny"
        small = hold * (1 - ease(0.818, 1.086, sec))
        fly = beat(sec, 0.872, 1, 1.062, 1.19 if tiny else 1.24)
        p.face.y += 12 * small - 9 * fly
        p.head.x -= 0.089 * small
        p.jaw = max(p.jaw, 0.77 * fly)
        p.tail = blend_tail(wag(dog), resting(dog, tucked=0.87), small) if tiny else tuck(dog, small)
        for s, _ in SIDES:
            p.paws[s, 0] += V((0.091 * s, -0.108, 0.136 + 0.053 * s)) * fly
            p.toes[s, 0].x -= 28 * fly
            p.ears[s] += V((13 if dog.floppy else -17, -9 * s, 0)) * fly
            if dog.floppy and not tiny:
                p.ears[s] += V((103, -20 * s, 4 * s)) * small
    elif key == "rear":
        beg = hold * (1 - ease(0.871, 1.121, sec))
        tip = sin(sec * tau * 2) * beg
        p.head.x += 0.089 * tip
        p.face.y += 13 * tip
        p.jaw = max(p.jaw, 0.7 * beg)
        p.tail = wag(dog, 4 * t * tau, 0.91 * beg)
        for s, _ in SIDES:
            p.paws[s, 0].z += 0.137 * s * tip
            p.toes[s, 0].x -= 40 * beg
            p.ears[s].y += 16 * s * tip
    elif key == "duck":
        down = ease(0, 0.72, hold) * (1 - ease(1.738, 2.124, sec))
        peek = beat(sec, 1.038, 1.173, 1.554, 1.835)
        p.head.x += 0.072 * peek
        p.face += V((-4, 12, 5)) * peek
        p.tail = blend_tail(wag(dog), resting(dog, tucked=0.74), down)
        # Hide behind both palms, then peek between them one eye at a time.
        cover = ease(0.4, 1, hold) * (1 - ease(1.56, 1.815, sec))
        p.head.z += 0.126 * cover
        p.face.x -= 10 * cover
        for s, _ in SIDES:
            gap = peek if s > 0 else beat(sec, 1.331, 1.502, 1.591, 1.824)
            low = mix(V((s * 0.307, -0.502, 0.169)), V((s * 0.366, -0.819, 0.169)), down)
            palm = p.head + V((s * (0.283 + 0.247 * gap), -0.711 + 0.094 * gap, -0.098 - 0.176 * gap))
            paw = mix(low, palm, cover) + V((s * 0.207, -0.108, 0.063)) * sin(pi * cover)
            elbow = mix(V((s * 0.300, -0.342, 0.556)), V((s * 0.415, -0.365, 0.251)), down)
            bend = mix(elbow, V((s * 0.639, -1.077, 0.321)), cover)
            p.plant(s, True, paw, V((-88 + 24 * gap, -11 * s, 9 * s)) * cover, bend)
            if dog.floppy:
                p.ears[s] = mix(p.ears[s], V((9, -14 * s, 3 * s)), down)
    elif key == "star":
        burst = hold * (1 - ease(0.885, 1.081, sec))
        p.jaw = max(p.jaw, 0.84 * burst)
        p.face.y += 8 * burst
        p.head.x += 0.089 * burst
        p.tail = wag(dog, tau * t, 0.61 * burst)
        for s, _ in SIDES:
            p.paws[s, 0].z += 0.087 * s * burst
            p.toes[s, 0].x -= 29 * burst
            p.ears[s] += V((17 if dog.floppy else -14, -6 * s, 0)) * burst
    elif key == "boop":
        # Wet nose first, recoil, two short sniffs, and a little lick.
        sniff = pulse(sec, 0.557, 0.656, 0.739) + pulse(sec, 0.709, 0.804, 0.891)
        lick = pulse(sec, 0.892, 1.002, 1.125)
        p.head += V((0, -0.087 * sniff, 0.092 * lick))
        p.face.x -= 11 * lick + 5 * sniff
        p.jaw = max(p.jaw, 0.83 * lick)
        for s, _ in SIDES:
            p.ears[s].y += 11 * s * sniff
    elif key == "wonder":
        tilt = pulse(sec, 0.119, 0.437, 0.71) - 0.9 * pulse(sec, 0.79, 1.181, 1.498)
        p.head.x += 0.087 * tilt
        p.face.y += 11 * tilt
        p.ears[1].y -= 18 * tilt
        p.ears[-1].z -= 11 * tilt
        p.jaw = 0.53 * pulse(sec, 1.141, 1.337, 1.51)


def drop_ears(p, key, t):
    """Long ears hang down from the same pivots as the pricked ears.

    Counter-rotate against the nod of the head. A big twitch outwards at
    the top of a pointed ear would otherwise send a floppy tip into an eye.
    Contact poses (rolling, falling, paws over the face) have their own folds.
    """
    if key in GAITS or key in FALLS or key in ("roll", "curl", "uncurl", "duck", "huddle"):
        return
    influence = 1 - beat(t, 0.051, 0.146, 0.839, 0.957) if key == "belly" else 1.0
    for s, _ in SIDES:
        raw = p.ears[s]
        pitch = p.face.x + 4
        lift = s * raw.y - 2
        sweep = min(2.5, 0.56 * lift - 0.12 * abs(raw.x))
        if key in ("yawn", "puff", "meow", "perk", "leap", "pounce", "left", "right", "both"):
            flare = -0.39 * abs(lift) - 0.14 * abs(raw.x) - 0.17 * abs(pitch)
            sweep = mix(sweep, flare, beat(t, 0, 0.062, 0.933, 1))
        soft = V((clamp(0.47 * raw.x - 0.72 * pitch, -19, 39), s * sweep - 0.21 * p.face.y, 0.71 * raw.z))
        p.ears[s] = mix(raw, soft, influence)


def bruno(p, key, t):
    """A broad, easygoing greeting. Start at the shoulders and let the ears catch up."""
    w = tau * t
    if key == "timber":
        # The lower wrist braces the broad shoulder as he lands on one side.
        brace = beat(t, 0.537, 0.612, 0.746, 0.827)
        p.paws[-1, 0].x -= 0.123 * brace
        p.elbows[-1].x -= 0.056 * brace
    elif key in ("idle", "sit", "loading", "listen"):
        lean = beat(t, 0.045, 0.16, 0.289, 0.452)
        nod = pulse(t, 0.119, 0.238, 0.352)
        up = pulse(t, 0.286, 0.371, 0.475)
        offset(p, V((-0.072 * lean, -0.048 * lean, -0.082 * nod)), V((0.054 * lean, 0, -0.022 * nod)))
        p.head += V((-0.127 * lean, -0.097 * lean, -0.116 * nod + 0.063 * up))
        p.face += V((8 * nod - 4 * up, -13 * lean, -8 * nod))
        p.jaw = max(p.jaw, 0.72 * lean)
        p.lids(max(p.blink[1], 0.91 * pulse(t, 0.178, 0.237, 0.32)))
        p.ears[-1] += V((12, -17, 9)) * pulse(t, 0.283, 0.35, 0.431)
        if key == "sit":
            # Lift a paw for a handshake and offer it again when it goes unnoticed.
            give = beat(t, 0.429, 0.577, 0.722, 0.85) + 0.62 * pulse(t, 0.803, 0.886, 0.978)
            p.paws[-1, 0] += V((-0.232, -0.314, 0.48)) * give
            p.toes[-1, 0].x -= 51 * give
            p.elbows[-1] += V((-0.169, -0.103, 0.217)) * give
            offset(p, V((0.08, 0, 0.046)) * give, V((0.035, 0, 0)) * give)
    elif key in GAITS:
        run = key in ("run", "canter")
        step = w - 2.1 if run else 2 * w - 0.64
        roll = 0.048 * sin(w - 0.38)
        # Lean into each supporting shoulder, leaving the contact exactly alone.
        offset(p, V((roll, -0.025, -0.032 * cos(step))), V((-0.67 * roll, 0, -0.019)))
        p.head += V((0.051 * sin(w - 0.79), 0.02, -0.061 * cos(step - 0.73)))
        p.face.y += 3.9 * sin(w - 0.6)
        for s, _ in SIDES:
            p.elbows[s].x += 0.044 * s
            p.ears[s] += V((9, 7 * s, 5 * s)) * sin(step - 1.63 + s * 0.251)
    elif key == "meow":
        # Two barks, the first propelled by the whole chest.
        take = pulse(t, 0.071, 0.195, 0.392)
        answer = pulse(t, 0.419, 0.529, 0.729)
        offset(p, V((0, -0.066 * take, 0.102 * take)), V((0, 0, -0.056 * take)))
        p.head += V((0, -0.062 * take, 0.091 * take))
        p.face.x -= 8 * take
        p.face.y -= 10 * answer
        for s, _ in SIDES:
            p.ears[s].z += 17 * s * pulse(t, 0.217, 0.323, 0.461)
    elif key in ("purr", "stretch", "knead"):
        bow = beat(t, 0.213, 0.338, 0.656, 0.799)
        wag = sin(w * (6 if key == "purr" else 4)) * bow
        offset(p, V((-0.045 * wag, 0, 0.039 * bow)), V((0.116 * wag, 0, 0)))
        p.face.z += 6 * wag
        for s, _ in SIDES:
            p.elbows[s].x += s * 0.073 * bow
            if key != "purr":
                p.paws[s, 0].x += s * 0.059 * bow
    elif key in ("left", "right", "both"):
        spring = pulse(t, 0.037, 0.185, 0.314)
        settle = pulse(t, 0.385, 0.481, 0.688)
        p.head.z -= 0.061 * settle
        p.squeeze += 0.025 * settle
        for s, _ in SIDES:
            p.ears[s].x += 12 * (spring - settle)
    elif key in ("sleep", "dream"):
        # One last huff into the paws.
        sigh = pulse(t, 0.289, 0.448, 0.653)
        p.head.z += 0.041 * sigh
        p.face.x -= 4 * sigh
        p.jaw = max(p.jaw, 0.32 * sigh)
        p.ears[-1].y -= 12 * pulse(t, 0.641, 0.673, 0.758)
    elif key in ("type", "groove"):
        p.head.x -= 0.062 * sin(w)
        p.ears[-1].y -= 9 * (1 - cos(2 * w))
    elif key in ("grip", "carry"):
        p.head.z += 0.078 * sin(w - 0.35)
        p.face.y -= 12 * cos(w)


def frankie(p, key, t):
    """Nose first, then the ears and the rest of this long, low little hound."""
    w = tau * t
    # The hound's back is lower on the common skeleton. Ease the root
    # into the coat as the hindquarters rise out of a sit.
    raised = ease(0.548, 0.824, p.hip.z)
    p.tailRoot.z -= 0.11 * raised
    if key == "belly":
        # Gather the muzzle over the chest on the way onto his back.
        p.head.y += 0.169 * beat(t, 0.056, 0.127, 0.857, 0.965)
    # A full turn has the same clearance as the beginning of the roll.
    tilt = max(abs((angle + 180) % 360 - 180) for angle in (p.turn.x, p.turn.y))
    upright = 0 if key in ("roll", "curl", "uncurl") else 1 - ease(14, 64, tilt)
    seat = 0.088 * (1 - raised) * upright
    offset(p, V((0, 0, 0.35 * seat)), V((0, 0, seat)))
    p.tailRoot.z -= 0.73 * seat
    # Room for the longer nose and dropped ears over the front toes.
    low = (1 - ease(0.712, 1.09, p.head.z)) * upright
    p.head.z += 0.113 * low
    for s, _ in SIDES:
        p.ears[s] += V((9, -4 * s, 0)) * low
    if key in ("idle", "sit", "listen", "loading"):
        track = beat(t, 0.047, 0.144, 0.312, 0.439)
        sweep = sin(2 * w - 1.26) * track
        sniff = pulse(t, 0.078, 0.153, 0.213) + 0.84 * pulse(t, 0.191, 0.253, 0.346)
        p.head += V((0.154 * sweep, -0.102 * track, -0.121 * sniff))
        p.face += V((12 * sniff, 8 * sweep, 21 * sweep))
        p.gaze.x += 0.63 * sin(2 * w - 0.86) * track
        p.gaze.y -= 0.62 * track
        p.jaw *= 1 - track
        offset(p, V((0.067 * sweep, -0.049 * track, -0.042 * sniff)), V((-0.054 * sweep, 0, 0)))
        for s, _ in SIDES:
            p.ears[s] += V((14 * sniff, -9 * s * track, 17 * sin(2 * w - 2.5) * track))
    elif key in GAITS:
        run = key in ("run", "canter")
        step = w - 2.29 if run else 2 * w - 0.84
        # Ripple through the back while the muzzle travels nearly level.
        p.back.z += 0.064 * sin(step - 0.63)
        p.head.z -= 0.061 * cos(step)
        p.head.y -= 0.028 * sin(step)
        p.face.x += (9 if key == "tiptoe" else 4) + 2 * sin(step)
        for s, _ in SIDES:
            flap = sin(step - 1.24 + 0.41 * s)
            p.ears[s] += V((11 * flap, -s * (9 + 7 * flap), -s * 6 * flap))
    elif key in ("stalk", "eat", "yarn"):
        trail = sin(w - 0.17)
        p.head.x += 0.094 * trail
        p.face.z += 9 * trail
        p.face.x -= 6
        p.head.z += 0.069 * (1 - 0.42 * cos(2 * w))
        for s, _ in SIDES:
            p.ears[s] += V((15, -14 * s, 6 * trail))
    elif key == "meow":
        # A clipped second yap with an extra bounce of the ears.
        yap = pulse(t, 0.397, 0.548, 0.731)
        p.face.z -= 15 * yap
        p.head.x -= 0.122 * yap
        for s, _ in SIDES:
            p.ears[s] += V((14, -16 * s, -6 * s)) * pulse(t, 0.465, 0.609, 0.752)
    elif key in ("purr", "stretch", "knead", "groove"):
        beat_ = beat(t, 0.12, 0.296, 0.682, 0.893)
        ears = sin(w * (2 if key == "groove" else 6) - 0.8) * beat_
        p.back.z += 0.061 * beat_
        p.head.z += 0.062 * beat_
        for s, _ in SIDES:
            p.ears[s] += V((15 * ears, -s * 11 * beat_, 8 * ears))
    elif key in ("sleep", "dream"):
        curl_ = beat(t, 0.208, 0.45, 0.612, 0.919)
        p.head.x -= 0.018 * curl_
        p.face.y -= 1.7 * curl_
        p.ears[1].z += 9 * pulse(t, 0.273, 0.377, 0.479)
    elif key in ("grip", "carry", "type"):
        p.head.z += 0.047 * (1 - cos(2 * w))
        p.ears[1].z += 17 * sin(w)
    elif key in ("pounce", "perk", "leap"):
        flight = beat(t, 0.135, 0.272, 0.471, 0.667)
        for s, _ in SIDES:
            p.ears[s] += V((22, -12 * s, 9 * s)) * flight
        p.back.z -= 0.085 * flight


def play(p, breed, key, phase):
    dog = BREEDS[breed]
    t = phase
    if key in GAITS:
        gait(p, dog, key, t)
    elif key in ("idle", "sit", "loading", "lower", "rise"):
        watch(p, dog, key, t)
    elif key in ("roll", "curl", "uncurl"):
        roll(p, dog, key, t)
    elif key == "meow":
        p = bark(t, dog)
    elif key == "purr":
        p = invitation(t, dog)
    elif key == "knead":
        p = dig(t)
    elif key == "groom":
        p = shake_coat(t)
    elif key == "listen":
        p = head_tilt(t)
    elif key in ("sleep", "wake", "quick", "lie", "dream", "resettle", "belly"):
        nap(p, dog, key, t)
    elif key in ("stretch", "scratch", "tail", "yawn"):
        comforts(p, dog, key, t)
    elif key in ("wobble", "stalk", "type", "groove", "grip", "carry", "yarn"):
        desktop(p, dog, key, t)
    elif key in ("pounce", "perk", "leap"):
        bounce(p, dog, key, t)
    elif key in ("eat", "yum", "peek"):
        treats(p, dog, key, t)
    elif key in FALLS:
        tumble(p, dog, key, t)
    elif key in GESTURES:
        gesture(p, dog, key, t)
    brush(p, dog, key, t)
    if dog.floppy:
        drop_ears(p, key, t)
    if dog is PIT_BULL:
        bruno(p, key, t)
    elif dog is DACHSHUND:
        frankie(p, key, t)
    lead = -1 if dog in (GOLDEN, SPOTTED, PIT_BULL) else 1
    p = finish(p, breed, key, t, dog.spring, lead, canine=True)
    if dog is DACHSHUND:
        # The rest mesh sits .10 higher relative to the shared jaw and
        # eye pivots. Bring the whole assembly back in local head space.
        p.head += rot(*p.face) @ V((0, 0, -0.10))
    if key == "pounce" and t < 0.122:
        poised = play(CLIPS["stalk"].pose(0), breed, "stalk", 0)
        p.blend(poised, 1 - ease(0, 0.122, t))
    return p

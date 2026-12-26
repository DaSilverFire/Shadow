"""The dope sheet. Time is normalized within each Action, authored at 60 Hz.
Loops have a closing key, omitted from the exported sprites. One-shots include
both endpoints. 'ticks' controls real time, 'samples' controls render cadence.
"""

from dataclasses import dataclass
from math import tau, sin, cos, pi, atan2, exp, sqrt
from keyposes import *


@dataclass(frozen=True)
class Clip:
    key: str
    title: str
    ticks: int
    samples: int
    loop: bool
    pose: object
    family: str
    headings: int
    start: str
    end: str

    @property
    def duration(self):
        return self.ticks / 60.0

    def sample(self, i):
        return i / (self.samples if self.loop else self.samples - 1)

    def frame(self, i):
        return 1 + self.ticks * self.sample(i)


CLIPS = {}


def clip(
    key, title, ticks, n, loop=False, family="Play", dirs=8, start="Stand", end="Stand"
):
    def attach(f):
        CLIPS[key] = Clip(key, title, ticks, n, loop, f, family, dirs, start, end)
        return f

    return attach


def beat(t, a, b, c, d):
    return ease(a, b, t) * (1 - ease(c, d, t))


def pulse(t, a, b, c):
    return beat(t, a, b, b, c)


def wind(t, *stops):
    """Smooth, bounded interpolation through pairs (time, value)."""
    for (a, x), (b, y) in zip(stops, stops[1:]):
        if t <= b:
            return mix(x, y, ease(a, b, t))
    return stops[-1][1]


def twitch(p, s, a):
    p.ears[s] += V((a * 9, s * a * 14, s * -a * 11))


def rest_breath(p, w, amount=1.0):
    a = sin(w) * amount
    p.chest.z += 0.021 * a
    p.hip.z += 0.008 * a
    p.head.z += 0.027 * amount * sin(w - 0.35)
    p.face.x -= 1.23 * a
    p.squeeze = -0.006 * a
    p.attach()


@clip("idle", "Idle", 228, 60, True, "Everyday", 32)
def idle(t):
    p = stand()
    u = tau * t
    rest_breath(p, 2 * u)
    look = beat(t, 0.112, 0.231, 0.437, 0.581)
    p.face += V((3.1 * look, 4.3 * sin(u) - 2.2 * look, 11 * look + 2 * sin(u)))
    p.head.x += 0.040 * sin(u)
    p.gaze.x = 0.85 * beat(t, 0.081, 0.138, 0.427, 0.526) - 0.49 * beat(
        t, 0.633, 0.67, 0.78, 0.897
    )
    p.gaze.y = 0.47 * beat(t, 0.181, 0.242, 0.378, 0.478)
    p.lids(beat(t, 0.529, 0.551, 0.576, 0.609))
    twitch(p, -1, pulse(t, 0.143, 0.17, 0.221) - 0.37 * pulse(t, 0.212, 0.242, 0.26))
    twitch(p, 1, pulse(t, 0.74, 0.766, 0.827))
    p.tailTo("swish", 0.23 * beat(t, 0.246, 0.52, 0.56, 0.90))
    p.sway(u, 0.93)
    return p


def foot_cycle(t, duty, distance, lift, late=1.0):
    # Contact is linear in ground space. The return is a cubic with matching
    # derivatives at toe-off and touchdown, allowing soft overshoot in the air.
    t %= 1.0
    if t < duty:
        return distance * (2 * t / duty - 1), 0.0, 0.0, 0.0
    q = (t - duty) / (1 - duty)
    offset = distance * (
        1 - 2 * cubic(q) + 2 * (1 - duty) / duty * q * (1 - q) * (1 - 2 * q)
    )
    # Picked up smartly and set down gently.
    height = lift * max(0.0, sin(pi * q ** (0.82 * late))) ** 0.95
    return offset, height, 22 * sin(tau * q) * sin(pi * q), sin(pi * q)


# Floor covered by one cycle. The desktop turns his legs over by the distance he
# travels, so a paw on the floor stays exactly where it is.
WALK_STEP = (0.625, 0.415)  # share of the cycle on the floor, and half its reach
RUN_STEP = (0.307, 0.511)
STRIDES = {"walk": 2 * WALK_STEP[1] / WALK_STEP[0], "run": 2 * RUN_STEP[1] / RUN_STEP[0]}


def walking(t):
    """Four beats: hind left, fore left, hind right, fore right. The hips and the
    shoulders rise and fall in turn, twice in each cycle."""
    p = stand()
    w = t * tau
    p.hip.x = 0.050 * cos(w - 0.20)
    p.hip.z += 0.010 + 0.040 * cos(2 * w - 0.79)
    p.chest.x = -0.046 * cos(w + 1.18)
    p.chest.z += 0.004 - 0.045 * cos(2 * w - 0.79)
    p.head += V((-0.028 * cos(w + 0.95), -0.052 - 0.024 * cos(2 * w + 1.55), -0.030 + 0.036 * cos(2 * w + 1.55)))
    p.face = V((-4 + 3.0 + 2.2 * cos(2 * w + 1.55), 3.0 * cos(w + 1.18), -2 + 2.6 * sin(w - 0.31)))
    p.bodyTwist = -3.6 * cos(w + 1.18)
    p.haunchTwist = 3.4 * cos(w - 0.20)
    p.tailTo("walk", 0.55)
    p.sway(w - 1.06, 0.95)
    p.squeeze = 0.012 * cos(2 * w - 0.79)
    p.attach()
    for s, _ in SIDES:
        p.ears[s] = V((2 + 3 * sin(2 * w - 0.6 * s), 4 * s + 3 * sin(w), -3 * s))
        for front in (True, False):
            down = (0.0 if s > 0 else 0.5) + (0.0 if front else 0.75)
            dy, z, pitch, arc = foot_cycle(t - down, *WALK_STEP, 0.335 if front else 0.290)
            tip = V((
                s * ((0.292 if front else 0.305) - 0.045 * arc),
                (-0.552 if front else 0.560) + dy,
                (0.169 if front else 0.164) + z,
            ))
            p.plant(s, front, tip, (pitch * 0.95, 0, 1.6 * s))
    return p


def running(t):
    """A gallop. Hind left, hind right, fore right, fore left, and two moments with
    nothing on the floor: gathered under him, and at full stretch."""
    p = stand()
    w = t * tau
    long = cos(w - tau * 0.365)  # stretched out at 1, gathered at -1
    p.hip = V((-0.012 * sin(w), 0.500 + 0.142 * long, 0.945 + 0.158 * cos(w - tau * 0.865)))
    p.chest = V((0.012 * sin(w), -0.425 - 0.158 * long, 0.950 + 0.158 * cos(w - tau * 0.345)))
    p.back.z = 0.020 - 0.085 * long
    p.head = V((0.026 * sin(w - 0.4), -0.760 - 0.155 * long, 1.405 + 0.110 * cos(w - tau * 0.385)))
    p.face = V((3 - 6 * cos(w - tau * 0.390), -2.5 * sin(w), 1.5 * sin(w)))
    p.squeeze = 0.038 * cos(w - 4.22)
    p.tailTo("sprint")
    p.sway(w - 0.78, 1.0)
    for j, v in enumerate(p.tail):
        k = j / NTAIL
        p.tail[j] = v + V((0.012, -0.040, 0.250 * cos(w - 1.94 * k - 1.33))) * k
    p.bodyTwist = 3 * sin(w + 0.8)
    p.haunchTwist = 3.5 * sin(w - 1.44)
    p.attach()
    for s, _ in SIDES:
        p.ears[s] = V((14 + 7 * sin(w - 0.6 * s), 8 * s + 4 * sin(w), -8 * s))
        for front in (True, False):
            down = (0.492 if s > 0 else 0.422) if front else (0.968 if s > 0 else 0.038)
            dy, z, pitch, arc = foot_cycle(t - down, *RUN_STEP, 0.425 if front else 0.390)
            if front:
                tip = V((s * (0.255 - 0.010 * arc), -0.675 + dy, 0.169 + z))
                elbow = mix(p.shoulders[s], tip, 0.472) + V((s * 0.02, 0.132 + 0.076 * arc, -0.052 - 0.039 * arc))
                p.plant(s, True, tip, (pitch - 0.09 * dy, 0, 0), elbow)
            else:
                tip = V((s * (0.315 + 0.020 * arc), 0.520 + dy, 0.164 + z))
                knee = mix(p.thighs[s], tip, 0.435) + V((s * 0.036, -0.207, 0.016 + 0.115 * arc))
                heel = mix(p.thighs[s], tip, 0.792) + V((s * 0.018, 0.143 + 0.078 * arc, 0.013))
                p.plant(s, False, tip, (pitch * 0.79, 0, 0), knee, heel)
    return p


@clip("walk", "Walk", 46, 24, True, "Everyday", 32, "Stride", "Stride")
def walk(t):
    return walking(t)


@clip("run", "Run", 28, 18, True, "Everyday", 32, "Bound", "Bound")
def run(t):
    return running(t)


@clip("sit", "Sit", 240, 56, True, "Rest", start="Sit", end="Sit")
def sit(t):
    p = seated()
    u = tau * t
    rest_breath(p, 2 * u, 0.83)
    slow = beat(t, 0.429, 0.488, 0.555, 0.62)
    gaze = beat(t, 0.14, 0.318, 0.50, 0.726)
    p.face += V((-4 * gaze + 3 * slow, -8 * gaze + 2 * sin(u), -16 * gaze))
    p.head.x -= 0.057 * gaze
    p.gaze.x = -0.89 * beat(t, 0.099, 0.162, 0.547, 0.635)
    p.gaze.y = 0.92 * gaze
    p.lids(slow)
    twitch(p, 1, pulse(t, 0.173, 0.213, 0.268))
    twitch(p, -1, 0.86 * pulse(t, 0.674, 0.706, 0.801))
    tap = sin(3 * u) ** 2 * beat(t, 0.49, 0.60, 0.77, 0.875)
    for i, v in enumerate(p.tail):
        k = i / NTAIL
        p.tail[i] = v + V((0.087 * sin(u), 0.058 * sin(u - 0.5), 0.214 * tap)) * k**3
    return p


@clip("loading", "Loading", 168, 56, True, "Play", start="Sit", end="Sit")
def loading(t):
    p = seated()
    u = tau * t
    rest_breath(p, 2 * u)
    p.face = V((-29 + 5 * cos(u), 6 * cos(u), 21 * sin(u)))
    p.head.x += 0.074 * sin(u - 0.4)
    p.gaze = V((0.96 * sin(u + 0.27), 0.79, 0.79))
    p.lids(beat(t, 0.726, 0.748, 0.766, 0.797))
    for s, _ in SIDES:
        twitch(p, s, 0.78 * max(0, s * sin(2 * u)) ** 4)
    return p


@clip("lower", "Sit down", 40, 20, False, "Bridges", start="Stand", end="Sit")
def lower(t):
    p = stand().blend(seated(), ease(0.095, 0.89, t))
    p.tail = [
        mix(a, b, ease(0.184, 0.992, t))
        for a, b in zip(TEMPLATES["flag"], TEMPLATES["sit"])
    ]
    p.hip.z += 0.056 * pulse(t, 0, 0.156, 0.481) - 0.012 * pulse(t, 0.635, 0.826, 1)
    p.head.z += (
        -0.085 * pulse(t, 0, 0.24, 0.502)
        + 0.052 * pulse(t, 0.41, 0.576, 0.762)
        - 0.056 * pulse(t, 0.71, 0.864, 1)
    )
    p.face.x += 5 * sin(2 * pi * t) * sin(pi * t)
    p.squeeze = 0.039 * pulse(t, 0.66, 0.831, 0.996)
    p.attach()
    for s, _ in SIDES:
        p.paws[s, 1].z += 0.077 * pulse(t, 0.13, 0.353 + 0.065 * s, 0.709)
        p.paws[s, 0].z += 0.05 * pulse(
            t, 0.16 + 0.14 * s, 0.421 + 0.14 * s, 0.70 + 0.14 * s
        )
        twitch(p, s, 0.52 * pulse(t, 0.72, 0.84 + 0.03 * s, 1))
    return p


@clip("rise", "Stand up", 27, 16, False, "Bridges", start="Sit", end="Stand")
def rise(t):
    p = seated().blend(stand(), ease(0.059, 0.818, t))
    p.head += V((0, -0.122, -0.135)) * pulse(t, 0, 0.327, 0.797)
    p.head.z += 0.046 * pulse(t, 0.695, 0.831, 1)
    p.face.x -= 6 * pulse(t, 0.411, 0.679, 1)
    p.hip.z += 0.069 * pulse(t, 0.358, 0.687, 0.92)
    p.squeeze = -0.042 * pulse(t, 0.247, 0.587, 0.835)
    p.attach()
    for s, _ in SIDES:
        p.paws[s, 1].z += 0.109 * pulse(t, 0.08, 0.418 + s * 0.081, 0.826)
        p.paws[s, 0].z += 0.084 * pulse(
            t, 0.22 + s * 0.16, 0.478 + s * 0.16, 0.779 + s * 0.16
        )
    return p


@clip("lie", "Lie down", 124, 48, False, "Rest", start="Sit", end="Sleep")
def lie(t):
    p = seated().blend(low(), ease(0.044, 0.522, t))
    p.blend(sleeping(), ease(0.604, 0.991, t))
    lift = pulse(t, 0, 0.10, 0.244)
    p.head.z += (
        0.072 * lift
        - 0.064 * pulse(t, 0.363, 0.50, 0.625)
        + 0.047 * pulse(t, 0.6, 0.711, 0.860)
    )
    p.face.x += 8 * pulse(t, 0.083, 0.285, 0.55) - 6 * pulse(t, 0.480, 0.645, 0.87)
    p.head.x += 0.065 * pulse(t, 0.139, 0.288, 0.52)
    p.squeeze = 0.051 * pulse(t, 0.37, 0.508, 0.671) + 0.022 * pulse(t, 0.89, 0.966, 1)
    p.gaze.y = -0.72 * beat(t, 0.04, 0.143, 0.335, 0.503)
    p.lids(0.26 * beat(t, 0.25, 0.449, 0.632, 0.79) + ease(0.689, 0.822, t))
    p.tailRoot.z += 0.062 * pulse(t, 0.083, 0.33, 0.537)
    p.hip.z += 0.047 * pulse(t, 0.085, 0.303, 0.605)
    p.back.z += 0.041 * pulse(t, 0.06, 0.293, 0.633)
    for s, _ in SIDES:
        p.paws[s, 0].z += 0.131 * pulse(
            t, 0.096 + s * 0.081, 0.232 + s * 0.081, 0.422 + s * 0.081
        )
        p.paws[s, 0].y -= 0.148 * pulse(
            t, 0.118 + s * 0.063, 0.378 + s * 0.063, 0.624 + s * 0.063
        )
        p.elbows[s].x += 0.053 * s * pulse(t, 0.092, 0.321, 0.634)
        twitch(p, s, 0.58 * pulse(t, 0.545, 0.655 + s * 0.033, 0.812))
    return p


@clip("sleep", "Sleep", 264, 72, True, "Rest", start="Sleep", end="Sleep")
def sleep(t):
    p = sleeping()
    w = t * tau
    # The two breaths have different lengths. A brief nuzzle on the second
    # breath and a shallow settling arc make a full loop without duplicated poses.
    inhale = (1 - cos(2 * w + 0.312 * (1 - cos(w)))) * 0.5
    p.head.x += 0.039 * sin(w) - 0.025 * pulse(t, 0.458, 0.65, 0.858)
    p.head.y -= 0.018 * (1 - cos(w))
    p.face.y += 2.33 * sin(w)
    p.face.z += 1.32 * (1 - cos(w))
    p.chest.z += 0.063 * inhale
    p.hip.z += 0.021 * inhale
    p.back.z += 0.037 * inhale
    p.head.z += 0.041 * inhale
    p.face.x -= 2.4 * inhale
    p.squeeze = 0.028 * inhale
    p.attach()
    twitch(
        p, -1, 0.56 * pulse(t, 0.611, 0.646, 0.691) - 0.19 * pulse(t, 0.68, 0.715, 0.75)
    )
    tip = 0.137 * pulse(t, 0.38, 0.44, 0.56) + 0.03 * inhale
    p.tail = [
        v + V((0, -0.024 * inhale, tip)) * (j / NTAIL) ** 3
        for j, v in enumerate(p.tail)
    ]
    return p


@clip("quick", "Quick wake", 58, 30, False, "Rest", start="Sleep", end="Stand")
def quick(t):
    p = (
        sleeping()
        .blend(low(), ease(0.018, 0.266, t))
        .blend(stand(), ease(0.226, 0.833, t))
    )
    p.lids(1 - ease(0.027, 0.162, t) + 0.93 * beat(t, 0.36, 0.413, 0.446, 0.501))
    p.ears[1] += V((-19, -19, 7)) * pulse(t, 0, 0.097, 0.253)
    p.ears[-1] += V((-16, 11, -6)) * pulse(t, 0.026, 0.161, 0.313)
    p.head.z += (
        0.138 * pulse(t, 0.094, 0.27, 0.422)
        - 0.037 * pulse(t, 0.28, 0.395, 0.512)
        + 0.121 * pulse(t, 0.455, 0.715, 0.944)
    )
    p.head.y += 0.127 * pulse(t, 0.383, 0.645, 0.874)
    p.face.x -= 15 * pulse(t, 0.057, 0.263, 0.536)
    p.hip.z += 0.17 * pulse(t, 0.215, 0.494, 0.787)
    p.squeeze = -0.059 * pulse(t, 0.502, 0.698, 0.842) + 0.038 * pulse(
        t, 0.769, 0.870, 0.99
    )
    shake = sin((t - 0.67) * tau * 5.5) * beat(t, 0.625, 0.74, 0.787, 0.99)
    p.face.y += 10 * shake
    p.face.z += 10 * shake
    p.gaze.z = 0.78 * pulse(t, 0.08, 0.246, 0.85)
    for s, _ in SIDES:
        p.paws[s, 0].z += 0.103 * pulse(
            t, 0.278 + 0.076 * s, 0.515 + 0.076 * s, 0.749 + 0.076 * s
        )
        p.paws[s, 1].z += 0.084 * pulse(
            t, 0.15 - 0.05 * s, 0.411 - 0.05 * s, 0.685 - 0.05 * s
        )
        p.ears[s].y -= 16 * shake
    p.attach()
    return p


@clip("stretch", "Stretch", 151, 58, False, "Rest", start="Sit", end="Sit")
def stretch(t):
    p = seated()
    p.blend(stand(), ease(0.021, 0.252, t))
    depth = beat(t, 0.18, 0.507, 0.662, 0.868)
    p.blend(bow(), depth)
    p.blend(seated(), ease(0.831, 0.991, t))
    p.hip.z += 0.095 * pulse(t, 0.164, 0.312, 0.523) + 0.043 * pulse(
        t, 0.62, 0.735, 0.853
    )
    p.face.x += 6 * pulse(t, 0.012, 0.125, 0.255) - 11 * pulse(t, 0.65, 0.78, 0.919)
    p.back.z += 0.156 * pulse(t, 0.682, 0.807, 0.912)
    p.head.z += 0.07 * pulse(t, 0, 0.154, 0.287) + 0.059 * pulse(t, 0.467, 0.541, 0.673)
    p.lids(beat(t, 0.298, 0.387, 0.689, 0.755))
    p.jaw = 0.81 * beat(t, 0.374, 0.518, 0.535, 0.674)
    p.squeeze = 0.046 * depth
    for s, _ in SIDES:
        p.paws[s, 0].z += 0.111 * pulse(
            t, 0.166 + 0.029 * s, 0.273 + 0.029 * s, 0.429 + 0.029 * s
        )
        p.paws[s, 0].z += 0.097 * pulse(
            t, 0.691 + 0.037 * s, 0.794 + 0.037 * s, 0.921 + 0.037 * s
        )
        p.paws[s, 0].y -= 0.081 * pulse(
            t, 0.44 + 0.04 * s, 0.562 + 0.04 * s, 0.684 + 0.04 * s
        )
        p.paws[s, 1].z += 0.091 * (
            pulse(t, 0.04, 0.135 + 0.031 * s, 0.231)
            + pulse(t, 0.815, 0.893 + 0.027 * s, 0.978)
        )
    p.sway(2 * tau * t, 0.60 * depth)
    p.attach()
    return p


def slap(t, s, both=False):
    """Rear back with the paw high and wide, slap the floor on the click, hold
    there for a moment, then gather the paw home. Contact is at t = 0.40, a
    fixed distance ahead of the root, so the desktop can put it on the pointer."""
    p = stand()
    dip = pulse(t, 0, 0.066, 0.168)
    rear = beat(t, 0.022, 0.212, 0.262, 0.392)
    land = clamp((t - 0.268) / 0.130) ** 1.55 * (1 - ease(0.585, 0.818, t))
    hit = pulse(t, 0.372, 0.428, 0.602)
    home = pulse(t, 0.715, 0.838, 0.990)
    side = 0 if both else s
    p.hip += V((-0.028 * side, -0.058, -0.196)) * rear + V((0, -0.088, -0.040)) * land
    p.chest += V((-0.046 * side, 0.262, 0.236)) * rear + V((0.018 * side, -0.142, -0.268)) * land
    p.head += V((-0.052 * side, 0.330, 0.190)) * rear + V((0.024 * side, -0.128, -0.330)) * land
    if both:
        p.chest += V((0, 0.128, 0.185)) * rear + V((0, 0, -0.030)) * land
        p.head += V((0, 0.128, 0.225)) * rear + V((0, 0, -0.045)) * land
    p.hip.z += -0.085 * dip - 0.026 * hit + 0.020 * home
    p.chest.z += -0.098 * dip - 0.046 * hit + 0.034 * home
    p.head.z += -0.118 * dip - 0.070 * hit + 0.046 * home
    p.face += V((-9 * rear + 13 * land + 4 * hit - 3 * home, -7 * side * rear, 5 * side * rear + 4 * side * land))
    p.turn.z = 10 * side * rear
    p.bodyTwist = -9 * side * rear
    p.squeeze = 0.052 * dip - 0.036 * rear + 0.088 * hit - 0.022 * home
    p.gaze = V((0.30 * side * rear, -0.80 * land, 0.85 * rear))
    p.attach()
    for q, _ in SIDES:
        if q == s or both:
            high = V((q * (1.215 if both else 1.135), -0.150 if both else -0.215, 1.860 if both else 1.680))
            low = V((q * (0.205 if both else 0.150), -1.250, 0.169))
            tip = mix(mix(p.paws[q, 0], high, rear), low, land)
            # Swing over the top on the way down, and lift clear on the way back.
            tip += V((0, -0.150, 0.175)) * pulse(t, 0.262, 0.330, 0.400)
            tip.z += 0.150 * pulse(t, 0.592, 0.704, 0.838)
            bend = mix(p.shoulders[q], tip, 0.49) + mix(
                V((q * 0.030, 0.105, -0.030)), V((q * 0.085, 0.060, -0.135)), rear
            )
            p.plant(q, True, tip, (-52 * rear * (1 - land), 0, q * 30 * rear), bend)
        else:
            p.plant(q, True, p.paws[q, 0] + V((q * 0.052, 0.045, 0)) * rear)
        p.plant(q, False, p.paws[q, 1] + V((q * 0.022, -0.052, 0)) * rear)
        p.ears[q].x += 13 * hit - 9 * rear
        p.ears[q].y += 9 * q * hit
    if both:
        p.offset.z = 0.034 * pulse(t, 0.268, 0.332, 0.398)
        p.lids(0.92 * pulse(t, 0.392, 0.440, 0.545))
    p.tailTo("alert", 0.55 * rear)
    p.sway(t * tau, 0.62 * sin(t * pi))
    return p


@clip("left", "Left paw", 26, 16, dirs=32)
def left(t):
    return slap(t, 1)


@clip("right", "Right paw", 26, 16, dirs=32)
def right(t):
    return slap(t, -1)


@clip("both", "Both paws", 32, 21, dirs=32)
def both(t):
    return slap(t, 1, True)


@clip("meow", "Meow", 65, 32)
def meow(t):
    """One big meow. Breathe in low, then throw the head up with the ears flat.
    The desktop draws the speech bubble, so it is never clipped by the sprite."""
    p = stand()
    inhale = pulse(t, 0.0, 0.078, 0.172)
    voice = beat(t, 0.078, 0.180, 0.722, 0.872)
    waver = sin(tau * 6.5 * t) * voice
    p.chest.z += -0.090 * inhale + 0.074 * voice
    p.chest.y += -0.052 * voice
    p.hip.z += -0.040 * inhale + 0.012 * voice
    p.head += V((0, -0.090, 0.128)) * voice + V((0, 0.040, -0.135)) * inhale
    p.head.z += 0.015 * waver - 0.034 * pulse(t, 0.800, 0.896, 0.990)
    p.face += V((-19, 5, 3)) * voice
    p.face.x += 1.8 * waver + 7 * inhale
    p.squeeze = 0.062 * inhale - 0.034 * voice + 0.026 * pulse(t, 0.800, 0.890, 1)
    p.jaw = beat(t, 0.086, 0.170, 0.700, 0.848) * (0.93 + 0.07 * sin(tau * 6.5 * t))
    p.lids(beat(t, 0.110, 0.178, 0.742, 0.842))
    p.tailTo("alert", 0.42 * voice)
    p.sway(t * tau * 1.4, 0.70 * sin(pi * t))
    p.attach()
    for s, _ in SIDES:
        p.ears[s] += V((-31, 25 * s, -9 * s)) * voice
        twitch(p, s, 0.55 * pulse(t, 0.862, 0.922, 0.992))
    return p


@clip("wobble", "Wobble", 50, 26)
def wobble(t):
    p = stand()
    env = beat(t, 0, 0.132, 0.42, 1)
    w = t * tau * 2.61
    swing = sin(w) * env
    catch = sin(w - 0.85) * env
    p.hip.x -= 0.089 * swing
    p.chest.x += 0.165 * swing
    p.head += V((0.289 * catch, 0, -0.104 * env * abs(swing)))
    p.face.y += 21 * catch
    p.face.z -= 12 * swing
    p.gaze.x = -0.91 * swing
    p.bodyTwist = 12 * swing
    p.lids(beat(t, 0.137, 0.195, 0.4, 0.482))
    p.tailTo("walk", 0.8 * env)
    p.sway(w - 2.01, 1.41 * env)
    p.attach()
    for s, _ in SIDES:
        p.ears[s].y -= 29 * sin(w - 1.42) * env
        p.plant(
            s, True, p.paws[s, 0] + V((s * 0.083 * env, 0, 0.083 * max(0, s * catch)))
        )
    return p


CURL_END = 0.15  # phase of the rolling loop at which the curl joins
OPEN_AT = 0.90  # and the phase where the head comes up and Shadow can stand


def rolling(phase):
    p = ball()
    p.pivot = V((0, -0.030, 0.745))
    p.turn.x = 360 * phase
    p.ground = 0.0002
    return p


@clip("roll", "Roll", 40, 32, True, dirs=16, start="Ball", end="Ball")
def roll(t):
    return rolling(t)


@clip("curl", "Curl up", 9, 10, False, "Bridges", 16, "Stand", "Ball")
def curl(t):
    p = stand().blend(ball(), ease(0, 0.90, t))
    p.pivot = V((0, -0.030, 0.745))
    p.turn.x = 360 * CURL_END * t ** 1.35
    p.lids(beat(t, 0.20, 0.42, 0.62, 0.86))
    p.ground = 0.0002 + 0.062 * pulse(t, 0.08, 0.50, 0.97)
    return p


@clip("uncurl", "Uncurl", 16, 14, False, "Bridges", 16, "Ball", "Stand")
def uncurl(t):
    p = ball().blend(stand(), ease(0.03, 0.74, t))
    p.pivot = V((0, -0.030, 0.745))
    p.turn.x = -360 * (1 - OPEN_AT) * (1 - ease(0, 0.52, t))
    p.lids(beat(t, 0.12, 0.28, 0.40, 0.56))
    p.head.z += 0.052 * pulse(t, 0.46, 0.68, 0.93) - 0.020 * pulse(t, 0.80, 0.90, 1)
    p.squeeze -= 0.030 * pulse(t, 0.38, 0.60, 0.80) - 0.030 * pulse(t, 0.74, 0.86, 1)
    shake = sin((t - 0.52) * tau * 3.4) * beat(t, 0.50, 0.64, 0.78, 0.99)
    p.face.y += 8 * shake
    p.attach()
    for s, _ in SIDES:
        p.ears[s].y -= 13 * shake
    p.ground = 0.0002 + 0.040 * pulse(t, 0.02, 0.22, 0.52)
    return p


def steady(t, a, b, soft):
    """0 to 1 at an even pace, easing in and out over `soft` at each end."""

    def area(u):  # of a smoothstep, from its start
        u = clamp(u)
        return (u**3 - u**4 / 2) * soft

    ramp_up = area((t - a) / soft) + max(0.0, min(t, b) - a - soft)
    ramp_down = 0.5 * soft - area((b + soft - t) / soft) if t > b else 0.0
    whole = b - a - soft + soft
    return clamp((ramp_up + ramp_down) / whole)


@clip("purr", "Purr and turn", 144, 60)
def purr(t):
    """Eyes shut, one slow happy turn at an even pace, buzzing all the way round."""
    p = stand()
    spin = steady(t, 0.095, 0.745, 0.150)
    travel = beat(t, 0.10, 0.22, 0.760, 0.885)
    nuzzle = beat(t, 0.070, 0.165, 0.845, 0.930)
    p.chest.z -= 0.060 * pulse(t, 0.0, 0.055, 0.125)
    p.head.z -= 0.105 * pulse(t, 0.0, 0.060, 0.130) + 0.050 * pulse(t, 0.875, 0.935, 0.990)
    a = tau * spin
    flutter = sin(tau * 9 * t) * nuzzle
    p.turn.z = 360 * spin
    p.head += V(
        (
            0.117 * sin(a + 0.34) * nuzzle,
            0.021 * flutter,
            0.078 * nuzzle + 0.011 * flutter,
        )
    )
    p.chest.z += 0.058 * nuzzle + 0.016 * flutter
    p.face += V((-11, 10 * cos(a + 0.57), 18 * sin(pi * spin))) * nuzzle
    p.face.y += flutter * 1.61
    p.lids(beat(t, 0.075, 0.130, 0.880, 0.940))
    p.tailTo("alert", 0.79 * nuzzle)
    p.sway(2 * a, nuzzle * 1.2)
    p.attach()
    # Little revolving dance steps, alternating diagonal pairs.
    for s, _ in SIDES:
        twitch(p, s, 0.64 * pulse(t, 0.04, 0.14, 0.24))
        for i in (0, 1):
            step = 3 * a + (pi if s == 1 else 0) + pi * i
            dz = 0.183 * max(0, sin(step)) * travel
            end = p.paws[s, i] + V(
                (
                    0.137 * cos(step) * (-1 if i else 1) * travel,
                    0.127 * s * cos(step) * travel,
                    dz,
                )
            )
            p.plant(s, i == 0, end, (-68 * dz, 0, 10 * travel))
    return p


@clip("yarn", "Chase yarn", 55, 28, True, "Play", 32, "Yarn", "Yarn")
def yarn(t):
    p = stand()
    w = t * tau
    p.hip = V((0.038 * cos(w), 0.39, 0.945 + 0.067 * cos(2 * w)))
    p.chest = V((0.067 * sin(w), -0.413, 0.711 + 0.051 * sin(2 * w)))
    p.head = V((0.115 * sin(w - 0.39), -0.584, 1.217 + 0.062 * sin(2 * w - 0.76)))
    p.back.z = -0.073
    p.face = V((7 + 0.4 * cos(w), 8 * cos(w), 15 * sin(w)))
    p.gaze = V((0.717 * sin(w + 0.394), -0.92, 0.67))
    p.squeeze = -0.017 * sin(2 * w - 0.73)
    p.tailTo("bow")
    p.sway(2 * w, 0.879)
    p.attach()
    p.toy = (
        V((0.421 * sin(w), -1.528 + 0.036 * cos(2 * w), 0.257 + 0.062 * cos(w) ** 4)),
        V((360 * t, 64 * cos(w), 17 * cos(w))),
        1.0,
    )
    for s, _ in SIDES:
        stroke = 0.5 + 0.5 * s * sin(w + 0.78)
        p.plant(
            s,
            True,
            (
                s * (0.321 + 0.044 * stroke),
                -0.706 - 0.345 * stroke,
                0.169 + 0.128 * sin(stroke * pi) + 0.024 * stroke,
            ),
            (-22 * stroke, 0, 3 * s),
            (s * 0.353, -0.488 - 0.112 * stroke, 0.465 - 0.117 * stroke),
        )
        dy, dz, pitch, _ = foot_cycle(t + 0.25 * s, 0.61, 0.247, 0.132)
        p.plant(s, False, (s * 0.343, 0.52 + dy, 0.164 + dz), (pitch, 0, 0))
        twitch(p, s, 0.78 * stroke)
    return p


@clip("listen", "Listen", 95, 36, False, "Everyday")
def listen(t):
    p = stand()
    look = beat(t, 0.07, 0.34, 0.637, 0.952)
    quick = beat(t, 0.021, 0.093, 0.599, 0.739)
    p.face += V((-8, 18, 17)) * look
    p.head += V((0.103, 0, 0.07)) * look
    p.gaze = V((quick, 0.85 * quick, 0.6 * quick))
    p.ears[-1].y += 18 * quick
    twitch(p, 1, pulse(t, 0.36, 0.425, 0.506) + 0.61 * pulse(t, 0.478, 0.535, 0.6))
    p.lids(beat(t, 0.672, 0.718, 0.752, 0.803))
    p.paws[1, 0].z += 0.096 * look
    p.paws[1, 0].y -= 0.084 * look
    p.tailTo("alert", look * 0.81)
    p.sway(t * tau, 0.65 * look)
    return p


@clip("groom", "Wash a paw", 132, 54, False, "Rest", start="Sit", end="Sit")
def groom(t):
    p = seated()
    lean = beat(t, 0, 0.23, 0.836, 1)
    lift = beat(t, 0.057, 0.229, 0.764, 0.981)
    scrub = beat(t, 0.407, 0.522, 0.562, 0.675) + 0.84 * pulse(t, 0.656, 0.753, 0.875)
    lick = pulse(t, 0.193, 0.272, 0.392) + pulse(t, 0.349, 0.424, 0.511)
    p.head += V((-0.065 * lean, 0, -0.129 * lean + 0.07 * scrub))
    p.face += V((14 * lean, -13 * lean, 10 * lean))
    p.face.y += 12 * scrub
    p.lids(
        max(beat(t, 0.173, 0.236, 0.408, 0.484), beat(t, 0.493, 0.549, 0.801, 0.904))
    )
    p.jaw = 0.79 * lick
    p.plant(
        1,
        True,
        mix(
            p.paws[1, 0],
            V(
                (
                    0.208 + 0.264 * scrub,
                    -1.098 + 0.143 * scrub,
                    1.018 + 0.382 * scrub + 0.051 * lick,
                )
            ),
            lift,
        ),
        (-86 * lift, -11 * lift, -28 * lift),
        mix(p.elbows[1], V((0.417, -0.581, 0.665 + 0.164 * scrub)), lift),
    )
    p.ears[1].y += 16 * scrub
    p.tail[-1] = p.tail[-1] + V((0, 0.037, 0.059)) * lift
    return p


# Three intermediate, phase-aligned gait cycles. These are actual armature
# poses. At runtime each speed change keeps the current footfall clock and
# travels through the neighbouring cycles, using one silhouette at a time.
@clip("tiptoe", "Short step", 52, 24, True, "Bridges", 32, "Step", "Step")
def tiptoe(t):
    p = stand().blend(walk(t), 0.49)
    w = tau * t
    p.chest.z -= 0.012 * (1.0 + sin(2 * w - 0.32))
    p.head.z -= 0.016 * (1.0 + sin(2 * w - 0.73))
    p.face.x -= 1.8
    p.attach()
    return p


def gather(t, r):
    a = walking(t)
    b = running(t)
    p = a.blend(b, r)
    # The hips lead and the tips follow. A small loading dip closes the
    # distance between the supporting paws and the next airborne reach.
    w = tau * t
    p.hip.z -= 0.012 * (1.0 + cos(2 * w - 0.5))
    p.chest.z -= 0.017 * (1.0 + cos(2 * w - 1.02))
    p.head.z -= 0.016 * (1.0 + cos(2 * w - 1.39))
    p.face.x -= 1.8 * cos(w - 0.77)
    for j, v in enumerate(p.tail):
        k = j / NTAIL
        p.tail[j] = (
            v + V((0.012 * sin(w - 1.8 * k), 0.041 * k, 0.094 * sin(w - 1.55 * k))) * k
        )
    p.attach()
    return p


@clip("trot", "Trot", 40, 24, True, "Bridges", 32, "Trot", "Trot")
def trot(t):
    return gather(t, 0.342)


@clip("canter", "Canter", 34, 24, True, "Bridges", 32, "Canter", "Canter")
def canter(t):
    return gather(t, 0.681)


def hold_pose(t, elevated):
    """Keep the hands around a single world contact while taking small hind steps."""
    p = stand()
    w = tau * t
    height = 0.82 if elevated else 0.192
    spring = 0.5 - 0.5 * cos(2 * w)
    p.hip = V((0.035 * sin(w), 0.395, 0.942 + 0.057 * spring))
    p.chest = V(
        (0.029 * sin(w + 0.13), -0.437, (0.965 if elevated else 0.686) + 0.039 * spring)
    )
    p.head = V(
        (
            0.051 * sin(w - 0.35),
            -0.623,
            (1.543 if elevated else 1.129) + 0.048 * sin(2 * w - 0.65),
        )
    )
    p.back.z = -0.032
    p.face = V((9 - 2 * cos(2 * w), 3.8 * cos(w), 3.5 * sin(w)))
    p.gaze = V((0.31 * sin(w + 0.2), -0.92, 0.66))
    p.squeeze = 0.018 * cos(2 * w)
    p.tailTo("walk" if elevated else "bow")
    p.sway(w, 0.88)
    p.attach()
    for s, _ in SIDES:
        paw_height = height + 0.020 * sin(w + 0.5 * s)
        reach = 1.235 if elevated else 1.268
        grip = 0.38 if elevated else 0.251
        p.plant(
            s,
            True,
            (s * grip, -reach + s * 0.027 * sin(w), paw_height),
            (-14 if elevated else 0, 4 * s, -s * 13),
            (
                s * 0.407,
                -0.751 + 0.027 * cos(w),
                0.736 + 0.021 * sin(w) if elevated else 0.279,
            ),
        )
        dy, dz, pitch, _ = foot_cycle(t + 0.25 * s, 0.645, 0.248, 0.141)
        p.plant(s, False, (s * 0.321, 0.566 + dy, 0.167 + dz), (pitch, 0, 0))
        twitch(p, s, 0.45 * pulse(t, 0.16 + 0.07 * s, 0.23 + 0.07 * s, 0.39 + 0.07 * s))
    return p


@clip("grip", "Hold on", 48, 24, True, "Play", 32, "Hold", "Hold")
def grip(t):
    return hold_pose(t, False)


@clip("carry", "Carry the ball", 48, 24, True, "Play", 32, "Carry", "Carry")
def carry(t):
    return hold_pose(t, True)


@clip("wake", "Wake up", 168, 84, False, "Rest", start="Sleep", end="Stand")
def wake(t):
    """Come round slowly, climb straight into a long stretch, then shake it off."""
    peek = ease(0.040, 0.205, t)
    p = sleeping().blend(low(), ease(0.055, 0.262, t))
    p.head.z += 0.115 * peek * (1 - ease(0.26, 0.36, t)) + 0.050 * pulse(t, 0.055, 0.118, 0.182)
    p.blend(stand(), 0.62 * beat(t, 0.246, 0.352, 0.366, 0.452))
    p.blend(bow(), ease(0.345, 0.462, t))
    p.blend(stand(), ease(0.612, 0.745, t))
    hold = beat(t, 0.430, 0.500, 0.590, 0.655)
    p.hip.z += 0.032 * hold + 0.072 * pulse(t, 0.268, 0.338, 0.430)
    p.back.z += 0.120 * pulse(t, 0.618, 0.690, 0.772)
    p.head.z += 0.088 * pulse(t, 0.655, 0.752, 0.850)
    p.jaw = 0.74 * beat(t, 0.420, 0.492, 0.545, 0.612)
    groggy = 0.55 * beat(t, 0.205, 0.240, 0.345, 0.420)
    p.lids(
        clamp(
            1
            - ease(0.050, 0.108, t)
            + pulse(t, 0.118, 0.152, 0.192)
            + groggy
            + beat(t, 0.400, 0.452, 0.622, 0.690)
            + beat(t, 0.742, 0.772, 0.872, 0.918)
        )
    )
    p.squeeze = 0.034 * hold + 0.042 * pulse(t, 0.730, 0.782, 0.830)
    shake = sin(tau * 9.2 * (t - 0.752)) * beat(t, 0.752, 0.792, 0.846, 0.918)
    p.face += V((-8 * pulse(t, 0.056, 0.135, 0.252), 9 * shake, 15 * shake))
    p.tailTo("alert", 0.55 * pulse(t, 0.70, 0.80, 0.97))
    p.sway(tau * 1.5 * t, 0.62 * hold)
    p.attach()
    for s, _ in SIDES:
        p.paws[s, 0].z += 0.105 * (
            pulse(t, 0.262 + 0.020 * s, 0.312 + 0.020 * s, 0.366 + 0.020 * s)
            + pulse(t, 0.352 + 0.026 * s, 0.408 + 0.026 * s, 0.468 + 0.026 * s)
            + pulse(t, 0.616 + 0.020 * s, 0.668 + 0.020 * s, 0.730 + 0.020 * s)
        )
        p.paws[s, 0].y -= 0.060 * hold
        p.ears[s].y -= 13 * shake
        twitch(p, s, 0.55 * pulse(t, 0.070, 0.108, 0.158) + 0.62 * pulse(t, 0.900, 0.936 + 0.014 * s, 0.996))
    return p


import extras, falls, hands  # noqa: E402,F401  the rest of his performances, registered the same way

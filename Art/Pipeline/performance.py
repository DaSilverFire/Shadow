"""Weight, footwork and beats shared by the cast.

Everything is solved offline, before keys are baked and before contact is
fitted to the actual coat. Positions are in rig space. Time is a fraction
of a clip unless named in seconds. A held gesture can reverse at any point.
"""

from dataclasses import dataclass
from itertools import pairwise
from math import cos, pi, sin, sqrt, tau

from anatomy import CHEST, HEAD, HIP, NTAIL, SIDES, V, clamp, legs, mix
from motions import (
    CLIPS,
    CURL_END,
    OPEN_AT,
    RUN_STEP,
    WALK_STEP,
    beat,
    foot_cycle,
    pulse,
    steady,
)
from pose import ease, rot


@dataclass(frozen=True)
class Player:
    name: str
    spring: float
    lead: int
    canine: bool

    @property
    def hound(self):
        return self.name == "dachshund"


def wrist(p, s, tip, toe, amount=1, walking=False):
    """Flex at the elbow instead of pulling both arm bones into one line.

    The shoulder blade slides over the rib cage to finish a long reach.
    Hang the elbow behind the wrist and a little outside the chest.
    The hand alone determines where a click lands.
    """
    if amount <= 0:
        return
    origin = p.shoulders[s]
    axis = tip - origin
    length = max(axis.length, 1.0e-7)
    axis /= length
    slide = min(0.134, max(0.0, length - 0.766) * 0.74)
    shoulder = origin + axis * slide
    reach = length - slide
    pole = V((0.23 * s, -axis.z, axis.y)) if walking else V((0.28 * s, 0.81, -0.73))
    normal = pole - axis * pole.dot(axis)
    if normal.length < 0.10:
        normal += V((0.14 * s, 0, 0))
    normal.normalize()
    upper = clamp(
        (reach * reach + 0.379**2 - 0.417**2) / max(2 * reach, 1.0e-6), 0.38 * reach, 0.485 * reach
    )
    depth = sqrt(max(0.0, 0.379**2 - upper**2) + 0.087**2)
    elbow = shoulder + axis * upper + normal * min(0.252, depth)
    p.shoulders[s] = mix(origin, shoulder, amount)
    p.elbows[s] = mix(p.elbows[s], elbow, amount)
    p.paws[s, 0] = mix(p.paws[s, 0], tip, amount)
    p.toes[s, 0] = mix(p.toes[s, 0], toe, amount)


def back_foot(p, s, tip, toe, amount=1, heel=None):
    """Hock above and behind the pad, knee tucked forward under the flank."""
    if amount <= 0:
        return
    thigh = p.thighs[s]
    if heel is None:
        heel = tip + V((0.016 * s, 0.118, 0.157))
    axis = heel - thigh
    length = max(axis.length, 1.0e-7)
    axis /= length
    pole = V((0.24 * s, -0.91, -0.08))
    normal = pole - axis * pole.dot(axis)
    normal.normalize()
    depth = min(0.278, sqrt(max(0.0, 0.375**2 - (0.47 * length) ** 2) + 0.119**2))
    knee = mix(thigh, heel, 0.47) + normal * depth
    p.knees[s] = mix(p.knees[s], knee, amount)
    p.hocks[s] = mix(p.hocks[s], heel, amount)
    p.paws[s, 1] = mix(p.paws[s, 1], tip, amount)
    p.toes[s, 1] = mix(p.toes[s, 1], toe, amount)


def swat(p, cat, key, t):
    """Dip, gather the wrist beside the cheek, pat and peel away.

    Contact is 40% of the way through, even when a click is chained.
    These poses work alone and added over a running stride.
    """
    both = key == "both"
    side = 0 if both else 1 if key == "left" else -1
    lead = cat.lead if both else side
    dip = pulse(t, 0, 0.071, 0.161)
    lift = beat(t, 0.037, 0.18, 0.208, 0.385)
    press = beat(t, 0.213, 0.393, 0.542, 0.806)
    land = pulse(t, 0.338, 0.439, 0.58)
    recoil = pulse(t, 0.517, 0.673, 0.817)
    settle = pulse(t, 0.697, 0.827, 0.981)
    around = lead * (0.047 if both else 0.092)
    spring = cat.spring
    p.hip = HIP + V((-around * 0.59 * lift, -0.079 * press, -0.149 * lift - 0.046 * dip + 0.034 * recoil))
    p.chest = CHEST + V(
        (
            -around * lift + 0.034 * lead * press,
            0.137 * lift - 0.228 * press,
            (0.254 if both else 0.086) * lift
            - 0.231 * press
            - 0.069 * land
            - 0.058 * dip
            + 0.057 * recoil,
        )
    )
    p.head = HEAD + V(
        (
            -0.82 * around * lift + 0.083 * lead * press,
            0.192 * lift - 0.124 * press,
            (0.255 if both else 0.121) * lift
            - 0.239 * press
            - 0.102 * land
            - 0.073 * dip
            + 0.068 * recoil
            - 0.027 * settle,
        )
    )
    p.back.z = -0.047 * lift + 0.069 * press
    p.bodyTwist = -8.0 * lead * lift + 4 * lead * press
    p.haunchTwist = 5 * lead * lift
    p.turn.z = 0
    p.face = V(
        (
            -4 - 8 * lift + 12 * press + 4 * land - 3 * recoil,
            -2 - 10 * lead * lift + 6 * lead * press,
            -5 + 9 * lead * lift,
        )
    )
    p.squeeze = (
        0.048 * dip
        - 0.046 * lift
        + (0.093 + 0.096 * (1 - spring)) * land
        - 0.026 * recoil
        + 0.016 * settle
    )
    p.gaze = V((0.44 * lead * lift, -0.82 * press, 0.78 * lift))
    if cat.canine:
        # The pup offers the pad straight to us. A cat hooks it in.
        p.jaw = 0.70 * beat(t, 0.055, 0.156, 0.234, 0.418)
        p.head.z += 0.036 * lift - (0.072 if cat.name == "pitbull" else 0.025) * land
        p.face.y += 15 * lead * lift
        p.chest.y += 0.029 * press - 0.047 * lift
        p.chest.z += 0.061 * lift
        p.head.y -= 0.066 * lift
        p.head.x -= 0.059 * lead * lift
        p.face.x -= 5 * lift
        p.gaze.y += 0.71 * lift
    if both:
        p.lids(beat(t, 0.34, 0.425, 0.461, 0.604))
    p.offset.z = 0
    p.attach()
    for s, _ in SIDES:
        # The other wrist follows just behind the first. Both land on
        # the same beat. Keep both samples bracketing the contact.
        front, hind = legs(s)
        tip, toe = front[-1], V((0, 0, 0))
        if both or s == side:
            delay = 0.027 if both and s != lead else 0
            raised = beat(t, 0.0 + delay, 0.193 + delay, 0.194 + delay, 0.396)
            hit = beat(t, 0.184 + delay, 0.395, 0.578 + delay, 0.853 + delay)
            arc = pulse(t, 0.0 + delay, 0.155 + delay, 0.324)
            peel = pulse(t, 0.566 + delay, 0.703 + delay, 0.854 + delay)
            if cat.canine:
                width = 0.612 if both else 0.65
                high = V((width * s, -1.015, (1.333 if both else 1.16) - 0.051 * cat.hound))
            else:
                width = 0.784 if both else 0.881
                high = V((width * s, -0.811, 1.261 if both else 1.163))
            high.z += 0.18 * (spring - 1) - 2.1 * delay
            target = V(((0.205 if both else 0.150) * s, -1.25, 0.169))
            tip = front[-1] + (high - front[-1]) * raised + (target - front[-1]) * hit
            forward = beat(t, 0.190 + delay * 0.53, 0.45 if both else 0.405, 0.577 + delay, 0.834 + delay)
            tip.y = mix(front[-1].y, high.y, ease(0.028 + delay, 0.204 + delay, t))
            tip.y = mix(tip.y, target.y, forward)
            tip.y = mix(tip.y, front[-1].y, ease(0.63 + delay, 0.852 + delay, t))
            tip += V(((0.058 if cat.canine else 0.085) * s, -0.036, 0)) * arc
            if not cat.canine:
                tip.y -= 0.094 * pulse(t, 0.154 + delay, 0.254, 0.352)
            tip += V((0.072 * s, -0.017, 0.162 * spring)) * peel
            toe = V(
                ((-81 if cat.canine else -73) * raised - 25 * peel, -10 * s * raised, 21 * s * raised)
            )
            lock = beat(t, 0.369, 0.386, 0.577, 0.593)
            tip = mix(tip, p.paws[s, 0], lock)
            toe = mix(toe, p.toes[s, 0], lock)
            p.shoulders[s] += V((0.079 * s, -0.118, 0.025)) * raised
        if cat.canine:
            p.ears[s] += V((-11 * land, s * 10 * recoil, s * 9 * land))
        else:
            p.ears[s] += V((9, 12 * s, -9 * s)) * land
        # Start and finish in the same four-foot stance as idle.
        p.paws[s, 0], p.toes[s, 0], p.elbows[s] = front[-1], V((0, 0, 0)), front[1]
        p.paws[s, 1], p.knees[s], p.hocks[s] = hind[-1], hind[1], hind[2]
        amount = beat(t, 0.0, 0.034, 0.827, 1.0)
        wrist(p, s, tip, toe, amount)
        back_foot(p, s, hind[-1], V((0, 0, 0)), amount)


def beg(p, cat, t):
    """Balance over two feet. One wrist tests the air, the other stays bent."""
    sec = t * CLIPS["rear"].duration
    stand = ease(0.036, 0.704, sec) * (1 - ease(0.89, 1.16, sec))
    side = cat.lead
    wave = sin(tau * (sec - 0.484) * 2.42) * beat(sec, 0.366, 0.571, 0.894, 1.146)
    p.hip.y += 0.087 * stand
    p.chest += V((0.065 * side, 0.166, 0)) * stand
    p.head += V(((0.061 + 0.062 * wave) * side, 0.169, 0)) * stand
    p.face.y += side * (8 - 5 * wave) * stand
    p.face.x += 5 * stand
    p.bodyTwist += 8.7 * side * stand
    p.attach()
    for s, _ in SIDES:
        lead = s == side
        height = 0.534 + 0.081 * wave if lead else -0.103 - 0.095 * wave
        front, hind = legs(s)
        top = p.chest + V(((0.773 if lead else 0.639) * s, -0.455 if lead else -0.567, height))
        half = V((s * 0.569, -0.664, 0.896))
        raised = beat(sec, 0.059 if lead else 0.122, 0.424, 0.912, 1.156 if lead else 1.109)
        reach = ease(0.273, 0.703, sec) * (1 - ease(0.914, 1.151, sec))
        tip = mix(front[-1], mix(half, top, reach), raised)
        tip.y -= 0.071 * sin(pi * raised)
        toe = V(((-71 if lead else -16) + 15 * wave * s, -11 * s, 17 * s)) * raised
        if cat.canine:
            # Sit up and beg. Both wrists droop in front of the chest,
            # then one bobs up in a last little appeal.
            bob = pulse(sec, 0.393, 0.531, 0.668) + 0.72 * pulse(sec, 0.664, 0.782, 0.922)
            top = p.chest + V((s * 0.408, -0.628, 0.061 + 0.101 * bob + (0.079 if lead else -0.067)))
            tip = mix(front[-1], top, raised)
            tip.y -= 0.123 * sin(pi * raised)
            toe = V((42 - 22 * bob, 12 * s, -10 * s)) * raised
            p.face.x -= 3 * stand
            p.jaw = max(p.jaw, (0.75 + 0.22 * bob) * stand)
        p.shoulders[s] += V((0.069 * s, -0.037, 0.057 if lead else 0)) * raised
        p.elbows[s], p.paws[s, 0], p.toes[s, 0] = front[1], front[-1], V((0, 0, 0))
        wrist(p, s, tip, toe, beat(sec, 0.008, 0.067, 1.17, 1.38))
        start = 0.072 if lead else 0.231
        end = 1.329 if lead else 1.176
        step = beat(sec, start, start + 0.164, end, end + 0.18)
        ankle = hind[-1] + V((0.041 * s, -0.124, 0)) * step
        ankle.z += 0.071 * sin(pi * step)
        p.knees[s], p.hocks[s] = hind[1], hind[2]
        back_foot(p, s, ankle, V((0, 0, 6 * s * step)), beat(sec, 0, 0.069, 1.512, 1.628))


def star(p, cat, t):
    """An airborne skip with one leading foot and the opposite heel trailing."""
    sec = CLIPS["star"].duration * t
    jump = (clamp(sec / 0.8) * (1 - ease(0.90, 1.08, sec))) ** 0.75
    if not jump:
        return
    s = cat.lead
    p.turn.x += 18 * jump
    p.turn.y += 7.8 * s * jump
    p.face.x -= 6 * jump
    p.face.y -= 8 * s * jump
    p.chest.z += 0.095 * jump
    p.head.z += 0.047 * jump
    if cat.canine:
        # Kick back in a little bounding leap.
        p.turn.x += 11 * jump
        p.turn.y += 4 * s * jump
        p.face.x += 4.8 * jump
        p.head.y -= 0.133 * jump
        p.chest.y -= 0.069 * jump
        p.hip.y += 0.088 * jump
    p.bodyTwist -= 6 * s * jump
    p.attach()
    for hand, _ in SIDES:
        lead = hand == s
        front = V(
            ((0.843 if lead else 0.809) * hand, -0.753 if lead else -0.69, 1.524 if lead else 1.053)
        )
        if cat.canine:
            front = V(
                ((0.714 if lead else 0.612) * hand, -1.017 if lead else -0.883, 1.24 if lead else 1.047)
            )
        start = V((0.307 * hand, -0.502, 0.169))
        tip = mix(start, front, jump)
        tip.y -= 0.126 * sin(pi * jump)
        tip.x += 0.086 * hand * sin(pi * jump)
        p.shoulders[hand] += V((0.073 * hand, -0.044, 0.027)) * jump
        wrist(p, hand, tip, V((-73 if lead else -53, -8 * hand, 19 * hand)) * jump, min(1, jump * 3))
        back = V(((0.514 if lead else 0.683) * hand, 0.29 if lead else 0.709, 0.352 if lead else 0.268))
        if cat.canine:
            back = V(
                ((0.38 if lead else 0.511) * hand, 0.855 if lead else 0.702, 0.456 if lead else 0.299)
            )
        tip = mix(V((0.311 * hand, 0.529, 0.164)), back, jump)
        tip.z += 0.083 * sin(pi * jump)
        back_foot(p, hand, tip, V((27 if lead else 12, 0, 15 * hand)) * jump, min(1, jump * 3))


def hide(p, cat, t):
    """Tuck the chin into a pair of paws and peek over them one at a time."""
    sec = t * CLIPS["duck"].duration
    cover = ease(0.28, 0.754, sec) * (1 - ease(1.551, 1.867, sec))
    if cat.canine:
        # A dog drops its chin between the paws and sneaks a look up.
        rest = beat(sec, 0.044, 0.617, 1.708, 2.057)
        look = beat(sec, 0.968, 1.278, 1.568, 1.935)
        sniff = pulse(sec, 1.101, 1.177, 1.289) + 0.68 * pulse(sec, 1.276, 1.356, 1.471)
        p.chest.y -= 0.111 * rest
        p.head += V(
            (0.127 * cat.lead * look, -0.093 * rest - 0.037 * sniff, -0.104 * cover + 0.041 * sniff)
        )
        p.face.x -= 8 * look + 2 * sniff
        p.gaze.y += 0.69 * look
        p.gaze.z += 0.44 * look
        p.attach()
        for hand, _ in SIDES:
            front = legs(hand)[0]
            lag = 0.092 if hand != cat.lead else 0
            reach = beat(sec, 0.053 + lag, 0.504 + lag, 1.669 + lag, 2.066 + lag)
            tip = mix(front[-1], V((hand * 0.485, -1.216 + 0.71 * lag, 0.169)), reach)
            tip.z += 0.151 * sin(pi * reach)
            toe = V((-27 * sin(pi * reach), 0, 9 * hand * reach))
            p.elbows[hand] = front[1]
            wrist(p, hand, tip, toe, beat(sec, 0, 0.058, 2.135, 2.317))
            p.ears[hand].z += -9 * hand * rest + 17 * hand * look
        return
    if not cover:
        return
    p.chest += V((0, -0.089, 0.101 + 0.052 * beat(sec, 0.946, 1.186, 1.638, 1.816))) * cover
    p.head.y -= 0.042 * cover
    p.head.z -= (0.089 + 0.021 * beat(sec, 0.948, 1.216, 1.649, 1.859)) * cover
    p.attach()
    for hand, _ in SIDES:
        gap = beat(sec, 0.978, 1.166, 1.609, 1.845) if hand > 0 else beat(sec, 1.347, 1.558, 1.665, 1.898)
        open_ = gap * cover
        tip = p.head + V((hand * (0.264 + 0.199 * open_), -0.648 + 0.078 * open_, -0.122 - 0.209 * open_))
        p.shoulders[hand].y -= 0.102 * cover
        wrist(p, hand, tip, V((-73 + 22 * open_, -16 * hand, 14 * hand)), cover)


# Start and end of each support in cycles. Four contacts for a walk,
# two pairs and two brief suspensions in the gallop. On the in-between
# strides the original timing of every planted pad is preserved. Extend
# each contact along its own straight line, replacing a hover in the blends.
TROT = ((0.352, 0.681), (0.435, 0.861), (-0.102, 0.292), (0.156, 0.493))
CANTER = ((0.446, 0.759), (0.417, 0.807), (-0.052, 0.295), (0.078, 0.375))


def crossing(key, t, s, fore):
    """The two cycles have different lengths. Join at the matching speed."""
    index = (0 if fore else 2) + (s < 0)
    start, end = (TROT if key == "trot" else CANTER)[index]
    r = 0.342 if key == "trot" else 0.681
    slow = (0, 0.5, -0.25, 0.25)[index]
    fast = (0.492, 0.422, -0.032, 0.038)[index]
    duty = end - start
    speed = mix(2 * WALK_STEP[1] / WALK_STEP[0], 2 * RUN_STEP[1] / RUN_STEP[0], r)
    mid = 0.5 * (end + start)
    y0 = (-0.552 if fore else 0.56) + WALK_STEP[1] * (2 * (mid - slow) / WALK_STEP[0] - 1)
    y1 = (-0.675 if fore else 0.52) + RUN_STEP[1] * (2 * (mid - fast) / RUN_STEP[0] - 1)
    x = (mix(0.292, 0.255, r) if fore else mix(0.305, 0.315, r)) * s
    phase = (t - start) % 1
    travel = foot_cycle(phase, duty, 0.5 * speed * duty, 0)[0]
    tip = V((x, mix(y0, y1, r) + travel, 0.169 if fore else 0.164))
    # Follow the angle of the ball of the foot out to the contact edge.
    pitch = -0.09 * r * RUN_STEP[1] * (2 * (mid + travel / speed - fast) / RUN_STEP[0] - 1) if fore else 0
    toe = V((pitch, 0, (1 - r) * 1.6 * s))
    return tip, toe, clamp((phase - duty) / (1 - duty))


def follow_through(path):
    """Guide the tip around the bend instead of letting it double back
    on the neighbouring joint as the tail swings into a new direction.
    """
    result = [path[0]]
    for start, end in pairwise(path):
        segment = end - start
        length = max(segment.length, 1.0e-5)
        tangent = segment / length
        if len(result) > 1:
            last = (result[-1] - result[-2]).normalized()
            slow = 0.704 * (1 - ease(0.18, 0.933, tangent.dot(last)))
            tangent = mix(tangent, last, slow).normalized()
        result.append(result[-1] + tangent * clamp(length, 0.114, 0.212))
    return result


def stride(p, a, key, t):
    """Let the trunk carry the gait. Cats place a soft, narrow step under
    the body. Puppies put more lift in the chest and paddle out in front.
    """
    run = key in ("run", "canter")
    tiptoe = key == "tiptoe"
    trot = key == "trot"
    dog = a.canine
    w = tau * t
    side = sin(w - 0.264)
    rear = cos(w - 0.401)
    drive = cos(w - 2.196)
    weight = cos(2 * w - 0.746)
    spring = a.spring
    if run:
        # Extend from the haunches, land on the far forefoot and fold
        # the back under the head to recover. The chin follows late.
        speed = 1 if key == "run" else 0.78
        long = cos(w - 2.283) * speed
        load = cos(2 * w - 0.753)
        impulse = (0.142 * cos(w - 1.763) - 0.051 * load) * speed
        trail = (-0.133 * cos(w - 1.547) + 0.044 * cos(2 * w - 4.118)) * speed
        chest = V((0.043 * side, -0.477 - 0.133 * long, 0.919 + impulse * spring))
        hip = V((-0.038 * side, 0.489 + 0.106 * long, 0.935 + trail * spring))
        head = V(
            (
                0.052 * sin(w - 0.87),
                -0.801 - 0.141 * long,
                1.379 + 0.123 * cos(w - 2.241) * speed - 0.026 * load,
            )
        )
        if dog:
            head += V((0, -0.063, 0.058 + 0.028 * drive))
            chest.z += 0.029 * drive
            hip.x -= 0.029 * side
        p.hip = mix(p.hip, hip, 0.79)
        p.chest = mix(p.chest, chest, 0.81)
        p.head = mix(p.head, head, 0.62 if dog else 0.71)
        p.back.z = mix(p.back.z, 0.052 - 0.121 * long, 0.67)
        p.bodyTwist += 3.4 * cos(w - 0.74)
        p.haunchTwist -= 4.5 * cos(w - 0.56)
        p.face.x += (2.6 if dog else 4.2) - 3.4 * cos(w - 2.547)
        p.gaze.y += 0.48
        p.gaze.z += 0.35
        p.squeeze += 0.029 * cos(w - 4.211)
        lag = w - 2.28
    else:
        # Low on contact, high over the planted paw. The opposite hip
        # clears the flying heel a quarter of a cycle later.
        pace = 0.55 if tiptoe else 1.24 if trot else 1
        spring_ = pace * spring
        footfall = -weight * spring_
        low = 0.062 if tiptoe else 0
        chest = V(
            (
                0.081 * side,
                -0.471 - 0.035 * sin(2 * w),
                0.937 + (0.087 if dog else 0.058) * footfall - low,
            )
        )
        hip = V((0.073 * rear, 0.493 + 0.027 * sin(2 * w - 1.714), 0.891 - 0.047 * footfall - 0.37 * low))
        head = V(
            (
                0.052 * sin(w - 0.672),
                -0.742 - 0.041 * cos(2 * w - 1.366),
                1.416 - (0.065 if dog else 0.028) * cos(2 * w - 1.338) * spring_ - 1.82 * low,
            )
        )
        if dog:
            head += V((0, -0.038, 0.067 + 0.021 * footfall))
            hip.x += 0.036 * rear
        if trot:
            head.y -= 0.072
            hip.y += 0.038
            chest.y -= 0.039
        if tiptoe:
            # Keep the little nose low, shoulders high enough for
            # a deliberate pickup, eyes still on the destination.
            head.y -= 0.074
            p.gaze.y += 0.71
            p.face.x += -3 if dog else 2
        p.hip = mix(p.hip, hip, 0.72)
        p.chest = mix(p.chest, chest, 0.73)
        p.head = mix(p.head, head, 0.683)
        p.back.z += (0.05 if tiptoe else 0.031) + 0.041 * sin(2 * w - 1.772)
        p.bodyTwist += 5.4 * side
        p.haunchTwist += 3.1 * rear
        p.face.y += 3.7 * sin(w - 1.207)
        p.face.z -= 3.5 * sin(w - 1.162)
        p.squeeze += 0.018 * weight * pace
        lag = 2 * w - 1.28
    p.attach()
    # The tip travels after the haunch and softly changes direction.
    swing = 0.099 if run else 0.157 if not dog else 0.083
    arc = (0.103 if run else 0.064) * spring
    p.tail = [
        v + V((-swing * sin(w - 1.817 * u), 0, arc * sin(lag - 1.755 * u))) * u**2
        for i, v in enumerate(p.tail)
        for u in (i / NTAIL,)
    ]
    if not dog:
        p.tail = follow_through(p.tail)
    for s, _ in SIDES:
        flap = sin(lag - 0.631 + s * 0.224)
        if a.name in ("dachshund", "retriever", "dalmatian"):
            p.ears[s] += V((10, -9 * s, 6 * s)) * flap
        else:
            p.ears[s] += V((4.8, 3.4 * s, -2.8 * s)) * flap
        for fore in (True, False):
            step(p, a, key, t, s, fore)


def step(p, a, key, t, s, fore):
    """A folded wrist, then an open pad. The return stroke takes an arc
    under the body. Do not move an established contact, even by a pixel.
    """
    i = 0 if fore else 1
    floor = 0.169 if fore else 0.164
    tip, toe = p.paws[s, i].copy(), p.toes[s, i].copy()
    run = key in ("run", "canter")
    tiptoe = key == "tiptoe"
    if key in ("trot", "canter"):
        new_tip, new_toe, q = crossing(key, t, s, fore)
        if tip.z > floor + 1e-7:
            tip, toe = new_tip, new_toe
    else:
        if run:
            start = (0.492 if s > 0 else 0.422) if fore else (0.968 if s > 0 else 0.038)
            duty = RUN_STEP[0]
        else:
            start = (0 if s > 0 else 0.5) + (0 if fore else 0.75)
            duty = WALK_STEP[0]
        q = clamp(((t - start) % 1 - duty) / (1 - duty))
        if tip.z <= floor + 1e-7:
            q = 0
    tuck = 0.0
    if q:
        # Keep the ankles on different paths as the back feet pass
        # the front in a gallop. The dog steps wider than the cat.
        tuck = beat(q, 0.014, 0.27, 0.392, 0.719)
        open_ = pulse(q, 0.478, 0.719, 0.997)
        lift = sin(pi * q) ** 1.38 * (1 + 0.21 * (1 - 2 * q))
        height = (0.389 if fore else 0.345) if run else (0.289 if fore else 0.247)
        if tiptoe:
            height *= 0.62
        elif key == "trot":
            height *= 1.18
        if a.canine:
            height += 0.027 if a.hound else 0.055
        tip.z = floor + height * (0.68 + 0.32 * a.spring) * lift
        if a.canine:
            tip.x += s * (0.071 if a.hound else 0.041) * lift
            tip.y += (-0.069 if fore else 0.037) * (a.spring * lift)
        else:
            tip.y += (-0.052 if fore else 0.031) * lift
        if fore:
            tip.x += s * ((0.101 if a.canine else 0.006) * lift - (0.079 if run else 0.014) * tuck)
            tip.y += (0.036 if run else 0.074) * tuck - 0.037 * open_
            pitch = (39 if a.canine else 51) * tuck - (29 if a.canine else 19) * open_
        else:
            tip.x += s * ((0.078 if run else 0.019) * lift + (0.037 if a.canine else 0) * open_)
            tip.y += 0.067 * tuck + (0.041 if run else 0.023) * open_
            pitch = (48 if run else 37) * tuck - 12 * open_
        if not tiptoe:
            # At the pass the back foot arrives outside the front
            # wrist. Lift the wrist forward and let the ankle follow.
            if fore:
                fold = beat(q, 0.0, 0.208, 0.255, 0.58)
                if run:
                    tip.x += s * ((-0.042 if a.canine else 0.072) * tuck)
                tip.y -= (0.328 if run else 0.131 if key == "trot" else 0.089) * fold
                tip.z += (0.089 if run else 0.061) * pulse(q, 0.001, 0.19, 0.393)
                pitch -= 21 * fold
            else:
                around = beat(q, 0.411, 0.70, 0.824, 1.0)
                tip.x += s * (0.135 if run else 0.064) * around
                clear = beat(q, 0.398, 0.683, 0.793, 0.998)
                tip.y += (0.387 if run else 0.143 if key == "trot" else 0.088) * clear
                pitch += 11 * around
                toe.z += 6 * s * around
        toe.x = min(pitch, 148 * (tip.z - floor))
        toe.z += (13 if a.canine else 8) * s * lift
    if fore:
        # The scapula glides forward just behind the reaching wrist.
        anchor = p.shoulders[s]
        anchor.y += 0.243 * (tip.y - anchor.y)
        anchor.z += 0.081 * (tip.z - floor) - 0.021 * ease(0.275, 0.601, abs(tip.y - anchor.y))
        wrist(p, s, tip, toe, walking=True)
    else:
        anchor = p.thighs[s]
        anchor.y += 0.205 * (tip.y - anchor.y)
        anchor.z += 0.047 * (tip.z - floor)
        push = ease(-0.247, 0.428, tip.y - anchor.y)
        heel = tip + V(
            (0.017 * s, 0.135 + 0.039 * tuck - 0.061 * push, 0.14 - 0.056 * tuck + 0.052 * push)
        )
        back_foot(p, s, tip, toe, heel=heel)


def collar(p, length=0.669):
    """Keep the base of the neck under the chin on a long reach."""
    neck = p.head - p.chest
    excess = max(0, neck.length - length)
    if excess:
        shift = neck.normalized() * (excess * ease(0, 0.079, excess))
        p.head -= shift * 0.45
        p.chest += shift * 0.55


def on_watch(p, a, key, t):
    """Short attention, then a quieter answer. Let the animal breathe
    between the two. The standing paws are available for a desktop turn.
    """
    w = tau * t
    side = a.lead
    if key in ("idle", "sit"):
        seated_now = key == "sit"
        # Rejoin the reference stance exactly at the breathing seam.
        p.head.z += 0.027 * (0.83 if seated_now else 1) * sin(0.35) * cos(2 * w)
        first = beat(t, 0.021, 0.119, 0.296, 0.458)
        second = beat(t, 0.517, 0.66, 0.814, 0.965)
        if a.canine:
            # The scent reaches the nose before the ears.
            chin = pulse(t, 0.536, 0.644, 0.764)
            huff = sin(w * 7 - 0.49) * p.jaw
            p.chest += V((0.046 * side * first, -0.041 * first, 0.037 * huff - 0.039 * chin))
            p.head += V((0.067 * side * first, -0.051 * first, 0.024 * huff))
            p.face += V((5 * chin, 7 * side * first, -12 * side * second))
            p.ears[-side].z += 23 * side * pulse(t, 0.624, 0.736, 0.836)
            p.gaze.x -= 0.68 * side * pulse(t, 0.545, 0.619, 0.78)
            if seated_now:
                p.lids(max(p.blink[1], 0.63 * pulse(t, 0.685, 0.719, 0.758)))
        else:
            # A deep, quiet breath when the first thought passes.
            inhale = pulse(t, 0.339, 0.484, 0.688)
            breathe = pulse(t, 0.396, 0.548, 0.709)
            p.chest += V((-0.041 * side * second, -0.046 * inhale, 0.054 * inhale))
            p.head += V((-0.056 * side * second, 0, 0.063 * breathe - 0.026 * second))
            p.face.x += -4 * breathe + 4.3 * second
            p.face.y -= side * (5 * inhale - 7 * second)
            p.gaze.z += 0.36 * first + 0.47 * second
            p.back.z += 0.035 * inhale
            p.squeeze -= 0.019 * inhale
            p.ears[-side] += V((9, 11 * side, 18 * side)) * pulse(t, 0.53, 0.664, 0.779)
            if seated_now:
                p.hip.z += 0.023 * inhale
                p.face.z += 16 * side * second
        p.hip.x += 0.033 * side * second
        p.bodyTwist += 4 * side * (first - second)
    elif key == "loading":
        if a.canine:
            # Wait for the throw. A pair of eager, short hops of the chin.
            ask = pulse(t, 0.119, 0.221, 0.367) + 0.91 * pulse(t, 0.598, 0.682, 0.773)
            p.head.z += 0.084 * ask
            p.chest.z += 0.073 * ask
            p.face.z += 8 * side * sin(2 * w)
            p.jaw = (0.51 + 0.17 * cos(6 * w)) * beat(t, 0, 0.19, 0.741, 1)
            for s, _ in SIDES:
                p.ears[s].x += 14 * pulse(t, 0.162, 0.276, 0.403)
        else:
            # Eyes follow the little wheel. Lose patience, reach once
            # and quietly tap the floor while it carries on spinning.
            arc = beat(t, 0.152, 0.286, 0.33, 0.512)
            tap = pulse(t, 0.637, 0.716, 0.798)
            hover = (0.77 + 0.23 * a.spring) * arc
            p.head += V((-0.104 * side * arc, -0.037 * tap, 0.052 * arc - 0.076 * tap))
            p.chest += V((-0.074 * side * arc, 0.014 * tap, 0.068 * arc))
            p.face += V((8 * tap, 14 * side * arc, 6 * side * tap))
            p.gaze.x += 0.49 * cos(3 * w)
            p.ears[-side].z += 19 * side * pulse(t, 0.349, 0.428, 0.513)
            p.paws[side, 0] += V((0.375 * side, -0.314, 0.819)) * hover
            p.toes[side, 0] += V((-71, -6 * side, 16 * side)) * arc
            p.paws[-side, 0] += V((-0.046 * side, -0.076, 0.153)) * tap
            p.toes[-side, 0].x -= 26 * tap
    elif key == "listen":
        first = beat(t, 0.034, 0.229, 0.336, 0.528)
        second = beat(t, 0.396, 0.562, 0.745, 0.951)
        if a.canine:
            p.chest.x -= 0.096 * (first - 0.76 * second)
            p.hip.x -= 0.043 * (first - second)
            p.head.y -= 0.066 * first
            p.jaw = max(p.jaw, 0.49 * pulse(t, 0.586, 0.715, 0.861))
            p.ears[1].x += 14 * pulse(t, 0.072, 0.174, 0.318)
            p.ears[-1].x += 16 * pulse(t, 0.454, 0.583, 0.72)
        else:
            # Pivot on the sound. Keep the raised paw suspended until
            # the other ear has caught up.
            paw = -1 if a.name in ("Poppy", "Chai") else 1
            if paw < 0:
                p.paws[1, 0] = legs(1)[0][-1]
                p.toes[1, 0] = V((0, 0, 0))
            p.chest += V((-0.039 * paw * first, -0.067 * second, -0.073 * first + 0.045 * second))
            p.head += V((-0.12 * second, -0.075 * first, -0.046 * first + 0.073 * second))
            p.face.z -= 19 * second
            p.face.y -= 11 * second
            p.gaze.x -= 1.26 * pulse(t, 0.334, 0.481, 0.716)
            p.paws[paw, 0] += V((0.072 * paw, 0.056, 0.177)) * second
            p.toes[paw, 0].x -= 49 * second
    collar(p, 0.691)
    p.attach()
    active = beat(t, 0, 0.102, 0.882, 1)
    for s, _ in SIDES:
        wrist(p, s, p.paws[s, 0], p.toes[s, 0], active)


def seat(p, a, key, t):
    """Lead with one hip and step the other heel forward to take weight.
    Reverse the order when getting up. Keep two paws down throughout.
    """
    down = key == "lower"
    # Leave the same diagonal available for the in-place turn in Feet.
    side = 1
    take = pulse(t, 0, 0.216, 0.479) if down else pulse(t, 0, 0.26, 0.506)
    release = pulse(t, 0.316, 0.629, 0.93)
    sway = side * (take - release)
    p.chest += V((-0.044 * sway, -0.095 * take, -0.048 * take + 0.039 * release))
    p.hip.x += 0.064 * sway
    p.head += V((-0.065 * sway, -0.071 * take + 0.044 * release, 0.037 * release))
    p.bodyTwist += 5.6 * sway
    p.haunchTwist -= 4.8 * sway
    if a.canine:
        p.jaw = 0.54 * beat(t, 0.119, 0.292, 0.534, 0.79)
        p.ears[-a.lead].x += 14 * release
    else:
        p.back.z += 0.066 * release
        p.face.x -= 5 * release
    collar(p)
    p.attach()
    for s, _ in SIDES:
        lead = s == side
        if down:
            fore = ease(0.178, 0.471, t) if lead else ease(0.488, 0.764, t)
            hind = ease(0.318, 0.623, t) if lead else ease(0.037, 0.306, t)
        else:
            fore = 1 - (ease(0.027, 0.341, t) if lead else ease(0.355, 0.692, t))
            hind = 1 - (ease(0.428, 0.774, t) if lead else ease(0.119, 0.411, t))
        front, back = legs(s)
        roll = sin(pi * fore)
        forepaw = mix(front[-1], V((s * 0.236, -0.43, 0.169)), fore)
        forepaw += V((s * 0.019, -0.039, 0.093 * a.spring)) * roll
        foretoe = V((-18 * roll, 0, 4 * s * fore))
        tuck = sin(pi * hind)
        ankle = mix(back[-1], V((s * 0.415, 0.066, 0.164)), hind)
        ankle += V((s * 0.067, 0, 0.131)) * tuck
        heel = mix(back[2], V((s * 0.398, 0.322, 0.235)), hind)
        heel += V((s * 0.047, 0.025, 0.109)) * tuck
        toe = V((12 * tuck, 0, 25 * s * hind))
        # The paw positions follow their arcs all the way into contact.
        # Ease the elbow and knee into the corresponding rest pose.
        p.paws[s, 0], p.toes[s, 0] = forepaw, foretoe
        p.paws[s, 1], p.toes[s, 1] = ankle, toe
        active = beat(t, 0, 0.163, 0.711, 1)
        wrist(p, s, forepaw, foretoe, active, walking=True)
        back_foot(p, s, ankle, toe, active, heel=heel)


def hold(p, a, key, t):
    """Bring the shoulders to a fixed grip and cup the load between the
    forearms. Neither paw is allowed to leave the actual target.
    """
    up = key == "carry"
    w = tau * t
    tug = 0.5 - 0.5 * cos(2 * w)
    foot = cos(w - 0.452)
    follow = sin(w - 0.76)
    dip = cos(2 * w - 1.083)
    pull = (0.042 if a.canine else 0.027) * tug
    p.hip = V((0.079 * foot, 0.379 + 0.021 * dip, 0.891 + 0.054 * tug))
    if up:
        # Lift from underneath, keeping the chin clear of the paws.
        p.hip.y -= 0.069
        p.hip.z -= 0.067
        p.chest = V((-0.043 * foot, -0.481 + 0.43 * pull, 1.176 + 0.049 * tug))
        p.head = mix(p.head, V((-0.051 * follow, -0.666, 1.751 + 0.061 * dip)), 0.804)
        p.face.x += 4 * dip - 3.6
        p.back.z += 0.078 + 0.021 * dip
    else:
        # Sink onto the elbows. The ribs rock back against the pull
        # while the hand contact stays fixed in its own plane.
        p.chest = V((-0.056 * foot, -0.589 + pull, 0.659 + 0.048 * tug))
        p.head = mix(p.head, V((0.043 * follow, -0.83 + 0.066 * tug, 1.091 + 0.067 * dip)), 0.761)
        p.face.x += 6.1 * dip + 3
        p.back.z += 0.037 * dip
    if a.canine:
        p.chest.y -= 0.039 * (1 - tug)
        p.head.y -= 0.059 * (1 - tug)
        p.face.z += 6 * follow
        p.jaw = (0.42 if up else 0.61) + 0.18 * sin(2 * w - 0.83)
    else:
        p.gaze.z += 0.36 * tug
        p.face.y -= 3 * dip
    p.bodyTwist = -4.1 * foot
    p.haunchTwist = 4.8 * foot
    p.squeeze += 0.027 * dip
    p.attach()
    for s, _ in SIDES:
        support = s * foot
        p.shoulders[s] += V(
            (
                0.037 * s if up else 0.017 * s,
                (-0.126 if up else -0.109) + 0.018 * support,
                -0.026 * support,
            )
        )
        wrist(p, s, p.paws[s, 0], p.toes[s, 0])
        back_foot(p, s, p.paws[s, 1], p.toes[s, 1])
        p.ears[s].x += (7.5 if a.canine else 4.2) * sin(2 * w - 1.707 + s * 0.36)
    if not a.canine:
        p.tail = follow_through(p.tail)


def chase(p, a, t):
    """Cats hook and return the yarn. Puppies nose the ball at each
    crossing and collect it between two short bounding steps.
    """
    w = tau * t
    cross = 0.5 + 0.5 * cos(2 * w)
    alert = sin(w + 0.416)
    high = sin(2 * w - 0.414)
    p.hip.x -= (0.119 if a.canine else 0.072) * sin(w - 0.688)
    p.bodyTwist = -6.1 * sin(w - 0.82)
    p.haunchTwist = 4.7 * cos(w - 0.72)
    if a.canine:
        p.chest += V((0.034 * sin(w), -0.183 + 0.063 * high, -0.067 * cross))
        p.head = mix(
            p.head, V((0.168 * sin(w - 0.12), -0.936 + 0.097 * high, 1.112 - 0.156 * cross)), 0.879
        )
        p.face.x += 12 * cross
        p.jaw *= 1 - 0.81 * cross
    else:
        p.chest += V((-0.069 * sin(w - 0.493), -0.122, -0.057 * high))
        p.head += V((0.034 * alert, -0.114, -0.074 * cross))
        p.gaze.x += 0.317 * alert
        p.gaze.z += 0.44 * cross
        p.face.z += 9 * alert
    p.attach()
    for s, _ in SIDES:
        q = (t + (0.5 if s < 0 else 0)) % 1
        if a.canine:
            flight = pulse(q, 0.023, 0.18, 0.33)
            reach = beat(q, 0.071, 0.237, 0.346, 0.491)
            tip = V((s * (0.356 + 0.115 * flight), -0.679 - 0.494 * reach, 0.169 + 0.246 * flight))
            toe = V((-42 * flight, -7 * s * flight, -9 * s * reach))
        else:
            rise = pulse(q, 0.004, 0.14, 0.244)
            bat = beat(q, 0.099, 0.224, 0.308, 0.472)
            hook = pulse(q, 0.219, 0.329, 0.457)
            off = pulse(q, 0.309, 0.403, 0.487)
            tip = V(
                (
                    s * (0.336 + 0.224 * rise + 0.153 * bat - 0.248 * hook),
                    -0.648 - 0.135 * rise - 0.543 * bat - 0.036 * hook,
                    0.169 + 0.357 * rise + 0.051 * bat + 0.132 * off,
                )
            )
            toe = V((-64 * rise - 18 * off, -11 * s * rise, -33 * s * hook))
        p.shoulders[s].y -= 0.061
        wrist(p, s, tip, toe)
        back_foot(p, s, p.paws[s, 1], p.toes[s, 1])


def rest_yaw(a):
    return -23 if a.canine else -32


def support(a, s, fore, kind):
    """Wrist (or ankle), pad angle and raised heel at a known contact.
    Express it in floor space so the turn of the head and back cannot
    pull a planted pad out from under the animal.
    """
    heel = V((0, 0, 0))
    toe = V((0, 0, 0))
    if kind == "bed":
        if fore:
            if a.canine:
                tip = V((0.31 * s - 0.069, -1.026 + 0.046 * s, 0.169))
                toe.z = 8 * s
            else:
                tip = V((0.222 * s - 0.091, -0.806 + 0.031 * s, 0.169))
                toe.z = 4 + 2 * s
        else:
            tip = V((0.30 * s + 0.08, 0.102, 0.164))
            heel = V((0.344 * s + 0.085, 0.312, 0.236))
            toe.z = 23 * s
        yaw = rest_yaw(a)
        turn = rot(z=yaw)
        tip, heel = turn @ tip, turn @ heel
        toe.z += yaw
    elif kind == "low":
        if fore:
            tip = V((s * 0.344, -0.819, 0.169))
            toe.z = 3 * s
        else:
            tip = V((s * 0.369, 0.207, 0.164))
            heel = V((s * 0.357, 0.434, 0.235))
            toe.z = 17 * s
    elif kind == "sit":
        if fore:
            tip = V((s * 0.236, -0.43, 0.169))
            toe.z = 4 * s
        else:
            tip = V((s * 0.415, 0.066, 0.164))
            heel = V((s * 0.398, 0.322, 0.235))
            toe.z = 25 * s
    elif kind == "stretch":
        tip = V((s * (0.416 if a.canine else 0.373), -1.164, 0.169))
        toe.z = 8 * s
    else:
        front, back = legs(s)
        tip = front[-1] if fore else back[-1]
        heel = back[2]
    return tip, toe, heel


def footsteps(a, s, fore, start, route):
    tip, toe, heel = support(a, s, fore, start)
    for goal, phase, height in route:
        if not phase:
            break
        end, angle, rear = support(a, s, fore, goal)
        tip = mix(tip, end, phase)
        toe = mix(toe, angle, phase)
        heel = mix(heel, rear, phase)
        arc = sin(pi * phase) * height
        tip += V((0.4 * s, -0.22, 1)) * arc
        toe.x += (-158 if fore else 84) * arc
        if not fore:
            heel += V((0.39 * s, 0.22, 0.834)) * arc
    return tip, toe, heel


def step_to(p, a, s, fore, start, route, amount=1):
    tip, toe, heel = footsteps(a, s, fore, start, route)
    yaw = (p.turn.z + 180) % 360 - 180
    back = rot(z=-yaw)
    tip = back @ tip
    toe.z -= yaw
    i = 0 if fore else 1
    p.paws[s, i], p.toes[s, i] = tip, toe
    if fore:
        lead = ease(0.365, 0.771, p.shoulders[s].y - tip.y)
        p.shoulders[s].y -= 0.109 * lead * amount
        wrist(p, s, tip, toe, amount)
    else:
        back_foot(p, s, tip, toe, amount, back @ heel)


def drift_off(p, a, t):
    """Set the elbows down, release one hip, tuck the second paw, sigh."""
    down = beat(t, 0.069, 0.258, 0.387, 0.642)
    lift = pulse(t, 0.226, 0.327, 0.457)
    sigh = pulse(t, 0.634, 0.788, 0.964)
    old = p.turn.z
    p.turn.z = rest_yaw(a) * ease(0.416, 0.893, t)
    p.face.z += 0.74 * (old - p.turn.z)
    p.chest += V((0.058 * a.lead * lift, -0.147 * down, 0.033 * down))
    p.head.y -= 0.079 * down
    p.head.z += 0.071 * lift - 0.027 * sigh
    p.bodyTwist += 4 * a.lead * down
    if a.canine:
        p.head.x += 0.091 * sin(tau * (t - 0.11)) * down
        p.jaw = 0.38 * pulse(t, 0.249, 0.331, 0.416)
    else:
        p.face.y += 9 * a.lead * sigh
        p.lids(max(p.blink[1], 0.74 * pulse(t, 0.295, 0.411, 0.568)))
    p.attach()
    for s, _ in SIDES:
        near = s == a.lead
        fore = [
            ("low", ease(0.05, 0.214, t) if near else ease(0.226, 0.407, t), 0.134),
            ("bed", ease(0.447, 0.619, t) if s < 0 else ease(0.625, 0.816, t), 0.089),
        ]
        hind = [
            ("low", ease(0.257, 0.44, t) if near else ease(0.082, 0.247, t), 0.083),
            ("bed", ease(0.526, 0.696, t) if s > 0 else ease(0.701, 0.86, t), 0.067),
        ]
        amount = ease(0, 0.105, t)
        step_to(p, a, s, True, "sit", fore, amount)
        step_to(p, a, s, False, "sit", hind, amount)


def wake_up(p, a, key, t):
    """Open an eye, draw a breath and press up from the forearms.

    The short response has the same first and last poses. There is no
    stretch or second thought when the mouse really needs to get going.
    """
    rapid = key == "quick"
    old = p.turn.z
    turn = ease(0.027, 0.421, t) if rapid else ease(0.045, 0.263, t)
    p.turn.z = rest_yaw(a) * (1 - turn)
    p.face.z += 0.70 * (old - p.turn.z)
    if rapid:
        stretch = 0
        push = pulse(t, 0.133, 0.362, 0.607)
        watch = beat(t, 0.051, 0.22, 0.417, 0.673)
        p.chest += V((0.041 * a.lead * push, -0.073 * push, 0.059 * push))
        p.head.y -= 0.055 * push
        # One ear catches the change of direction just after the other.
        # The half-second response has no room for a full shake.
        tip = pulse(t, 0.542, 0.733, 0.856) - 0.54 * pulse(t, 0.738, 0.854, 0.998)
        flutter = sin((t - 0.67) * tau * 5.5) * beat(t, 0.625, 0.74, 0.787, 0.99)
        p.face.y += 9 * a.lead * tip - 10 * flutter
        p.face.z += 8 * a.lead * tip - 10 * flutter
        for s, _ in SIDES:
            p.ears[s].y += 16 * flutter - 12 * tip
        p.gaze.z += 0.441 * watch
        p.face.x += 4 * push
        if a.canine:
            p.ears[-1].x += 17 * pulse(t, 0.174, 0.425, 0.702)
        else:
            p.blink[-a.lead] = max(p.blink[-a.lead], 1 - ease(0.071, 0.194, t))
    else:
        stretch = beat(t, 0.306, 0.463, 0.584, 0.747)
        push = pulse(t, 0.116, 0.232, 0.338)
        rise = pulse(t, 0.608, 0.711, 0.862)
        p.chest += V(
            (0.042 * a.lead * push, -0.166 * stretch - 0.062 * push, 0.057 * push + 0.027 * stretch)
        )
        p.head += V((0.087 * a.lead * stretch, -0.083 * stretch, 0.043 * push + 0.086 * rise))
        p.back.z += 0.059 * rise
        p.face.x -= 4 * rise
        p.face.y += 8 * a.lead * stretch
        # A dog shakes the sleep out of its ears. A cat unfurls the
        # spine more slowly, lifting the chin after the shoulders.
        original = sin(tau * 9.2 * (t - 0.752)) * beat(t, 0.752, 0.792, 0.846, 0.918)
        p.face.y -= 9 * original
        p.face.z -= 15 * original
        for s, _ in SIDES:
            p.ears[s].y += 13 * original
        if a.canine:
            p.hip.x += 0.075 * sin(tau * 6 * t) * stretch
            p.face.x -= 7 * stretch
        else:
            chin = pulse(t, 0.671, 0.789, 0.94)
            p.face.x -= 11 * chin
            p.face.y += 12 * a.lead * chin
            p.head.x += 0.092 * a.lead * chin
            p.ears[a.lead].z -= 21 * a.lead * pulse(t, 0.774, 0.854, 0.923)
    collar(p, 0.686)
    p.attach()
    for s, _ in SIDES:
        if rapid:
            fore = [("stand", ease(0.142, 0.472, t) if s > 0 else ease(0.483, 0.788, t), 0.153)]
            hind = [("stand", ease(0.329, 0.675, t) if s > 0 else ease(0.035, 0.319, t), 0.101)]
        else:
            fore = [
                ("low", ease(0.031, 0.148, t) if s > 0 else ease(0.16, 0.266, t), 0.084),
                ("stretch", ease(0.276, 0.388, t) if s > 0 else ease(0.392, 0.486, t), 0.104),
                ("stand", ease(0.567, 0.674, t) if s < 0 else ease(0.677, 0.771, t), 0.136),
            ]
            hind = [("stand", ease(0.262, 0.411, t) if s > 0 else ease(0.091, 0.25, t), 0.115)]
        active = 1 - ease(0.802, 1, t)
        step_to(p, a, s, True, "bed", fore, active)
        step_to(p, a, s, False, "bed", hind, active)


def doze(p, a, key, t):
    """A soft inhale through the ribs, then an ear and the last few
    joints of the tail settle. Nothing on the floor needs to slide.
    """
    w = tau * t
    dream = key == "dream"
    if not dream:
        breath = 0.5 - 0.5 * cos(2 * w + 0.312 * (1 - cos(w)))
        deep = pulse(t, 0.481, 0.714, 0.967)
        sigh = pulse(t, 0.229, 0.415, 0.651)
        p.chest.z += 0.011 * breath
        p.back.z += 0.015 * breath
        p.head.z += 0.016 * deep - 0.006 * sigh
        p.head.x += 0.012 * a.lead * deep
        p.face.y += (0.89 if a.canine else 1.6) * a.lead * deep
        p.ears[-a.lead].z += 13 * a.lead * pulse(t, 0.602, 0.666, 0.744)
        if a.canine:
            p.ears[a.lead].x += 5.7 * sigh
            p.face.x -= 0.51 * deep
        else:
            p.squeeze += 0.015 * sigh
            p.ears[a.lead].x -= 9 * pulse(t, 0.101, 0.196, 0.376)
    else:
        first = beat(t, 0.125, 0.214 + 0.077 * (1 - a.spring), 0.346, 0.439)
        second = beat(t, 0.488, 0.536, 0.649, 0.763)
        sigh = pulse(t, 0.711, 0.828, 0.951)
        p.head.x -= a.lead * 0.063 * first
        p.head.z += 0.069 * first + 0.043 * second
        p.face.y -= 8 * a.lead * first
        p.ears[a.lead].z += 16 * second
        p.squeeze += 0.031 * sigh
    p.lids(1)
    p.attach()
    for s, _ in SIDES:
        step_to(p, a, s, True, "bed", [])
        step_to(p, a, s, False, "bed", [])
        if not dream:
            continue
        if a.canine:
            # A muffled bark, a pause, then two bursts of running.
            chase = first + second
            phase = tau * (7.5 * t + 1.63 * t**2) + (0 if s > 0 else pi)
            lift = (0.5 - 0.5 * cos(phase)) * chase
            pull = V(
                (s * 0.079 * lift, (0.151 - 0.204 * sin(phase)) * chase, 0.208 * lift + 0.047 * chase)
            )
            toe = V((-31 * lift, 0, 9 * s * lift))
        else:
            # Almost catch something with one paw, then try again
            # with just the tip of the other. The eyes stay shut.
            catch = (first if s == a.lead else 0.66 * second) * (0.57 + 0.43 * a.spring)
            reach = pulse(t, 0.213, 0.299, 0.395) if s == a.lead else 0.64 * pulse(t, 0.506, 0.623, 0.701)
            pull = V((s * 0.329 * catch, -0.097 * reach, 0.324 * catch + 0.109 * reach))
            toe = V((-74 * catch, -9 * s * reach, 15 * s * catch))
        wrist(p, s, p.paws[s, 0] + pull, p.toes[s, 0] + toe)


def around(p, s, fore, enter, leave, lift=1, direction=1, turns=1):
    """Small steps around a point. When a paw is down, undo the body's
    rotation at that pad. World position AND direction then stay fixed.

    One diagonal gets a short placing step before the turn. The other
    diagonal makes the same adjustment at the end. Alternate the two
    pairs five times in between, with a forepaw leading the heel.
    """
    i = 0 if fore else 1
    first = (s == direction) == fore
    delay = 0.009 if turns > 1 else 0.025
    lag = 0 if fore else delay
    count = 5 * turns
    turn = abs(p.turn.z) / 72
    home = legs(s)[i][-1]
    ready = V(((0.411 if fore else 0.397) * s, -0.493 if fore else 0.468, home.z))
    # A beat consists of a lift, a short arc, and a soft touchdown.
    if first:
        step = min(count - 1, max(0, int(turn)))
        start = step + delay + lag
        old = 0 if step == 0 else step - 0.25
        new = step + 0.75
    else:
        step = min(count - 1, max(0, int(turn - 0.5)))
        start = step + 0.5 + delay + lag
        old = 0.25 * enter if step == 0 else step + 0.25
        new = min(count, step + 1.25)
    f = ease(start, start + (0.474 if turns > 1 else 0.443), turn)
    stance = mix(old, new, f)
    raised = sin(pi * f)
    size = 1.0
    if first:
        size = ease(0, 1, f) if step == 0 else 1 - leave
        stance = mix(stance, count, leave)
        raised += 0.61 * sin(pi * leave)
    else:
        size = enter if step == 0 else 1 - ease(0, 1, f) if step == count - 1 else 1.0
        raised += 0.57 * sin(pi * enter)
    delta = (stance - turn) * 72 * direction
    tip = rot(0, 0, delta) @ mix(home, ready, size)
    tip.x += s * 0.047 * raised
    tip.z += (0.206 if fore else 0.161) * raised * lift
    toe = V(((12 if fore else 16) * raised, 2 * raised * s, delta))
    return tip, toe


def circle(p, a, t):
    """A sleepy, backward turn. A cat finds the warm hollow in the bed.
    A dog follows its nose all the way around before lying down.
    """
    w = tau * t
    up = beat(t, 0.027, 0.167, 0.779, 0.953)
    feet = beat(t, 0.019, 0.145, 0.831, 0.978)
    phase = steady(t, 0.165, 0.656, 0.119)
    p.turn.z = rest_yaw(a) * (1 - feet) - 360 * phase
    walk = beat(t, 0.166, 0.252, 0.666, 0.783)
    weight = sin(5 * tau * phase - 0.536) * walk
    sniff = (pulse(t, 0.201, 0.304, 0.389) + 0.8 * pulse(t, 0.472, 0.57, 0.699)) * a.canine
    breath = sin(2 * w - 0.486) * up
    p.hip = mix(p.hip, V((0.055 * weight, 0.457, 0.839 + 0.023 * breath)), up)
    p.chest = mix(p.chest, V((-0.059 * weight, -0.457 - 0.04 * sniff, 0.782 - 0.049 * sniff)), up)
    p.head = mix(
        p.head,
        V((-0.072 - 0.059 * weight, -0.772 - 0.091 * sniff, 1.182 - 0.161 * sniff + 0.032 * breath)),
        0.86 * up,
    )
    p.back.z += 0.073 * up
    p.bodyTwist -= 4.3 * weight
    p.haunchTwist += 4 * weight
    p.face.z -= (7 if a.canine else 23) * walk
    p.face.x += 6 * sniff
    p.squeeze += 0.017 * breath
    if not a.canine:
        p.lids(1 - 0.38 * up + 0.38 * pulse(t, 0.463, 0.589, 0.68))
        p.ears[-a.lead].x -= 13 * pulse(t, 0.103, 0.23, 0.39)
    p.attach()
    for s, _ in SIDES:
        for fore in (True, False):
            if t < 0.147:
                if fore:
                    f = ease(0.024, 0.091, t) if s > 0 else ease(0.094, 0.146, t)
                else:
                    f = ease(0.054, 0.131, t) if s > 0 else ease(0.004, 0.051, t)
                step_to(p, a, s, fore, "bed", [("stand", f, 0.142 if fore else 0.099)])
            elif t > 0.83:
                if fore:
                    f = ease(0.882, 0.969, t) if s > 0 else ease(0.831, 0.88, t)
                else:
                    f = ease(0.842, 0.928, t) if s > 0 else ease(0.932, 0.986, t)
                step_to(p, a, s, fore, "stand", [("bed", f, 0.113 if fore else 0.088)])
            else:
                ready = ease(0.147, 0.193, t)
                home = ease(0.754, 0.829, t)
                tip, toe = around(p, s, fore, ready, home, 0.71 + 0.097 * a.spring, direction=-1)
                if fore:
                    wrist(p, s, tip, toe)
                else:
                    back_foot(p, s, tip, toe)
                    p.hocks[s] = mix(p.hocks[s], legs(s)[1][2], 1 - beat(t, 0.147, 0.188, 0.764, 0.83))


def belly(p, a, t):
    """Forearms relax over the chest, the hind knees stay loose. Soft
    little extensions interrupt the long stretch on the back. Coordinates
    are still local to the animal, so the pads lift toward negative Z.
    """
    sec = CLIPS["belly"].duration * t
    over = beat(sec, 0.25, 1.15, 7.65, 8.7)
    rest = beat(sec, 1.28, 2.1, 7.1, 7.83)
    breath = 0.5 - 0.5 * cos(tau * sec / 2.4)
    reach = pulse(sec, 0.679, 1.394, 2.274)
    soft = pulse(sec, 5.476, 6.625, 7.694)
    p.back.z -= 0.046 * breath * over
    p.turn.y += (2.3 * sin(tau * t * 2) - 4 * soft) * rest
    p.face.y += 6 * a.lead * soft
    p.face.z += 7 * a.lead * reach
    if a.canine:
        chase = beat(sec, 3.017, 3.616, 4.079, 4.777) + 0.63 * beat(sec, 5.354, 5.796, 6.377, 7.046)
        p.jaw = (0.26 + 0.39 * chase + 0.072 * breath) * over
        p.ears[-a.lead].z += 13 * chase
    else:
        p.jaw = 0.41 * pulse(sec, 1.294, 1.597, 1.897)
        p.ears[a.lead].y += 11 * a.lead * pulse(sec, 4.23, 4.44, 4.78)
    p.attach()
    for s, _ in SIDES:
        start, toe, _ = support(a, s, True, "bed")
        ankle, angle, heel = support(a, s, False, "bed")
        undo = rot(z=-rest_yaw(a))
        start, ankle, heel = undo @ start, undo @ ankle, undo @ heel
        toe.z -= rest_yaw(a)
        angle.z -= rest_yaw(a)
        slide = ease(0.365, 0.771, p.shoulders[s].y - start.y)
        p.shoulders[s].y -= 0.109 * slide * (1 - over)
        if a.canine:
            phase = tau * (2.28 * sec + 0.27 * sin(sec)) + (0 if s == a.lead else pi)
            tap = sin(phase) * chase
            relax = cos(phase) * chase
            paw = V((0.108 * s, -0.273 + 0.154 * tap, -0.547 - 0.128 * reach - 0.118 * relax))
            foot = V((0.337 * s, 0.169 - 0.194 * tap, -0.604 - 0.083 * reach + 0.095 * relax))
            fold = V((43 + 22 * tap, 8 * s, 11 * s))
            roll = V((23 - 17 * tap, 7 * s, 14 * s))
        else:
            catch = pulse(sec, 2.123, 2.902, 3.907) if s == a.lead else pulse(sec, 3.668, 4.291, 4.853)
            kick = pulse(sec, 4.11, 4.391, 4.745) if s != a.lead else pulse(sec, 5.899, 6.188, 6.578)
            paw = V(
                (
                    (0.052 + 0.134 * catch) * s,
                    -0.169 - 0.153 * reach - 0.116 * catch,
                    -0.526 - 0.168 * reach - 0.129 * catch + 0.067 * soft,
                )
            )
            foot = V(
                ((0.257 + 0.094 * kick) * s, 0.139 + 0.156 * kick, -0.577 - 0.121 * reach - 0.113 * kick)
            )
            fold = V((55 + 17 * reach - 21 * catch, -6 * s, -12 * s))
            roll = V((17 + 21 * kick, 9 * s, 14 * s))
        paw.y += 0.032 * sin(tau * (t * 2.3 + 0.031 * s))
        paw.z -= 0.027 * breath
        high = p.shoulders[s] + paw
        wrist(p, s, mix(start, high, over), mix(toe, fold, over))
        kick = p.thighs[s] + foot
        bend = kick + V((0.015 * s, 0.112, 0.157))
        back_foot(p, s, mix(ankle, kick, over), mix(angle, roll, over), heel=mix(heel, bend, over))


def hunt(p, a, t):
    """Three turns after a disappearing tip. The nose rounds the
    corner first, the ears catch up and the paws do the work.
    """
    w = tau * t
    progress = steady(t, 0.154, 0.714, 0.085)
    progress += 0.0041 * sin(3 * tau * progress)
    p.turn.z = 1080 * progress
    p.pivot = V((0, 0, 0))
    ready = ease(0.131, 0.164, t)
    home = ease(0.798, 0.832, t)
    up = beat(t, 0.046, 0.128, 0.826, 0.954)
    run = beat(t, 0.129, 0.247, 0.687, 0.817)
    rock = sin(15 * tau * progress - 0.317) * run
    look = pulse(t, 0.015, 0.106, 0.194)
    crouch = pulse(t, 0.095, 0.158, 0.264)
    coast = pulse(t, 0.688, 0.79, 0.86)
    blink = pulse(t, 0.786, 0.822, 0.873)
    slip = sin(3 * tau * progress - 0.52) * run
    p.hip = mix(p.hip, HIP + V((0.063 * run - 0.029 * rock, -0.061, -0.08 * run - 0.047 * crouch)), up)
    p.chest = mix(
        p.chest, CHEST + V((0.145 * run + 0.031 * rock, 0.033, -0.104 * run - 0.116 * crouch)), up
    )
    head = HEAD + V(
        (
            0.391 * run + 0.17 * look + 0.045 * slip,
            0.17 * run,
            -0.111 * run - 0.168 * crouch + 0.051 * slip,
        )
    )
    p.head = mix(p.head, head, up)
    p.face = mix(p.face, V((4 - 5 * slip, 15 * run + 8 * coast, 66 * run + 62 * look)), up)
    p.bodyTwist = 12 * run + 4.1 * rock - 7.4 * coast
    p.haunchTwist = -4 * rock
    p.back = mix(p.back, V((-0.066 * run, 0, 0.053 * run)), up)
    p.tailRoot = mix(p.tailRoot, V((0, 0.329, 0.007 if a.hound else 0.117)), up)
    p.lids(max(p.blink[1], blink))
    p.gaze.z = max(p.gaze.z, run)
    if a.canine:
        # The ears fly out and take an extra beat to fall back in.
        pant = beat(t, 0.736, 0.828, 0.911, 0.993)
        p.jaw = 0.67 * run + (0.60 + 0.21 * cos(11 * w)) * pant
        p.head.z -= 0.068 * run
        p.face.z += (11 if a.name == "corgi" else 5) * run
    else:
        p.jaw = 0.39 * run + 0.64 * pulse(t, 0.853, 0.895, 0.934)
        p.face.x += 8 * blink
        p.face.y -= 7 * a.lead * blink
    collar(p, 0.692)
    p.attach()
    for s, _ in SIDES:
        p.ears[s] += V(
            ((17 if a.canine else 5) * run, 7 * s * slip, (-23 if a.canine else -14) * run + 17 * coast)
        )
        active = beat(t, 0, 0.072, 0.918, 1)
        for fore in (True, False):
            if t < 0.13:
                f = ease(0.032, 0.081, t) if (s > 0) == fore else ease(0.083, 0.129, t)
                step_to(p, a, s, fore, "sit", [("stand", f, 0.12)], active)
            elif t > 0.833:
                f = ease(0.835, 0.898, t) if (s < 0) == fore else ease(0.90, 0.965, t)
                step_to(p, a, s, fore, "stand", [("sit", f, 0.109)], active)
            else:
                tip, toe = around(p, s, fore, ready, home, 0.641 + 0.112 * a.spring, turns=3)
                if fore:
                    wrist(p, s, tip, toe)
                else:
                    back_foot(p, s, tip, toe)


def stretch(p, a, t):
    """Send the hips up and away from the hands. Leave the paws down
    until the chest starts to come back, then pick them up one by one.
    """
    dip = beat(t, 0.169, 0.438, 0.642, 0.847)
    return_ = pulse(t, 0.635, 0.761, 0.883)
    shoulder = pulse(t, 0.251, 0.421, 0.541) - pulse(t, 0.441, 0.563, 0.681)
    p.hip.y -= 0.098 * dip
    p.chest += V((0.051 * a.lead * shoulder, -0.187 * dip, 0.032 * dip))
    p.head += V((0.073 * a.lead * shoulder, -0.104 * dip, 0.042 * return_))
    p.bodyTwist += 6 * a.lead * shoulder
    if a.canine:
        p.face.y += 7.1 * shoulder
        p.jaw = max(p.jaw, 0.53 * pulse(t, 0.621, 0.742, 0.841))
        p.ears[a.lead].x -= 19 * return_
    else:
        p.head.x += 0.074 * a.lead * return_
        p.face.x -= 9.3 * return_
        p.back.z += 0.057 * return_
        p.gaze.z += 0.39 * return_
    collar(p)
    p.attach()
    for s, _ in SIDES:
        near = s == a.lead
        fore = [
            ("stand", ease(0.069, 0.149, t) if near else ease(0.153, 0.238, t), 0.092),
            ("stretch", ease(0.243, 0.351, t) if near else ease(0.356, 0.468, t), 0.149),
            ("stand", ease(0.625, 0.729, t) if not near else ease(0.734, 0.829, t), 0.124),
            ("sit", ease(0.831, 0.906, t) if near else ease(0.909, 0.99, t), 0.075),
        ]
        hind = [
            ("stand", ease(0.024, 0.125, t) if not near else ease(0.134, 0.251, t), 0.112),
            ("sit", ease(0.797, 0.884, t) if not near else ease(0.893, 0.979, t), 0.096),
        ]
        active = beat(t, 0, 0.114, 0.907, 1)
        step_to(p, a, s, True, "sit", fore, active)
        step_to(p, a, s, False, "sit", hind, active)
        if a.canine and not near:
            # A long push through the heel, just before bounding back.
            foot = pulse(t, 0.413, 0.533, 0.642)
            tip = p.paws[s, 1] + V((s * 0.079, 0.243, 0.17)) * foot
            back_foot(p, s, tip, V((32, 0, 8 * s)) * foot, foot)


def yawn(p, a, t):
    """One elbow opens to give the ribs room. Hold the planted paw
    throughout the yawn and swallow twice before the eyes fully open.
    """
    side = 1 if a.canine else a.lead
    reach = beat(t, 0.092, 0.301, 0.61, 0.839)
    arch = pulse(t, 0.243, 0.461, 0.706)
    end = pulse(t, 0.69, 0.796, 0.906)
    p.chest += V((-0.047 * side * reach, -0.086 * reach, -0.027 * end))
    p.head.x += 0.074 * side * end
    p.face.y += (6.3 * end - 8 * arch) * side
    if a.canine:
        p.ears[-side].x += 16 * end
        p.face.z += 9 * arch
    else:
        p.face.x += 7 * pulse(t, 0.676, 0.769, 0.866)
        p.blink[side] = max(p.blink[side], 0.81 * pulse(t, 0.782, 0.832, 0.899))
    p.attach()
    for s, _ in SIDES:
        tip, toe, _ = support(a, s, True, "sit")
        if s == side:
            lift = sin(pi * reach)
            tip += V((s * 0.115, -0.428 if a.canine else -0.332, 0)) * reach
            tip.z += 0.159 * lift
            toe.x -= 31 * lift
            p.shoulders[s].y -= 0.088 * reach
        p.paws[s, 0], p.toes[s, 0] = tip, toe
        wrist(p, s, tip, toe, beat(t, 0, 0.12, 0.874, 1))


def scratch(p, a, t):
    """Lower the ear to a folded hind leg. Three paws stay planted
    through the rapid strokes, the pause and the little final shake.
    """
    up = beat(t, 0.035, 0.217, 0.749, 0.937)
    first = beat(t, 0.174, 0.252, 0.414, 0.486)
    again = beat(t, 0.478, 0.548, 0.694, 0.771)
    rate = 17.1 if a.canine else 14.6
    phase = tau * (rate * t + 0.139 * sin(tau * 2 * t) + 0.42 * (a.spring - 1))
    rub = sin(phase) * (first + again)
    ring = sin(phase - 0.913) * (first + 0.79 * again)
    shake = sin(tau * (7.31 if a.canine else 4.58) * (t - 0.837)) * beat(t, 0.844, 0.881, 0.938, 1)
    p.turn.z = 0
    p.hip += V((0.078, 0.014, 0.053)) * up
    p.chest += V((0.089, -0.039, -0.067)) * up
    p.head += V((0.084, -0.037, -0.139)) * up
    p.face.y += 7 * up + 3 * rub
    p.face.z -= 14 * up
    p.face.x += 6 * sin(pi * up)
    p.jaw = (0.58 if a.canine else 0.32) * up + 0.098 * rub
    p.ears[1] += V((8 * ring, -14 * up + 7 * ring, -8 * rub))
    p.ears[-1].x += 8 * ring
    p.ears[-1].z += (24 if a.canine else 12) * shake
    p.attach()
    active = beat(t, 0, 0.121, 0.836, 1)
    for s, _ in SIDES:
        front, toe, _ = support(a, s, True, "sit")
        wrist(p, s, front, toe, active)
    # Raise the knee first. The ankle circles around the outside
    # of the arm and taps the cheek at the base of the ear.
    ankle, angle, _ = support(a, 1, False, "sit")
    knee_at_rest = p.knees[-1].copy()
    knee_at_rest.x *= -1
    heel = p.hocks[-1].copy()
    heel.x *= -1
    floppy = a.name in ("retriever", "dachshund", "dalmatian")
    point = V((0.746, -0.164, 0.105)) if floppy else V((0.642, -0.123, 0.141))
    tap = p.head + rot(*p.face) @ point + V((0.021, -0.019, 0.079)) * rub
    knee = V((0.561 + 0.037 * ring, -0.045, 0.694 + 0.039 * rub))
    high = tap + V((0.072, 0.084, -0.168))
    out = sin(pi * up)
    p.paws[1, 1] = mix(ankle, tap, up) + V((0.216, 0.056, 0.034)) * out
    p.toes[1, 1] = mix(angle, V((-63 + 9 * rub, 16, 8)), up)
    p.knees[1] = mix(knee_at_rest, knee, up) + V((0.088, 0, 0.081)) * out
    p.hocks[1] = mix(heel, high, up) + V((0.181, -0.037, -0.021)) * out


def wash(p, a, t):
    """Two licks. Draw the damp mitten up the cheek, over the brow,
    then back over the ear. The cheek follows the paw on its way down.
    """
    hand = a.lead
    up = beat(t, 0.042, 0.217, 0.809, 0.984)
    lick = pulse(t, 0.175, 0.276, 0.352) + 0.79 * pulse(t, 0.336, 0.418, 0.523)
    brush = beat(t, 0.386, 0.532, 0.551, 0.681) + 0.85 * pulse(t, 0.676, 0.761, 0.886)
    trail = pulse(t, 0.526, 0.619, 0.728) + 0.61 * pulse(t, 0.746, 0.817, 0.937)
    p.head.x = hand * (0.088 * brush + 0.043 * trail - 0.025 * up)
    p.head.z -= 0.06 * lick + 0.083 * trail
    p.face.y = 4 + hand * (-13 * up + 18 * brush + 7 * trail)
    p.face.z = 6 + hand * (9 * up - 15 * brush)
    p.hip.z += 0.049 * up
    p.chest += V((-0.049 * hand, -0.09, -0.063)) * up
    p.jaw = 0.94 * lick
    p.ears[hand] += V((-13, 19 * hand, -11 * hand)) * trail
    p.bodyTwist -= 6 * hand * up
    p.attach()
    for s, _ in SIDES:
        tip, toe, _ = support(a, s, True, "sit")
        if s == hand:
            palm = V((0.109 * s, -0.653, -0.383 + 0.064 * lick))
            cheek = V((0.476 * s, -0.465, 0.044 + 0.072 * brush))
            goal = p.head + rot(*p.face) @ mix(palm, cheek, brush)
            tip = mix(tip, goal, up) + V((0.165 * s, -0.092, 0)) * sin(pi * up)
            toe = mix(toe, V((-76 + 18 * brush, -11 * s, (-17 + 21 * brush) * s)), up)
            p.shoulders[s] += V((0.061 * s * brush, -0.129, 0.041 + 0.136 * brush)) * up
        p.paws[s, 0], p.toes[s, 0] = tip, toe
        wrist(p, s, tip, toe, beat(t, 0, 0.108, 0.863, 1))


def knead(p, a, t):
    """A slow press into a soft spot. The other wrist peels up
    and curls back under the chin. No scraping along the floor.
    """
    work = beat(t, 0.098, 0.191, 0.816, 0.911)
    w = tau * 7 * t
    nod = pulse(t, 0.204, 0.324, 0.425) + 0.78 * pulse(t, 0.632, 0.732, 0.824)
    p.head += V((0, -0.077 * nod, -0.093 * nod))
    p.face.x += 4 * nod
    p.back.z += 0.052 * work
    p.chest.z += 0.028 * work
    p.hip.z += 0.056 * beat(t, 0.007, 0.112, 0.914, 0.998)
    p.attach()
    for s, _ in SIDES:
        home, angle, _ = support(a, s, True, "sit")
        ready = beat(t, 0.031, 0.121, 0.837, 0.922) if s > 0 else beat(t, 0.121, 0.204, 0.922, 0.995)
        angle.z += 3 * s * ready
        lift = max(0, s * sin(w)) ** 1.52 * work
        arc = sin(pi * ready)
        tip = home + V((0.036 * s, -0.258, 0)) * ready
        tip += V((0.059 * s, 0.098 * cos(w) * s - 0.036, 0.292 * a.spring)) * lift
        tip.z += 0.077 * arc
        angle.x -= 56 * lift + 12 * arc
        p.paws[s, 0], p.toes[s, 0] = tip, angle
        wrist(p, s, tip, angle, beat(t, 0, 0.099, 0.892, 1))
        back, toe, heel = support(a, s, False, "sit")
        p.paws[s, 1], p.toes[s, 1], p.hocks[s] = back, toe, heel


def dig(p, a, t):
    """Throw loose ground behind the paws. Raise both shoulders on
    the backswing and stop to sniff before the final energetic scoop.
    """
    first = beat(t, 0.143, 0.201, 0.554, 0.617)
    last = beat(t, 0.704, 0.748, 0.807, 0.856)
    work = first + last
    w = tau * 8 * t
    sniff = pulse(t, 0.541, 0.643, 0.746)
    p.head.x -= 0.056 * a.lead * sniff
    p.chest.y -= 0.119 * work + 0.037 * sniff
    p.hip.z -= 0.036 * work
    p.bodyTwist = -9 * sin(w) * work
    p.haunchTwist = 3 * sin(w - 0.842) * work
    p.attach()
    for s, _ in SIDES:
        active = beat(t, 0, 0.096, 0.949, 1)
        lift = beat(t, 0.009, 0.072, 0.858, 0.918) if s > 0 else beat(t, 0.076, 0.142, 0.922, 0.991)
        step_to(p, a, s, False, "sit", [("stand", lift, 0.129)], active)
        ready = beat(t, 0.116, 0.201, 0.77, 0.858) if s > 0 else beat(t, 0.034, 0.113, 0.864, 0.966)
        tip, angle, _ = support(a, s, True, "sit")
        tip = mix(tip, V((0.324 * s, -0.815, 0.169)), ready)
        tip.z += 0.111 * sin(pi * ready)
        reach = 0.5 + 0.5 * s * cos(w)
        swing = max(0, -s * sin(w)) ** 1.52
        rake = max(0, s * sin(w)) ** 1.23
        goal = V(
            (
                (0.337 + 0.073 * swing) * s,
                -0.382 - 0.769 * reach,
                0.169 + 0.281 * a.spring * swing + 0.032 * rake,
            )
        )
        tip = mix(tip, goal, work)
        angle = mix(angle, V((37 * swing + 5 * rake, -6 * s * swing, 6 * s)), work)
        p.paws[s, 0], p.toes[s, 0] = tip, angle
        wrist(p, s, tip, angle, active)


def shake_off(p, a, t):
    """The wet shake travels down the back. Brace all four paws
    before the ears start flapping and let the ears settle last.
    """
    w = tau * (4.5 * t + 0.55 * t * t)
    braced = beat(t, 0.034, 0.198, 0.743, 0.959)
    toss = beat(t, 0.115, 0.226, 0.658, 0.87)
    p.chest += V((0, -0.211, -0.067)) * braced
    p.hip += V((0, 0.171, 0.3)) * braced
    p.head += V((0, -0.419, -0.208)) * braced
    p.haunchTwist += 11.5 * sin(w - 1.837) * toss
    p.back.x -= 0.085 * sin(w - 0.542) * toss
    p.tailRoot.z += (0.109 if a.hound else 0.219) * braced
    p.jaw = 0.49 * pulse(t, 0.824, 0.894, 0.961)
    p.attach()
    for s, _ in SIDES:
        reach = beat(t, 0.044, 0.128, 0.747, 0.854) if s > 0 else beat(t, 0.129, 0.217, 0.861, 0.962)
        back = beat(t, 0.12, 0.207, 0.862, 0.95) if s > 0 else beat(t, 0.018, 0.113, 0.74, 0.854)
        active = beat(t, 0, 0.106, 0.89, 1)
        step_to(p, a, s, True, "sit", [("stand", reach, 0.11)], active)
        step_to(p, a, s, False, "sit", [("stand", back, 0.112)], active)
        p.ears[s].z += 13 * sin(w - 0.843) * toss
        p.ears[s].y += 12 * s * pulse(t, 0.817, 0.901, 0.986)


def typing(p, a, t):
    """Two independent lifts. Down, left and right are the three
    poses added together as the real typing rhythm changes.
    """
    left = pulse(t, 0.0, 0.25, 0.50)
    right = pulse(t, 0.50, 0.75, 1.0)
    side = left - right
    p.hip.z += 0.081
    p.chest += V((-0.027 * side, -0.041, 0.023 + 0.016 * (left + right)))
    p.head.y -= 0.049
    p.face.x -= 3 * (left + right)
    p.back.z += 0.039 * (left + right)
    p.attach()
    for s, _ in SIDES:
        up = left if s > 0 else right
        tip = V((s * 0.20, -0.86, 0.245))
        if a.canine:
            # A heavier slap of the pad, with the ears flying back.
            tip += V((0.178 * s, -0.017, 0.508 + 0.056 * a.spring)) * up
            toe = V((4 - 41 * up, -6 * s * up, s * (9 * up - 4)))
            p.ears[s].x += 13 * up
        else:
            # Curl the wrist above the key before setting the toes down.
            tip += V((0.137 * s, 0.122, 0.479 + 0.071 * a.spring)) * up
            toe = V((4 - 62 * up, -11 * s * up, -s * (11 * up + 4)))
            p.ears[s].z -= 15 * s * up
        p.shoulders[s].y -= 0.072 * (1 - up)
        wrist(p, s, tip, toe)


def rhythm(p, a, t):
    """The ears arrive on the offbeat. Weight stays over the sitting
    hip when both eyes close and one paw starts to keep time.
    """
    w = tau * t
    swing = sin(w)
    lift = 0.5 - 0.5 * cos(2 * w)
    nod = sin(2 * w - 0.433)
    p.hip.x += 0.041 * sin(w - 0.953)
    p.hip.z += 0.041 + 0.017 * nod
    p.chest.x += 0.061 * swing
    p.chest.z += 0.027 * cos(2 * w)
    p.back.z += 0.031 * lift
    p.face.z += 9 * sin(w - 0.423)
    if a.canine:
        p.head.z += 0.058 * cos(2 * w - 0.64)
        p.lids(0.23 + 0.77 * (0.5 + 0.5 * nod) ** 1.7)
        p.jaw = 0.626 + 0.151 * nod
    else:
        p.head.z -= 0.038 * nod
        p.face.y -= 6.2 * sin(w + 0.768)
        p.jaw *= 0.39
    collar(p)
    p.attach()
    for s, _ in SIDES:
        beat_ = max(0, -s * swing) ** 1.58
        tip, toe, _ = support(a, s, True, "sit")
        tip += V((0.132 * s, -0.123 if a.canine else -0.079, 0.316 * a.spring)) * beat_
        toe.x -= (36 if a.canine else 58) * beat_
        p.ears[s].x += 8.2 * sin(2 * w - 1.17 + 0.19 * s)
        wrist(p, s, tip, toe)


def wobble(p, a, t):
    """Let the head follow the shoulders, then let the ear tips
    carry on after the chest stops. This is also an additive cue.
    """
    w = tau * (2.37 * t - 0.337 * t**2)
    active = beat(t, 0.0, 0.132, 0.354, 1)
    wave = sin(w) * active
    catch = sin(w - 0.773) * active
    late = sin(w - 1.427) * active
    p.hip = HIP + V((-0.092 * wave, 0.017 * catch, -0.058 * wave**2))
    p.chest = CHEST + V((0.149 * wave, -0.054 * active, -0.064 * catch**2))
    p.head = HEAD + V(((0.257 if a.canine else 0.302) * catch, -0.044 * active, -0.094 * wave**2))
    p.face = V((-4 + 5 * wave**2, -2 + (16 if a.canine else 21) * catch, -5 - 12 * wave))
    p.gaze.x = -0.91 * wave
    p.bodyTwist = 11 * wave
    p.haunchTwist = -4 * wave
    p.lids(beat(t, 0.121, 0.20, 0.267, 0.382))
    p.attach()
    for s, _ in SIDES:
        touch = pulse(t, 0.027, 0.195, 0.374) if s > 0 else pulse(t, 0.315, 0.476, 0.674)
        tip = legs(s)[0][-1] + V((0.112 * s, 0.072, 0.129)) * touch
        p.paws[s, 0] = tip
        wrist(p, s, tip, V((-28 * touch, 0, 7 * s * touch)), beat(t, 0, 0.077, 0.814, 1))
        p.ears[s].y += 29 * sin(tau * 2.61 * t - 1.42) * beat(t, 0, 0.132, 0.42, 1) - 22 * late
        p.ears[s].z += (16 if a.canine else 9) * late
        back_foot(p, s, p.paws[s, 1], p.toes[s, 1], active)


def peeking(p, a, t):
    """Ears first, then eyes. One wrist stays hooked over the lip
    while the other tries to get a little more height.
    """
    up = beat(t, 0.121, 0.253, 0.799, 0.906)
    look = beat(t, 0.244, 0.352, 0.431, 0.53) - beat(t, 0.518, 0.628, 0.703, 0.788)
    first = pulse(t, 0.063, 0.121, 0.185)
    settle = pulse(t, 0.837, 0.918, 0.989)
    p.head += V((0.073 * look, -0.074 * up, 0.079 * first + 0.024 * settle))
    p.chest += V((0.037 * look, -0.052 * up, 0.069 * up))
    p.hip.z += 0.031 * up
    p.gaze.x += 0.43 * sin(tau * 2 * t - 0.09) * up
    p.gaze.z += 0.63 * first
    p.ears[a.lead].z += 22 * a.lead * first
    p.ears[-a.lead].x -= 14 * settle
    p.attach()
    for s, _ in SIDES:
        early = s == a.lead
        lift = beat(
            t,
            0.083 if early else 0.14,
            0.197 if early else 0.269,
            0.798 if early else 0.743,
            0.925 if early else 0.879,
        )
        tap = pulse(t, 0.284, 0.381, 0.459) if early else pulse(t, 0.541, 0.642, 0.739)
        if a.canine:
            tap = tap * (0.56 if early else 1)
        bottom = V((0.25 * s, -0.5, 0.169))
        top = V((0.33 * s, -0.64, 1.06))
        tip = mix(bottom, top, lift)
        tip += V((s * 0.119, -0.082, 0.064)) * sin(pi * lift)
        tip += V((0.095 * s, -0.053, 0.217 * a.spring)) * tap
        toe = V((-12 * lift - 44 * tap, 6 * s * tap, s * (3 + 4 * tap)))
        wrist(p, s, tip, toe)
        back_foot(p, s, V((s * 0.362, 0.112, 0.164)), V((0, 0, s * 18)))


def stalk(p, a, t):
    """A cat gathers its feet under a still chin. A puppy follows
    the scent back and forth, then swings both ears after the nose.
    """
    w = tau * t
    aim = sin(2 * w)
    check = sin(w - 0.43)
    tension = cos(4 * w - 0.715)
    if a.canine:
        nose = 0.5 - 0.5 * cos(2 * w - 0.324)
        p.hip.x = 0.071 * cos(w - 0.82)
        p.haunchTwist = 5 * aim
        p.chest += V((0.061 * check, -0.111, 0.063 - 0.035 * nose))
        p.head = mix(
            p.head,
            V((0.143 * check, -0.923 - 0.048 * nose, (0.992 if a.hound else 0.944) - 0.105 * nose)),
            0.82,
        )
        p.face.z += 13 * check
        p.face.x += 4.7 * nose
        p.gaze.y -= 0.73 * nose
    else:
        p.hip.x = 0.138 * aim
        p.hip.z += 0.037 * tension
        p.chest += V((-0.031 * aim, -0.06, 0.043 + 0.021 * tension))
        p.head = mix(p.head, V((0.043 * sin(w - 0.261), -0.867, 0.879 - 0.043 * sin(w))), 0.73)
        p.face.x -= 6 * sin(w)
        p.gaze.y += 0.46
        p.back.z += 0.055 + 0.017 * tension
    p.attach()
    for s, _ in SIDES:
        tip = p.paws[s, 0]
        if a.canine:
            tip.x += 0.051 * s
            tip.y -= 0.078
        else:
            p.ears[s].z += 13 * s * cos(w + 0.72 * s)
        wrist(p, s, tip, p.toes[s, 0])
        paw = p.paws[s, 1]
        amount = max(0, s * (check if a.canine else aim)) ** 1.41
        paw.z = 0.164 + 0.089 * amount
        paw.x += 0.055 * s * amount
        back_foot(p, s, paw, V((9 * amount, 0, 6 * s)))
    if not a.canine:
        p.tail = follow_through(p.tail)


def spring_forward(p, a, t):
    """The core supplies the flight arc. Load the back legs, skim
    forward, land with the leading wrist at .57 and gather underneath.
    """
    launch = pulse(t, 0, 0.102, 0.221)
    fly = beat(t, 0.122, 0.31, 0.403, 0.579)
    land = pulse(t, 0.53, 0.642, 0.804)
    release = pulse(t, 0.683, 0.795, 0.981)
    p.hip.y -= 0.089 * launch
    p.hip.z -= 0.045 * launch
    p.chest += V(
        (
            0.069 * a.lead * land,
            -0.131 * land - 0.044 * fly,
            0.082 * launch + 0.017 * (1 - ease(0.152, 0.295, t)),
        )
    )
    p.head += V((0.08 * a.lead * land, -0.08 * land, -0.064 * launch + 0.07 * release))
    p.back.z += 0.115 * launch - 0.063 * fly + 0.097 * land
    p.bodyTwist += 9 * a.lead * (land - 0.65 * fly)
    if a.canine:
        p.head.y -= 0.117 * fly
        p.face.x -= 11 * fly
        p.face.y += 12 * a.lead * release
        p.jaw = max(p.jaw, 0.42 * release)
    else:
        p.gaze.z += 0.26 * launch
        p.face.z -= 11 * a.lead * release
        p.lids(max(p.blink[1], 0.965 * pulse(t, 0.516, 0.623, 0.746)))
    p.attach()
    for s, _ in SIDES:
        lead = s == a.lead
        delay = 0 if lead else 0.024
        air = beat(t, 0.121 + delay, 0.301 + delay, 0.392 + delay, 0.566 + 0.4 * delay)
        out = ease(0.135, 0.46, t) * (1 - ease(0.705, 0.968, t))
        start = V(((0.381 if a.canine else 0.33) * s, -0.878 if a.canine else -0.8, 0.169))
        catch = V(((0.313 if a.canine else 0.224) * s, -0.753 if a.canine else -0.921, 0.169))
        if a.canine:
            high = V((0.412 * s, -1.092 if lead else -0.892, 0.491 if lead else 0.562))
        else:
            high = V(
                ((0.329 if lead else 0.273) * s, -1.233 if lead else -1.146, 0.424 if lead else 0.487)
            )
        tip = mix(mix(start, catch, ease(0.139, 0.433, t)), high, air)
        recover = ease(0.688, 0.819, t) if lead else ease(0.827, 0.972, t)
        tip = mix(tip, legs(s)[0][-1], recover)
        tip.z += 0.097 * sin(pi * recover)
        toe = V(
            (
                (-18 if a.canine else -39) * air - 18 * sin(pi * recover),
                -7 * s * air,
                4 * s * (1 - recover),
            )
        )
        p.shoulders[s].y -= 0.094 * out
        active = 1 - ease(0.898, 1, t)
        front, rear = legs(s)
        p.elbows[s], p.knees[s], p.hocks[s] = front[1], rear[1], rear[2]
        wrist(p, s, tip, toe, active)
        hind = mix(V((0.33 * s, 0.33, 0.164)), legs(s)[1][-1], ease(0.12, 0.563, t))
        hind += V((s * 0.067, 0.54 if a.canine else 0.462, 0.292 if lead else 0.226)) * fly
        back_foot(p, s, hind, V((36 * fly, 0, 6 * s * (1 - ease(0, 0.3, t)))), active)


def spring_up(p, a, t):
    """A leap at the wings. Let the paws meet in front of the
    nose just after the apex. A puppy catches with an open mouth.
    """
    up = beat(t, 0.134, 0.337, 0.458, 0.679)
    close = pulse(t, 0.297, 0.426, 0.556)
    land = pulse(t, 0.649, 0.739, 0.891)
    p.face.y += a.lead * (7 * up - 5 * land)
    p.head.x += a.lead * 0.085 * (up - 0.61 * close)
    p.chest.y -= 0.069 * up
    p.chest.z -= 0.068 * up
    p.head.z -= 0.067 * up
    p.bodyTwist += 7 * a.lead * up
    p.hip.x -= 0.069 * a.lead * up
    if a.canine:
        p.head.y -= 0.159 * up
        p.face.x += 6.2 * up
        p.jaw = max(p.jaw, 0.988 * close)
    else:
        p.lids(max(p.blink[1], 0.56 * pulse(t, 0.359, 0.433, 0.532)))
        p.gaze.y += 0.48 * close
    p.attach()
    for s, _ in SIDES:
        lead = s == a.lead
        fore, hind = legs(s)
        down = V((s * 0.33, -0.80, 0.169))
        home = mix(down, fore[-1], ease(0.16, 0.642, t))
        width = 0.696 - 0.496 * close
        if a.canine:
            high = V(((0.523 if lead else 0.477) * s, -0.862, 1.154 if lead else 0.975))
            toe = V((17 if lead else 34, -11 * s, -15 * s))
        else:
            high = V(
                (
                    s * width,
                    -0.674 - 0.116 * close,
                    1.617 + (0.078 if lead else -0.076) * (1 - 0.65 * close) + 0.034 * close,
                )
            )
            toe = V((-74, -11 * s, 18 * s * (1 - close)))
        tip = mix(home, high, up)
        tip.y -= 0.174 * sin(pi * up)
        p.shoulders[s] += V((0.044 * s, -0.08, 0.028)) * up
        active = 1 - ease(0.824, 1, t)
        wrist(p, s, tip, toe * up, active)
        foot = mix(V((0.33 * s, 0.33, 0.164)), hind[-1], ease(0.16, 0.636, t))
        foot += V((0.105 * s, 0.127 if lead else -0.098, 0.128 if lead else 0.217)) * up
        back_foot(p, s, foot, V((37, 0, 15 * s)) * up, active)


def delight(p, a, t):
    """A little vertical jump, landing on the forefeet, then either
    a single soft paw or two bounding steps of delight.
    """
    dip = pulse(t, 0, 0.112, 0.209)
    jump = beat(t, 0.145, 0.268, 0.307, 0.441)
    land = pulse(t, 0.405, 0.481, 0.628)
    repeat = beat(t, 0.512, 0.602, 0.841, 0.978)
    u = clamp((t - 0.15) / 0.29)
    p.offset.z = (0.482 if a.canine else 0.551) * 4 * u * (1 - u)
    p.chest.y += 0.092 * jump
    p.head.y += 0.087 * jump - 0.083 * land
    p.head.x += 0.082 * a.lead * jump
    p.bodyTwist -= 4.3 * a.lead * jump
    p.hip.x += 0.054 * a.lead * dip
    p.attach()
    for s, _ in SIDES:
        lead = s == a.lead
        fore, hind = legs(s)
        if a.canine:
            tap = max(0, s * sin(tau * (4.1 * t + 0.07))) ** 1.49 * repeat
            high = V((0.561 * s, -0.761 if lead else -0.68, 0.989 if lead else 0.761))
        else:
            tap = pulse(t, 0.553, 0.706, 0.904) if lead else 0
            high = V((0.712 * s, -0.727, 1.227 if lead else 0.934))
        tip = mix(fore[-1], high, jump) + V((0.128 * s, -0.138, 0.355 * a.spring)) * tap
        toe = V((-63 * jump - 47 * tap, -8 * s * jump, 14 * s * jump))
        amount = beat(t, 0, 0.14, 0.902, 1)
        wrist(p, s, tip, toe, amount)
        foot = hind[-1] + V((0.083 * s, 0.126 if lead else -0.104, 0.197)) * jump
        back_foot(p, s, foot, V((23 * jump, 0, 5 * s * jump)), amount)


def nibble(p, a, t):
    """Two bites. Pull back a little between them, and let the
    jaw close before the nose goes down to the dish again.
    """
    w = tau * t
    lift = 0.5 - 0.5 * cos(2 * w - 1.332)
    due = sin(w - 0.186)
    swallow = pulse(t, 0.577, 0.764, 0.944)
    p.hip.z += 0.026 * lift
    p.chest += V((0.033 * due, -0.053, 0.016 + 0.023 * lift))
    p.head += V((0.047 * due, 0.059 * lift, 0.107 * lift))
    p.face.x -= 11 * lift
    p.bodyTwist += 4 * due
    if a.canine:
        p.gaze.x += 0.64 * cos(w)
        p.face.z += 6 * due
        p.head.z += 0.064 * swallow
        p.ears[a.lead].x += 11 * swallow
    else:
        p.face.y += 6.2 * a.lead * swallow
        p.ears[-a.lead].z += 19 * a.lead * pulse(t, 0.629, 0.714, 0.847)
        p.lids(max(p.blink[1], 0.78 * pulse(t, 0.662, 0.728, 0.823)))
    p.attach()
    for s, _ in SIDES:
        wrist(p, s, p.paws[s, 0], p.toes[s, 0])
        back_foot(p, s, p.paws[s, 1], p.toes[s, 1])


def savour(p, a, t):
    """Look up for another bite. A dog licks its nose and leans in.
    A cat quietly cleans the corner of the mouth with one paw.
    """
    side = a.lead
    whole = beat(t, 0, 0.137, 0.832, 1)
    lick = pulse(t, 0.081, 0.196, 0.329) + 0.837 * pulse(t, 0.317, 0.43, 0.563)
    wish = pulse(t, 0.61, 0.814, 0.976)
    p.hip.z += 0.041 * whole
    p.head.x += 0.081 * side * wish
    p.face.z += 12 * side * wish
    if a.canine:
        p.head.y -= 0.107 * wish
        p.face.x -= 6 * wish
        p.chest += V((0.036 * side * lick, -0.07 * wish, 0.047 * lick))
        p.lids(beat(t, 0.114, 0.212, 0.525, 0.735))
        p.gaze.z += 0.806 * wish
        p.ears[-side].z += 21 * side * wish
    else:
        p.head.z -= 0.124 * lick
        p.chest += V((-0.068 * side, -0.081, 0.036)) * whole
        p.face.y += 7 * side * wish
        p.face.x += 11 * lick
    collar(p, 0.686)
    p.attach()
    for s, _ in SIDES:
        tip, toe, _ = support(a, s, True, "sit")
        if s == side and not a.canine:
            lift = beat(t, 0.138, 0.332, 0.494, 0.742)
            target = p.head + rot(*p.face) @ V((0.339 * s, -0.577, -0.362))
            tip = mix(tip, target, lift)
            tip.x += 0.132 * s * sin(pi * lift)
            p.shoulders[s] += V((0.039 * s, -0.083, 0.041)) * lift
            toe = mix(toe, V((-67, -11 * s, 17 * s)), lift)
        wrist(p, s, tip, toe, whole)


def call(p, animal, t):
    """The voice doubles as an overlay on a stride. Move only what the
    runtime carries over: shoulders, muzzle, ears, lids, jaw and tail.
    """
    side = animal.lead
    if animal.canine:
        # Two attacks, with the muzzle chasing the chest. Leave a real
        # break between them. The second is more a question than a shout.
        first = pulse(t, 0.098, 0.211, 0.34)
        next_ = pulse(t, 0.426, 0.542, 0.744)
        breath = pulse(t, 0.316, 0.39, 0.498)
        linger = beat(t, 0.59, 0.704, 0.764, 0.91)
        p.chest.y -= 0.063 * first + 0.033 * next_
        p.head += V(
            (
                side * (0.056 * next_ - 0.037 * first),
                -0.089 * first - 0.045 * next_,
                -0.045 * breath + 0.065 * linger,
            )
        )
        p.face.y += 9 * side * linger
        p.face.z += side * (8 * next_ - 5 * breath)
        p.squeeze += 0.026 * breath
        for s, _ in SIDES:
            lag = 0.02 if s == side else 0
            echo = pulse(t, 0.22, 0.304 + lag, 0.404) + pulse(t, 0.548, 0.659 + lag, 0.807)
            p.ears[s] += V((10, -5 * s, 11 * s)) * echo
    else:
        # One unbroken call, swell and taper. The cat opens one eye
        # near the end to see if it worked.
        take = pulse(t, 0.045, 0.138, 0.249)
        swell = beat(t, 0.117, 0.276, 0.53, 0.735)
        lift = pulse(t, 0.229, 0.428, 0.611)
        still = pulse(t, 0.519, 0.654, 0.83)
        peek = beat(t, 0.576, 0.672, 0.751, 0.882)
        p.hip.z -= 0.047 * take
        p.chest += V((0.043 * side * take, -0.076 * take, 0.064 * lift - 0.044 * still))
        p.head += V(
            (
                0.061 * side * take,
                -0.103 * take + 0.082 * swell - 0.059 * still,
                0.052 * lift - 0.085 * still,
            )
        )
        p.face += V((9 * take - 6 * lift + 7 * still, 6 * side * still, -11 * side * lift))
        p.squeeze += 0.036 * take - 0.027 * lift
        p.lids(beat(t, 0.086, 0.24, 0.596, 0.841))
        p.blink[side] *= 1 - 0.69 * peek
        p.jaw *= 1 - 0.32 * still
        p.ears[-side].z += side * 16 * peek
        p.ears[side].x += 14 * still
    p.attach()
    for s, _ in SIDES:
        amount = beat(t, 0, 0.1, 0.866, 1)
        wrist(p, s, p.paws[s, 0], p.toes[s, 0], amount)
        back_foot(p, s, p.paws[s, 1], p.toes[s, 1], amount)


def wheel(p, a, key, t):
    """Same clock in both directions, including when the wheel reverses.
    A cat folds its spine into a forward somersault. A dog tips onto one
    shoulder, rolls over the back and sets the other side down first.
    """
    if key == "curl":
        phase = CURL_END * t**1.35
        degrees = phase * 360
        fold = ease(0, 0.94, t)
        load = pulse(t, 0, 0.344, 0.704)
        land = 0
    elif key == "uncurl":
        phase = OPEN_AT + (1 - OPEN_AT) * ease(0, 0.52, t)
        degrees = (phase - 1) * 360
        fold = 1 - ease(0.03, 0.795, t)
        load = 0
        land = pulse(t, 0.43, 0.783, 1)
    else:
        phase, degrees, fold = t, t * 360, 1
        load = land = 0
    w = tau * phase
    shoulder = sin(w)
    over = 0.5 - 0.5 * cos(w)
    hand = a.lead
    energy = a.spring - 1
    if a.canine:
        hip = V((0.051 * shoulder, 0.366 + 0.104 * energy, 0.657 + 0.043 * cos(w)))
        chest = V((-0.039 * shoulder, -0.304, 0.654 + 0.042 * over))
        head = V(
            (-0.091 * shoulder, -0.799 - 0.064 * over, 0.825 - 0.048 * over + (0.064 if a.hound else 0))
        )
        face = V((8 - 8 * cos(w), -8 * shoulder, 8 * sin(w - 0.28)))
        spine = V((0.043 * sin(w - 0.62), 0.03, 0.05 + 0.041 * over))
        shut = beat(phase, 0.008, 0.118, 0.482, 0.724)
        p.turn = V((0, degrees, 0))
        p.jaw = (0.38 + (0.29 + 0.58 * energy) * over) * fold
    else:
        hip = V(
            (0.035 * hand * shoulder, 0.317 + 0.047 * cos(w) + 0.113 * energy, 0.632 + 0.041 * cos(w))
        )
        chest = V((-0.029 * hand * shoulder, -0.098 - 0.059 * shoulder, 0.894 + 0.044 * over))
        head = V((0.048 * hand * sin(w - 0.451), -0.551 + 0.089 * over, 0.834 - 0.098 * over))
        face = V((41 + 8 * sin(w - 0.267), 7 * hand * shoulder, -6 * hand * cos(w)))
        spine = V((0.0, 0.083, 0.125 + 0.044 * shoulder))
        shut = beat(phase, 0.014, 0.119, 0.282, 0.43)
        p.turn = V((degrees, 7.4 * hand * shoulder * fold, 0))
        p.jaw = 0.0
    # Keep the two ends of the bridges exactly on the looping poses.
    p.hip = mix(HIP, hip, fold) + V((0, 0.042 * load, 0.06 * load - 0.078 * land))
    p.chest = mix(CHEST, chest, fold) - V((0, 0.051 * land, 0.108 * (load + land)))
    p.head = mix(HEAD, head, fold) + V((0.068 * hand * land, -0.083 * load, -0.151 * load - 0.137 * land))
    p.back = spine * fold
    p.face = mix(V((-4, -2, -5)), face, fold) + V((7 * load + 4 * land, -11 * hand * land, 0))
    p.squeeze = 0.053 * load + 0.047 * land + (0.036 + 0.031 * cos(2 * w - 0.422)) * fold
    p.gaze = V((0.42 * hand * shoulder, 0.65 * over, 0.86)) * fold
    p.lids(max(0.96 * shut * fold, 0.86 * land))
    p.haunchTwist = -4.7 * shoulder * fold
    p.bodyTwist = 4.7 * shoulder * fold
    p.ground = 0.0002 + (0.014 + 0.044 * over) * fold + 0.041 * load
    p.pivot = V((0, -0.03, 0.745))
    p.attach()
    for s, _ in SIDES:
        fore, hind = legs(s)
        foot = sin(w - 0.67 * s)
        if a.canine:
            floppy = a.name in ("retriever", "dachshund", "dalmatian")
            ear = (
                V((13 + 7.1 * foot, s * (0.4 + 5.9 * shoulder), 7 * foot))
                if floppy
                else V(
                    (
                        (-114 if a.name == "corgi" else -103) + 7 * cos(w),
                        s * (-5 - 7 * shoulder),
                        5 * foot,
                    )
                )
            )
            front = V(
                (
                    s * (0.288 + (0.163 + 0.218 * energy) * over),
                    -0.691 - 0.107 * s * shoulder,
                    0.238 + 0.084 * s * shoulder + 0.061 * (1 - over),
                )
            )
            knee = V((s * (0.319 + 0.084 * over), 0.339 + 0.151 * foot, 0.245 + 0.077 * foot))
            wrist_angle = V((16 - 8 * cos(w), 6 * s, 8 * s))
            toe_angle = V((19 + 6 * foot, 4 * s, 13 * s))
        else:
            ear = V((-78 + 7 * cos(w), s * (10 + 6.4 * foot), -8 * s))
            front = V(
                (
                    s * (0.268 + (0.146 + 0.193 * energy) * over),
                    -0.349 - 0.163 * over - 0.055 * shoulder * s,
                    0.346 + 0.072 * foot - 0.057 * a.spring * over,
                )
            )
            knee = V((s * (0.316 + 0.041 * over), 0.215 + 0.062 * foot, 0.238 - 0.038 * foot))
            wrist_angle = V((-52 + 8 * cos(w), 11 * s, 8 * s))
            toe_angle = V((-17 + 7 * foot, 5 * s, 7 * s))
        p.ears[s] = mix(V((0, 2 * s, 0)), ear, fold) + V((11 * land, 7 * s * land, -8 * s * load))
        tip = mix(fore[-1], front, fold)
        heel = mix(hind[-1], knee, fold)
        # Let the outside foot catch the weight before the inside one.
        if key == "uncurl":
            late = pulse(t, 0.494, 0.662 + 0.041 * s, 0.869)
            tip += V((s * 0.047, -0.108, 0.09)) * late
        if key == "curl":
            tip.y -= 0.067 * load
            heel.z += 0.078 * load
        p.elbows[s], p.knees[s], p.hocks[s] = fore[1], hind[1], hind[2]
        p.paws[s, 0], p.paws[s, 1] = tip, heel
        p.toes[s, 0], p.toes[s, 1] = wrist_angle * fold, toe_angle * fold
        active = ease(0, 0.215, fold) if not land else 1 - ease(0.86, 1, t)
        wrist(p, s, tip, p.toes[s, 0], active)
        ankle = heel + V((0.016 * s, 0.145, 0.142))
        back_foot(p, s, heel, p.toes[s, 1], active, ankle)


def puff(p, a, sec):
    """Stretch from the pads. A cat raises the arch and turns broadside.
    A dog presents the chest. A breath out and the wrists fold under it.
    """
    fill = clamp(sec / 0.8) * (1 - ease(0.86, 1.1, sec))
    expand = fill**0.8
    air = sin(pi * fill)
    spill = beat(sec, 0.887, 1.089, 1.278, 1.606)
    bounce = pulse(sec, 1.224, 1.446, 1.658)
    watch = pulse(sec, 1.881, 2.003, 2.178)
    hand = a.lead
    p.hip += V((-0.041 * hand * air, 0.048 * expand, -0.071 * expand))
    p.chest += V((0.056 * hand * air, -0.061 * expand, -0.056 * expand + 0.043 * bounce))
    p.head += V((0.059 * hand * air, -0.095 * expand, 0.077 * air + 0.122 * bounce))
    if a.canine:
        p.back.z -= 0.349 * expand
        p.face += V((-18 * expand, 8 * hand * air, -19 * expand))
        p.chest.y -= 0.07 * expand
        p.jaw = max(p.jaw, 0.68 * expand)
    else:
        p.bodyTwist += 9 * expand
        p.face.z += 7 * expand
        p.back.z -= 0.116 * expand
        p.gaze.x -= 0.62 * expand
    p.head.x -= hand * 0.081 * watch
    p.face.y -= hand * 13 * watch
    p.attach()
    for s, _ in SIDES:
        early = s == hand
        f = sec - (0 if early else 0.062)
        release = pulse(f, 0.855, 0.966, 1.071)
        set_down = pulse(f, 1.249, 1.431, 1.591)
        p.ears[s] += V((17 * release, 11 * s * air - 14 * s * bounce, 13 * hand * watch))
        tip = p.paws[s, 0] + V(
            (s * (0.119 * spill + 0.043 * air), -0.107 * spill, 0.135 * release + 0.059 * set_down)
        )
        toe = p.toes[s, 0] + V((-24 * release - 11 * set_down, 0, 13 * s * spill))
        active = beat(sec, 0, 0.173, 1.498, 1.732)
        wrist(p, s, tip, toe, active)
        back_foot(p, s, p.paws[s, 1], p.toes[s, 1], active)


def bundle(p, a, key, sec):
    """Crouch to peer up or curl all the way over the toes. Both pop
    open from the haunches but land forepaws first, one then the other.
    """
    ball = key == "huddle"
    small = clamp(sec / 0.8) * (1 - ease(0.84 if ball else 0.82, 1 if ball else 0.96, sec))
    tuck = small ** (0.85 if ball else 0.8)
    mid = sin(pi * small)
    jump = beat(sec, 0.856, 0.993, 1.074 if ball else 1.031, 1.238 if ball else 1.178)
    arc = pulse(sec, 0.84, 1.023, 1.227)
    down = pulse(sec, 1.126, 1.251 if ball else 1.206, 1.417)
    rebound = pulse(sec, 1.266 if ball else 1.207, 1.412, 1.621)
    take = pulse(sec, 1.744, 1.898, 2.078) if ball else pulse(sec, 1.578, 1.713, 1.883)
    side = a.lead
    p.chest += V((-0.051 * side * mid, -0.058 * tuck, -0.033 * tuck - 0.024 * down))
    p.hip += V((0.043 * side * mid, 0.069 * tuck, 0.047 * down))
    p.head += V((-0.068 * side * mid + 0.064 * side * take, -0.083 * tuck - 0.046 * arc, 0.089 * rebound))
    p.face += V((-6 * mid + 6 * down, 12 * side * arc - 8 * side * take, 8 * side * mid))
    if ball:
        p.head.z += (0.111 if a.canine else 0.07) * tuck
        p.face.x -= (18 if a.canine else 9) * tuck
        p.back.z -= 0.06 * tuck
        p.lids(
            max(beat(sec, 0.252, 0.625, 0.84, 0.973), 0.83 * down, p.blink[side] * ease(1.2, 1.407, sec))
        )
    else:
        p.face.x -= 6 * tuck
        p.gaze.x += 0.43 * side * mid
    p.haunchTwist -= 6 * side * jump
    p.bodyTwist += 7 * side * jump
    p.attach()
    active = beat(sec, 0, 0.206, 1.384, 1.587)
    for hand, _ in SIDES:
        early = hand == side
        phase = sec - (0 if early else 0.041)
        reach = pulse(phase, 0.887, 1.036, 1.161)
        p.ears[hand] += V((17 * down, hand * (9 * reach - 11 * mid), 17 * hand * take))
        # Wrap the forelegs around the chin, leaving room between the
        # wrists and the folded hocks even halfway through a reversal.
        near = V(
            (hand * (0.286 if ball else 0.232), -0.343 if ball else -0.411, 0.223 if ball else 0.169)
        )
        toes = V((hand * (0.342 if ball else 0.263), 0.222 if ball else 0.343, 0.213 if ball else 0.164))
        pose = mix(legs(hand)[0][-1], near, tuck)
        kick = mix(legs(hand)[1][-1], toes, tuck)
        fore = p.shoulders[hand] + V(
            (
                hand * (0.163 if ball else 0.081),
                -0.263 - (0.149 if early else 0.042) * reach,
                -0.418 + 0.112 * reach,
            )
        )
        rear = p.thighs[hand] + V((hand * 0.149, 0.091 + 0.093 * reach, -0.541 + 0.093 * reach))
        if a.canine:
            fore += V((0.067 * hand, 0.048, -0.081))
        pose = mix(pose, fore, jump) + V((0.118 * hand, -0.091, 0.071 * (not early))) * down
        kick = mix(kick, rear, jump) + V((0.097 * hand, 0.048, 0.189)) * down
        wrist(p, hand, pose, V((-11 * tuck - 41 * jump, hand * 8 * jump, hand * 12 * down)), active)
        back_foot(p, hand, kick, V((24 * jump + 23 * down, 9 * hand * jump, 7 * hand * down)), active)


def curious(p, a, key, sec):
    """Tap reactions. A cat tests the glass with a curled paw, a dog
    relies on the nose. In Wonder a second look tips the other way.
    """
    tap = key == "boop"
    hand = a.lead
    if tap:
        close = beat(sec, 0.154, 0.402, 0.965, 1.288)
        bump = pulse(sec, 0.321, 0.445, 0.589)
        listen = pulse(sec, 0.477, 0.727, 0.962)
        side = hand * listen
        load = beat(sec, 0.337, 0.541, 0.878, 1.136)
        if a.canine:
            load *= 0.49
        second = pulse(sec, 0.896, 1.075, 1.275)
        p.head += V((0.071 * side, 0.062 * bump, 0.091 * bump - 0.058 * listen))
        p.face += V((8 * bump, 11 * side, -12 * side))
        p.chest += V((-0.083 * hand * load, -0.085 * close, -0.061 * bump))
        p.hip.y -= 0.078 * close
        p.gaze.x += 0.68 * side
        active = beat(sec, 0, 0.171, 1.291, 1.448)
    else:
        hand = 1
        side = beat(sec, 0.103, 0.338, 0.779, 1.063) - beat(sec, 1.017, 1.212, 1.614, 1.999)
        load = beat(sec, 0.184, 0.42, 1.514, 1.798)
        second = pulse(sec, 0.861, 1.197, 1.474)
        bump = pulse(sec, 0.827, 1.018, 1.174)
        p.head += V((0.061 * side - 0.056 * load, -0.068 * second, -0.125 * bump))
        p.face += V((8 * bump - 6 * second, -6 * side, 8 * a.lead * side))
        p.chest += V((-0.128 * load + 0.035 * side, -0.049 * second, -0.058 * bump))
        p.hip.x += 0.049 * side
        p.gaze.x -= 0.643 * side
        active = beat(sec, 0.025, 0.207, 1.835, 2.062)
    p.bodyTwist += 7 * side
    p.attach()
    # Keep the muzzle attached at the furthest sniff of a long hound.
    neck = p.head - p.chest
    if neck.length > 0.709:
        p.head = p.chest + neck.normalized() * 0.709
    for s, _ in SIDES:
        p.ears[s] += V((-7 * bump + 11 * side * s, -10 * s * second, 16 * s * bump))
        point = p.paws[s, 0] if tap else legs(s)[0][-1]
        if s == hand:
            pose = p.shoulders[s] + V(
                (
                    s * (0.165 + 0.092 * second),
                    -0.571 if tap else -0.344 - 0.135 * second,
                    -0.166 if tap else -0.381,
                )
            )
            if a.canine:
                pose += V((s * 0.049, 0.119, -0.142))
            point = mix(point, pose, load)
        wrist(p, s, point, V((-48 * load, 0, s * 17 * second)) if s == hand else V((0, 0, 0)), active)
        back_foot(p, s, p.paws[s, 1], p.toes[s, 1], active)


def stumble(p, a, sec):
    """Run ahead of the feet. The chin stops but the back keeps going.
    Dogs take two extra strides. Cats try to pick the high paw up first.
    Both roll off one hip, uncross the feet and prop the chin up.
    """
    if sec <= 1.012 or sec >= 3.31:
        return
    skip = beat(sec, 1.012, 1.129, 1.436, 1.671)
    miss = pulse(sec, 1.342, 1.539, 1.72)
    slide = beat(sec, 1.462, 1.692, 2.924, 3.159)
    lean = pulse(sec, 1.666, 1.728, 1.902)
    hold = beat(sec, 1.921, 2.187, 2.389, 2.594)
    sag = pulse(sec, 2.426, 2.569, 2.718)
    prop = pulse(sec, 2.522, 2.801, 3.11)
    heave = pulse(sec, 2.715, 2.961, 3.211)
    direction = a.lead
    p.head += V(
        (
            direction * 0.091 * hold - 0.069 * prop,
            0.067 * slide,
            0.086 * miss + 0.049 * lean + 0.123 * prop,
        )
    )
    p.face += V(
        (
            11 * miss - (14 if a.canine else 19) * hold - 11 * prop,
            -14 * direction * hold + 11 * prop,
            5 * miss + 12 * direction * hold - 15 * prop,
        )
    )
    p.chest += V((0.077 * hold, 0.056 * heave, 0.089 * slide + 0.034 * lean + 0.071 * prop))
    p.hip += V((0.035 * skip, 0.048 * miss, -0.062 * hold - 0.047 * lean + 0.061 * heave))
    p.back.z -= 0.086 * lean + 0.091 * sag
    p.bodyTwist += 13 * miss - 14 * prop
    p.haunchTwist -= 10 * miss
    p.turn.z -= 9 * miss
    p.jaw *= 1 - 0.73 * sag
    p.attach()
    # The tail tip is the last bit to drop. Keep the tip clear as
    # the two hind paws tuck in, especially on a plumed tail.
    flick = pulse(sec, 2.512, 2.732, 2.95)
    p.tail = [
        v + V((0.10 * hold - 0.095 * flick, -0.08 * lean, 0.108 * flick)) * (i / NTAIL) ** 2
        for i, v in enumerate(p.tail)
    ]
    for hand, _ in SIDES:
        leader = hand == direction
        f = sec - (0 if leader else 0.089)
        lift = pulse(f, 1.515, 1.598, 1.709)
        press = pulse(f, 2.618, 2.795, 2.998)
        p.ears[hand] += V(
            (
                17 * lean - 16 * hold,
                hand * (14 * miss + 10 * sag - 9 * press),
                hand * 18 * lift - 11 * prop,
            )
        )
        # Reach across, slip apart and catch the chest in the crook
        # of the elbow. Keep the two toes distinct as they cross.
        cross = max(0, sin(tau * (sec - 1.077) / 0.309) * hand) ** 1.32
        run = V((hand * (0.308 - 0.187 * cross), -0.557 - 0.189 * cross, 0.169 + 0.313 * cross))
        get_up = pulse(f, 2.78, 2.934, 3.122)
        x = 0.541 + 0.059 * hand + 0.061 * lean + 0.058 * sag
        y = -0.373 - 0.141 * hold - 0.203 * prop - 0.161 * press
        if a.canine:
            y -= 0.081 * slide
        else:
            x -= 0.067 * press
        tip = V((hand * x, y, 0.17 + 0.109 * lean + 0.101 * get_up))
        point = mix(mix(p.paws[hand, 0], run, skip), tip, slide)
        point += V((hand * 0.077, -0.237, 0.184)) * lift
        toe = mix(p.toes[hand, 0], V((-17 * cross, 0, hand * 12 * cross)), skip)
        toe = mix(toe, V((-12 * lean - 23 * get_up, -8 * hand * sag, hand * (58 - 34 * press))), slide)
        active = beat(sec, 1.012, 1.142, 3.119, 3.31)
        wrist(p, hand, point, toe, active)
        # Keep the tucked lower ankle behind the forepaw on the
        # final bounce. The hocks carry the running motion too.
        clutch = pulse(
            f, 1.766 if leader else 2.01, 1.934 if leader else 2.137, 2.118 if leader else 2.312
        )
        if a.canine:
            clutch *= 0.268
        tuck = pulse(f, 2.186, 2.435, 2.731)
        follow = beat(sec, 2.421, 2.579, 2.95, 3.137)
        point = p.paws[hand, 1] + V(
            (0.071 * hand * clutch, 0.149 * clutch + 0.136 * follow, 0.178 * clutch + 0.107 * tuck)
        )
        toe = p.toes[hand, 1] + V((26 * clutch - 17 * tuck, 0, 11 * hand * tuck))
        heel = p.hocks[hand] + V(
            (0.035 * hand * clutch, 0.117 * clutch + 0.076 * follow, 0.105 * clutch + 0.083 * tuck)
        )
        back_foot(p, hand, point, toe, active * (1 - 0.86 * follow), heel)
        p.paws[hand, 1] = point
        p.toes[hand, 1] = toe
        p.hocks[hand] = heel


def overbalance(p, a, sec):
    """Keep the lower hip heavy through the tilt. The upper wrist
    circles for purchase and the other hand finds the ground first.
    """
    if sec <= 1.048 or sec >= 3.56:
        return
    seat = beat(sec, 1.067, 1.292, 3.248, 3.541)
    round_ = beat(sec, 1.306, 1.523, 2.256, 2.412)
    twirl = tau * (sec - 1.298) / 0.641
    bump = pulse(sec, 1.145, 1.273, 1.466)
    loose = beat(sec, 2.321, 2.547, 2.806, 3.046)
    spin = tau * (sec - 2.408) * (3.57 if a.canine else 3.14)
    slip = pulse(sec, 2.389, 2.555, 2.731)
    last = pulse(sec, 2.627, 2.832, 2.993)
    caught = pulse(sec, 2.841, 2.973, 3.118)
    let_go = pulse(sec, 2.971, 3.182, 3.412)
    p.chest += V((-0.076 * loose - 0.12 * caught, -0.065 * last, -0.065 * loose - 0.112 * caught))
    p.hip += V((-0.086 * loose, 0.044 * bump, 0.078 * bump - 0.033 * last))
    p.back.z += 0.056 * round_ - 0.057 * caught
    p.head += V(
        (
            -0.063 * last - 0.121 * caught,
            -0.084 * slip + 0.134 * let_go,
            -0.081 * loose - 0.116 * caught + 0.056 * let_go,
        )
    )
    p.face += V(
        (
            6 * slip - 11 * last + 6 * caught,
            11 * last - 7 * caught - 7 * a.lead * let_go,
            13 * slip - 9 * last + 9 * caught,
        )
    )
    p.bodyTwist += 7.3 * round_ * sin(twirl - 0.58) - 9 * slip + 9 * last
    p.haunchTwist -= 7 * loose + 3 * caught
    if sec >= 2.301:
        tilt = -(23.6 * loose + 5.4 * slip + 10.7 * last) + 4.9 * caught
        p.turn.y = tilt
        p.pivot = V((-0.313, 0.119, 0.044))
    p.jaw = max(p.jaw, (0.74 if a.canine else 0.471) * last)
    p.attach()
    balance = rot(0, -p.turn.y, 0)
    for hand, _ in SIDES:
        up = hand > 0
        # A small first correction fails to catch the second wobble.
        test = pulse(sec, 1.669, 1.844, 2.011) if hand == a.lead else pulse(sec, 2.015, 2.164, 2.322)
        to_air = beat(
            sec,
            2.299 if up else 2.42,
            2.555 if up else 2.598,
            2.85 if up else 2.757,
            3.184 if up else 2.944,
        )
        cycle = spin + (0 if up else pi)
        work = sin(cycle) * to_air
        pull = cos(cycle) * to_air
        p.ears[hand] += V(
            (
                11 * bump - 14 * test,
                17 * hand * caught - 16 * hand * slip,
                13 * hand * work + 16 * a.lead * let_go,
            )
        )
        # The low paw lands wide, supports the shoulder, then takes a
        # short step back alongside its partner. Set it flat in world.
        brace = beat(sec, 2.658, 2.872, 3.124, 3.308) if not up else 0
        home = V((hand * (0.303 + 0.41 * brace), -0.447 - 0.061 * brace, 0.167))
        home += V((0.018 * hand, -0.115, 0.168)) * test
        home.z += 0.115 * sin(pi * brace) if sec > 3.1 else 0
        ground = p.pivot + balance @ (home - p.pivot)
        tip = p.shoulders[hand] + V(
            (0.18 * hand + 0.064 * work, -0.435 - 0.188 * pull, (-0.215 if up else -0.292) + 0.164 * work)
        )
        if a.canine:
            tip += V((hand * 0.05, -0.031, -0.083))
        toe = V((-20 * test, -p.turn.y, 5 * hand))
        curled = V((-42 + 24 * work, 11 * hand * pull, 16 * hand))
        point = mix(p.paws[hand, 0], mix(ground, tip, to_air), seat)
        toe = mix(p.toes[hand, 0], mix(toe, curled, to_air), seat)
        wrist(p, hand, point, toe, beat(sec, 1.048, 1.174, 3.33, 3.56))
        if not up:
            home = V((-0.415, 0.066, 0.164))
            rest = p.pivot + balance @ (home - p.pivot)
            p.paws[hand, 1] = mix(p.paws[hand, 1], rest, seat)
            p.toes[hand, 1].y -= p.turn.y * seat
            p.hocks[hand].z += 0.094 * loose
        else:
            p.paws[hand, 1] += V((0, 0.018 * pull + 0.126 * loose, 0.084 * work))
            p.toes[hand, 1].x += 21 * work
            p.hocks[hand].z += 0.038 * work
    lift = pulse(sec, 2.869, 3.041, 3.274)
    p.tail = [
        v
        + V((-0.187 * slip + 0.13 * let_go, 0, -0.173 * loose + 0.114 * bump + 0.112 * lift))
        * (i / NTAIL) ** 2
        for i, v in enumerate(p.tail)
    ]


def topple(p, a, key, sec):
    """A proud freeze gives way one joint at a time in Timber. Coin
    chases its own balance almost to the ground. The near hind leg
    catches the landing and the upper wrist flops down much later.
    """
    coin = key == "coin"
    if sec < (0.7 if coin else 1.071) or sec >= 3.53:
        return
    if coin:
        # Keep precession and the new yaw clock in the same space. Let
        # it run down on the edge, without a one-frame snap at contact.
        angle = -tau * ((1 - clamp((sec - 0.70) / 1.5)) ** 1.35 * 3 + p.turn.z / 360)
        tip = (
            6 * ease(0.7, 1.08, sec)
            + 12 * ease(0.981, 1.352, sec)
            + 72 * clamp((sec - 1.16) / 0.763) ** 2.21
        )
        splay = ease(1.298, 1.833, sec)
        ring = (
            pulse(sec, 1.926, 1.998, 2.09)
            - 0.51 * pulse(sec, 2.09, 2.138, 2.201)
            + 0.17 * pulse(sec, 2.201, 2.235, 2.303)
        )
        lie = 1 - ease(2.889, 3.234, sec)
        p.turn.y = (-tip * mix(cos(angle), 1, splay) + 8 * ring) * lie
        p.turn.x = (tip * sin(angle) * (1 - splay) - 5 * ring) * lie
        seek = beat(sec, 0.951, 1.291, 1.563, 1.881)
        nod = sin(angle + 0.59) * seek
        p.head += V((0.077 * nod, 0.036 * seek, -0.103 * seek))
        p.face += V((7 * seek, 13 * nod, -12 * nod))
        p.chest.z -= 0.082 * seek
        p.back.z += 0.053 * seek
        # Bend the tail as a counterweight, keeping a plume in frame.
        curve = beat(sec, 1.112, 1.377, 1.548, 1.859)
        p.tail = [
            v * (1 - 0.142 * curve) + V((-0.073 * curve * (i / NTAIL) ** 2, 0, 0))
            for i, v in enumerate(p.tail)
        ]
        start = 1.924
        hang = beat(sec, 1.483, 1.903, 2.907, 3.198)
        spread = pulse(sec, 1.391, 1.743, 2.014)
        grab = pulse(sec, 2.042, 2.286, 2.556)
        tired = pulse(sec, 2.321, 2.617, 2.951)
    else:
        proud = beat(sec, 1.111, 1.284, 1.623, 1.904)
        air = pulse(sec, 1.376, 1.699, 2.066)
        wobble = pulse(sec, 1.611, 1.846, 2.091) - pulse(sec, 1.997, 2.158, 2.354)
        p.hip += V((-0.052 * wobble, 0.058 * proud, -0.045 * proud))
        p.chest += V((0.071 * wobble, -0.049 * proud, -0.043 * proud - 0.039 * air))
        p.head += V((0.098 * wobble, -0.093 * proud, 0.043 * air - 0.083 * wobble))
        p.face += V((6 * wobble, -7 * a.lead * proud, 11 * a.lead * air))
        p.gaze.x += 0.639 * wobble
        p.bodyTwist -= 7 * wobble
        p.ears[a.lead].z += 17 * a.lead * air
        start = 2.347
        hang = beat(sec, 2.128, 2.371, 2.954, 3.217)
        spread = pulse(sec, 2.19, 2.349, 2.505)
        grab = pulse(sec, 2.409, 2.586, 2.819)
        tired = pulse(sec, 2.608, 2.858, 3.081)
    thump = pulse(sec, start - 0.057, start + 0.039, start + 0.195)
    settle = pulse(sec, start + 0.098, start + 0.205, start + 0.388)
    heave = pulse(sec, 2.794, 3.008, 3.23)
    roll = 6.5 * grab - 7.4 * tired + 6 * heave
    p.turn.y -= roll
    p.head += V(
        (0.103 * hang + 0.076 * grab - 0.046 * settle, 0.081 * tired, -0.086 * hang + 0.071 * heave)
    )
    p.face += V((13 * tired - 9 * heave, 8 * grab - 7 * settle, -17 * grab + 9 * tired))
    p.chest += V((-0.03 * hang + 0.064 * grab, 0.033 * thump, -0.079 * hang))
    p.hip += V((-0.042 * hang - 0.045 * grab, 0, -0.019 * tired))
    p.bodyTwist += 8 * heave - 7 * grab
    p.haunchTwist -= 7 * settle
    p.back.z += 0.071 * heave
    p.attach()
    active = beat(sec, 1.078, 1.245, 3.266, 3.53)
    for s, _ in SIDES:
        upper = s > 0
        wave = grab if upper else thump
        p.ears[s] += V((15 * thump - 9 * settle, s * (16 * wave - 8 * tired), 9 * heave))
        # The upper paw catches up with the chest, the lower one braces.
        if upper:
            tip = p.shoulders[s] + V(
                (
                    0.078 + 0.155 * spread - 0.122 * tired,
                    -0.123 - (0.177 if a.canine else 0.292) * grab + 0.077 * thump,
                    -0.515 - 0.159 * spread + 0.148 * grab + 0.068 * tired,
                )
            )
            toe = V((-30 - 17 * grab + 21 * spread, -13 * tired, 8))
            heel = p.thighs[s] + V(
                (
                    0.095 + 0.103 * spread - 0.118 * tired,
                    0.097 + 0.035 * thump - 0.106 * settle,
                    -0.613 - 0.108 * grab + 0.184 * tired,
                )
            )
        else:
            tip = V((-0.454 - 0.029 * heave, -0.635 - 0.117 * heave, 0.209 + 0.071 * tired))
            toe = V((-6 - 12 * tired, 42 * hang, -8))
            heel = V((-0.438, 0.529 + 0.126 * thump, 0.227 + 0.141 * tired))
        point = mix(p.paws[s, 0], tip, hang)
        if not coin and upper:
            check = pulse(sec, 1.689, 1.933, 2.227)
            point += V((0.069, -0.107, 0.121)) * check
        wrist(p, s, point, mix(p.toes[s, 0], toe, hang), active)
        foot = mix(p.paws[s, 1], heel, hang)
        ankle = mix(p.toes[s, 1], V((24 * wave, 17 * tired, s * 13)), hang)
        back_foot(p, s, foot, ankle, active)
    p.tail = [
        v
        + V((0.079 * thump + 0.067 * tired, -0.071 * hang, 0.167 * settle - 0.133 * grab))
        * (i / NTAIL) ** 2
        for i, v in enumerate(p.tail)
    ]


def glide(p, a, sec):
    """When the propeller stops, the paws go on swimming for a beat.
    Glance down, pull everything up, land belly first, check the nose.
    """
    if sec <= 0.583 or sec >= 3.409:
        return
    up = beat(sec, 0.583, 0.879, 1.601, 1.854)
    swim = tau * (3.63 if a.canine else 3.03) * (sec - 0.752) + a.lead
    hover = beat(sec, 1.411, 1.619, 1.902, 2.038)
    blink = pulse(sec, 1.682, 1.82, 2.006)
    brace = pulse(sec, 1.83, 2.014, 2.11)
    impact = pulse(sec, 2.022, 2.113, 2.308)
    rest = beat(sec, 2.023, 2.111, 2.919, 3.173)
    peek = pulse(sec, 2.248, 2.487, 2.724)
    sniff = pulse(sec, 2.491, 2.703, 2.921)
    slide = pulse(sec, 2.723, 2.953, 3.231)
    p.hip.z -= 0.037 * up
    p.head += V(
        (
            0.067 * a.lead * hover + 0.112 * peek - 0.094 * sniff,
            -0.042 * hover + 0.062 * rest,
            -0.059 * up + 0.029 * blink + 0.116 * peek - 0.051 * sniff,
        )
    )
    p.face += V(
        (7 * hover - 13 * peek + 9 * sniff, 8 * blink - 13 * peek, -12 * blink + 9 * peek - 11 * sniff)
    )
    p.chest.z += 0.119 * rest + 0.036 * peek - 0.047 * impact
    p.hip.z += 0.137 * rest + 0.079 * slide
    p.bodyTwist += 7 * up * sin(swim - 0.761) + 9 * peek
    p.haunchTwist -= 5 * up * sin(swim - 1.342)
    p.attach()
    for s, _ in SIDES:
        late = sec - (0 if s == a.lead else 0.052)
        sag = pulse(late, 1.421, 1.731, 1.947)
        paddle = up * sin(swim) * s
        sweep = up * cos(swim) * s
        p.ears[s] += V((-8 * sag + 13 * brace, s * (13 * impact - 14 * peek), s * 17 * sniff))
        fly = beat(late, 0.583, 0.838, 1.996, 2.094)
        tip = p.shoulders[s] + V(
            (
                s * (0.036 + 0.24 * brace),
                -0.108 + 0.202 * paddle - 0.145 * brace,
                -0.546 + 0.128 * sweep - 0.184 * sag + 0.222 * brace,
            )
        )
        rear = p.thighs[s] + V(
            (s * (0.06 + 0.216 * brace), 0.104 - 0.167 * sweep, -0.617 - 0.122 * paddle + 0.109 * brace)
        )
        paw = mix(p.paws[s, 0], tip, fly)
        foot = mix(p.paws[s, 1], rear, fly)
        flop = pulse(late, 2.038, 2.178, 2.321)
        drag = pulse(late, 2.417, 2.712, 2.987)
        stretched = V(
            (
                s * (0.814 + 0.087 * impact - 0.128 * drag),
                -0.646 - 0.199 * peek - 0.109 * drag,
                0.168 + 0.134 * flop,
            )
        )
        paw = mix(paw, stretched, rest)
        foot = mix(
            foot,
            V((s * (0.841 - 0.117 * slide), 0.796 - 0.082 * drag, 0.169 + 0.108 * flop + 0.123 * drag)),
            rest,
        )
        turn = mix(p.toes[s, 0], V((-26 + 23 * paddle, 6 * s * sweep, 7 * s)), fly)
        turn = mix(turn, V((-11 * flop, 0, s * (38 - 21 * peek))), rest)
        active = beat(sec, 0.583, 0.769, 3.209, 3.409)
        wrist(p, s, paw, turn, active)
        bend = mix(p.toes[s, 1], V((18 - 11 * sweep, 0, 6 * s)), fly)
        bend = mix(bend, V((19 * drag, 0, 112 * s)), rest)
        heel = mix(foot + V((s * 0.016, 0.118, 0.157)), foot + V((-s * 0.162, -0.08, 0.089)), rest)
        back_foot(p, s, foot, bend, active, heel)


# Seconds stay aligned with the dust, streaks and stars in Companion.
# A burst has a windup, a fast coast and a longer brake. The feet work
# against the skid on their own clock, below the eye's flicker threshold.
WHIRLS = {
    "spin": (1.32, 4, 3.13),
    "trip": (1.10, 3, 3.20),
    "teeter": (1.10, 3, 3.33),
    "coin": (2.05, 5, 3.26),
    "copter": (1.42, 4, 3.34),
    "timber": (1.12, 3, 3.31),
}


def whirl_clock(p, key, sec):
    """Keep every revolution and finish on the original frame. Spread
    the bunch of very fast turns over a longer, legible arc. Do this
    before a pet's tail is animated so the rotor knows its azimuth.
    """
    from falls import CLASSIC, COINED, FLOWN, TEETERED, TIMBERED, TRIPPED

    old = {
        "spin": CLASSIC,
        "trip": TRIPPED,
        "teeter": TEETERED,
        "coin": COINED,
        "copter": FLOWN,
        "timber": TIMBERED,
    }[key]
    end, turns, _ = WHIRLS[key]
    if sec >= end:
        return
    lead = 20 if key == "copter" else 34
    feather = 0.315 if key == "copter" else 0.267
    ramp = steady(sec, 0.087, end - feather, feather)
    yaw = (360 * turns + lead) * ramp - lead * ease(0.012, 0.163, sec)
    p.turn.z += yaw - old(sec)


def scurry(p, a, key, sec):
    """Lean away from the start, into the turn, then ahead of the feet.
    The paws spread for balance, two at a time, on the way down.
    """
    brake = 1.24 if key == "coin" else WHIRLS[key][0]
    if sec >= brake + 0.086:
        return
    skid = beat(sec, 0.147, 0.293, brake - 0.221, brake)
    if key == "copter":
        skid *= 1 - ease(0.561, 0.821, sec)
    brace = pulse(sec, 0, 0.144, 0.31)
    energy = a.spring - 1
    step = tau * (4.02 + 0.64 * energy) * (sec - 0.208) + 0.54 * a.lead
    lean = sin(step * 0.5 - 0.58) * skid
    shrug = sin(step - 0.35) * skid
    dip = cos(2 * step - 1.161) * skid
    p.chest += V((-0.062 * brace + 0.039 * shrug, 0.042 * brace, -0.021 * dip))
    p.hip += V((0.068 * brace - 0.041 * shrug, -0.038 * brace, -0.015 * dip))
    p.head += V((-0.083 * brace + 0.081 * lean, 0.036 * lean, 0.062 * lean))
    p.back.z += 0.055 * brace + 0.039 * lean
    p.face.y += 6 * brace + 7 * lean
    p.face.z += (8 if a.canine else 14) * skid - 7 * brace
    p.haunchTwist -= 9 * lean
    p.bodyTwist += 8 * shrug - 6 * lean
    p.attach()
    for hand, _ in SIDES:
        for i in (0, 1):
            phase = step + (pi if (hand == 1) == (i == 1) else 0) - 0.286 * i
            rise = max(0, sin(phase)) ** 1.57
            sweep = cos(phase)
            x = hand * (0.382 + 0.067 * rise) + (-0.114 if i else 0.128) * sweep
            y = (0.549 if i else -0.572) + 0.097 * hand * sweep
            z = (0.164 if i else 0.169) + (0.173 if i else 0.244) * a.spring * rise
            # Erase the older fast step before blending the running feet.
            active = beat(sec, 0.13, 0.178, brake - 0.218, brake)
            home = mix(p.paws[hand, i], legs(hand)[i][-1], active)
            foot = mix(home, V((x, y, z)), skid)
            toe = mix((1 - active) * p.toes[hand, i], V(((17 if i else -27) * rise, 0, 18 * sweep)), skid)
            solve = back_foot if i else wrist
            solve(p, hand, foot, toe, beat(sec, 0, 0.142, brake - 0.161, brake + 0.086))


def recover(p, a, key, sec):
    """The shoulders shake once, the ears shake twice. A dog starts
    shaking at the nose. A cat blinks, then flicks each ear separately.
    """
    start = WHIRLS[key][2]
    t = sec - start
    if t < -0.102 or t > 0.46:
        return
    clear = beat(t, 0, 0.08, 0.25, 0.42) * (0.8 if key == "teeter" else 1)
    # Replace the stock fast shake. Preserve the squint and release.
    old = tau * (t - 0.030) / 0.118
    speed = 4.89 if a.canine else 4.23
    angle = tau * (t - 0.025) * speed
    snap = a.lead * sin(angle) * (1.12 if a.canine else 0.76)
    shake = (snap - sin(old)) * clear
    follow = (a.lead * sin(angle - 1.23) - sin(old - 1.1)) * clear
    push = pulse(t, -0.102, 0.109, 0.361)
    p.face += V((-7 * push, 13 * shake, 18 * shake))
    p.head += V((0.036 * shake + 0.071 * snap * clear, -0.066 * push, 0.041 * push))
    p.chest.x += 0.046 * snap * clear
    p.hip.x -= 0.037 * snap * clear
    p.back.z += 0.034 * push
    p.attach()
    for hand, _ in SIDES:
        p.ears[hand] += V((6 * push, -20 * follow, 8 * follow))
        if not a.canine:
            p.ears[hand].z += (
                hand * 17 * pulse(t, 0.101, 0.204, 0.343)
                if hand == a.lead
                else hand * 21 * pulse(t, 0.213, 0.32, 0.452)
            )
        wrist(p, hand, p.paws[hand, 0], p.toes[hand, 0], push)
        back_foot(p, hand, p.paws[hand, 1], p.toes[hand, 1], push)


def classic_fall(p, a, sec):
    """A last attempt to catch the balance, then the spine rolls down
    first. The hands don't catch up until the second bounce. One paw
    tries to reach the stars as the rest sink into the floor.
    """
    if sec <= 1.171 or sec >= 3.512:
        return
    lurch = pulse(sec, 1.206, 1.427, 1.615) - pulse(sec, 1.604, 1.779, 1.963)
    lose = pulse(sec, 1.68, 1.859, 2.045)
    impact = pulse(sec, 2.024, 2.101, 2.24)
    rock = beat(sec, 2.14, 2.289, 2.956, 3.144)
    test = pulse(sec, 2.318, 2.579, 2.931)
    right = pulse(sec, 2.813, 3.032, 3.231)
    surge = pulse(sec, 3.097, 3.255, 3.512)
    recoil = sin(tau * (sec - 2.193) / 0.746) * rock
    soft = 0.88 if a.canine else 1
    # A pointy ear is a poor prop. Flatten the lower ear on contact,
    # leave the skull off it and let the broad back carry the weight.
    rest = beat(sec, 1.935, 2.088, 2.97, 3.111)
    flat = beat(sec, 1.859, 2.039, 3.017, 3.125)
    mass = (0.049 if a.hound else 0.257 if a.name == "pitbull" else 0.192) * rest
    if a.name in ("Atlas", "Miso", "Mochi", "husky"):
        p.tailRoot.z -= 0.082 * rest
    p.hip.z += mass + 0.037 * rock
    p.chest.z += 0.727 * mass
    p.head.z -= 0.481 * mass
    p.turn.y += 8.31 * recoil + 7 * right
    p.hip += V((-0.059 * recoil, 0.044 * rock, -0.053 * right))
    p.chest += V((0.052 * recoil + 0.08 * right, 0.035 * impact, -0.077 * test + 0.042 * right))
    p.back.z += 0.082 * lose - 0.062 * test
    p.head += V(
        (
            -0.124 * lose + 0.073 * recoil + 0.104 * right,
            -0.072 * lose,
            -0.076 * test - 0.048 * right + 0.058 * surge,
        )
    )
    p.face += V((-11 * rock + 9 * right + 7 * lose, -8 * recoil + 12 * right, 12 * test - 8 * right))
    p.bodyTwist += 9 * lose + 11 * recoil
    p.haunchTwist -= 8 * recoil + 6 * right
    p.squeeze += 0.034 * impact - 0.039 * right
    if a.canine:
        p.jaw += 0.213 * test
    else:
        p.jaw *= 1 - 0.584 * test
    p.attach()
    p.tail = [
        v + V((-0.181 * recoil, -0.106 * rest, -0.16 * right - 0.14 * test)) * (i / NTAIL) ** 2
        for i, v in enumerate(p.tail)
    ]
    for hand, _ in SIDES:
        lead = hand == a.lead
        # The two loose paws keep different time even at rest.
        delay = sec - (0.0 if lead else 0.062)
        flare = pulse(delay, 1.769, 1.94, 2.121)
        trail = pulse(delay, 2.013, 2.123, 2.294)
        rebound = pulse(delay, 2.119, 2.227, 2.431)
        fold = beat(delay, 2.167, 2.424, 2.901, 3.041)
        reach = pulse(delay, 2.291 if lead else 2.658, 2.529 if lead else 2.82, 2.816 if lead else 2.96)
        brace = pulse(delay, 2.848, 3.06, 3.242)
        flatten = 22 if hand < 0 else 10
        if a.canine:
            flatten *= 0.7 if a.name in ("husky", "corgi") else 0.17
        p.ears[hand] += V(
            (flatten * flat + 8 * rebound - 9 * reach, hand * (12 * trail - 9 * brace), hand * 17 * reach)
        )
        reach *= 1 if a.canine or lead else 0.44
        # Seen upside down, the folded elbow is below the wrist.
        x = 0.128 + 0.126 * flare - 0.015 * fold + 0.128 * trail + 0.066 * brace
        y = -0.136 - 0.088 * flare + 0.183 * trail - 0.112 * rebound - 0.164 * reach - 0.12 * brace
        z = -0.613 - 0.073 * flare + 0.153 * trail - 0.148 * rebound + 0.093 * fold - 0.223 * reach
        tip = p.shoulders[hand] + V((hand * x, y, z))
        toe = V((-24 - 22 * soft * fold + 38 * reach - 11 * brace, 9 * hand * flare, 11 * hand))
        f = sec - (0.039 if hand < 0 else 0)
        air = beat(f, 1.688, 1.902, 3.01, 3.248)
        catch = max(0, -hand * lurch)
        step = V((hand * 0.137, -0.058, 0.051)) * catch
        load = mix(p.paws[hand, 0] + step, tip, air)
        swing = beat(sec, 1.171, 1.313, 3.327, 3.512)
        wrist(p, hand, load, mix(p.toes[hand, 0], toe, air), swing)
        # Ankles circle inward on the rebound. One last sleepy kick
        # draws the haunch forward just before the roll to all fours.
        kick = pulse(delay, 2.413, 2.606, 2.877) if not lead else pulse(delay, 2.673, 2.802, 2.97)
        kick *= a.spring * (1 if not lead else 0.54)
        x = 0.199 + 0.075 * flare + 0.084 * trail - 0.032 * kick
        y = 0.121 + 0.183 * rebound - 0.165 * kick - 0.147 * right
        z = -0.637 + 0.164 * trail - 0.115 * rebound + 0.041 * fold - 0.203 * kick - 0.029 * hand
        tip = p.thighs[hand] + V((hand * x, y, z))
        toe = V((18 + 31 * rebound - 25 * kick, hand * 15 * flare, hand * 11))
        air = beat(f, 1.735, 1.987, 2.997, 3.182)
        load = mix(p.paws[hand, 1], tip, air)
        back_foot(p, hand, load, mix(p.toes[hand, 1], toe, air), swing)


def tumble(p, a, key, t):
    sec = CLIPS[key].duration * t
    scurry(p, a, key, sec)
    if key == "spin":
        classic_fall(p, a, sec)
    elif key == "trip":
        stumble(p, a, sec)
    elif key == "teeter":
        overbalance(p, a, sec)
    elif key in ("coin", "timber"):
        topple(p, a, key, sec)
    elif key == "copter":
        glide(p, a, sec)
    recover(p, a, key, sec)


def finish(p, name, key, t, spring, lead, canine=False):
    """Last pass on the pose before the animator keys it."""
    actor = Player(name, spring, lead, canine)
    if key in WHIRLS:
        tumble(p, actor, key, t)
    elif key == "puff":
        puff(p, actor, t * CLIPS[key].duration)
    elif key in ("huddle", "tiny"):
        bundle(p, actor, key, t * CLIPS[key].duration)
    elif key in ("boop", "wonder"):
        curious(p, actor, key, t * CLIPS[key].duration)
    elif key in ("roll", "curl", "uncurl"):
        wheel(p, actor, key, t)
    elif key == "type":
        typing(p, actor, t)
    elif key == "groove":
        rhythm(p, actor, t)
    elif key == "wobble":
        wobble(p, actor, t)
    elif key == "peek":
        peeking(p, actor, t)
    elif key == "stalk":
        stalk(p, actor, t)
    elif key == "pounce":
        spring_forward(p, actor, t)
    elif key == "leap":
        spring_up(p, actor, t)
    elif key == "perk":
        delight(p, actor, t)
    elif key == "eat":
        nibble(p, actor, t)
    elif key == "yum":
        savour(p, actor, t)
    elif key == "groom":
        if canine:
            shake_off(p, actor, t)
        else:
            wash(p, actor, t)
    elif key == "knead":
        if canine:
            dig(p, actor, t)
        else:
            knead(p, actor, t)
    elif key == "stretch":
        stretch(p, actor, t)
    elif key == "scratch":
        scratch(p, actor, t)
    elif key == "yawn":
        yawn(p, actor, t)
    elif key == "tail":
        hunt(p, actor, t)
    elif key == "resettle":
        circle(p, actor, t)
    elif key == "belly":
        belly(p, actor, t)
    elif key == "lie":
        drift_off(p, actor, t)
    elif key in ("sleep", "dream"):
        doze(p, actor, key, t)
    elif key in ("wake", "quick"):
        wake_up(p, actor, key, t)
    elif key in ("grip", "carry"):
        hold(p, actor, key, t)
    elif key == "yarn":
        chase(p, actor, t)
    elif key in ("idle", "sit", "loading", "listen"):
        on_watch(p, actor, key, t)
    elif key in ("lower", "rise"):
        seat(p, actor, key, t)
    elif key == "meow":
        call(p, actor, t)
    elif key in ("tiptoe", "walk", "trot", "canter", "run"):
        stride(p, actor, key, t)
    elif key in ("left", "right", "both"):
        swat(p, actor, key, t)
    elif key == "rear":
        beg(p, actor, t)
    elif key == "star":
        star(p, actor, t)
    elif key == "duck":
        hide(p, actor, t)
    return p

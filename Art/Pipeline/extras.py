"""What only the live cat does: little habits, dreams, and answers to the desktop.

Written the same way as motions.py and registered next to it. These are packed into the
.cat file and baked into the Blender file, but have no sprite sheets.
"""

from motions import *


def patter(p, degrees, much, wide=0.200, high=0.255):
    """Paws that keep up with a turn on the spot. Each one lands ahead of it, stays where
    it is on the floor while he comes round over it, and is picked up behind."""
    for s, _ in SIDES:
        for fore in (True, False):
            home = p.paws[s, 0 if fore else 1]
            step = (degrees / 118 + (0.0 if fore == (s > 0) else 0.5)) % 1.0
            if step < 0.62:
                u, lift = 1 - 2 * step / 0.62, 0.0
            else:
                u, lift = -1 + 2 * cubic((step - 0.62) / 0.38), sin(pi * (step - 0.62) / 0.38)
            spread = 1 + wide * much
            swing = 34 * u * much
            tip = rot(0, 0, swing) @ V((home.x * spread, home.y * spread, home.z))
            tip.z += high * lift * much
            p.plant(s, fore, tip, ((-24 if fore else 20) * lift * much, 0, swing * 0.7))


def chased_tail():
    """Bent round to his left, with the tip just out of reach of his nose."""
    return bezier_path(
        [
            (0, 0, 0),
            (0.120, 0.300, 0.050),
            (0.360, 0.500, 0.110),
            (0.680, 0.520, 0.180),
            (0.980, 0.330, 0.250),
            (1.130, 0.020, 0.330),
            (1.120, -0.300, 0.420),
        ]
    )


CHASED = chased_tail()


# ---- Now and then, before he lies down -----------------------------------------------
@clip("yawn", "Yawn", 144, 58, False, "Rest", 32, "Sit", "Sit")
def yawn(t):
    """A breath that won't stop. Chin down, then the head goes back with the jaw wide and
    the ears flat, a tremble at the top, and a smack of the lips."""
    p = seated()
    dip = pulse(t, 0.0, 0.120, 0.270)
    wide = beat(t, 0.150, 0.400, 0.600, 0.760)
    strain = sin(tau * 13 * t) * beat(t, 0.360, 0.450, 0.560, 0.660)
    smack = 0.42 * pulse(t, 0.790, 0.830, 0.875) + 0.30 * pulse(t, 0.875, 0.910, 0.955)
    p.chest.z += 0.070 * wide - 0.045 * dip
    p.chest.y += 0.035 * wide
    p.hip.z += 0.016 * wide
    p.back.y += 0.050 * wide
    p.head += V((0, 0.085, 0.085)) * wide + V((0, -0.060, -0.125)) * dip
    p.head.z += 0.010 * strain - 0.040 * pulse(t, 0.720, 0.810, 0.930)
    p.face += V((-30, 7, 5)) * wide + V((14, 0, 0)) * dip
    p.face.y += 5 * sin(tau * 2.2 * (t - 0.780)) * beat(t, 0.780, 0.830, 0.930, 1.0)
    p.jaw = max(wide, smack)
    p.lids(max(0.55 * dip, beat(t, 0.190, 0.310, 0.735, 0.860)))
    p.squeeze = -0.034 * wide + 0.040 * dip + 0.030 * pulse(t, 0.720, 0.800, 0.910)
    p.attach()
    for s, _ in SIDES:
        p.ears[s] += V((-34, 24 * s, -8 * s)) * wide
        twitch(p, s, 0.55 * pulse(t, 0.905, 0.945, 0.995))
        p.paws[s, 0].y -= 0.050 * wide
    p.tail = [v + V((0, 0, 0.230 * wide)) * (j / NTAIL) ** 3 for j, v in enumerate(p.tail)]
    return p


@clip("scratch", "Scratch an ear", 156, 62, False, "Rest", 32, "Sit", "Sit")
def scratch(t):
    """Up comes the hind paw, and the head goes to meet it. He swings round to the front
    for it, or nobody would see the leg against the rest of him."""
    p = seated()
    p.turn.z = 40 * beat(t, 0.010, 0.190, 0.800, 0.970)
    up = beat(t, 0.030, 0.205, 0.770, 0.930)
    rub = beat(t, 0.190, 0.250, 0.700, 0.780)
    k = sin(tau * 21 * t) * rub
    p.hip += V((-0.150, 0.030, -0.015)) * up
    p.chest += V((-0.165, 0.050, -0.070)) * up
    p.haunchTwist = -22 * up
    p.bodyTwist = -10 * up
    p.head += V((-0.045, 0.080, -0.200)) * up
    p.head += V((-0.016, -0.010, 0.012)) * k
    p.face += V((2, 27, 26)) * up
    p.face += V((1.5, 4.5, 2)) * k
    p.lids(beat(t, 0.165, 0.250, 0.760, 0.850))
    p.squeeze = 0.022 * up
    p.attach()
    p.plant(
        1,
        False,
        mix(p.paws[1, 1], V((0.790, -0.400, 1.360)) + V((0.050, 0.040, 0.140)) * k, up),
        (V((0, 0, 25)) + (V((-70, 20, 10)) - V((0, 0, 25))) * up),
        mix(p.knees[1], V((0.840, -0.330, 0.640)), up),
        mix(p.hocks[1], V((1.080, -0.330, 1.000)) + V((0.020, 0.020, 0.060)) * k, up),
    )
    p.ears[1] += V((-12 + 9 * k, 24 + 10 * k, 0)) * up
    p.ears[-1] += V((4, -8, 4)) * up
    # Then a shake, to get them all lying the right way again.
    shake = sin(tau * 9.5 * (t - 0.860)) * beat(t, 0.860, 0.900, 0.950, 1.0)
    p.face += V((0, 8, 12)) * shake
    for s, _ in SIDES:
        p.ears[s].y -= 13 * shake
    p.tail = [v + V((0.050 * k, 0, 0.060 * up)) * (j / NTAIL) ** 3 for j, v in enumerate(p.tail)]
    return p


TAIL_SECONDS = 4.6


def tail_turned(s):
    """Degrees to his left. He comes round slowly, gets faster, and runs out of breath."""
    return 1080 * steady(s, 0.820, 2.980, 0.760)


@clip("tail", "Chase his tail", 276, 110, False, "Everyday", 32, "Sit", "Sit")
def tail(t):
    """Something moved back there. Round after it he goes, three times, and it is always
    just ahead. Then he sits down as if nothing had happened."""
    s = TAIL_SECONDS * t
    p = seated()
    notice = beat(s, 0.060, 0.320, 0.700, 0.900)
    up = beat(s, 0.420, 0.760, 2.940, 3.420)
    wiggle = sin(tau * 5.2 * s) * beat(s, 0.560, 0.660, 0.780, 0.880)
    run = beat(s, 0.780, 1.080, 2.760, 3.060)
    reel = sin(tau * 1.7 * (s - 2.900)) * beat(s, 2.900, 3.080, 3.300, 3.620)
    p.blend(stand(), up)
    crouch = beat(s, 0.480, 0.680, 0.780, 0.980)
    p.hip += V((0.060 * run + 0.075 * wiggle, 0, -0.060 * crouch - 0.085 * run))
    p.chest += V((0.185 * run, 0.045 * run, -0.170 * crouch - 0.130 * run))
    p.back += V((-0.075 * run, 0, 0.030 * run))
    p.head += V((0.420, 0.170, -0.150)) * run + V((0.190, 0.110, -0.060)) * notice * (1 - run)
    p.head.z -= 0.110 * crouch
    p.face += V((8, 8, 66)) * run + V((4, 6, 62)) * notice * (1 - run)
    p.gaze = V((0.9, -0.2, 1.0)) * max(run, notice)
    p.attach()
    # The tip gives itself away, and stays a nose ahead from then on.
    flick = pulse(s, 0.100, 0.200, 0.330) + pulse(s, 0.420, 0.520, 0.640)
    p.tail = [mix(a, b, run) for a, b in zip(p.tail, CHASED)]
    p.tail = [
        v + V((0.020, 0.060 * sin(tau * 2.6 * s - 2.2 * u), 0.300 * flick + 0.060 * run * sin(tau * 3.1 * s))) * u**3
        for v, u in zip(p.tail, [j / NTAIL for j in range(NTAIL + 1)])
    ]
    patter(p, tail_turned(s), run)
    p.turn.z = tail_turned(s)
    p.turn.y = 9 * run - 7 * reel
    p.head.x += 0.090 * reel
    p.face.y += 13 * reel
    p.lids(max(0.55 * beat(s, 2.980, 3.120, 3.360, 3.560), beat(s, 4.020, 4.070, 4.100, 4.170)))
    # Who, me?
    who = beat(s, 3.560, 3.800, 4.300, 4.580)
    p.face += V((-9, -7, -27)) * who
    p.head += V((-0.045, 0, 0.045)) * who
    p.gaze = p.gaze + V((-0.6, 0.7, 0)) * who
    for q, _ in SIDES:
        p.ears[q] += V((-14 * run, 0, 0))
        twitch(p, q, 0.60 * pulse(s, 3.760, 3.860 + 0.05 * q, 4.020))
    p.pivot = V((0.060, 0, 0))
    p.attach()
    return p


@clip("knead", "Make biscuits", 228, 91, False, "Rest", 32, "Sit", "Sit")
def knead(t):
    """Left, right, left, right, with his eyes shut."""
    p = seated()
    down = beat(t, 0.020, 0.150, 0.870, 0.985)
    p.blend(low(), 0.46 * down)
    w = tau * 7 * t
    push = sin(w)
    p.chest += V((0.050 * push, 0.020 * cos(2 * w), 0.026 * cos(2 * w))) * down
    p.head += V((0.040 * sin(w - 0.5), 0.030, 0.060 + 0.024 * cos(2 * w - 0.6))) * down
    p.face += V((9 + 3 * cos(2 * w - 0.4), 7 * sin(w - 0.5), 4 * sin(w - 0.7))) * down
    p.bodyTwist = 7 * push * down
    p.hip.x -= 0.018 * push * down
    p.lids(beat(t, 0.120, 0.220, 0.840, 0.930))
    p.tailTo("sit", 0.8 * down)
    p.attach()
    for s, _ in SIDES:
        a = w if s > 0 else w + pi
        lift = max(0.0, sin(a)) ** 0.9
        press = max(0.0, -sin(a))
        home = p.paws[s, 0]
        tip = home + V((-0.030 * s, -0.100 * cos(a) - 0.060, 0.190 * lift - 0.004 * press)) * down
        p.plant(s, True, tip, (V((-38 * lift + 9 * press, 0, 4 * s)) * down), p.elbows[s] + V((0.020 * s, 0, 0.060 * lift)) * down)
        p.ears[s] += V((-7, 13 * s, 0)) * down
    p.sway(tau * 2 * t, 0.42 * down)
    p.tail = [V((v.x, v.y, max(v.z, -0.300))) for v in p.tail]
    return p


# ---- In his sleep --------------------------------------------------------------------
@clip("dream", "Dream", 204, 82, False, "Rest", 32, "Sleep", "Sleep")
def dream(t):
    """He is after something. His paws run, his ears follow it, and then he sighs."""
    p = sleep(0.25 * t)
    chase = beat(t, 0.110, 0.230, 0.640, 0.800)
    fits = chase * (0.62 + 0.38 * sin(tau * 3.4 * t))
    w = tau * 17 * t
    sigh = pulse(t, 0.760, 0.860, 0.990)
    p.chest.z += 0.050 * sigh
    p.head += V((0.024 * sin(w * 0.5), -0.020, 0.040 + 0.030 * sin(w))) * fits
    p.head.z += 0.030 * sigh
    p.face += V((-7 + 4.5 * sin(w * 0.5), 5.5 * sin(w * 0.33), 0)) * chase
    p.jaw = 0.34 * pulse(t, 0.270, 0.310, 0.350) + 0.28 * pulse(t, 0.430, 0.470, 0.515) + 0.24 * sigh
    p.attach()
    for s, _ in SIDES:
        for i in (0, 1):
            a = w + (0 if (s > 0) == (i == 0) else pi)
            much = fits * (1.0 if i == 0 else 0.72)
            p.paws[s, i] += V((0.030 * s, 0.150 * sin(a) - 0.070, 0.150 * max(0.0, cos(a)))) * much
            p.toes[s, i] += V((-16 * cos(a) * much, 0, 0))
        twitch(p, s, 1.70 * fits * max(0.0, sin(w * 0.37 + s)))
    lash = 0.560 * fits * sin(w * 0.42)
    p.tail = [v + V((0, 0, abs(lash))) * (j / NTAIL) ** 3 for j, v in enumerate(p.tail)]
    return p


def belly_up():
    """On his back without a care. As in flat_out, this is before he is rolled over, so
    down is up in the air."""
    p = flat_out()
    p.hip = V((-0.030, 0.400, 0.660))
    p.chest = V((-0.020, -0.400, 0.650))
    p.head = V((-0.020, -0.930, 0.600))
    p.face = V((68, 6, -16))
    p.lids(1.0)
    p.attach()
    for s, _ in SIDES:
        p.ears[s] = V((-10, 16 * s, -4 * s))
        root = p.shoulders[s]
        # The forepaws hang over his chest, bent at the wrist.
        p.plant(
            s, True, root + V((0.060 * s, -0.330, -0.690)), (58, 8 * s, -8 * s), root + V((0.150 * s, 0.050, -0.480))
        )
        root = p.thighs[s]
        p.plant(
            s,
            False,
            root + V((0.400 * s, 0.170, -0.760)),
            (12, 12 * s, 24 * s),
            root + V((0.330 * s, -0.200, -0.330)),
            root + V((0.420 * s, 0.200, -0.500)),
        )
    return p


BELLY_SECONDS = 9.0


@clip("belly", "Belly up", 540, 216, False, "Rest", 32, "Sleep", "Sleep")
def belly(t):
    """Too warm. He rolls onto his back, stays there with his paws in the air, and rolls
    back again."""
    s = BELLY_SECONDS * t
    p = sleeping()
    over = beat(s, 0.250, 1.150, 7.650, 8.700)
    lie = beat(s, 1.000, 1.700, 7.200, 7.800)
    breath = (1 - cos(tau * s / 2.4)) * 0.5
    stretch_ = beat(s, 0.700, 1.200, 1.500, 2.100)
    p.head.z += 0.060 * pulse(s, 0.050, 0.300, 0.700)
    p.chest.z += 0.050 * pulse(s, 0.0, 0.260, 0.620)
    out = belly_up()
    out.chest.z -= 0.050 * breath
    out.back.z -= 0.070 * breath
    out.jaw = 0.26 + 0.10 * breath
    out.face += V((3 * breath, 5 * sin(tau * s / 6.1), 6 * sin(tau * s / 7.3)))
    kick = sin(tau * 5.5 * s) * (beat(s, 4.100, 4.200, 4.520, 4.700) + 0.6 * beat(s, 5.900, 5.980, 6.160, 6.300))
    for q, _ in SIDES:
        out.paws[q, 0] += V((0.012 * sin(tau * s / 4.7 + q), -0.110 * stretch_, -0.190 * stretch_ - 0.030 * breath))
        out.paws[q, 1] += V((0.020 * q * sin(tau * s / 5.3), 0.060 * stretch_, -0.170 * stretch_))
        out.ears[q].x += 5 * sin(tau * s / 5.9 + q)
    out.paws[1, 1] += V((0, 0.050 * kick, 0.040 * kick))
    out.toes[1, 1] += V((14 * kick, 0, 0))
    out.paws[-1, 0] += V((0, 0.030 * kick, 0.020 * kick))
    out.tail = [
        v + V((0.110 * sin(tau * s / 4.4 - 1.9 * u) * u, 0, 0))
        for v, u in zip(out.tail, [j / NTAIL for j in range(NTAIL + 1)])
    ]
    out.pivot = V((0, 0, 0.480))
    out.turn = V((0, 0, -32))
    p.pivot = V((0, 0, 0.480))
    p.blend(out, over)
    # Over his right side. A little too far, and back.
    p.turn.y = -168 * over - 7 * pulse(s, 0.950, 1.200, 1.700)
    p.turn.z = -32 - 6 * over
    p.lids(1.0)
    p.attach()
    p.ground = 0.0002
    return p


@clip("resettle", "Turn over", 228, 91, False, "Rest", 32, "Sleep", "Sleep")
def resettle(t):
    """This side is done. Up, once round without opening his eyes much, and down again."""
    s = 3.8 * t
    p = sleeping()
    up = beat(s, 0.150, 0.800, 2.500, 3.250)
    p.blend(low(), beat(s, 0.050, 0.500, 2.750, 3.500))
    p.blend(stand(), 0.52 * up)
    turn = 360 * steady(s, 0.700, 2.650, 0.520)
    walk_ = beat(s, 0.650, 0.950, 2.350, 2.700)
    p.head += V((0, 0.020, -0.120)) * up
    p.head.x += 0.045 * sin(tau * turn / 150) * walk_
    p.face += V((9, 6 * sin(tau * turn / 150), 0)) * up
    p.lids(1 - 0.46 * beat(s, 0.450, 0.800, 2.500, 2.950))
    p.jaw = 0.50 * beat(s, 0.500, 0.720, 0.900, 1.150)
    p.squeeze = 0.040 * pulse(s, 3.050, 3.250, 3.600)
    p.attach()
    patter(p, turn * 0.9, walk_, 0.04, 0.150)
    p.tailTo("round", 0.70 * walk_)
    # He settles into the hollow he has made, and that takes a wriggle.
    p.hip.x += 0.045 * sin(tau * 2.3 * (s - 2.900)) * beat(s, 2.900, 3.050, 3.350, 3.650)
    p.turn.z = -32 * (1 - up) - turn
    p.attach()
    return p


# ---- When something happens ----------------------------------------------------------
def crouched():
    """Belly to the floor in front and his behind in the air."""
    p = Pose()
    p.hip = V((0, 0.420, 0.840))
    p.chest = V((0, -0.390, 0.600))
    p.head = V((0, -0.780, 0.870))
    p.back = V((0, 0, 0.020))
    p.face = V((-4, 0, 0))
    p.gaze = V((0, 0, 1.0))
    p.tailTo("sprint")
    p.tailRoot = V((0, 0.320, 0.060))
    p.attach()
    for s, _ in SIDES:
        p.plant(s, True, (s * 0.330, -0.800, 0.169), (0, 0, 4 * s), (s * 0.420, -0.400, 0.330))
        p.plant(
            s, False, (s * 0.330, 0.330, 0.164), (0, 0, 6 * s), (s * 0.350, 0.080, 0.470), (s * 0.345, 0.480, 0.330)
        )
        p.ears[s] = V((9, 2 * s, -3 * s))
    return p


@clip("stalk", "Stalk", 54, 22, True, "Reactions", 32, "Stalk", "Stalk")
def stalk(t):
    """Eyes wide, chin low, and a wiggle to get the aim right."""
    p = crouched()
    w = tau * t
    k = sin(2 * w)
    p.hip += V((0.125 * k, 0, 0.016 * cos(4 * w)))
    p.haunchTwist = 13 * k
    p.head += V((-0.012 * k, 0, 0.010 * sin(w)))
    p.face.y = -2.5 * k
    p.attach()
    for s, _ in SIDES:
        p.paws[s, 1].z += 0.060 * max(0.0, s * k)
        p.knees[s].x += 0.040 * k
    p.tail = [
        v + V((0.240 * sin(2 * w - 2.0 * u), 0, 0.050 * cos(2 * w - 1.5 * u))) * u**2
        for v, u in zip(p.tail, [j / NTAIL for j in range(NTAIL + 1)])
    ]
    return p


@clip("pounce", "Pounce", 37, 15, False, "Reactions", 32, "Stalk", "Stand")
def pounce(t):
    """The engine carries him through the air. This is only what he does on the way."""
    p = crouched()
    press = pulse(t, 0.0, 0.110, 0.230)
    fly = beat(t, 0.130, 0.300, 0.440, 0.620)
    land = beat(t, 0.520, 0.640, 0.700, 0.860)
    p.hip.z -= 0.140 * press
    p.chest.z -= 0.050 * press
    p.blend(stand(), ease(0.150, 0.330, t))
    p.hip += V((0, 0.120, 0.050)) * fly + V((0, 0.020, 0.090)) * land
    p.chest += V((0, -0.120, 0.090)) * fly + V((0, 0.060, -0.300)) * land
    p.head += V((0, -0.110, 0.030)) * fly + V((0, 0.020, -0.400)) * land
    p.face += V((3, 0, 0)) * fly + V((13, 0, 0)) * land
    p.gaze.z = 1 - ease(0.700, 0.950, t)
    p.squeeze = 0.050 * land
    p.tailTo("sprint", fly)
    p.tailTo("pole", 0.70 * land)
    p.attach()
    for s, _ in SIDES:
        tip = p.paws[s, 0]
        p.plant(s, True, tip + V((-0.090 * s, -0.560, 0.250)) * fly + V((-0.060 * s, -0.140, 0)) * land, (V((-42, 0, 0)) * fly))
        tip = p.paws[s, 1]
        p.plant(s, False, tip + V((0, 0.480, 0.190)) * fly, (V((52, 0, 0)) * fly))
        p.ears[s] += V((-20, 6 * s, 0)) * fly
    return p


def desk():
    """Sat up to a keyboard of his own, both paws on the keys."""
    p = seated()
    p.hip += V((0, 0.040, -0.010))
    p.chest += V((0, -0.080, -0.070))
    p.head += V((0, -0.080, -0.110))
    p.face = V((9, 0, 0))
    p.gaze = V((0, -0.55, 0.4))
    p.attach()
    for s, _ in SIDES:
        p.plant(s, True, (s * 0.200, -0.860, 0.245), (4, 0, -4 * s), (s * 0.330, -0.420, 0.520))
    return p


@clip("type", "Type along", 36, 14, True, "Reactions", 32, "Type", "Type")
def typing(t):
    """One key with each paw. The engine borrows the two raised poses and puts them where
    the keys are really pressed."""
    p = desk()
    for s, u in ((1, pulse(t, 0.0, 0.25, 0.50)), (-1, pulse(t, 0.50, 0.75, 1.0))):
        p.chest += V((-0.026 * s, 0, 0.014)) * u
        p.head += V((-0.030 * s, 0, 0.016)) * u
        p.face += V((-2, -5 * s, -4 * s)) * u
        p.bodyTwist += -5 * s * u
    p.attach()
    for s, u in ((1, pulse(t, 0.0, 0.25, 0.50)), (-1, pulse(t, 0.50, 0.75, 1.0))):
        tip = V((s * 0.200, -0.860, 0.245)) + V((0.050 * s, 0.040, 0.470)) * u
        p.plant(s, True, tip, (4 - 34 * u, 0, -4 * s), (s * (0.330 + 0.040 * u), -0.420, 0.520 + 0.110 * u))
        p.ears[s] += V((0, 5 * s, 0)) * u
    return p


@clip("groove", "Bob to music", 70, 28, True, "Reactions", 32, "Sit", "Sit")
def groove(t):
    """Two beats, one to each side."""
    p = seated()
    w = tau * t
    side = sin(w)
    # Down on the beat, and up again more slowly.
    q = (2 * t) % 1.0
    hit = ease(0.0, 0.200, q) * (1 - ease(0.200, 0.900, q))
    p.hip.x += 0.022 * side
    p.chest += V((0.058 * side, 0, -0.030 * hit))
    p.bodyTwist = 6 * side
    p.head += V((0.085 * sin(w - 0.35), -0.030 * hit, -0.085 * hit))
    p.face += V((11 * hit, 11 * sin(w - 0.30), 7 * sin(w - 0.55)))
    p.lids(1.0)
    p.squeeze = 0.026 * hit
    p.attach()
    for s, _ in SIDES:
        p.ears[s] += V((-9 * hit, 6 * s * hit, 0))
        p.paws[s, 0].z += 0.085 * max(0.0, -s * side) ** 1.5
    tap = max(0.0, sin(2 * w + 0.9)) ** 2
    p.tail = [v + V((0.080 * side, 0, 0.300 * tap)) * (j / NTAIL) ** 3 for j, v in enumerate(p.tail)]
    return p


@clip("perk", "Perk up", 90, 36, False, "Reactions", 32, "Stand", "Stand")
def perk(t):
    """Something good has happened. Straight up in the air, then he can't keep still."""
    p = stand()
    dip = pulse(t, 0.0, 0.110, 0.200)
    air = beat(t, 0.150, 0.290, 0.300, 0.440)
    land = pulse(t, 0.400, 0.470, 0.600)
    glee = beat(t, 0.540, 0.620, 0.840, 0.980)
    w = tau * 5.5 * t
    p.hip.z += -0.170 * dip + 0.040 * air - 0.150 * land
    p.chest.z += -0.200 * dip + 0.070 * air - 0.190 * land + 0.090 * glee
    p.head += V((0, 0, -0.230 * dip + 0.090 * air - 0.240 * land + 0.070 * glee))
    p.head.x += 0.050 * sin(w * 0.5) * glee
    p.face += V((-13 * air - 8 * glee + 6 * land, 9 * sin(w * 0.5) * glee, 0))
    p.gaze = V((0, 0.5, 1.0)) * beat(t, 0.030, 0.120, 0.480, 0.580)
    p.lids(beat(t, 0.560, 0.620, 0.830, 0.920))
    p.squeeze = 0.060 * dip - 0.040 * air + 0.075 * land
    p.jaw = 0.55 * beat(t, 0.570, 0.640, 0.780, 0.880)
    p.tailTo("pole", max(air, 0.85 * glee))
    p.sway(w, 0.85 * glee)
    p.offset.z = 0.620 * air
    p.attach()
    for s, _ in SIDES:
        p.ears[s] += V((8, -5 * s, 0)) * beat(t, 0.020, 0.090, 0.400, 0.520)
        step = max(0.0, s * sin(w)) * glee
        p.paws[s, 0].z += 0.170 * air + 0.190 * step
        p.paws[s, 0].y -= 0.080 * air
        p.paws[s, 1].z += 0.150 * air + 0.090 * max(0.0, -s * sin(w)) * glee
        p.toes[s, 0] += V((-34 * air - 26 * step, 0, 0))
        p.toes[s, 1] += V((26 * air, 0, 0))
    return p


# ---- In Play -------------------------------------------------------------------------
@clip("eat", "Eat", 54, 22, True, "Play", 32, "Eat", "Eat")
def eat(t):
    """Head down over it, two bites to a round."""
    p = low()
    w = tau * t
    chew = max(0.0, sin(2 * w))
    p.hip.z += 0.070
    p.chest += V((0, -0.030, -0.050))
    p.head = V((0.020 * sin(w), -0.900 - 0.020 * chew, 0.610 + 0.055 * chew))
    p.face = V((25 - 9 * chew, 5 * sin(w), 5 * sin(w + 0.6)))
    p.jaw = 0.62 * chew
    p.gaze = V((0, -0.7, 0.5))
    p.lids(0.30 + 0.12 * sin(w))
    p.tailTo("swish", 0.65)
    p.attach()
    for s, _ in SIDES:
        p.plant(s, True, (s * 0.390, -0.560, 0.169), (0, 0, 8 * s), (s * 0.450, -0.180, 0.330))
        p.ears[s] = V((-6 - 7 * chew, 11 * s, 0))
    p.sway(w, 0.55)
    p.tail = [V((v.x, v.y, max(v.z, -0.250))) for v in p.tail]
    return p


@clip("yum", "Lick his lips", 72, 29, False, "Play", 32, "Sit", "Sit")
def yum(t):
    p = seated()
    glad = beat(t, 0.050, 0.190, 0.820, 0.980)
    lick = pulse(t, 0.120, 0.200, 0.290) + pulse(t, 0.310, 0.390, 0.480) + 0.8 * pulse(t, 0.500, 0.580, 0.660)
    p.head += V((0, 0.020, 0.070)) * glad
    p.head.x += 0.030 * sin(tau * 2 * t) * glad
    p.face += V((-11 - 5 * lick, 9 * sin(tau * 2 * t), 0)) * glad
    p.jaw = 0.46 * lick
    p.lids(beat(t, 0.060, 0.150, 0.760, 0.880))
    p.chest.z += 0.024 * glad
    p.attach()
    for s, _ in SIDES:
        twitch(p, s, 0.5 * pulse(t, 0.700, 0.780 + 0.03 * s, 0.900))
    p.tail = [v + V((0, 0, 0.300 * glad)) * (j / NTAIL) ** 3 for j, v in enumerate(p.tail)]
    return p


@clip("leap", "Leap", 48, 19, False, "Play", 32, "Stand", "Stand")
def leap(t):
    """Straight up after something, with both paws, and a clap at the top."""
    p = crouched()
    press = pulse(t, 0.0, 0.120, 0.220)
    up = beat(t, 0.130, 0.340, 0.460, 0.680)
    land = pulse(t, 0.640, 0.740, 0.900)
    p.hip.z -= 0.150 * press
    p.blend(stand(), ease(0.120, 0.260, t))
    p.blend(wave(1, True), up)
    clap = pulse(t, 0.330, 0.420, 0.520)
    p.hip.z -= 0.140 * land
    p.chest.z -= 0.220 * land
    p.head.z -= 0.260 * land
    p.face.x += -10 * up + 9 * land
    p.gaze = V((0, 0.8, 1.0)) * (1 - ease(0.620, 0.800, t))
    p.squeeze = 0.060 * land
    p.offset.z = 0.740 * (4 * clamp((t - 0.160) / 0.520) * (1 - clamp((t - 0.160) / 0.520)))
    p.tailTo("pole", up)
    p.attach()
    for s, _ in SIDES:
        p.paws[s, 0] += V((-0.560 * s, -0.080, 0.100)) * clap * up
        tip = p.paws[s, 1]
        p.plant(s, False, tip + V((0, 0.120, -0.060)) * up, (V((46, 0, 0)) * up))
        p.ears[s] += V((-14, 5 * s, 0)) * up
    return p


@clip("peek", "Peek out", 240, 96, True, "Play", 32, "Box", "Box")
def peek(t):
    """For inside the box. Only his ears, then his eyes over the edge, a look each way,
    and down again."""
    p = low()
    p.hip += V((0, -0.130, 0.040))
    p.chest += V((0, 0.080, 0.020))
    p.head += V((0, 0.180, 0.020))
    p.attach()
    for s, _ in SIDES:
        p.plant(s, True, (s * 0.250, -0.500, 0.169), (0, 0, 3 * s), (s * 0.330, -0.260, 0.330))
    p.tailTo("curl")
    rise_ = beat(t, 0.120, 0.250, 0.800, 0.900)
    p.blend(seated(), 0.92 * rise_)
    p.tail = TEMPLATES["curl"].copy()  # or it would go through the side
    p.tail = [V((v.x * (1 - 0.30 * rise_), v.y, v.z)) for v in p.tail]
    look = wind(t, (0.250, 0), (0.340, 1), (0.460, 1), (0.570, -1), (0.690, -1), (0.780, 0))
    p.face += V((3, 5 * look, 34 * look)) * rise_
    p.gaze = V((0.8 * look, 0.1, 0.8)) * rise_
    p.head.x += 0.060 * look * rise_
    p.lids(beat(t, 0.500, 0.515, 0.530, 0.560))
    for s, _ in SIDES:
        # Hands on the edge.
        p.plant(
            s,
            True,
            mix(p.paws[s, 0], V((s * 0.330, -0.640, 1.060)), rise_),
            (V((-10, 0, 0)) * rise_),
            mix(p.elbows[s], V((s * 0.340, -0.300, 0.800)), rise_),
        )
        twitch(p, s, 0.8 * (pulse(t, 0.030, 0.060 + 0.01 * s, 0.100) + pulse(t, 0.930, 0.955, 0.990)))
    return p

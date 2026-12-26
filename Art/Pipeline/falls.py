"""What comes of being shaken too hard. He whirls on the spot, and then it goes wrong in
one of six ways. All of them start and end on his feet, and take less than four seconds.

Times are in seconds. Positive x is his left, he looks along negative y, and z is up. A
positive lean goes over to his right, where the viewer sees his legs rather than his back.
The engine adds the streaks of the whirl, dust where he lands and stars round his head. When
that happens is in the table of falls in Companion.cpp, so change both together.
"""

from extras import *


def spinner(until, turns, back=34.0, burst=0.330):
    """Degrees to his left by the clock. He winds up a little against the turn, bursts
    into it and runs down evenly, to face the way he did."""
    n, fine = round(until * 100), 10
    pace, sums = 0.0, [0.0]
    for i in range(n * fine):
        s = (i + 0.5) / (100 * fine)
        pace += ease(0.120, burst, s) * max(0.0, until + 0.050 - s) ** 0.80
        if (i + 1) % fine == 0:
            sums.append(pace)
    table = [(360 * turns + back) * v / sums[-1] - back * ease(0.010, 0.170, i / 100) for i, v in enumerate(sums)]

    def turned(s):
        x = clamp(s / until) * (len(table) - 1)
        i = min(len(table) - 2, int(x))
        return mix(table[i], table[i + 1], x - i)

    return turned


def whirling(p, s, until, degrees, wild=1.0):
    """On his feet and round, faster than his paws can follow. Ears and tail fly out, and he
    wobbles like a top. Tells how much of it there is."""
    crouch = beat(s, 0.000, 0.140, 0.165, 0.360)
    whirl = beat(s, 0.170, 0.340, until - 0.240, until - 0.020)
    w = tau * (s - 0.560) / 0.360
    top = 7.5 * wild * sin(w) * beat(s, 0.280, 0.420, until - 0.240, until - 0.060)
    p.hip += V((0, 0, -0.250 * crouch - 0.120 * whirl))
    p.chest += V((0.030 * sin(w) * whirl, 0, -0.275 * crouch - 0.100 * whirl))
    p.head += V((0.050 * sin(w - 0.7) * whirl, 0.040 * whirl, -0.345 * crouch - 0.120 * whirl))
    p.face += V((-15 * crouch + 5 * whirl, -11 * sin(w - 0.7) * whirl, -16 * crouch + 9 * whirl))
    p.bodyTwist += 7 * whirl
    p.squeeze += 0.070 * crouch - 0.030 * whirl
    p.gaze.z = 0.8 * whirl
    p.tailTo("whip", 0.6 * crouch)
    p.tailTo("fling", 0.70 * whirl)
    p.sway(tau * s / 0.360, 0.40 * whirl)
    p.turn.y -= top
    p.turn.z += degrees
    p.attach()
    for s_, _ in SIDES:
        p.ears[s_] += V((-13 * whirl, 20 * s_ * whirl, -6 * s_ * whirl))
    patter(p, degrees, whirl, 0.240, 0.300)
    return whirl


def shaken(p, s, a, much=1.0):
    """Eyes shut tight, he shakes the last of it off. The ears are always late."""
    clear = beat(s, a, a + 0.080, a + 0.250, a + 0.420) * much
    k = sin(tau * (s - a - 0.030) / 0.118) * clear
    late = sin(tau * (s - a - 0.030) / 0.118 - 1.1) * clear
    p.face += V((4 * clear, 13 * k, 18 * k))
    p.head += V((0.036 * k, 0, -0.020 * clear))
    for s_, _ in SIDES:
        p.ears[s_] += V((-7 * clear, -20 * late, 8 * late))
    p.tail = [v + V((0.060 * late * u, 0, 0)) for v, u in zip(p.tail, [(j / NTAIL) ** 2 for j in range(NTAIL + 1)])]
    return beat(s, a - 0.010, a + 0.045, a + 0.330, a + 0.420)


def getting_up(p, rise):
    """Low on all fours, on the way to his feet."""
    p.hip += V((0, 0, -0.400 * rise))
    p.chest += V((0, 0, -0.420 * rise))
    p.head += V((0, 0, -0.440 * rise))
    p.face += V((5 * rise, 0, 0))


def wide_paws(p, much, fore=0.150, hind=0.150):
    for s_, _ in SIDES:
        for front, by in ((True, fore), (False, hind)):
            tip = p.paws[s_, 0 if front else 1]
            p.plant(s_, front, tip + V((s_ * by * much, 0, 0)), p.toes[s_, 0 if front else 1])


def flop_tail(p, points, much):
    """Limp along the floor, given from its root."""
    p.tail = [mix(a, b, much) for a, b in zip(p.tail, bezier_path([(0, 0, 0)] + points))]


# ---- The one everybody knows --------------------------------------------------------
CLASSIC = spinner(1.32, 4)


@clip("spin", "Spin and fall", 216, 216)
def spin(t):
    """Four turns, a lurch one way and then the other, and over he goes. Flat on his back
    with his legs in the air and his tongue out."""
    s = 3.6 * t
    p = stand()
    whirl = whirling(p, s, 1.32, CLASSIC(s))
    reel = beat(s, 1.180, 1.420, 1.780, 1.960)
    # The brakes: his feet stop, and the rest of him doesn't at once.
    skid = pulse(s, 1.190, 1.320, 1.500)
    side = wind(s, (1.160, 0), (1.450, 1), (1.760, -1.12), (1.930, 0))
    late = wind(s, (1.230, 0), (1.500, 1), (1.800, -1.15), (1.980, 0))
    p.hip += V((0.105 * side, 0, -0.200 * reel - 0.050 * abs(side)))
    p.chest += V((0.200 * side, 0, -0.180 * reel))
    p.head += V((0.400 * late, -0.050 * reel, -0.250 * reel))
    p.face += V((5 * reel, 20 * late, 26 * skid))
    p.bodyTwist += 9 * skid - 5 * side * reel
    p.tailTo("whip", beat(s, 1.080, 1.230, 1.270, 1.450))
    p.tailTo("pole", beat(s, 1.330, 1.450, 1.540, 1.700))
    p.tailTo("whip", 0.8 * beat(s, 1.690, 1.830, 1.860, 2.000))
    p.attach()
    for s_, _ in SIDES:
        light = (clamp(-side) if s_ > 0 else clamp(side)) * beat(s, 1.190, 1.340, 1.830, 1.930)
        for fore in (True, False):
            i = 0 if fore else 1
            tip = p.paws[s_, i] + V((s_ * 0.120 * reel, 0, 0))
            tip += V((s_ * 0.180, -0.190 if fore else -0.030, 0.460 if fore else 0.220)) * light
            p.plant(s_, fore, tip, p.toes[s_, i] + V(((-34 if fore else 12) * light, 0, 0)))

    # Over, by the back, and it hurts a little.
    lean = wind(s, (1.150, 0), (1.310, -10), (1.470, -12), (1.750, 13), (1.755, 13))
    lean += 148 * cubic(clamp((s - 1.690) / 0.430) ** 1.55)
    lean += 13 * pulse(s, 2.070, 2.160, 2.290) - 5 * pulse(s, 2.250, 2.330, 2.440)
    lean *= 1 - ease(2.960, 3.270, s)
    down = beat(s, 1.830, 2.060, 2.980, 3.200)
    rise = beat(s, 2.980, 3.170, 3.180, 3.540)
    thud = pulse(s, 2.070, 2.115, 2.250)
    still = beat(s, 2.300, 2.460, 2.880, 2.990)
    out = flat_out()
    kick = pulse(s, 2.600, 2.650, 2.720) + 0.7 * pulse(s, 2.720, 2.765, 2.830)
    for s_, _ in SIDES:
        for i in (0, 1):
            # Legs arrive after the rest of him, fly up with the bounce, and sag.
            flap = -0.30 * pulse(s, 2.090, 2.180, 2.320) + 0.13 * pulse(s, 2.260, 2.360, 2.500)
            sag = ease(2.350, 2.800, s) * 0.10
            out.paws[s_, i] += V((s_ * (0.05 * flap + 0.10 * sag), (-0.5 if i == 0 else 0.5) * flap * 0.55, -0.22 * flap + sag))
            out.toes[s_, i] += V((14 * still * sin(tau * (s - 2.3) / 0.85 + s_ + 2 * i), 0, 0))
        out.ears[s_] += V((20 * thud, 12 * s_ * thud, 0))
    out.paws[1, 1] += V((0.02, 0.20, -0.06)) * kick
    out.knees[1] += V((0, 0.10, -0.02)) * kick
    out.head += V((0.050 * sin(tau * (s - 2.350) / 0.950) * still, 0, -0.050 * thud))
    out.face += V((3 * thud, 11 * sin(tau * (s - 2.350) / 0.950 - 0.5) * still, 7 * sin(tau * (s - 2.350) / 0.950) * still))
    out.jaw = 0.62 * beat(s, 2.110, 2.200, 2.900, 3.020)
    slap = 0.34 * pulse(s, 2.110, 2.230, 2.400)
    out.tail = [
        v + V((0.050 * sin(tau * (s - 2.3) / 0.85 - 2.6 * u) * u, 0, 0.4 * slap * u * u))
        for v, u in zip(out.tail, [j / NTAIL for j in range(NTAIL + 1)])
    ]
    squeeze, gaze, jaw = p.squeeze, p.gaze, out.jaw
    p.pivot = out.pivot = V((0, 0, 0.560))
    out.turn = p.turn.copy()
    getting_up(p, rise)
    p.attach()
    wide_paws(p, rise)
    p.blend(out, down)
    p.jaw = jaw
    p.squeeze = squeeze + 0.110 * thud - 0.030 * pulse(s, 2.110, 2.210, 2.330)
    p.gaze = gaze + V((0, 0, 0.9)) * down
    p.turn.y -= lean
    p.turn.z -= 33 * beat(s, 1.700, 2.100, 2.970, 3.280)
    p.attach()
    shut = shaken(p, s, 3.130)
    p.lids(max(shut, 0.75 * pulse(s, 2.070, 2.110, 2.200)))
    p.spiral = beat(s, 0.420, 0.620, 3.080, 3.150)
    p.ground = 0.0002 + 0.115 * (pulse(s, 2.090, 2.180, 2.270)) + 0.034 * pulse(s, 2.270, 2.325, 2.380)
    return p


# ---- Over his own feet ----------------------------------------------------------------
TRIPPED = spinner(1.10, 3)


def nosedive():
    """Chin on the floor, front paws lost under him, and his bottom high in the air."""
    p = Pose()
    p.hip = V((0, 0.300, 1.050))
    p.chest = V((0, -0.420, 0.520))
    p.back = V((0, 0.060, 0.070))
    p.head = V((0, -0.930, 0.560))
    p.face = V((21, 0, 0))
    p.tailRoot = V((0, 0.300, 0.150))
    p.tailTo("pole", 0.80)
    p.attach()
    for s, _ in SIDES:
        p.plant(s, True, (s * 0.560, -0.150, 0.169), (0, 0, 118 * s), (s * 0.480, -0.330, 0.330))
        p.plant(
            s, False, (s * 0.310, 0.560, 0.190), (14, 0, 4 * s), (s * 0.320, 0.270, 0.640), (s * 0.325, 0.610, 0.440)
        )
        p.ears[s] = V((22, 20 * s, 0))
    return p


@clip("trip", "Trip", 222, 89, False, "Reactions", 32)
def trip(t):
    """He nearly gets away with it, and then his paws cross. Down on his chin, a short slide,
    and his bottom takes a while to notice that it is up there by itself."""
    s = 3.7 * t
    p = stand()
    whirling(p, s, 1.10, TRIPPED(s), 0.8)
    run = beat(s, 1.020, 1.200, 1.420, 1.560)
    w = tau * (s - 1.080) / 0.300
    p.hip += V((0.090 * sin(w), 0, -0.120)) * run
    p.chest += V((0.130 * sin(w - 0.4), -0.110, -0.150)) * run
    p.head += V((0.210 * sin(w - 0.9), -0.170, -0.190)) * run
    p.face += V((6, 13 * sin(w - 0.9), 0)) * run
    p.tailTo("pole", 0.80 * run)
    p.sway(1.5 * w, 0.8 * run)
    p.attach()
    for s_, _ in SIDES:
        step = max(0.0, sin(w * s_)) * run
        p.plant(s_, True, p.paws[s_, 0] + V((-s_ * 0.300 * step, -0.230 * step, 0.300 * step)), (-24 * step, 0, 0))
        back = max(0.0, -sin(w * s_)) * run
        p.plant(s_, False, p.paws[s_, 1] + V((s_ * 0.050, -0.060 * back, 0.190 * back)), (18 * back, 0, 0))

    dive = beat(s, 1.480, 1.690, 2.880, 3.160)
    thud = pulse(s, 1.650, 1.700, 1.840)
    q = nosedive()
    # Bottom up. It sways, further each time, and then it goes as well.
    sway = sin(tau * (s - 1.760) / 0.520) * beat(s, 1.760, 2.060, 2.280, 2.420)
    over = ease(2.310, 2.560, s) ** 1.6
    plop = pulse(s, 2.530, 2.580, 2.720)
    q.hip += V((0.185 * sway * (0.6 + 0.8 * ease(1.8, 2.3, s)), 0, 0.050 * pulse(s, 1.690, 1.800, 1.930)))
    q.haunchTwist = -21 * sway - 72 * over
    q.hip = mix(q.hip, V((0.330, 0.330, 0.480 + 0.075 * pulse(s, 2.570, 2.650, 2.750))), over)
    q.back += V((0.040, 0, -0.050)) * over
    q.head += V((0.020 * sway, 0, -0.040 * thud + 0.020 * pulse(s, 1.730, 1.800, 1.880) + 0.045 * plop))
    q.face += V((6 * thud - 5 * plop, 5 * sway + 10 * over, 6 * over))
    q.attach()
    for s_, _ in SIDES:
        tip = mix(V((s_ * 0.310, 0.560, 0.190)), V((0.830 + 0.080 * s_, 0.240 + 0.260 * s_, 0.215 + 0.150 * (s_ > 0))), over)
        tip.z += 0.120 * pulse(s, 2.570, 2.660, 2.780) * (1.0 if s_ > 0 else 0.4)
        knee = mix(V((s_ * 0.320 + 0.110 * sway, 0.270, 0.640)), V((0.560 + 0.050 * s_, 0.120 + 0.180 * s_, 0.330 + 0.110 * (s_ > 0))), over)
        heel = mix(V((s_ * 0.325, 0.610, 0.440)), V((0.700 + 0.060 * s_, 0.330 + 0.220 * s_, 0.250 + 0.130 * (s_ > 0))), over)
        q.plant(s_, False, tip, mix(V((14, 0, 4 * s_)), V((4, 62, 10 * s_)), over), knee, heel)
        q.ears[s_] += V((26 * thud, 9 * s_ * thud, 0))
    # The tail stands for as long as his bottom does, and then comes down in its own time.
    q.sway(tau * (s - 1.7) / 0.52, 0.55 * beat(s, 1.700, 1.900, 2.250, 2.500))
    flop_tail(
        q, [(0.18, 0.26, -0.03), (0.42, 0.52, -0.17), (0.74, 0.70, -0.24), (1.08, 0.72, -0.26), (1.36, 0.58, -0.25)],
        ease(2.440, 2.760, s),
    )
    rise = beat(s, 2.880, 3.120, 3.130, 3.520)
    getting_up(p, rise)
    p.attach()
    wide_paws(p, rise)
    q.turn = p.turn.copy()
    p.blend(q, dive)
    slide = ease(1.560, 1.980, s) * (1 - ease(2.900, 3.350, s))
    p.offset += V((0, -0.300 * slide, 0))
    p.squeeze += 0.130 * thud + 0.030 * plop
    p.gaze.z = max(p.gaze.z, 0.9 * dive)
    p.jaw = 0.50 * beat(s, 1.720, 1.800, 2.760, 2.900)
    p.attach()
    shut = shaken(p, s, 3.200)
    p.lids(max(shut, 0.9 * pulse(s, 1.640, 1.700, 1.830), 0.7 * plop))
    p.spiral = beat(s, 0.420, 0.620, 3.140, 3.220)
    p.ground = 0.0002 + 0.030 * pulse(s, 1.690, 1.750, 1.820)
    return p


# ---- Nearly ----------------------------------------------------------------------------
TEETERED = spinner(1.10, 3)


@clip("teeter", "Teeter", 228, 91, False, "Reactions", 32)
def teeter(t):
    """He sits down with a bump and sways round and round, a little further every time. Too
    far. He hangs there, rowing with his paws, and gets one down just in time."""
    s = 3.8 * t
    p = stand()
    whirling(p, s, 1.10, TEETERED(s), 0.8)
    sit = beat(s, 1.060, 1.280, 3.280, 3.560)
    bump = pulse(s, 1.230, 1.290, 1.430)
    q = seated()
    much = 0.070 + 0.185 * ease(1.350, 2.350, s)
    round_ = beat(s, 1.260, 1.480, 2.280, 2.460)
    w = tau * (s - 1.300) / 0.640
    oops = beat(s, 2.300, 2.540, 2.900, 3.030)
    caught = pulse(s, 2.890, 2.960, 3.120)
    row = beat(s, 2.460, 2.560, 2.820, 2.900)
    q.hip += V((0.200 * much * sin(w), 0, -0.030 * bump)) * round_
    q.chest += V((1.05 * much * sin(w), 0.85 * much * cos(w), -0.030)) * round_
    q.head += V((2.30 * much * sin(w - 0.55), 1.70 * much * cos(w - 0.55), -0.090 - 0.25 * much)) * round_
    q.face += V((52 * much * cos(w - 0.9), 95 * much * sin(w - 0.9), 34 * much * sin(w - 1.5))) * round_
    q.chest += V((0, 0, -0.070 * bump)) + V((-0.050, 0.030, 0.050)) * oops
    q.head += V((0, 0, -0.130 * bump)) + V((0.130, 0, 0.060)) * oops
    # Over on one hip, looking down at where he is about to be.
    q.face += V((6, -17, -26)) * oops
    q.attach()
    for s_, _ in SIDES:
        k = tau * (s - 2.460) / 0.190 + (0 if s_ > 0 else pi)
        paddle = V((0.060 * sin(k), -0.170 * cos(k), 0.150 * sin(k)))
        up = V((s_ * 0.170, -0.330, 0.560 if s_ > 0 else 0.330)) + paddle
        tip = q.paws[s_, 0] + V((s_ * 0.070, -0.030, 0)) * round_ + up * oops * (1 if s_ > 0 else row)
        if s_ < 0:  # the one that saves him
            tip = mix(tip, V((-0.760, -0.420, 0.169)), beat(s, 2.830, 2.930, 3.100, 3.300))
        q.plant(s_, True, tip, (-30 * oops, 0, 6 * s_))
        if s_ > 0:
            q.plant(
                1, False, q.paws[1, 1] + V((0.120, -0.120, 0.300 + 0.050 * sin(k))) * oops, (V((-26, 0, 25))),
                q.knees[1] + V((0.040, -0.050, 0.170)) * oops, q.hocks[1] + V((0.060, -0.030, 0.210)) * oops,
            )
        q.ears[s_] += V((8 * round_ + 9 * bump - 16 * oops, 6 * s_ * round_, 0))
    q.tail = [
        v + V((0.200 * much * sin(w - 2.2 * u), 0, 0.50 * oops * u)) * u * 1.5
        for v, u in zip(q.tail, [j / NTAIL for j in range(NTAIL + 1)])
    ]
    q.turn = p.turn.copy()
    p.blend(q, sit)
    p.pivot = V((-0.230, 0.150, 0.150)) * (s > 1.120)
    p.turn.y -= 36 * oops - 5 * caught + 1.6 * sin(tau * (s - 2.5) / 0.085) * beat(s, 2.500, 2.580, 2.800, 2.880)
    p.squeeze += 0.095 * bump + 0.030 * caught
    dizzy = beat(s, 0.420, 0.620, 2.340, 2.420)
    p.gaze.z = max(p.gaze.z, 0.9 * dizzy, 1.0 * oops)
    p.gaze.x += 0.8 * oops
    p.jaw = max(0.40 * beat(s, 1.480, 1.620, 2.260, 2.360), 0.34 * oops)
    p.attach()
    # That was close.
    sigh = beat(s, 3.060, 3.170, 3.250, 3.400)
    p.chest.z -= 0.050 * sigh
    p.head += V((0, -0.030, -0.085)) * sigh
    p.face.x += 9 * sigh
    p.attach()
    shut = shaken(p, s, 3.330, 0.8)
    p.lids(max(shut, sigh, 0.7 * bump))
    p.spiral = dizzy
    p.ground = 0.0002 + 0.050 * pulse(s, 1.290, 1.350, 1.420)
    return p


# ---- Like a coin ------------------------------------------------------------------------
@clip("coin", "Coin", 228, 91, False, "Reactions", 32)
def coin(t):
    """Stiff as a board he leans further out the slower he turns, round and round his edge,
    faster and faster, until he rattles flat on the floor."""
    s = 3.8 * t
    p = stand()
    turned = COINED(s)
    # The whirl is over before he starts to lean out.
    whirling(p, s, 1.24, turned, 0.4)
    tilt = 5 * ease(0.700, 0.980, s) + 14 * ease(0.940, 1.250, s) + 71 * clamp((s - 1.120) / 0.800) ** 2.1 * (s > 1.120)
    tilt = min(tilt, 90.0)
    # Which way he leans, in turns. The end is over his right side.
    x = clamp((s - 0.700) / 1.500)
    way = -(1.0 - x) ** 1.35 * 3.0
    rattle = (s > 1.900) * exp(-max(0.0, s - 1.900) * 7.0) * 13.0
    r = tau * (5.5 * (s - 1.900) + 7.0 * (s - 1.900) ** 2)
    stiff = beat(s, 0.980, 1.300, 2.560, 2.800)
    limp = beat(s, 2.560, 2.780, 2.920, 3.140)
    lie = 1 - ease(2.900, 3.240, s)
    p.hip.z += 0.030 * stiff
    p.chest += V((0, 0.030, 0.070)) * stiff
    p.head += V((0, 0.070, 0.090)) * stiff
    p.face = mix(p.face, V((-9, 0, 0)), stiff)
    p.tailTo("pole", 0.25 * stiff)
    p.attach()
    for s_, _ in SIDES:
        # Four straight legs, a little apart. They only sag once it is quiet.
        sag = V((0.110 * s_ - 0.100, 0, 0.120)) * limp
        p.plant(
            s_, True, mix(p.paws[s_, 0], V((s_ * 0.360, -0.640, 0.150)), stiff) + sag, p.toes[s_, 0] * (1 - stiff)
        )
        p.plant(
            s_, False, mix(p.paws[s_, 1], V((s_ * 0.360, 0.640, 0.150)), stiff) + sag, p.toes[s_, 1] * (1 - stiff)
        )
        p.ears[s_] = mix(p.ears[s_], V((-4, 7 * s_, 0)), stiff)
        twitch(p, s_, 0.9 * pulse(s, 2.470, 2.520 + 0.02 * s_, 2.590))
    flop_tail(
        p, [(0.02, 0.27, 0.10), (-0.05, 0.55, 0.15), (-0.18, 0.84, 0.13), (-0.33, 1.12, 0.06), (-0.44, 1.36, -0.06)],
        0.85 * beat(s, 2.500, 2.760, 2.900, 3.150),
    )
    rise = beat(s, 2.920, 3.160, 3.170, 3.560)
    getting_up(p, rise)
    p.attach()
    wide_paws(p, rise)
    # The middle of him stays where it is, so his paws slide out from under him.
    p.pivot = V((0, 0, mix(0.420, 1.060, ease(1.150, 1.600, s))))
    p.offset.y -= 0.200 * ease(1.600, 1.980, s) * lie
    # Leaning out is measured on the floor, and he turns on it at the same time.
    a = radians(360 * way - turned)
    level = tilt * lie
    lean = -level + rattle * cos(r) * lie
    p.turn.x = level * sin(a) * (1 - ease(1.500, 1.880, s))
    p.turn.y += lean * mix(cos(a), 1.0, ease(1.500, 1.880, s))
    p.turn.x += 0.55 * rattle * sin(r) * lie
    p.squeeze += 0.040 * pulse(s, 1.900, 1.950, 2.060)
    p.gaze.z = max(p.gaze.z, 0.9 * lie * ease(0.9, 1.1, s))
    p.jaw = 0.40 * beat(s, 2.500, 2.600, 2.840, 2.960)
    p.attach()
    shut = shaken(p, s, 3.260)
    p.lids(shut)
    p.spiral = beat(s, 0.420, 0.620, 3.190, 3.280)
    p.ground = 0.0002
    return p


COINED = spinner(2.05, 5, burst=0.360)


# ---- Up, up, and down again ---------------------------------------------------------------
FLOWN = spinner(1.42, 4, back=20.0, burst=0.560)


def rug():
    """Flat on his belly, with a leg in every direction."""
    p = low()
    p.hip = V((0, 0.300, 0.455))
    p.chest = V((0, -0.330, 0.450))
    p.back = V((0, 0, -0.020))
    p.head = V((0, -0.780, 0.520))
    p.face = V((12, 0, 0))
    p.tailRoot = V((0, 0.310, -0.060))
    p.attach()
    for s, _ in SIDES:
        p.plant(s, True, (s * 1.020, -0.800, 0.150), (0, 0, 58 * s), (s * 0.640, -0.560, 0.220))
        p.plant(
            s, False, (s * 0.960, 0.880, 0.150), (0, 0, 138 * s), (s * 0.560, 0.480, 0.250), (s * 0.780, 0.700, 0.190)
        )
        p.ears[s] = V((14, 26 * s, 0))
    flop_tail(p, [(0.02, 0.30, -0.16), (0.09, 0.62, -0.23), (0.05, 0.95, -0.24), (-0.10, 1.26, -0.24), (-0.22, 1.50, -0.23)], 1)
    return p


@clip("copter", "Take off", 234, 94, False, "Reactions", 32)
def copter(t):
    """His tail does it. Up he goes, paws paddling, as pleased as can be, until it runs down.
    He hangs there, looks at you, and then he is flat on the floor."""
    s = 3.9 * t
    p = stand()
    turned = FLOWN(s)
    whirl = whirling(p, s, 1.42, turned, 0.5)
    fly = beat(s, 0.560, 0.820, 1.960, 2.060)
    high = 0.840 * ease(0.560, 1.300, s) + 0.050 * sin(tau * (s - 0.9) / 0.420) * beat(s, 0.900, 1.100, 1.450, 1.650)
    drop = clamp((s - 1.900) / 0.175)
    high *= 1 - drop * drop
    # The rotor: up from his back, and then a blade that goes round overhead.
    spun = beat(s, 0.300, 0.560, 1.420, 1.760)
    a = radians(-1500 * (s - 0.3) * (1 - 0.32 * ease(1.300, 1.800, s)) - turned)
    limp = ease(1.480, 1.840, s)
    blade = 0.980 - 0.350 * limp
    mast = [V((0, 0.05, 0.200)), V((0, 0.02, 0.520)), V((0, -0.06, 0.860))]
    tip = [mast[-1] + V((sin(a) * blade * u, cos(a) * blade * u, 0.120 * u * (1 - u) * 4 - (0.05 + 0.95 * limp) * u * u)) for u in (0.30, 0.65, 1.0)]
    p.tail = [mix(x, y, spun) for x, y in zip(p.tail, bezier_path([V((0, 0, 0))] + mast + tip))]
    p.tailTo("bow", ease(1.500, 1.850, s) * (1 - drop))
    # Dangling, and paddling as if it helped.
    p.hip += V((0, 0, 0.040)) * fly
    p.chest += V((0, 0, 0.100)) * fly
    p.head += V((0, 0, 0.110)) * fly
    p.face += V((-7, 0, 0)) * fly
    look = beat(s, 1.560, 1.640, 1.700, 1.760)
    p.face += V((30, 0, 0)) * look  # down
    p.head += V((0, -0.050, -0.080)) * look
    there = beat(s, 1.730, 1.780, 1.950, 2.010)  # and at you
    p.face += V((-4, 0, 14)) * there
    p.gaze = V((0, 0, 1.0)) * max(fly, there)
    p.attach()
    for s_, _ in SIDES:
        k = tau * s / 0.230 + (0 if s_ > 0 else pi)
        busy = fly * (1 - ease(1.420, 1.640, s))
        up = fly * drop
        for fore in (True, False):
            i = 0 if fore else 1
            home = V((s_ * 0.290, -0.560 if fore else 0.420, 0.300))
            tip_ = mix(p.paws[s_, i], home, fly)
            tip_ += V((0, 0.170 * sin(k + (0 if fore else 1.9)), 0.090 * cos(k + (0 if fore else 1.9)))) * busy
            tip_ += V((s_ * 0.420, -0.120 if fore else 0.180, 0.520)) * up
            p.plant(s_, fore, tip_, ((-30 if fore else 34) * fly, 0, 0))
        p.ears[s_] += V((0, -9 * s_, 0)) * there + V((16, -8 * s_, 0)) * up
    p.tailTo("pole", up)

    splat = beat(s, 2.030, 2.085, 2.920, 3.240)
    thud = pulse(s, 2.060, 2.100, 2.270)
    q = rug()
    q.hip.z -= 0.050 * thud
    q.chest.z -= 0.040 * thud
    q.head += V((0, 0, -0.020 * thud + 0.055 * pulse(s, 2.140, 2.220, 2.330)))
    q.face += V((3 * thud, 7 * sin(tau * (s - 2.4) / 1.0) * beat(s, 2.350, 2.550, 2.750, 2.920), 0))
    for s_, _ in SIDES:
        for i in (0, 1):
            q.paws[s_, i].z += 0.170 * pulse(s, 2.090, 2.170 + 0.02 * i, 2.300)
        q.ears[s_] += V((20 * thud, 8 * s_ * thud, 0))
    q.toes[-1, 1] += V((-22, 0, 0)) * (pulse(s, 2.560, 2.600, 2.660) + pulse(s, 2.670, 2.710, 2.770))
    # The tail is the last to arrive.
    late = 1 - ease(2.120, 2.400, s)
    q.tail = [mix(v, w, 0.86 * late) for v, w in zip(q.tail, TEMPLATES["pole"])]
    q.tail = [
        v + V((0, 0, 0.240 * u * u)) * (pulse(s, 2.390, 2.450, 2.540) + 0.8 * pulse(s, 2.700, 2.770, 2.860))
        for v, u in zip(q.tail, [j / NTAIL for j in range(NTAIL + 1)])
    ]
    # Bottom first, and then the front comes off the floor with a pop.
    rise = beat(s, 2.900, 3.080, 3.090, 3.420)
    getting_up(p, 0.75 * rise)
    p.chest.z -= 0.160 * beat(s, 2.900, 3.000, 3.080, 3.230)
    p.head.z -= 0.160 * beat(s, 2.900, 3.000, 3.090, 3.260)
    p.attach()
    wide_paws(p, rise, 0.220, 0.190)
    q.turn = p.turn.copy()
    p.blend(q, splat)
    p.squeeze += 0.155 * thud - 0.060 * pulse(s, 3.080, 3.190, 3.320) - 0.045 * fly * drop
    p.jaw = max(0.42 * beat(s, 0.800, 0.950, 1.400, 1.540), 0.46 * beat(s, 2.200, 2.300, 2.820, 2.950))
    p.attach()
    shut = shaken(p, s, 3.340)
    blink = pulse(s, 1.830, 1.865, 1.900)
    p.lids(max(shut, blink, 0.5 * thud))
    p.spiral = max(beat(s, 0.420, 0.620, 0.660, 0.820), beat(s, 2.080, 2.180, 3.240, 3.350))
    p.ground = 0.0002 + high + 0.055 * pulse(s, 2.110, 2.180, 2.250)
    return p


# ---- And down like a tree --------------------------------------------------------------------
TIMBERED = spinner(1.12, 3)


@clip("timber", "Timber", 228, 91, False, "Reactions", 32)
def timber(t):
    """He stops on the spot, perfectly. Nose up, eyes shut, as proud as anything. Then he
    slowly tips over, without moving a paw."""
    s = 3.8 * t
    p = stand()
    whirling(p, s, 1.12, TIMBERED(s), 0.5)
    proud = beat(s, 1.080, 1.240, 1.640, 1.900)
    stiff = beat(s, 1.120, 1.260, 2.680, 2.880)
    limp = beat(s, 2.700, 2.880, 2.980, 3.180)
    bow_ = pulse(s, 1.080, 1.170, 1.290)
    p.hip.z += 0.030 * stiff - 0.060 * bow_
    p.chest += V((0, 0.060, 0.130)) * stiff + V((0, 0, -0.140)) * bow_
    p.head += V((0, 0.110, 0.170)) * stiff + V((0, 0, -0.160)) * bow_
    p.face = mix(p.face, V((-10, 0, 0)), stiff) + V((-13, 0, 0)) * proud
    p.tailTo("pole", 0.35 * stiff)
    p.attach()
    for s_, _ in SIDES:
        sag = V((0.100 * s_ - 0.110, 0.040, 0.130)) * limp
        p.plant(s_, True, mix(p.paws[s_, 0], V((s_ * 0.310, -0.560, 0.160)), stiff) + sag, p.toes[s_, 0] * (1 - stiff))
        p.plant(s_, False, mix(p.paws[s_, 1], V((s_ * 0.310, 0.560, 0.160)), stiff) + sag, p.toes[s_, 1] * (1 - stiff))
        p.ears[s_] = mix(p.ears[s_], V((-6, 5 * s_, 0)), stiff)
    lie = 1 - ease(2.960, 3.290, s)
    # A tree: next to nothing at first, and then all at once.
    x = clamp((s - 1.560) / 0.780)
    lean = 90 * x**3.4
    lean += 3.0 * sin(tau * (s - 1.480) / 0.300) * beat(s, 1.420, 1.560, 1.640, 1.860)
    thud = pulse(s, 2.335, 2.380, 2.500)
    quiver = sin(tau * (s - 2.350) / 0.070) * beat(s, 2.340, 2.360, 2.400, 2.640)
    lean += 7 * pulse(s, 2.380, 2.450, 2.530) * -1 + 1.8 * quiver
    # His paws slide out from under him, or he would end up well beside the pointer.
    p.pivot = V((-0.060 * (s > 1.120), 0, mix(0.400, 1.040, ease(1.900, 2.340, s))))
    p.offset.y -= 0.220 * ease(1.950, 2.340, s) * lie
    p.turn.y -= lean * lie
    flop_tail(
        p, [(0.02, 0.27, 0.10), (-0.06, 0.55, 0.14), (-0.21, 0.84, 0.11), (-0.38, 1.10, 0.03), (-0.50, 1.32, -0.09)],
        0.85 * beat(s, 2.640, 2.880, 2.970, 3.200),
    )
    rise = beat(s, 2.980, 3.210, 3.220, 3.600)
    getting_up(p, rise)
    p.attach()
    wide_paws(p, rise)
    p.squeeze += 0.075 * thud
    p.gaze.z = max(p.gaze.z, 0.9 * beat(s, 1.700, 1.800, 3.200, 3.300))
    p.jaw = 0.42 * beat(s, 2.640, 2.740, 2.900, 3.020)
    p.attach()
    shut = shaken(p, s, 3.310)
    p.lids(max(shut, beat(s, 1.110, 1.190, 1.600, 1.700)))
    p.spiral = max(beat(s, 0.420, 0.620, 1.080, 1.140), beat(s, 1.640, 1.720, 3.240, 3.330))
    p.ground = 0.0002 + 0.070 * pulse(s, 2.350, 2.430, 2.500) + 0.016 * pulse(s, 2.500, 2.540, 2.580)
    return p

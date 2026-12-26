"""What he makes of gestures on the trackpad.

The first six are played by the fingers. Up to HELD seconds the further they go, the
further he goes, back and forth as they please. What comes after that runs by itself once
they are lifted. The two at the end are for taps, and run by themselves from the start.

HELD is mirrored in the table of grips in Companion.cpp, so change both together. How large
he gets on the way is up to the engine as well.
"""

from falls import *

HELD = 0.8


def spread_paws(p, fore, hind, much):
    """Paws further apart, or closer together with less than 1."""
    for s_, _ in SIDES:
        for front, by in ((True, fore), (False, hind)):
            i = 0 if front else 1
            tip = p.paws[s_, i]
            p.plant(s_, front, V((tip.x * mix(1.0, by, much), tip.y, tip.z)), p.toes[s_, i])


BRUSH = bezier_path(
    [(0, 0, 0), (0.010, 0.170, 0.260), (0.030, 0.230, 0.560), (-0.020, 0.220, 0.900), (0.030, 0.240, 1.250), (0, 0.200, 1.600)]
)


# ---- Two fingers apart ----------------------------------------------------------------
@clip("puff", "Puff up", 132, 53, False, "Reactions", 32)
def puff(t):
    """As big as a cat can make himself: on tiptoe with his back up and a tail like a
    brush. Then it all goes out of him."""
    s = 2.2 * t
    a = clamp(s / HELD) * (1 - ease(0.860, 1.100, s))
    p = stand()
    full = a**0.8
    strain = sin(tau * 7 * a) * ease(0.55, 0.95, a) * (s <= HELD)
    out = beat(s, 0.840, 1.080, 1.300, 1.620)  # flat, like what is left of a balloon
    flutter = sin(tau * 9.5 * (s - 0.840)) * beat(s, 0.840, 0.900, 1.080, 1.300)
    p.hip += V((0.014 * strain, -0.130, 0.300)) * full + V((0, 0.020, -0.270)) * out
    p.chest += V((0.014 * strain, 0.150, 0.250)) * full + V((0, 0, -0.330)) * out
    p.back += V((0, 0.020, 0.430)) * full
    p.head += V((0.018 * strain, 0.060, 0.130)) * full + V((0.060 * flutter, -0.040, -0.520)) * out
    p.face += V((3, 5, 27)) * full + V((14, 0, 0)) * out + V((0, 7, 9)) * flutter
    p.squeeze = 0.040 * full + 0.050 * out
    p.gaze = V((0, 0.1, 1.0)) * full
    p.jaw = max(0.30 * ease(0.80, 1.0, a) * (s <= 0.9), 0.55 * beat(s, 0.850, 0.900, 1.150, 1.300))
    p.tailTo("pole", 0.35 * full)
    p.tail = [mix(v, w, full) for v, w in zip(p.tail, BRUSH)]
    p.tailTo("sit", 0.7 * out)
    p.attach()
    for s_, _ in SIDES:
        tip = p.paws[s_, 0]
        p.plant(s_, True, tip + V((s_ * -0.040, 0.110, 0.060)) * full, V((26, 0, 0)) * full)
        tip = p.paws[s_, 1]
        p.plant(s_, False, tip + V((s_ * -0.030, -0.200, 0.060)) * full, V((26, 0, 0)) * full)
        p.ears[s_] += V((-26, 24 * s_, 0)) * full + V((14, 16 * s_, 0)) * out
    spread_paws(p, 1.30, 1.25, out)
    if s > HELD:
        p.lids(max(0.62 * out, shaken(p, s, 1.560)))
    p.ground = 0.0002
    return p


# ---- Two fingers together -------------------------------------------------------------
@clip("tiny", "Get tiny", 114, 46, False, "Reactions", 32)
def tiny(t):
    """Paws together, ears flat, and the biggest eyes he has. And up he springs."""
    s = 1.9 * t
    a = clamp(s / HELD) * (1 - ease(0.820, 0.960, s))
    small = a**0.8
    p = stand()
    air = beat(s, 0.850, 0.990, 1.030, 1.180)
    land = pulse(s, 1.150, 1.220, 1.380)
    p.hip += V((0, -0.260, -0.330)) * small + V((0, 0, 0.040)) * air + V((0, 0, -0.150)) * land
    p.chest += V((0, 0.150, -0.300)) * small + V((0, 0, 0.120)) * air + V((0, 0, -0.210)) * land
    p.back += V((0, 0, 0.110)) * small
    p.head += V((0, 0.250, -0.470)) * small + V((0, 0.020, 0.190)) * air + V((0, 0, -0.270)) * land
    p.face += V((-9, 4, 0)) * small + V((-9, 0, 0)) * air + V((7, 0, 0)) * land
    p.gaze = V((0, 0.8, 1.0)) * max(small, air)
    p.squeeze = 0.030 * small - 0.050 * air + 0.070 * land
    p.tailRoot += V((0, -0.060, -0.200)) * small
    p.tailTo("round", 0.96 * small)
    p.tailTo("pole", 0.8 * air)
    p.attach()
    spread_paws(p, 0.62, 0.70, small)
    for s_, _ in SIDES:
        tip = p.paws[s_, 0]
        p.plant(s_, True, tip + V((0, 0.120, 0)) * small + V((s_ * 0.080, -0.090, 0.120)) * air, (V((-30, 0, 0)) * air))
        tip = p.paws[s_, 1]
        p.plant(s_, False, tip + V((0, -0.200, 0)) * small + V((s_ * 0.050, 0.120, 0.060)) * air, (V((34, 0, 0)) * air))
        p.ears[s_] += V((-20, 30 * s_, 0)) * small + V((10, -6 * s_, 0)) * air
    if s > HELD:
        p.lids(shaken(p, s, 1.330, 0.8))
    p.ground = 0.0002 + 0.340 * 4 * clamp((s - 0.900) / 0.270) * (1 - clamp((s - 0.900) / 0.270))
    return p


# ---- Three fingers up -----------------------------------------------------------------
@clip("rear", "Reach up", 120, 48, False, "Reactions", 32)
def rear(t):
    """Up on his hind legs, with both paws as high as they go. He could nearly touch it."""
    s = 2.0 * t
    a = clamp(s / HELD) * (1 - ease(0.900, 1.130, s))
    p = stand()
    up = ease(0.0, 0.80, a)
    high = ease(0.35, 1.0, a)
    wave_ = sin(tau * 5 * (s - 0.800)) * beat(s, 0.800, 0.840, 0.940, 1.040)
    land = pulse(s, 1.080, 1.160, 1.330)
    top = wave(1, True)
    top.hip = V((0, 0.300, 0.840))
    top.chest = V((0, -0.030, 1.420))
    top.head = V((0, -0.090, 2.030))
    top.face = V((-20, 0, 0))
    top.tailTo("sprint")
    top.attach()
    for s_, _ in SIDES:
        top.plant(
            s_, True, mix(V((s_ * 0.620, -0.900, 1.300)), V((s_ * 0.860, -0.560, 2.260)), high), (-40, 24 * s_ * high, 20 * s_),
            mix(V((s_ * 0.480, -0.520, 1.100)), V((s_ * 0.660, -0.330, 1.780)), high),
        )
        top.plant(s_, False, (s_ * 0.360, 0.250, 0.190), (18, 0, 8 * s_))
        top.ears[s_] = V((-8, 5 * s_, 0))
    p.blend(top, up)
    p.hip += V((0.070 * wave_, 0, -0.130 * land))
    p.chest += V((0.090 * wave_, 0, -0.240 * land))
    p.head += V((0.110 * wave_, 0, -0.300 * land))
    p.face.x += 9 * land
    p.gaze = V((0, 1.0, 1.0)) * up
    p.squeeze = 0.060 * land - 0.020 * high
    p.jaw = 0.30 * high
    p.attach()
    for s_, _ in SIDES:
        p.paws[s_, 0] += V((0.100 * wave_, 0, 0.140 * s_ * wave_))
    # And what was that all about? A look to both sides.
    look = wind(s, (1.250, 0), (1.400, 1), (1.540, 1), (1.700, -0.9), (1.800, -0.9), (1.960, 0))
    p.face += V((-3 * abs(look), 5 * look, 27 * look))
    p.gaze.x = 0.8 * look
    p.lids(beat(s, 1.560, 1.600, 1.620, 1.680))
    p.ground = 0.0002
    return p


# ---- Three fingers down ---------------------------------------------------------------
@clip("duck", "Duck", 150, 60, False, "Reactions", 32)
def duck(t):
    """Down flat with his paws over his head. After a while one eye wants to know."""
    s = 2.5 * t
    a = clamp(s / HELD) * (1 - ease(1.720, 2.150, s))
    down = ease(0.0, 0.70, a)
    cover = ease(0.40, 1.0, a) * (1 - ease(1.560, 1.780, s))
    peek_ = beat(s, 1.000, 1.120, 1.700, 1.900)
    p = stand()
    flat = low()
    flat.hip = V((0, 0.390, 0.520))
    flat.chest = V((0, -0.330, 0.530))
    flat.head = V((0, -0.700, 0.660))
    flat.face = V((15, 0, 0))
    flat.tailTo("tuck")
    flat.attach()
    p.blend(flat, down)
    shiver = sin(tau * 15 * s) * beat(s, 0.500, 0.700, 0.950, 1.050)
    p.head += V((0.008 * shiver, 0.020 * cover, 0.075 * peek_))
    p.face += V((-7 * peek_, 0, 0))
    p.squeeze = 0.040 * cover
    p.attach()
    look = wind(s, (1.120, 0), (1.230, 1), (1.360, 1), (1.480, -1), (1.600, -1), (1.720, 0))
    p.face += V((0, 3 * look, 9 * look)) * peek_
    p.gaze = V((0.95 * look, 0.5, 0.8)) * peek_
    for s_, _ in SIDES:
        lift = 0.110 * peek_ * (1.0 if s_ > 0 else 0.45)
        over = p.head + V((s_ * 0.330 + 0.008 * shiver, -0.120, 0.600 + lift))
        p.plant(
            s_, True, mix(p.paws[s_, 0], over, cover), (V((36, 0, -26 * s_)) * cover),
            mix(p.elbows[s_], p.head + V((s_ * 0.760, 0.080, 0.100 + 0.5 * lift)), cover),
        )
        p.ears[s_] = mix(p.ears[s_], V((-52, 20 * s_, 0)), max(cover, 0.6 * down) * (1 - 0.45 * peek_))
    shut = cover * (1 - ease(1.020, 1.140, s))
    second = cover * (1 - ease(1.380, 1.470, s))
    p.blink[1], p.blink[-1] = max(shut, 0.25 * down * (s <= HELD)), max(second, 0.25 * down * (s <= HELD))
    p.ground = 0.0002
    return p


# ---- Everything together ---------------------------------------------------------------
@clip("huddle", "Huddle up", 126, 51, False, "Reactions", 32)
def huddle(t):
    """All of him into as little room as possible, until he pops open again."""
    s = 2.1 * t
    a = clamp(s / HELD) * (1 - ease(0.840, 1.000, s))
    p = stand()
    q = ball()
    q.face = V((52, 0, 0))
    q.head = V((0, -0.400, 0.780))
    q.attach()
    p.blend(q, a**0.85)
    air = beat(s, 0.860, 1.000, 1.080, 1.240)
    land = pulse(s, 1.200, 1.280, 1.440)
    p.hip += V((0, 0.060, 0.030)) * air + V((0, 0, -0.170)) * land
    p.chest += V((0, -0.050, 0.110)) * air + V((0, 0, -0.230)) * land
    p.head += V((0, -0.030, 0.170)) * air + V((0, 0, -0.290)) * land
    p.face += V((-13, 0, 0)) * air + V((8, 0, 0)) * land
    p.gaze.z = air
    p.jaw = 0.45 * beat(s, 0.900, 0.980, 1.120, 1.240)
    p.squeeze += -0.040 * air + 0.075 * land
    p.tailTo("pole", 0.9 * air)
    p.attach()
    for s_, _ in SIDES:
        tip = p.paws[s_, 0]
        p.plant(s_, True, tip + V((s_ * 0.330, -0.230, 0.420)) * air, (V((-38, 0, 0)) * air))
        tip = p.paws[s_, 1]
        p.plant(s_, False, tip + V((s_ * 0.300, 0.260, 0.180)) * air, (V((40, 0, 0)) * air))
        p.ears[s_] += V((0, 14 * s_, 0)) * air
    p.lids(max(beat(a, 0.30, 0.70, 1.5, 2.0) * (s < 0.9), shaken(p, s, 1.420) if s > HELD else 0))
    p.ground = 0.0002 + 0.480 * 4 * clamp((s - 0.880) / 0.360) * (1 - clamp((s - 0.880) / 0.360))
    return p


# ---- Everything apart -------------------------------------------------------------------
@clip("star", "Star jump", 126, 51, False, "Reactions", 32)
def star(t):
    """Up in the air with a leg for every corner. Ta-da!"""
    s = 2.1 * t
    a = clamp(s / HELD) * (1 - ease(0.900, 1.080, s))
    p = stand()
    out = a**0.75
    q = Pose()
    q.hip = V((0, 0.330, 0.900))
    q.chest = V((0, -0.280, 1.060))
    q.head = V((0, -0.560, 1.640))
    q.face = V((8, 0, 0))
    q.tailTo("pole")
    q.attach()
    for s_, _ in SIDES:
        q.plant(s_, True, (s_ * 1.010, -0.760, 1.330), (-46, 0, 40 * s_), (s_ * 0.660, -0.560, 1.130))
        q.plant(s_, False, (s_ * 1.080, 0.700, 0.400), (46, 0, -38 * s_), (s_ * 0.640, 0.480, 0.620), (s_ * 0.880, 0.610, 0.500))
        q.ears[s_] = V((-4, 14 * s_, 0))
    p.blend(q, out)
    land = pulse(s, 1.060, 1.140, 1.310)
    p.hip.z -= 0.200 * land
    p.chest.z -= 0.260 * land
    p.head.z -= 0.330 * land
    p.face.x += 10 * land
    p.squeeze = 0.080 * land - 0.030 * out
    p.gaze.z = out
    p.jaw = 0.60 * ease(0.50, 0.90, a)
    p.pivot = V((0, 0.050, 0.950))
    p.turn.x = -42 * out
    p.attach()
    if s > HELD:
        wide_paws(p, land)
        p.lids(shaken(p, s, 1.320))
    p.ground = 0.0002 + 0.560 * out * (1 - 0.10 * out)
    return p


# ---- Taps ---------------------------------------------------------------------------------
@clip("boop", "Come close", 102, 41, False, "Reactions", 32)
def boop(t):
    """Nose to the glass, to see who is there."""
    s = 1.7 * t
    p = stand()
    dip = pulse(s, 0.0, 0.110, 0.240)
    near = beat(s, 0.160, 0.400, 0.980, 1.280)
    bonk = pulse(s, 0.390, 0.440, 0.580)
    sniff = sin(tau * 5.5 * (s - 0.600)) * beat(s, 0.600, 0.660, 0.840, 0.920)
    p.hip += V((0, 0.040, 0.030)) * near + V((0, 0.050, -0.090)) * dip
    p.chest += V((0, -0.130, -0.110)) * near + V((0, 0.060, -0.120)) * dip
    p.head += V((0, -0.330, -0.090)) * near + V((0, 0.090, -0.110)) * dip + V((0, 0.070, 0)) * bonk
    p.head.z += 0.018 * sniff
    p.face += V((-3, 0, 5)) * near + V((3.5 * sniff, 0, 0)) + V((-6, 0, 0)) * bonk
    p.squeeze = -0.060 * bonk + 0.020 * near
    p.gaze = V((0, 0, 1.0)) * near
    p.tailTo("alert", 0.8 * near)
    p.sway(tau * s / 0.9, 0.4 * near)
    p.attach()
    for s_, _ in SIDES:
        p.ears[s_] += V((9, -5 * s_, 0)) * near + V((-26, 10 * s_, 0)) * bonk
        tip = p.paws[s_, 0]
        p.plant(s_, True, tip + V((0, -0.050 * near, 0.130 * pulse(s, 0.180 + 0.05 * s_, 0.270 + 0.05 * s_, 0.360 + 0.05 * s_))), p.toes[s_, 0])
    p.lids(max(0.95 * pulse(s, 0.380, 0.440, 0.560), beat(s, 0.900, 0.940, 0.950, 1.010)))
    return p


@clip("wonder", "Wonder", 126, 51, False, "Reactions", 32)
def wonder(t):
    """What does that mean? He looks at it from one side, and then from the other."""
    s = 2.1 * t
    p = stand()
    there = beat(s, 0.060, 0.260, 1.720, 2.020)
    side = wind(s, (0.060, 0), (0.300, 1), (0.930, 1), (1.170, -1), (1.720, -1), (2.020, 0))
    p.head += V((0.110 * side, -0.090 * there, 0.030 * there))
    p.chest += V((0.045 * side, -0.040 * there, 0.020 * there))
    p.face += V((-3 * there, 27 * side, 5 * side))
    p.gaze = V((0, 0.35, 1.0)) * there
    p.tailTo("alert", 0.75 * there)
    p.attach()
    lift = beat(s, 0.240, 0.420, 1.560, 1.780)
    tip = p.paws[1, 0]
    p.plant(1, True, tip + V((-0.040, -0.050, 0.330)) * lift, V((-58, 0, 0)) * lift)
    for s_, _ in SIDES:
        up = clamp(s_ * side)
        p.ears[s_] += V((9, -7 * s_, 0)) * there + V((-10, 12 * s_, 0)) * up
        twitch(p, s_, 0.8 * pulse(s, 0.600 + 0.75 * (s_ > 0), 0.650 + 0.75 * (s_ > 0), 0.730 + 0.75 * (s_ > 0)))
    p.lids(max(beat(s, 0.700, 0.740, 0.750, 0.800), beat(s, 1.480, 1.520, 1.530, 1.580)))
    return p

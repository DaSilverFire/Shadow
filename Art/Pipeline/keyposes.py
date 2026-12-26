"""Story poses shared by clips with matching entrances and exits."""

from pose import *


def stand():
    return Pose()


def seated():
    p = Pose()
    p.hip = V((0, 0.266, 0.505))
    p.chest = V((0, -0.225, 0.934))
    p.head = V((0, -0.323, 1.588))
    p.back = V((0, 0.016, 0.02))
    p.face = V((-12, 4, 6))
    p.tailTo("sit")
    p.tailRoot = V((0, 0.337, -0.146))
    p.attach()
    for s, _ in SIDES:
        p.plant(s, True, (s * 0.236, -0.43, 0.169), (0, 0, 4 * s), (s * 0.27, -0.236, 0.535))
        p.thighs[s] = p.hip + V((s * 0.264, 0, 0.015))
        p.plant(
            s,
            False,
            (s * 0.415, 0.066, 0.164),
            (0, 0, 25 * s),
            (s * 0.376, -0.025, 0.376),
            (s * 0.398, 0.322, 0.235),
        )
        p.ears[s] = V((-2, 5 * s, -5 * s))
    return p


def low():
    p = Pose()
    p.hip = V((0, 0.398, 0.584))
    p.chest = V((0, -0.372, 0.637))
    p.head = V((0, -0.737, 0.768))
    p.face = V((-6, -9, 11))
    p.tailTo("bed")
    p.tailRoot = V((0, 0.333, -0.235))
    p.back = V((0, 0, 0.004))
    p.attach()
    for s, _ in SIDES:
        p.plant(s, True, (s * 0.366, -0.819, 0.169), (0, 0, s * 3), (s * 0.403, -0.365, 0.251))
        p.plant(
            s,
            False,
            (s * 0.381, 0.224, 0.164),
            (0, 0, 17 * s),
            (s * 0.377, 0.172, 0.344),
            (s * 0.357, 0.601, 0.212),
        )
        p.ears[s] = V((5, 10 * s, -5 * s))
    return p


def sleeping():
    p = low()
    # Tuck the paws and let the spine arc toward the nose. The tail
    # comes around the outside, with its tip against the nearer cheek.
    p.turn.z = -32
    p.hip = V((0.136, 0.276, 0.599))
    p.chest = V((-0.048, -0.232, 0.619))
    p.head = V((-0.205, -0.542, 0.708))
    p.face = V((3.0, -11.0, 46.0))
    p.lids(1.0)
    p.tailRoot = V((0.02, 0.32, -0.189))
    p.tailTo("curl")
    p.attach()
    for s, _ in SIDES:
        p.ears[s] = V((16, 16 * s, -9 * s))
        p.plant(
            s,
            True,
            (s * 0.208 - 0.091, -0.845, 0.169),
            (0, 0, 7 - s * 12),
            (s * 0.309 - 0.034, -0.471, 0.247),
        )
        p.plant(
            s,
            False,
            (s * 0.289 + 0.08, 0.089, 0.164),
            (0, 0, s * 23),
            (s * 0.319 + 0.072, 0.084, 0.331),
            (s * 0.357 + 0.085, 0.30, 0.232),
        )
    return p


def wave(s=1, both=False):
    p = Pose()
    p.hip = V((-0.078 * s, 0.4, 0.827))
    p.chest = V((-0.116 * s, -0.33, 1.081))
    p.head = V((-0.110 * s, -0.512, 1.685))
    p.face = V((-16, -s * 11, 10 * s))
    if both:
        p.hip = V((0, 0.256, 0.775))
        p.chest = V((0, -0.104, 1.31))
        p.head = V((0, -0.199, 1.91))
        p.face = V((-16, 2, 1))
    p.attach()
    for q, _ in SIDES:
        if s == q or both:
            p.plant(
                q,
                True,
                (q * 0.928, -0.946, 1.277 + (0.143 if both else 0.0)),
                (-45, -5 * q, q * 50),
                (q * 0.577, -0.629, 1.01 + (0.175 if both else 0.0)),
            )
            p.ears[q] = V((9, 14 * q, -3 * q))
        else:
            p.plant(q, True, (q * 0.361, -0.56, 0.169))
        p.plant(q, False, (q * 0.365, 0.414, 0.164))
    p.tailTo("swish" if not both else "flag")
    return p


def bow():
    p = Pose()
    p.hip = V((0, 0.572, 1.082))
    p.chest = V((0, -0.306, 0.599))
    p.head = V((0, -0.761, 0.822))
    p.back = V((0, 0.014, -0.040))
    p.face = V((-7, 5, 0))
    p.tailTo("bow")
    p.tailRoot = V((0, 0.261, 0.171))
    p.attach()
    for s, _ in SIDES:
        p.plant(s, True, (s * 0.392, -1.267, 0.169), (0, 0, s * 8), (s * 0.426, -0.77, 0.24))
        p.plant(
            s,
            False,
            (s * 0.303, 0.744, 0.164),
            (0, 0, s * 4),
            (s * 0.325, 0.457, 0.652),
            (s * 0.342, 0.785, 0.364),
        )
        p.ears[s] = V((12, s * 13, 0))
    p.lids(1)
    return p


def ball():
    """Curled for a roll. The spine arcs over the top, chin to belly, paws in."""
    p = Pose()
    p.hip = V((0, 0.300, 0.625))
    p.chest = V((0, -0.040, 0.985))
    p.back = V((0, 0.095, 0.150))
    p.head = V((0, -0.350, 0.715))
    p.face = V((64, 0, 0))
    p.squeeze = 0.07
    p.tailRoot = V((0, 0.285, 0.010))
    p.tailTo("ball")
    p.attach()
    for s, _ in SIDES:
        # Fold the ears back against the neck, on the outside of the curve.
        p.ears[s] = V((-98, 10 * s, -4 * s))
        p.plant(s, True, (s * 0.205, -0.230, 0.330), (-30, s * 14, s * 14), (s * 0.330, -0.060, 0.560))
        p.plant(
            s,
            False,
            (s * 0.250, 0.010, 0.290),
            (-16, s * 4, s * 6),
            (s * 0.350, 0.050, 0.520),
            (s * 0.330, 0.285, 0.340),
        )
    return p


def flat_out():
    """Out cold, for a cartoon. Coordinates are before the body is rolled over his
    right side, so "down" is up in the air. The left legs end up straight above
    him and the right ones fan out toward the viewer. The crown is on the floor."""
    p = Pose()
    p.hip = V((-0.030, 0.400, 0.640))
    p.chest = V((-0.020, -0.400, 0.640))
    p.back = V((0, 0, 0.010))
    p.head = V((-0.030, -0.950, 0.640))
    p.face = V((62, 4, -14))
    p.tailRoot = V((0, 0.310, 0.090))
    p.tailTo("flat")
    p.attach()
    for s, _ in SIDES:
        p.ears[s] = V((-4, 9 * s, -3 * s))
        for fore, y, away in ((True, -0.430, -0.135), (False, 0.455, 0.175)):
            root = p.shoulders[s] if fore else p.thighs[s]
            # Stiff: one straight line from the shoulder to the paw.
            aim = V((0.400, away, -0.905)) if s > 0 else V((-0.430, away * 0.8, -0.890))
            tip = root + aim.normalized() * (1.120 if s > 0 else 1.020)
            lean = (-6 if fore else 6, 0, 4 * s)
            if fore:
                p.plant(s, True, tip, lean, mix(root, tip, 0.500))
            else:
                p.plant(s, False, tip, lean, mix(root, tip, 0.400), mix(root, tip, 0.780))
    return p

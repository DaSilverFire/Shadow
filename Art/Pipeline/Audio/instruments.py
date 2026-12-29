"""Shadow's miniature instruments. Offline, mono, 24 kHz.

Felt, wood, air and metal have separate attack and decay envelopes. Take
numbers change the strike, never the pitches a player learns in Moon Bells.
The bank builder applies the final loudness and peak limits.
"""

import numpy as np

RATE = 24_000
_TAU = 2 * np.pi

# Absolute times keep a left/right drum pattern and a rolled chord in sync
# with the pet, even when a slower note is still ringing behind the stroke.
_LENGTH_MS = {
    'boop': 180, 'highPing': 213, 'lowPing': 216,
    'tonic': 218, 'third': 218, 'fifth': 218, 'sixth': 218, 'chord': 386,
    'drumL': 132, 'drumR': 146, 'flam': 212, 'question': 397,
    'clink': 271, 'squeak': 177, 'yipUp': 184, 'yipDown': 189,
    'chime': 448, 'bubble': 164, 'twinkle': 348,
}

_KEYS = {'tonic': 261.626, 'third': 329.628, 'fifth': 391.995, 'sixth': 440.0}


def _smooth(x):
    u = np.clip(x, 0.0, 1.0)
    return (3 - 2 * u) * u * u


def _grain(t, rng, frequency, width):
    """Pressure noise filtered through a short, damped resonator."""
    n = np.arange(int(5 * RATE / width)) / RATE
    kernel = np.sin(_TAU * frequency * n) * np.exp(-n * width)
    kernel /= np.sqrt(kernel @ kernel)
    return np.convolve(rng.standard_normal(len(t)), kernel)[:len(t)]


def _modes(t, rng, root, ratios, strength, sustain, attack, hardness,
           bend=0.0, recovery=0.009):
    """Sum independently damped modes after the mallet has left the surface."""
    onset = 1.0 - np.exp(-t * hardness / attack)
    cycles = root * (t + bend * recovery * (1 - np.exp(-t / recovery)))
    resonant = np.zeros_like(t)
    for i, (ratio, gain, decay) in enumerate(zip(ratios, strength, sustain)):
        weight = 1.0 if i == 0 else hardness * rng.uniform(.84, 1.16)
        phase = rng.uniform(-.5, .5) if i == 0 else rng.uniform(-2.5, 2.5)
        partial = np.sin(_TAU * ratio * cycles + phase)
        resonant += partial * weight * gain * np.exp(-t / (decay * rng.uniform(.96, 1.04)))
    return resonant * onset


def _knock(t, rng, hardness):
    # The low wooden enclosure radiates for longer than the contact noise.
    wood = _modes(t, rng, 182, (1, 2.61, 4.23), (1, .53, .26),
                  (.022, .014, .008), .0011, hardness)
    felt = _grain(t, rng, 730 * hardness, 1220) * np.exp(-t / .009)
    return .61 * wood + .36 * felt


def _strike(t, rng, hardness, frequency, decay):
    """A rounded mallet impact with a brief, pressure-dependent contact."""
    contact = _grain(t, rng, frequency * hardness, .65 * frequency)
    # The beater flexes after hitting the surface. A softer tip rings
    # longer but has less high-frequency energy on the way in.
    contact = np.tanh(.93 * contact) * _smooth(t / .0007)
    return contact * np.exp(-t * hardness / decay) * hardness ** 1.65


def _key(t, rng, fundamental, hardness, sustain=1.0):
    # A struck tongue over a hollow wood box. Keep the fundamental pure:
    # the paired upper tines do the beating, so all three articulations
    # still teach the same note even over a rapid Moon Bells sequence.
    tone = _modes(t, rng, fundamental, (1, 2, 3.013, 4.081, 5.76, 8.61),
                  (1, .52, .24, .141, .21, .086),
                  np.array([.081, .068, .042, .019, .026, .009]) * sustain,
                  .0012, hardness)
    bloom = _modes(t, rng, fundamental, (2 + 5.7 / fundamental, 3.026, 5.84),
                   (.209, .133, .062), (.102, .081, .043), .009, hardness)
    box = _modes(t, rng, 186, (1, 2.58, 4.47), (.29, .164, .093),
                 (.022, .014, .010), .001, hardness)
    # A small shift from the centre to the edge brings the upper modes
    # forward. Preserve the clean root, including in a rolled chord.
    attack = _strike(t, rng, hardness, 1990, .0051)
    return tone + hardness * bloom + box + .31 * attack


def _bell(t, rng, hz, hardness, sustain):
    # A struck lip and a freely vibrating bowl. The upper partial blooms
    # a few milliseconds later, giving long notes a moving, glassy edge.
    ring = _modes(t, rng, hz, (1, 1.5, 2.13, 2.716, 3.856, 4.728),
                  (1, .374, .217, .146, .12, .063),
                  np.array([1.18, .79, .57, .46, .265, .18]) * sustain,
                  .00083, hardness)
    sheen = _modes(t, rng, hz, (1.5 + 6.8 / hz, 2.13 - 9.2 / hz, 3.83),
                   (.205, .119, .066), np.array([.96, .66, .37]) * sustain,
                   .0081, hardness)
    tap = _strike(t, rng, hardness, 3120, .0048)
    return ring + hardness * sheen + .22 * tap + .14 * _knock(t, rng, hardness)


def _drum(t, rng, root, hardness):
    # The high bongo is struck near its rim. A palm on the lower drum
    # couples more strongly to the cavity and lets the bass note breathe.
    rim = root > 200
    skin = _modes(t, rng, root, (1, 1.594, 2.136, 2.296, 2.653, 3.16, 5.12),
                  (1, .53, .28, .245, .14, .217, .09),
                  (.041, .034, .023, .019, .015, .014, .008), .00078, hardness,
                  bend=(.29 if rim else .38) * hardness, recovery=.0085)
    shell = _modes(t, rng, root * .75, (1, 2.18, 3.36), (.58, .217, .127),
                   (.052, .023, .015), .0025, hardness)
    snap = _modes(t, rng, 836 if rim else 497, (1, 2.11, 3.27), (.53, .3, .15),
                  (.014, .009, .004), .00086, hardness)
    brush = _strike(t, rng, hardness, 2380 if rim else 1120, .008)
    return skin + (.57 if rim else 1.2) * shell + (.76 if rim else .34) * snap + .55 * brush


def _reed(t, rng, name, hardness):
    """A short puff through a reed. Pitch and throat opening move together."""
    u = t / t[-1]
    air = _grain(t, rng, 875, 850)
    flutter = _grain(t, rng, 39, 100)
    warble = np.sin(_TAU * t * rng.uniform(17, 20))
    pressure = (.95 + .055 * warble + .026 * flutter)
    if name == 'question':
        lift = _smooth((u - .33) / .31)
        hz = 291 + 221 * lift - 33 * u + 18 * np.sin(10 * u)
        mouth = .65 - .23 * np.cos(8 * u)
        pressure *= 1 - .81 * np.exp(-((u - .42) / .086) ** 2)
        rasp = .067
    elif name == 'squeak':
        hz = 490 + 390 * np.sin(np.pi * u ** .76) + 35 * warble
        mouth = .72 + .21 * warble
        pressure *= 1 - .63 * np.exp(-((u - .64) / .046) ** 2)
        rasp = .16
    else:
        up = name == 'yipUp'
        # Two voices answer in opposite directions. Round the ends
        # rather than snapping between the high and low registers.
        slide = _smooth((u - .07) / .76)
        hz = (721 + 266 * slide) if up else (731 - 212 * slide)
        hz += 42 * np.sin(5.2 * u)
        mouth = .73 - .27 * np.cos(7.2 * u)
        rasp = .125
    hz *= 1 + .016 * flutter + .008 * warble
    phase = _TAU / RATE * np.cumsum(hz)
    # Round the reed's sharp edge, leaving brief breath at the end.
    voice = np.sin(phase) + hardness * (
        mouth * .37 * np.sin(2 * phase + .3)
        + mouth ** 2 * .19 * np.sin(3 * phase + .55)
        + .073 * np.sin(4 * phase + .86))
    body = _smooth(u / .115) * _smooth((1 - u) / .39)
    breath = (.42 + .58 * np.sin(np.pi * u)) * air
    tongue = _strike(t, rng, hardness, 1580, .011)
    return body * voice * pressure + rasp * breath + .26 * tongue + .17 * _knock(t, rng, hardness)


def _sound(name, t, rng, hard):
    if name in _KEYS:
        return _key(t, rng, _KEYS[name], hard)

    if name == 'chord':
        # A tiny rolled C major finish, low C, G, then the upper E.
        struck = _key(t, rng, _KEYS['tonic'], hard, 1.52)
        for delay, hz, gain in [(.016, _KEYS['fifth'], .73), (.041, _KEYS['third'] * 2, .54)]:
            start = round(delay * RATE)
            struck[start:] += gain * _key(t[:-start], rng, hz, hard, 1.46)
        return struck

    if name in ('highPing', 'lowPing'):
        hz = 783.99 * (.77 if name == 'lowPing' else 1.0)
        high = name == 'highPing'
        return (_bell(t, rng, hz, hard, .07 if high else .055)
                + (.32 if high else .58) * _key(t, rng, hz / 2, hard))

    if name in ('drumL', 'drumR'):
        return _drum(t, rng, 232 if name == 'drumL' else 162, hard)

    if name == 'flam':
        reply = round(RATE * rng.uniform(.019, .025))
        pair = .59 * _drum(t, rng, 232, hard * .91)
        pair[reply:] += _drum(t[:-reply], rng, 162, hard)
        return pair

    if name in ('question', 'squeak', 'yipUp', 'yipDown'):
        return _reed(t, rng, name, hard)

    if name == 'boop':
        # A soft wooden button with a gently sprung return.
        bounce = _modes(t, rng, 586, (1, 1.973, 3.162), (.94, .32, .18),
                        (.041, .024, .014), .0036, hard, bend=-.34, recovery=.015)
        spring = _modes(t, rng, 293, (1, 2.01, 3.17), (.54, .18, .11),
                        (.042, .035, .013), .006, hard, bend=.24, recovery=.017)
        return bounce + spring + .57 * _knock(t, rng, hard)

    if name == 'bubble':
        # A brief pinch-off followed by a smaller drop.
        drop = _modes(t, rng, 1070, (1, 2.13, 3.25), (1, .12, .045),
                      (.019, .009, .007), .0033, hard, bend=-.676, recovery=.022)
        start = round(rng.uniform(.038, .051) * RATE)
        drop[start:] += .425 * _modes(t[:-start], rng, 1560, (1, 2.2), (1, .09),
                                      (.012, .007), .002, hard, bend=-.43)
        # Two soft-edged water flicks, one at each pinch-off.
        drop += .19 * _strike(t, rng, hard, 2730, .0071)
        drop[start:] += .11 * _strike(t[:-start], rng, hard, 3620, .0045)
        return drop

    if name == 'clink':
        cup = _modes(t, rng, 1460, (1, 1.008, 1.56, 2.48, 3.03),
                     (.82, .18, .28, .16, .076), (.069, .061, .046, .029, .017),
                     .0013, hard)
        saucer = _modes(t, rng, 687, (1, 2.31), (.41, .14), (.031, .015), .002, hard)
        rim = _modes(t, rng, 2190, (1, 1.34, 2.42), (.27, .14, .085),
                     (.038, .052, .026), .0023, hard)
        return cup + saucer + rim + .26 * _strike(t, rng, hard, 3760, .006)

    if name == 'chime':
        # Strike two rods a perfect fifth apart with a very soft mallet.
        start = round(.066 * RATE)
        rods = _bell(t, rng, 880, hard, .113)
        rods[start:] += .55 * _bell(t[:-start], rng, 1318.51, hard * .87, .084)
        return rods

    if name == 'twinkle':
        glints = _bell(t, rng, 987.77, hard * .92, .069)
        for delay, hz, gain in [(.047, 1318.51, .73), (.103, 1567.98, .52)]:
            start = round(delay * RATE)
            glints[start:] += gain * _bell(t[:-start], rng, hz, hard * .83, .054)
        return glints

    raise ValueError(name)


def render(name: str, variation: int) -> np.ndarray:
    """Render one deterministic performance, without global RNG or player state."""
    if name not in _LENGTH_MS or variation not in (0, 1, 2):
        raise ValueError((name, variation))
    seed = [0xB311, variation, *name.encode('ascii')]
    rng = np.random.default_rng(seed)
    t = np.arange(_LENGTH_MS[name] * (RATE // 1000)) / RATE
    hard = (1.0, .72, 1.245)[variation]
    dry = _sound(name, t, rng, hard)
    # Early reflections off wood and cloth, then a rapidly damped tail.
    wet = dry.copy()
    for delay, gain in ((.00437, .037), (.00721, -.045), (.0128, .031), (.0191, .019)):
        start = round(delay * RATE)
        wet[start:] += gain * dry[:-start]
    # A felt strike takes the edge off the treble. The rim strike brings
    # it forward. A five-sample reflection colours the transient without
    # moving the melodic frequencies or the start of the cue.
    if variation:
        reflected = .16 if variation == 1 else -.115
        wet[5:] += reflected * wet[:-5]
    wet *= 1 + .12 * np.exp(-t / .009)
    fade = _smooth(t / .0014) * _smooth((t[-1] - t) / min(.034, t[-1] * .17))
    wet -= np.dot(wet, fade) / fade.sum()
    wet *= fade
    return wet * (.8 / np.max(np.abs(wet)))

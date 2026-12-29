"""Dry, close-up contact and motion Foley for the offline Shadow sound bank.

Times below are in seconds relative to the animation's existing trigger.
The renderer is offline only. The caller sets the final perceived levels.
"""
import math

import numpy as np

RATE = 24_000
# The touch / tumble / eating sequences cross markers close together. Keep
# their original windows so that an interrupted action leaves no late beat.
DURATIONS = {
    "paw": .085, "paws": .151, "roll": .310, "spin": .640,
    "land": .250, "pop": .240, "nibble": .190, "leap": .270,
    "stretch": .530, "sniff": .142, "snow": .263, "shutter": .121,
    "leaves": .263, "flip": .169, "crunch": .121, "dough": .169,
    "buzz": .427, "tin": .286, "rustle": .148, "clap": .095,
}

# frequency ratio, relative strength, fraction of the low mode's ring time
_WOOD = ((1, 1, 1), (1.67, .52, .71), (2.78, .37, .58), (4.55, .22, .29),
         (6.18, .13, .22), (9.71, .06, .16))
_PAD = ((1, 1, 1), (1.43, .46, .82), (2.02, .21, .45), (3.47, .15, .29))
_SHELL = ((1, 1, 1), (1.98, .35, .52), (2.54, .38, .54), (3.92, .14, .35))
_TIN = ((1, .63, .87), (1.71, .87, 1), (1.737, .38, .83), (2.69, .49, .70),
        (3.83, .27, .55), (5.32, .16, .37), (7.24, .10, .24))
_TAU = 2 * np.pi


def _ramp(t):
    x = np.clip(t, 0, 1)
    return x*x*(3 - 2*x)


class _Take:
    def __init__(self, name, variation):
        # A stable per-take stream makes an independent build sound identical
        # regardless of build order or the number of parallel workers.
        seed = [0x53484457, *name.encode("ascii"), variation]
        self.rng = np.random.Generator(np.random.PCG64(seed))
        self.length = DURATIONS[name]
        self.t = np.arange(round(RATE*self.length)) / RATE
        self.f = self.t / self.length
        self.pitch = (1, 1.061, .944)[variation]
        self.weight = (1, .919, 1.075)[variation]
        self.ratio = self.rng.uniform(.93, 1.08)
        self.out = np.zeros_like(self.t)
        self.freq = np.fft.rfftfreq(len(self.t), 1/RATE)
        self.octaves = np.log2(np.maximum(1, self.freq))

    def air(self, hz, width=.78):
        """Band-limited turbulent flow. Width is a deviation in octaves."""
        shape = np.exp(-.5*((self.octaves-math.log2(hz*self.pitch))/width)**2)
        shape[0] = 0
        wave = self.rng.normal(size=self.freq.size) + 1j*self.rng.normal(size=self.freq.size)
        band = np.fft.irfft(wave*shape, n=self.t.size)
        return band / np.std(band)

    def gust(self, centers, width=.60):
        """Crossfade independent bands as the moving subject passes the ear."""
        pos = np.clip(self.f*(len(centers)-1), 0, len(centers)-1)
        result = np.zeros_like(self.t)
        for i, hz in enumerate(centers):
            mask = np.cos(np.minimum(1, np.abs(pos-i)) * np.pi/2)
            result += mask*self.air(hz, width)
        return result

    def pulse(self, at, attack, decay):
        t = np.maximum(0, self.t-at)
        return _ramp(t/attack) * np.exp(-t/(decay*self.weight))

    def modes(self, at, hz, level, decay, modes, drop=0, attack=.0014):
        """Damped vibrating surfaces with a brief pitch fall as load releases."""
        t = np.maximum(0, self.t-at)
        phase = _TAU*hz*self.pitch*(t-drop*.007*np.expm1(-t/.007))
        contact = level*_ramp(t/attack)
        for ratio, gain, life in modes:
            ring = np.exp(-t/(life*decay*self.weight))
            offset = self.rng.uniform(-.28, .28)
            self.out += contact*gain*ring*np.sin(phase*ratio + offset)

    def grit(self, at, span, count, hz, level, life=.002):
        """Individual soft fractures. Scatter onsets, pitch, decay and pressure."""
        for _ in range(count):
            start = round((at+span*self.rng.beta(1.4, 2.2))*RATE)
            tau = life*self.rng.uniform(.5, 1.5)
            n = min(self.out.size-start, round(6*tau*RATE))
            if n < 3:
                continue
            t = np.arange(n)/RATE
            tone = np.sin(_TAU*hz*self.pitch*self.rng.uniform(.6, 1.42)*t)
            flake = tone + .24*self.rng.normal(size=n)
            envelope = _ramp(t/min(tau*.33, .0006))*np.exp(-t/tau)
            self.out[start:start+n] += level*self.rng.uniform(.4, 1.2)*envelope*flake

    def tap(self, at, hz, force):
        # A toe compresses, then the pad loads the floor. Keep the transients
        # within a few ms so a single tap never reads as two clicks.
        self.modes(at, hz, force, .0152, _WOOD, .37)
        self.modes(at+.0031, hz*.82, .48*force, .014, _PAD, .20, .0027)
        self.out += force*.22*self.pulse(at, .00061, .009)*self.air(1120)
        self.out += force*.14*self.pulse(at, .0034, .017)*self.air(360)
        self.out += force*.055*self.pulse(at+.002, .0008, .007)*self.air(2700)

    def brush(self, at, duration, strength):
        u = np.clip((self.t-at)/duration, 0, 1)
        pressure = np.sin(np.pi*u)**1.45
        # Loose fibers ride a softer, slower fabric resonance.
        grain = np.clip(1 + .26*self.air(78, .70), .24, 1.65)
        self.out += strength*pressure*(.52*self.air(390) + .48*grain*self.air(1720))

    def performance(self, name):
        f, t = self.f, self.t
        shape = np.sin(np.pi*f)
        if name in ("paw", "paws"):
            self.tap(0, 206 if name == "paw" else 202, .94)
            if name == "paws":
                self.tap(.053, 172, .84*self.ratio)
        elif name == "land":
            self.tap(0, 142, .81)
            self.modes(0, 97, .78, .033, _PAD, .71, .0028)
            self.tap(.079, 174, .41)
            self.brush(.006, .164, .125)
        elif name == "clap":
            # The pads meet once. The fur disperses the brief pressure wave.
            self.modes(0, 562, .66, .0094, _PAD, .42, .00074)
            self.modes(.0025, 318, .46, .013, _PAD, .29)
            self.out += self.air(1860)*.61*self.pulse(0, .0006, .0068)
            self.out += self.air(733)*.44*self.pulse(.0019, .0012, .012)
            self.brush(.002, .055, .102)
        elif name == "pop":
            # The rubber membrane lets go almost instantly, then a warmer,
            # shorter column of air and the floor resonate together.
            self.modes(0, 146, .91, .026, _PAD, 3.28, .0009)
            self.modes(.0027, 103, .81, .031, _PAD, .67)
            self.out += .44*self.pulse(0, .00055, .0058)*self.air(2260)
            self.out += .47*self.pulse(0, .0012, .015)*self.air(641)
            self.out += .14*self.pulse(.015, .009, .042)*self.air(338)
        elif name == "roll":
            self.brush(0, .294, .23)
            # Two soft rolls of weight into the floor, with continuously
            # changing pressure rather than repeated samples.
            pressure = .62+.38*np.cos(_TAU*(2*f-.15))
            self.out += shape**.7*pressure*self.gust([220, 380, 280, 174], .71)
            self.out += .19*shape*self.air(118)
            self.modes(.011, 131, .30, .027, _WOOD, .21)
            self.modes(.155, 113, .34, .031, _WOOD, .13)
        elif name == "spin":
            # Air moves faster as the tumble accelerates. The engine owns
            # the later landing, so this sweep must dissipate into silence.
            turn = 1.9*f+1.8*f*f
            pressure = (.58-.42*np.cos(_TAU*turn))**1.27
            whoosh = self.gust([145, 220, 351, 539, 872, 434], .56)
            self.out += shape**.68*(pressure*whoosh + .15*self.air(191))
            self.out += .34*shape*pressure**2*self.gust([450, 1040, 2060, 1650], .61)
            self.out += .104*self.pulse(0, .004, .039)*self.air(533)
        elif name == "leap":
            self.tap(0, 183, .48)
            self.out += .33*shape**1.14*(1.33-f)*self.gust([213, 348, 693, 1130])
            self.out += .11*shape**1.25*self.air(165)
        elif name == "stretch":
            self.brush(0, .28, .34)
            self.brush(.119, .409, .245)
            tension = np.sin(np.pi*f**.77)
            self.out += .29*shape**1.2*self.gust([183, 331, 596, 263])
            # Very quiet tension in the fibers under the breath.
            rate = 170 + 112*tension + 12*self.air(18, .64)
            self.out += .072*shape*np.sin(_TAU*self.pitch*np.cumsum(rate)/RATE)
            self.out += .090*self.pulse(0, .005, .024)*self.air(378)
        elif name == "sniff":
            suction = _ramp(t/.018) * _ramp((self.length-t)/.044)
            self.out += suction*(.46*self.air(465, .54)+.23*self.air(2850, .38))
            self.out += .47*suction*self.gust([830, 1310, 1580, 940], .34)
            self.out += .18*self.air(271)*self.pulse(.018, .006, .031)
        elif name == "snow":
            self.modes(0, 132, .32, .017, _PAD, .23, .004)
            self.out += .37*self.pulse(0, .011, .067)*self.air(316, .79)
            self.out += .31*self.pulse(0, .023, .049)*self.air(1440, .82)
            self.grit(.001, .177, 143, 1720, .107, .0026)
            self.grit(.029, .201, 82, 3610, .036, .0022)
        elif name in ("rustle", "leaves"):
            dry = name == "leaves"
            self.brush(0, .131 if dry else .147, .31)
            if dry:
                self.brush(.055, .19, .24)
                self.grit(.021, .213, 59, 3110, .15, .0026)
            fiber = self.air(2003 if dry else 1205, .80)
            flutter = np.clip(1+.35*self.air(43 if dry else 64), .17, 1.72)
            self.out += .29*fiber*flutter*shape**.84
        elif name == "shutter":
            # Separate opening and closing shutters. A small resonant box
            # gives each stop a short mechanical tick.
            for at, hz, force in ((.008, 697, .97), (.060, 522, .83)):
                self.modes(at, hz, .43*force, .011, _TIN, attack=.0005)
                self.modes(at+.002, hz*.54, .75*force, .012, _WOOD, .12)
                self.out += .43*force*self.pulse(at, .00055, .004)*self.air(2180)
                self.grit(at, .019, 11, 2640, .26*force, .00114)
            self.out += .16*self.pulse(0, .001, .039)*self.air(1027, .59)
        elif name in ("crunch", "nibble"):
            hard = name == "crunch"
            for at, force in ((0, 1.), (.042 if hard else .083, .81)):
                self.modes(at, 407 if hard else 283, .73*force, .009, _SHELL, .31)
                self.modes(at+.003, 192, .36*force, .014, _PAD, .35)
                self.out += .32*force*self.pulse(at, .002, .011)*self.air(1557)
                self.grit(at, .030 if hard else .042, 21 if hard else 13,
                          2157 if hard else 1572, force*(.53 if hard else .36), .0017)
                self.brush(at+.004, .055, .106*force)
        elif name == "flip":
            self.brush(0, .124, .201)
            self.out += .34*shape*self.gust([277, 635, 1485, 737], .71)
            self.modes(.049, 266, .57, .015, _SHELL, .86)
            self.out += .23*self.pulse(.05, .001, .014)*self.air(2017)
        elif name == "dough":
            self.modes(0, 112, 1.13, .022, _PAD, 1.55, .002)
            self.out += .41*self.pulse(0, .001, .014)*self.air(621)
            self.out += .18*self.pulse(.008, .004, .019)*self.air(236)
            self.grit(.004, .052, 17, 770, .139, .0028)
            self.brush(.011, .117, .087)
        elif name == "buzz":
            # Turbulent wing beats; avoid a constant, pitched alarm tone.
            near = np.sin(np.pi*f**.69)
            rate = 169+44*near+14*np.sin(8*f)+6*self.air(42, .55)
            phase = _TAU*self.pitch*np.cumsum(rate)/RATE
            wing = np.sin(phase)+.31*np.sin(phase*2+.7)+.117*np.sin(phase*3-.2)
            pressure = (1+.11*np.sin(58*t)) * shape**.9
            self.out += pressure*(.49*wing+.19*self.air(361)+.061*self.air(1270))
        elif name == "tin":
            self.modes(0, 478, .63, .063, _TIN, .036, .00081)
            self.modes(.0025, 229, .56, .021, _SHELL, .08)
            self.out += .25*self.pulse(0, .001, .014)*self.air(1481)
            self.grit(.002, .025, 9, 2370, .17, .0013)

    def finish(self):
        # Suppress subsonic rumble and excessive treble before the shared
        # master gain stage. Use a soft knee for the sharpest contacts.
        eq = self.freq**4 / (self.freq**4 + 64**4)
        eq *= np.exp(-(self.freq/7310)**6)
        wave = np.fft.irfft(np.fft.rfft(self.out)*eq, n=self.t.size)
        wave = np.tanh(wave/(4.36*np.std(wave)))
        wave *= _ramp(self.t/.0008)*_ramp((self.t[-1]-self.t)/.009)
        wave -= np.mean(wave)*np.sin(np.pi*self.f)**2*2
        wave[[0, -1]] = 0
        return wave*(.80/np.max(np.abs(wave)))


def render(name: str, variation: int) -> np.ndarray:
    """Return a mono take, 24 kHz, as unit-range double-precision samples."""
    if name not in DURATIONS or variation not in (0, 1, 2):
        raise ValueError("Expected a known tactile effect and a variation in 0..2")
    take = _Take(name, int(variation))
    take.performance(name)
    return take.finish()

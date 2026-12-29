"""Original 24 kHz mono source/filter performances for Shadow's woodland pets.

Each phrase follows the beats of the 1x animation. The sound bank supplies
gain staging, individual pet pitch and speed adaptation at playback.
"""
import numpy as np

RATE = 24_000
TAU = 2 * np.pi
FAMILIES = {
    'fox': ('yip', 'chuckle'),
    'rabbit': ('sniff', 'thump'),
    'redPanda': ('twitter', 'trill'),
    'raccoon': ('chitter', 'patter'),
    'otter': ('whistle', 'peep'),
    'ferret': ('dook', 'rustle'),
    'squirrel': ('chitter', 'twitter'),
    'skunk': ('sniff', 'rustle'),
    'hamster': ('twitter', 'peep'),
    'guineaPig': ('whistle', 'trill'),
    'wolf': ('howl', 'huff'),
    'bear': ('grunt', 'hum'),
}
LENGTH = {v: 1.10 for v in ('howl', 'grunt', 'sniff', 'yip', 'twitter', 'chitter', 'whistle', 'dook')}
LENGTH.update({v: 2.60 for v in ('hum', 'huff', 'trill', 'patter', 'peep', 'rustle')})
LENGTH.update(chuckle=2.18, thump=2.18)


def _curve(t, values):
    """Smooth a small set of motion keys without overshooting the end pitches."""
    x = t * (len(values) - 1)
    i = np.minimum(x.astype(int), len(values) - 2)
    y = x - i
    a = np.asarray(values)
    return a[i] + (a[i + 1] - a[i]) * y * y * (3 - 2 * y)


def _envelope(t, attack=.012, release=.022):
    a = np.clip(np.minimum(t / attack, (t[-1] - t) / release), 0, 1)
    return a * a * (3 - 2 * a)


class _Phrase:
    def __init__(self, family, voice):
        self.rng = np.random.default_rng(7201 + 137 * list(FAMILIES).index(family) +
                                         FAMILIES[family].index(voice))
        self.out = np.zeros(round(RATE * LENGTH[voice]))

    def _slot(self, at, length):
        i = round(RATE * at)
        n = round(RATE * length)
        assert i + n <= len(self.out)
        return self.out[i:i+n], np.arange(n) / RATE

    def _wander(self, t, speed):
        return _curve(t / t[-1], self.rng.normal(size=2 + int(t[-1] * speed)))

    def _noise(self, n, bands):
        """Independent bands of turbulent air. Widths scale with the animal's size."""
        freq = np.fft.rfftfreq(n, 1 / RATE)
        spect = np.fft.rfft(self.rng.normal(size=n))
        shape = sum(g * np.exp(-.5 * ((freq - hz) / w) ** 2) for hz, w, g in bands)
        spect *= shape * np.minimum(1, freq / 135)
        a = np.fft.irfft(spect, n)
        return a / np.sqrt(np.mean(a * a))

    def call(self, at, length, pitches, gain, throat, rough=.3, wind=.17,
             pulse=0, depth=0, attack=.014, tail=.038, fall=1.2, tilt=1.65):
        """Variable glottal drive through two shifting vocal tract resonances."""
        slot, t = self._slot(at, length)
        u = t / t[-1]
        effort = _envelope(t, attack, tail) * (.85 + .15 * np.sin(np.pi * u)) * np.exp(-fall*u)
        flutter = self._wander(t, 42)
        wobble = self._wander(t, 9)
        jitter = self._wander(t, 335)
        beat = TAU * (pulse*t + .037*flutter + .059*wobble)
        trill = np.sin(beat)
        lift = np.sin(np.pi*u)**.65
        vibrato = np.sin(TAU * (5.71*t + .041*flutter + .07*wobble))
        hz = _curve(u, pitches) * np.clip(1 + .013*wobble + .009*flutter +
            rough*(.041*jitter + .044*flutter) + .012*vibrato*lift + depth*.074*trill, .75, 1.28)
        phase = TAU * np.cumsum(hz)/RATE
        open_mouth = .77 + .24 * lift + .069 * wobble - .065 * u + .055 * trill * depth
        f1, f2 = throat
        source = np.zeros_like(u)
        for n in range(1, min(35, int(10000 / min(pitches))) + 1):
            f = hz*n
            low = np.exp(-.5*((f-f1*open_mouth)/(.26*f1))**2)
            high = np.exp(-.5*((f-f2*(.88+.126*open_mouth))/(.19*f2))**2)
            envelope = (1 + 2.65*low + 1.33*high) * np.clip((9500-f)/2200, 0, 1) / n**tilt
            # Phase skew softens the closure and avoids a train of hard impulses.
            source += np.sin(phase*n + .61*(n-1) + .14*open_mouth*n) * envelope
        source /= max(1e-8, np.sqrt(np.mean(source*source)))
        throat_grain = (.39*np.sin(.5*phase + .83*wobble) + .44*np.sin(phase*1.5 + .55*flutter))
        source += rough * throat_grain
        air = self._noise(len(t), [(f1, .36*f1, 1), (f2, .34*f2, .51), (3500, 1150, .13)])
        edge = np.exp(-34*u) + np.exp(-12*(1-u))
        pressure = np.clip(1 + .066*wobble + (.055 + .13*rough)*flutter + .15*rough*jitter, .39, 1.45)
        throat_tone = source * pressure + wind * air * (.79 + 2*edge + .16*np.cos(phase))
        slot += gain * effort * (1-depth*(.5-.5*trill)) * np.tanh(.79 * throat_tone)

    def air(self, at, length, gain, center, texture=0, snap=False):
        slot, t = self._slot(at, length)
        u = t / t[-1]
        n = len(t)
        near = self._noise(n, [(center, .42*center, 1), (2*center, .50*center, .38)])
        bright = self._noise(n, [(3.4*center, .8*center, 1), (4520, 1370, .25)])
        volume = _envelope(t, .004 if snap else .019, min(.05, length*.42))
        volume *= _curve(u, (1, .54, .19, .03) if snap else (.10,.94,.76,.24,.04))
        grit = self._wander(t, 79)
        if texture:
            # Friction comes in irregular bursts as fibers catch and let go.
            volume *= np.clip(.72 + texture*(.4*grit + .25*self._wander(t, 270)), .09, 1.55)
        noise = near*(.88-.31*u) + bright*(.12+.23*np.sin(np.pi*u))
        slot += gain * volume * np.tanh(noise * (.88+.079*grit))

    def contact(self, at, length, hz, gain, wet=False):
        slot, t = self._slot(at, length)
        swell = (1-np.exp(-t*1240)) * np.exp(-t*(44 if wet else 33))
        body = TAU * (hz*t + .83*(1-np.exp(-136*t)))
        impact = np.sin(body) + .43*np.sin(body*1.73+.11) + .15*np.sin(body*2.3+.31)
        if wet:
            # A drop leaves the paw just after contact.
            phase = TAU * (497*t + 611*t*t)
            drop = .28*np.exp(-((t-.057)/.019)**2)*np.sin(phase)
            impact = .53*impact*swell + drop
        else:
            impact *= swell
        slot += gain * impact * _envelope(t,.001,.035)
        self.air(at,.068,.52*gain,1200 if wet else 650, .55, True)
        self.air(at+.024,length-.024,gain*(.51 if wet else .12),670 if wet else 412, .88)


def render(family: str, voice: str) -> np.ndarray:
    """Render one native woodland cue at normal speed, with a deterministic breath."""
    if voice not in FAMILIES.get(family, ()):
        raise ValueError(f"Unknown woodland performance {family}/{voice}")
    p = _Phrase(family, voice)
    call = p.call
    if voice == 'yip':
        for at, length, f, gain in [(.213,.261,676,1), (.510,.268,558,.81)]:
            call(at,length,[.72*f,1.27*f,1.13*f,1.02*f,.71*f,.48*f],gain,(1110,2800),
                 rough=.55,wind=.27,attack=.009,fall=2.05,tilt=1.24)
            p.air(at+.117,.14,.18,960,.45)
    elif voice == 'chuckle':
        for at, length, f, gain in [(.467,.193,416,.73),(.644,.192,484,1),(.803,.232,393,.80),
                                    (1.519,.196,441,.82),(1.708,.241,351,.75)]:
            call(at,length,[.69*f,1.13*f,.82*f,.55*f],gain,(814,1970),
                 rough=.68,wind=.28,pulse=30,depth=.33,attack=.008,fall=2.1,tilt=1.27)
        p.air(1.173,.25,.17,911)
    elif voice == 'sniff':
        rabbit = family=='rabbit'
        for at, length, center, gain in [(.204,.158,987,1),(.485,.146,1186,.84),(.727,.129,846,.59)]:
            if rabbit:
                p.air(at,length,gain,center, .37)
                p.air(at+.017,.044,.23,1680, .52,True)
            else:
                p.air(at,length,gain,center*.58,.89)
                call(at+.012,.099,[267,323,214],gain*.19,(571,1690),rough=.5,wind=.5)
    elif voice == 'thump':
        for at,length,hz,gain in [(.446,.221,128,.9),(.602,.174,149,.62),(1.56,.243,104,1)]:
            p.contact(at,length,hz,gain)
    elif voice == 'twitter':
        if family=='redPanda':
            for at, length, f, gain in [(.197,.208,747,.74),(.486,.293,681,1)]:
                call(at,length,[f*.82,f*1.22,f,f*.62],gain,(1180,2680),rough=.28,wind=.21,pulse=15,depth=.29)
        elif family=='squirrel':
            for at,f,gain in [(.197,1358,.84),(.305,1274,.64),(.486,1180,1),(.604,1072,.72),(.69,940,.5)]:
                call(at,.093,[f*.78,f*1.17,f*.76,f*.58],gain,(1900,3430),
                     rough=.45,wind=.35,attack=.006,tail=.019,fall=1.58,tilt=1.22)
        else:
            for at,length,f,gain in [(.197,.136,1270,.71),(.486,.148,1152,1),(.65,.105,1434,.58)]:
                call(at,length,[f*.84,f,f*.91,f*1.15],gain,(1483,2760),
                     rough=.09,wind=.21,pulse=28,depth=.27,tilt=2.1)
    elif voice == 'trill':
        for i,(at,length) in enumerate([(.55,.491),(1.516,.533)]):
            if family=='redPanda':
                f=(426,363)[i]
                call(at,length,[f*.75,f*1.08,f,f*.68],.85+.15*i,(758,2050),
                     rough=.39,wind=.25,pulse=16-i,depth=.63,attack=.045,tail=.095,fall=.61)
            else:
                f=(612,525)[i]
                call(at,length,[f,f*1.24,f*.88,f*1.04,f*.78],.88+.12*i,(968,2472),
                     rough=.24,wind=.12,pulse=25-i*3,depth=.83,attack=.031,tail=.088,fall=.55)
    elif voice == 'chitter':
        for at,length,f,gain in [(.183,.161,528,.94),(.370,.206,610,1),(.689,.254,384,.86)]:
            if family=='raccoon':
                call(at,length,[f*1.24,f*1.06,f*.81,f*.65],gain,(1031,2200),
                     rough=.61,wind=.29,pulse=32,depth=.76,attack=.01,fall=1.62,tilt=1.19)
            else:
                for i in range(3):
                    base=f*(1.91-.18*i)
                    call(at+i*length*.32,length*.36,[base*1.26,base,base*.61],gain*(1-.18*i),
                         (1510,3208),rough=.64,wind=.39,attack=.004,tail=.012,fall=1.65,tilt=1.36)
    elif voice == 'patter':
        for at,length,hz,gain in [(.662,.253,290,.76),(1.013,.242,224,1),
                                  (1.382,.277,316,.82),(1.757,.329,205,.79)]:
            p.contact(at,length,hz,gain,wet=True)
    elif voice == 'whistle':
        for i,(at,length) in enumerate([(.154,.362),(.547,.269)]):
            if family=='otter':
                f=(875,1004)[i]
                call(at,length,[f*.69,f*1.17,f*1.12,f*.88,f*.52],1-.21*i,
                     (1127,3177),rough=.15,wind=.19,pulse=13,depth=.125,tilt=2.13)
            else:
                f=(1038,1176)[i]
                call(at,length,[f*.49,f*.89,f*1.05,f*1.20,f*.93],1-.22*i,
                     (1330,2418),rough=.23,wind=.23,pulse=19,depth=.21,tilt=1.58)
    elif voice == 'peep':
        for i,(at,length) in enumerate([(.626,.248),(1.41,.296)]):
            if family=='otter':
                f=(631,574)[i]
                call(at,length,[f*.78,f*1.14,f,f*.69],.79+i*.12,(967,2120),
                     rough=.18,wind=.20,pulse=12,depth=.16,tilt=2.03)
            else:
                f=(1232,1092)[i]
                call(at,length*.56,[f*.83,f*1.16,f*.88],.79+i*.12,(1535,3134),
                     rough=.09,wind=.175,pulse=29,depth=.12,tilt=2.24)
                p.air(at+length*.58,length*.42,.19,1366,.34)
    elif voice == 'dook':
        for at,length,f,gain in [(.143,.147,372,1),(.343,.161,465,.92),(.611,.163,415,.87),(.799,.114,332,.68)]:
            call(at,length,[f,f*1.12,f*.83,f*.66],gain,(709,1963),rough=.52,wind=.35,
                 pulse=23,depth=.21,attack=.006,fall=1.89,tilt=1.37)
    elif voice == 'rustle':
        for at,length,gain in [(.394,.661,.87),(1.283,.643,1)]:
            if family=='ferret':
                p.air(at,length,gain,911,.81)
                p.air(at+.156,.13,.49*gain,1293,.61)
                p.air(at+.308,.12,.45*gain,526,.68)
            else:
                p.air(at,length,gain,472,.58)
                p.air(at+.177,.157,.36*gain,873,.92)
                p.air(at+.45,.156,.39*gain,1210,.85)
    elif voice == 'howl':
        p.air(.125,.112,.15,649,.3)
        call(.146,.847,[273,407,465,484,476,468,420,281],1,(585,1300),
             rough=.106,wind=.095,pulse=5.85,depth=.092,attack=.15,tail=.177,fall=.19,tilt=1.83)
    elif voice == 'huff':
        for at,length,f,gain in [(.48,.34,171,1),(1.31,.50,141,.79)]:
            p.air(at,length,gain,441,.24)
            p.air(at+.014,.096,.28*gain,1180,.5,True)
            call(at,length,[f*1.19,f,f*.73],.27*gain,(423,940),rough=.58,wind=.6,tail=.12)
    elif voice == 'grunt':
        for at,length,f,gain in [(.195,.255,137,1),(.54,.324,108,.80)]:
            call(at,length,[f*.88,f*1.19,f,f*.81,f*.74],gain,(313,782),
                 rough=.77,wind=.28,pulse=27,depth=.32,attack=.019,tail=.064,fall=1.29,tilt=1.18)
            p.air(at+.04,length-.04,.30*gain,265,.57)
    elif voice == 'hum':
        for at,length,f,gain in [(.60,.72,138,.73),(1.48,.69,118,1)]:
            call(at,length,[f*.87,f,f*1.05,f*.94,f*.84],gain,(277,718),
                 rough=.32,wind=.13,pulse=12,depth=.24,attack=.126,tail=.17,fall=.43,tilt=1.65)
            p.air(at+.05,length-.06,.14*gain,248,.38)

    # A gentle high-pass removes DC and subsonic movement. The short symmetric
    # kernel retains contact times and leaves the leading and trailing silence.
    window = np.hanning(721)
    audio = p.out - np.convolve(p.out, window / window.sum(), mode='same')
    audio *= _envelope(np.arange(len(audio)) / RATE)
    peak = np.max(np.abs(audio))
    if not np.isfinite(peak) or peak < 1e-6:
        raise ValueError(f"Silent or invalid woodland sound {family}/{voice}")
    return audio * (.8 / peak)

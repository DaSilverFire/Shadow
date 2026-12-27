"""Little Footsteps. Original score for the Shadow tour, 120 beats per minute.

All instruments are generated here. The effects come from the app. The score
takes timeline markers from the film so a scene edit can't silently desync it.
"""
from pathlib import Path
import sys
import wave

import numpy as np

DIR = Path(sys.argv[1])
detail = sys.argv[2:] == ["--playroom"]
RATE = 48000
beat = 0.50
T = 2 * np.pi
random = np.random.default_rng(82936)
timeline = {
    "hello": (4, "Shadow"),
    "desktop": (12, "Clicks, scrolls, drags and typing"),
    "waiting": (6, "Two loading tricks"),
    "friends": (8, "Six families"),
    "tricks": (6, "Wearable reactions"),
    "outfit": (6, "Create a pet"),
    "play": (6, "Play fetch"),
    "importPet": (10, "Import, change movement and share"),
    "pointer": (8, "The cursor and games"),
    "dash": (6, "The menu bar and zoomies"),
    "goodnight": (6, "Sweet dreams"),
}
if detail:
    timeline = {"sunroom": (6, "Wind-up mouse"), "boxes": (6, "Peekaboo")}
timing = [] if detail else [(k, int(d)) for k, d in [line.split() for line in (DIR / "timing.txt").read_text().splitlines()]]
if not detail and timing != [(k, sec) for k, (sec, _) in timeline.items()]:
    raise ValueError("Update the score and effects to match the new scene lengths.")
metadata = [";FFMETADATA1", "title=Shadow • A pet for your pointer", "artist=Shadow"]
duration = 0
for label, (length, title) in timeline.items():
    metadata.extend(["[CHAPTER]", "TIMEBASE=1/1000", f"START={duration * 1000}",
                     f"END={(duration + length) * 1000}", "title=" + title])
    duration += length
(DIR / "chapters.txt").write_text("\n".join(metadata) + "\n")
mix = np.zeros((duration * RATE, 2), dtype=np.float32)


def at(seconds):
    return np.arange(int(seconds * RATE), dtype=np.float64) / RATE


def add(start, data, gain, pan=0):
    begin = round(start * RATE)
    n = min(len(data), len(mix) - begin)
    if n <= 0 or begin < 0:
        return
    left, right = np.sqrt((1 - pan) * 0.5), np.sqrt((1 + pan) * 0.5)
    mix[begin:begin + n, 0] += data[:n] * (gain * left)
    mix[begin:begin + n, 1] += data[:n] * (gain * right)


def soft(x):
    f = np.clip(x, 0, 1)
    return f * f * (3 - 2 * f)


def swing(k):
    return k * beat + (0.024 if k % 1 == 0.5 else 0)


def pitch(midi):
    return 440 * 2 ** ((midi - 69) / 12)


def key(when, midi, vel, hold, pan=0, color="felt"):
    f = pitch(midi) * (1 + random.uniform(-0.0011, 0.0011))
    tail = 0.19 if color == "bass" else 0.42 if color == "felt" else 0.56
    t = at(hold + tail)
    phase = T * f * t
    end = np.exp(-6 * np.maximum(0, t - hold) / tail) * soft((t[-1] - t) / 0.035)
    attack = 0.007
    if color == "wood":
        # A struck wooden bar with short inharmonic partials.
        mod = 0.0022 * np.sin(T * 3.8 * t)
        x = np.sin(phase + mod) * np.exp(-3.25 * t)
        x += 0.17 * np.sin(phase * 3.91) * np.exp(-13 * t)
        x += 0.056 * np.sin(phase * 6.57) * np.exp(-29 * t)
        x += 0.082 * np.sin(2 * phase) * np.exp(-6.7 * t)
        attack = 0.0038
    elif color == "bass":
        phase += 0.41 * (1 - np.exp(-t * 60))
        x = np.sin(phase) * np.exp(-1.99 * t)
        x += 0.38 * np.sin(2 * phase) * np.exp(-4.5 * t)
        x += 0.17 * np.sin(3 * phase) * np.exp(-7.1 * t)
        x += 0.06 * np.sin(5.03 * phase) * np.exp(-19 * t)
    elif color == "chime":
        x = np.sin(phase) + 0.17 * np.sin(2.007 * phase) * np.exp(-2.9 * t)
        x += 0.084 * np.sin(4.1 * phase) * np.exp(-5.2 * t)
        x *= np.exp(-1.83 * t)
        attack = 0.005
    elif color == "pluck":
        x = np.sin(phase) + 0.28 * np.sin(phase * 2.002) + 0.16 * np.sin(phase * 3.003)
        x += 0.035 * np.sin(phase * 6.014) * np.exp(-15 * t)
        x *= np.exp(-8.2 * t)
        attack = 0.003
    else:
        # Two soft, slightly detuned tines and a short hammer.
        amp = vel * 7.5 * np.exp(-6.31 * t)
        x = np.sin(phase + amp * np.sin(2.003 * phase))
        x += 0.71 * np.sin(0.9986 * phase + 0.16)
        x += 0.16 * np.sin(2.004 * phase) * np.exp(-3.6 * t)
        x *= 0.56 * np.exp(-1.47 * t)
        attack = 0.014
    x *= end * soft(t / attack)
    add(when, x, vel, pan)
    if color != "bass":
        add(when + 0.038, x, vel * 0.073, -pan)
        add(when + 0.083, x, vel * 0.046, -0.81)
        if color in ("wood", "chime"):
            add(when + 0.367, x, vel * 0.103, -0.61)
            add(when + 0.742, x, vel * 0.05, 0.65)


def air(count, width):
    data = random.standard_normal(count)
    smooth = np.convolve(data, np.ones(width) / width, mode="same")
    return smooth * np.sqrt(width)


def drum(when, kind, level, pan):
    t = at(0.28)
    if kind == "kick":
        x = np.sin(T * (57.1 * t + 1.83 * (1 - np.exp(-t * 43)))) * np.exp(-18.7 * t)
        x += 0.13 * np.sin(T * 157 * t) * np.exp(-33.3 * t)
    elif kind == "rim":
        x = 0.45 * np.sin(T * 423 * t) * np.exp(-62 * t)
        x += 0.21 * np.sin(T * 682 * t) * np.exp(-94 * t)
        x += 0.32 * air(len(t), 8) * np.exp(-42 * t)
        x += 0.09 * air(len(t), 3) * np.exp(-20 * t)
    else:
        base = air(len(t), 3)
        x = (base - np.roll(base, 2)) * np.exp(-t * (50 if kind == "hat" else 18.3))
        x *= 0.51 * soft(t / (0.003 if kind == "hat" else 0.025))
    add(when, x * soft(t / 0.002) * soft((0.28 - t) / 0.035), level, pan)


# Chords with close voicings in the middle register.
harmony = {
    "D": (38, [54, 57, 61, 64]), "G": (43, [54, 57, 59, 62]),
    "Em": (40, [55, 59, 62, 66]), "A": (45, [52, 55, 59, 61]),
    "Bm": (35, [54, 57, 62, 66]), "Fsm": (42, [52, 57, 61, 66]),
    "D6": (38, [54, 57, 59, 64]), "Gm": (43, [55, 58, 62, 64]),
    "Asus": (45, [55, 59, 62, 64]), "C": (36, [55, 59, 62, 64]),
}
sequence = (
    "D G "                       # opening
    "D Fsm G D Em A "             # desktop
    "Bm Fsm Asus "                # split, orbit, merge
    "D G Em A "                   # family picker
    "G Fsm Bm "                   # costumes
    "Em A D "                     # outfit
    "G D A "                      # Play
    "Bm Fsm G Em Asus "           # Acorn
    "D G Em A "                   # pointer
    "Bm G A "                     # zoomies
    "G Gm D6"                     # goodnight
).split()
if detail:
    sequence = "D G D Fsm G D6".split()
assert len(sequence) * 2 == duration

# A short pickup is answered by the same motif on other instruments.
motif = {
    0: "0:69 0.5:74 1.5:78 2.5:76 3:74", 1: "0:71 1.5:69 2.5:66 3:67",
    2: "0:66 0.5:69 1.5:74 3:69", 3: "0:73 1.5:71 2.5:69",
    4: "0:67 0.5:69 1.5:71 2:74 3.5:78", 5: "0:76 1.5:74",
    6: "0:67 1:71 2.5:74 3.5:76", 7: "0:73 0.5:71 1:69 2.5:64",
    8: "0:66 0.5:71 1:74 1.5:78 2:83 2.5:78 3:74 3.5:71",
    9: "0:66 0.5:69 1:73 1.5:76 2:81 2.5:76 3:73 3.5:69",
    10: "0:74 1:73 2:69",
    11: "0:69 0.5:74 1.5:78 2.5:76 3:74", 12: "0:71 1:74 1.5:78 2.5:81",
    13: "0:79 0.5:78 1.5:76 2.5:74 3:71", 14: "0:73 1.5:76 3:69",
    15: "0:62 1.5:67 3:71", 16: "0:66 1.5:69 2:73", 17: "0:71 2.5:66 3:62",
    18: "0:64 1:66 1.5:67 2:71", 19: "0:69 1.5:73 2.5:76 3:73", 20: "0:74 2:69",
    21: "0:71 0.5:74 1.5:79 2.5:78 3:74", 22: "0:69 1.5:66 2:69 3.5:74",
    23: "0:73 1.5:71 2.5:69", 24: "0:66 1.5:69 2.5:71", 25: "0:73 2:69",
    26: "0:67 0.5:71 1.5:74 3:78", 27: "0:76 1.5:74 2.5:71",
    28: "0:69 1.5:71 2:74 3:73", 29: "0:74 1.5:69 2.5:66 3:62",
    30: "0:67 0.5:69 1:71 2.5:74", 31: "0:71 1:67 2.5:64", 32: "0:69 2:73",
    33: "0:71 0.5:74 1:78 1.5:81 2:83 2.5:81 3:78 3.5:74",
    34: "0:71 0.5:74 1:78 1.5:79 2:83 2.5:79 3:78 3.5:74", 35: "0:73 0.5:76 1.5:81 2.5:76",
    36: "0:71 1.5:69 2:67", 37: "0:70 1:69 2:64", 38: "0:62 0.5:66 1:69 1.5:74",
}
if detail:
    motif[5] = "0:69 0.5:73 1:74"
for bar, name in enumerate(sequence):
    bass, chord = harmony[name]
    start = bar * 2
    sleepy = bar >= 36
    open_space = bar in (0, 1, 8, 9, 10, 15, 16, 17, 24, 25) or sleepy
    # Keep space in the arrangement for the app sounds.
    chords = [(0, 0.72), (2.5, 0.38)] if not open_space else [(0, 1.66)]
    for j, (position, length) in enumerate(chords):
        for k, midi in enumerate(chord):
            when = start + swing(position) + k * (0.037 if sleepy else 0.011)
            vel = (0.053 if j == 0 else 0.033) * (1.24 if sleepy else 1)
            key(when, midi, vel, length, -0.38 + 0.21 * k)
    if not open_space:
        for i in [0.5, 1.5, 3.5]:
            note = chord[(bar + int(i)) % 4] + 12
            key(start + swing(i) + 0.012, note, 0.047, 0.17, -0.45, "pluck")
    bassline = [(0, bass, 0.60), (1.5, bass + 7, 0.20), (2.5, bass + 12, 0.35)]
    if open_space:
        bassline = [(0, bass, 1.21)] + ([] if sleepy else [(2, bass + 7, 0.60)])
    if bar % 4 == 2 and not open_space:
        bassline.append((3.5, harmony[sequence[bar + 1]][0] - 1, 0.18))
    for when, midi, length in bassline:
        key(start + swing(when), midi, 0.143 if when == 0 else 0.11, length, 0, "bass")
    if not open_space or bar in (8, 9, 15, 16, 17, 24, 25):
        for k in (0, 2.5 if bar % 2 else 2):
            drum(start + swing(k), "kick", 0.125, 0)
        for k in [1, 3]:
            drum(start + swing(k) + 0.012, "rim", 0.051 if open_space else 0.078, 0.23)
        for k in range(8):
            vel = random.uniform(0.016, 0.027) * (1 if k % 2 else 0.5)
            drum(start + swing(k * 0.5) + random.uniform(0, 0.008), "hat", vel, -0.29)
    if bar in (1, 7, 10, 14, 20, 23, 28, 32, 35):
        drum(start + 1.77, "swish", 0.052, 0.53)
    for part in motif[bar].split():
        offset, midi = map(float, part.split(":"))
        level = 0.121 if offset % 1 == 0 else 0.103
        if bar in (8, 9, 15, 16, 17, 33, 34):
            level *= 0.71
        when = start + swing(offset)
        key(when, midi, level, 0.60 if sleepy else 0.245, 0.17, "felt" if sleepy else "wood")
        if bar in (0, 4, 11, 18, 21, 29, 36, 38) and (offset == 0 or bar == 38):
            key(when + 0.004, midi + 12, 0.036, 0.57, -0.23, "chime")


def effect(when, name, level, pan=0):
    with wave.open(str(DIR / "sounds" / (name + ".wav")), "rb") as samples:
        assert samples.getnchannels() == 1 and samples.getsampwidth() == 2
        signal = np.frombuffer(samples.readframes(samples.getnframes()), dtype="<i2").astype(float)
        x = np.arange(len(signal))
        raw = np.interp(np.arange(0, len(x), samples.getframerate() / RATE), x, signal)
    raw /= max(1, abs(raw).max())
    add(when, raw, level, pan)


if detail:
    for when, name, gain, pan in [
        (0.17, "twinkle", 0.076, 0.05), (1.94, "squeak", 0.114, -0.40),
        (2.46, "patter", 0.062, -0.26), (4.21, "paw", 0.11, -0.14),
        (4.53, "squeak", 0.087, -0.29), (6.28, "rustle", 0.086, 0),
        (6.53, "squeak", 0.067, -0.39), (7.03, "rustle", 0.063, -0.21),
        (482 / 60, "paw", 0.11, -0.28), (482 / 60 + 0.079, "highPing", 0.115, -0.32),
        (9.60, "squeak", 0.07, 0.15), (10.10, "rustle", 0.071, 0.08),
        (665 / 60, "paw", 0.10, 0.16), (665 / 60 + 0.065, "chord", 0.11, 0.14),
    ]:
        effect(when, name, gain, pan)
else:
    for line in (DIR / "sounds/cues.txt").read_text().splitlines():
        when, name, pan = line.split()
        gain = {"buzz": 0.068, "tin": 0.086, "rustle": 0.031, "crunch": 0.065, "nibble": 0.055}
        effect(float(when), name, gain.get(name, 0.092), float(pan))

    for when, name, loudness, pan in [
        (1.90, "paw", 0.144, 0.23), (3.74, "bubble", 0.077, 0), (5.62, "paw", 0.114, -0.53),
        (6.74, "paws", 0.137, -0.54), (8.50, "roll", 0.152, 0.32), (10.24, "paw", 0.082, 0.37),
        (12.50, "paw", 0.060, -0.18), (16.51, "bubble", 0.118, 0.29), (16.63, "bubble", 0.067, 0.46),
        (19.43, "bubble", 0.079, 0.40), (19.58, "boop", 0.119, 0.26),
        (20.61, "twinkle", 0.080, 0.25), (28.57, "patter", 0.093, 0.24),
        (38.88, "boop", 0.10, -0.34), (40.30, "rustle", 0.036, -0.31),
        (42.62, "paw", 0.119, 0.35), (43.10, "leap", 0.111, 0.14), (45.95, "land", 0.129, -0.42),
        (46.81, "puppy", 0.080, 0), (49.29, "boop", 0.109, 0.07), (53.47, "hug", 0.084, 0.04),
        (56.61, "bubble", 0.105, 0.05), (61.1, "bubble", 0.08, 0),
        (67.64, "patter", 0.125, 0.4), (71.08, "land", 0.104, -0.56),
        (73.49, "bubble", 0.085, 0.38), (74.27, "purr", 0.064, 0.3),
    ]:
        effect(when, name, loudness, pan)
    for when in [23.18, 24.37, 25.56, 26.80, 28.24, 36.69, 37.57, 38.16, 39.60,
                 41.34, 50.94, 52.37, 55.38, 59.1, 61.85, 62.62, 63.58, 64.89]:
        effect(when, "paw", 0.059)
    for i in range(24):
        effect(12.59 + i * 2.85 / 24, "paw", random.uniform(0.018, 0.034), -0.27 + (i % 2) * 0.12)

# Small stereo room. No convolution libraries or external sample packs.
dry = mix.copy()
for delay, amplitude, channel in [(0.0563, 0.055, 1), (0.0727, 0.059, 0), (0.0971, 0.036, 0),
                                  (0.1157, 0.043, 1), (0.1541, 0.028, 0), (0.1996, 0.027, 1),
                                  (0.2311, 0.023, 0), (0.2759, 0.019, 1), (0.3827, 0.016, 0)]:
    count = int(delay * RATE)
    mix[count:, channel] += amplitude * dry[:-count, 1 - channel]
mix -= np.mean(mix, axis=0)
mix = np.tanh(mix * 2.38)
# A quiet breath at bedtime after the last lap.
mix[-7 * RATE:] *= (1 - 0.18 * soft(at(7) - 0.25))[:, None]
mix *= min(1, 0.812 / np.max(np.abs(mix)))
mix[:512] *= soft(np.arange(512) / 512)[:, None]
mix[-RATE:] *= soft(np.arange(RATE, 0, -1) / RATE)[:, None]
with wave.open(str(DIR / "Music.wav"), "wb") as audio:
    audio.setnchannels(2)
    audio.setsampwidth(2)
    audio.setframerate(RATE)
    audio.writeframes((mix * 32767).round().astype("<i2").tobytes())

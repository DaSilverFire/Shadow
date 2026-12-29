"""Measure the mono bank after balancing, before device or user volume."""
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Pipeline/Audio"))
from preview import INDEX, RATE, sample


def peak(phrase, spacing, clips):
    # Each key has three available takes. Assume all six notes keep ringing
    # while the next one starts and apply no limiter or room attenuation.
    out = np.zeros(40000)
    counts = {}
    for i, key in enumerate(phrase):
        j = counts.get(key, 0)
        if j == 3:
            continue
        counts[key] = j + 1
        start = round(spacing * RATE * i)
        note = clips[f"{key}.{j}"]
        out[start:start+len(note)] += note
    return float(max(out.max(), -out.min()))


def main():
    clips = {key: sample(key) for key in INDEX["sounds"]}
    for name, pcm in clips.items():
        assert pcm[0] == pcm[-1] == 0 and 0 < np.max(np.abs(pcm)) <= 12800 / 32768, name
        assert np.isfinite(pcm).all()
    for key, hz in {"tonic":261.626, "third":329.628, "fifth":391.995, "sixth":440}.items():
        measured = [int(np.argmax(np.abs(np.fft.rfft(clips[f"{key}.{i}"], RATE)))) for i in range(3)]
        assert all(abs(hz - f) < 1 for f in measured)
        print(key, "dominant frequency across takes in Hz", *measured)
    keys = "highPing lowPing tonic third fifth sixth chord drumL drumR flam chime twinkle".split()
    rng = np.random.default_rng(321)
    results = [peak(rng.choice(keys, 6), space, clips)
               for space in [.032,.034,.04,.06,.08,.10,.125,.18] for _ in range(1000)]
    assert max(results) < 1
    print(len(results), "six-note trials at full gain, maximum peak", round(max(results), 5))


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Make a listening sample and score the existing HearthReel from the app's own PCM."""
import hashlib
import json
import math
import subprocess
import sys
import tempfile
import wave
from pathlib import Path

import numpy as np

ART = Path(__file__).resolve().parents[2]
RATE = 24000
FPS = 30
BANK = (ART / "Audio/Companion.sfx").read_bytes()
INDEX = json.loads((ART / "Audio/Companion.json").read_text())
assert hashlib.sha256(BANK).hexdigest() == INDEX["sha256"] and RATE == INDEX["rate"]


def sample(key):
    row = INDEX["sounds"][key]
    pcm = np.frombuffer(BANK, '<i2', row["frames"], row["offset"]).astype(float)
    # Same per-cue peak and RMS targets as PetAudio.balanced.
    soft = key == "cat.purr" or key.split('.')[0] in ("paw", "paws", "nibble")
    gain = min((9200 if soft else 12800) / abs(pcm).max(),
               (1960 if soft else 2530) / np.sqrt(np.mean(pcm*pcm)), 3.8 if soft else 5)
    return np.rint(pcm * gain) / 32768


class Mix:
    def __init__(self, seconds):
        self.pcm = np.zeros((round(seconds * RATE), 2))
        self.rotation = {}
        self.count = 0

    def add(self, at, key, pan=0, level=1):
        if "." not in key:
            take = self.rotation.get(key, 0)
            self.rotation[key] = (take + 1) % 3
            key += "." + str(take)
        pcm = sample(key)
        start = round(at * RATE)
        end = start + len(pcm)
        assert 0 <= start < end <= len(self.pcm)
        self.pcm[start:end] += pcm[:, None] * level * np.sqrt([1-pan, 1+pan])
        self.count += 1

    def save(self, path):
        # One gain for the whole mix so taps stay gentler than calls.
        gain = min(1.72, .81 / np.max(np.abs(self.pcm)))
        frames = np.rint(self.pcm * gain * 32767).astype("<i2")
        assert np.all(frames[[0,-1]] == 0)
        with wave.open(str(path), "wb") as out:
            out.setparams((2,2,RATE,0,'NONE','not compressed'))
            out.writeframes(frames.tobytes())
        print(path.name, self.count, "events,", len(frames)/RATE, "seconds, peak", np.abs(frames).max())


def sampler():
    mix = Mix(21.6)
    # Two curious paws, Shadow's answer and a long two-breath purr.
    for t, name, pan in [
        (.18, "paw", -.29), (.39, "paw", -.17), (.64, "cat.meow", -.06),
        (1.58, "rustle", .10), (1.79, "cat.purr", 0), (4.48, "squeak", .27),
        (4.77, "dog.bark", .11), (5.72, "dog.pant", .16), (7.48, "leap", .25),
        (7.83, "leaves", -.18), (8.16, "fox.yip", -.18), (9.26, "crunch", .26),
        (9.45, "crunch", .18), (9.69, "rabbit.sniff", .12), (10.89, "bubble", -.3),
        (11.09, "bubble", -.09), (11.36, "otter.whistle", .15),
        (12.46, "snow", -.22), (12.81, "wolf.howl", -.08),
        (14.02, "roll", .28), (14.38, "pop", -.07), (14.71, "question", 0),
        (15.29, "flip", -.32), (15.55, "dough", -.24), (15.83, "dough", -.12),
        (16.13, "clink", .19), (16.53, "shutter", .06)
    ]:
        mix.add(t, name, pan)
    # A short original phrase played entirely on the room's bells and hand drums.
    for i, name in enumerate(("tonic", "third", "fifth", "sixth", "fifth", "third", "tonic", "third",
                              "fifth", "sixth", "third", "fifth", "chord")):
        mix.add(17.02 + i*.25, name, .19 * math.sin(i*.7), .88)
    for i, name in enumerate(("drumR", "drumL", "clap", "drumL", "drumR", "drumL",
                              "clap", "drumL", "drumR", "clap", "drumL", "flam")):
        mix.add(17.02 + i*.25 + .115, name, .19 if i%2 else -.19, .59)
    mix.add(20.57, "twinkle", 0, .81)
    return mix


def reel():
    # Keep these phases paired with sc_sound_trick and the camera cuts in HearthReel.swift.
    beats = [
        (2.62, [(.283, "rustle"), (.489, "lowPing"), (.670, "highPing")]),
        (1.87, [(.450, "clap"), (.910, "paw")]),
        (2.81, [(.259, "paw"), (.479, "paw"), (.791, "paws")]),
        (2.45, [(.366, "rustle"), (.845, "paw")]),
        (1.72, [(.305, "leap"), (.483, "twinkle"), (.661, "land")]),
        (2.32, [(.428, "rustle"), (.803, "boop")]),
        (2.94, [(.537, "question"), (.808, "paws")]),
        (2.59, [(.377, "third"), (.589, "chord")])
    ]
    mix = Mix(912 / FPS)
    frame = 0
    for duration, score in beats + [beats[4]]:
        for phase, name in score:
            for delay, pan in ((.28, -.36), (.59, .36)):
                # Match the first rendered frame at or past the contact.
                idx = frame + math.ceil((delay + phase * duration) * FPS)
                mix.add(idx / FPS, name, pan)
        frame += math.ceil((duration + 1.02) * FPS)
    assert frame == 912 and mix.count == 44
    return mix


def ffmpeg(*args):
    subprocess.run(["ffmpeg", "-v", "error", "-n", "-xerror", *args], check=True)


if __name__ == "__main__":
    dest = Path(sys.argv[1])
    dest.mkdir(exist_ok=False, parents=True)
    wav = dest / "Shadow Sounds.wav"
    film = dest / "Shadow - Rooms with Sound.mp4"
    mp3 = wav.with_suffix(".mp3")
    sampler().save(wav)
    ffmpeg("-i", wav, "-c:a", "libmp3lame", "-q:a", "2", "-metadata", "title=Shadow Sounds", mp3)
    with tempfile.TemporaryDirectory() as folder:
        track = Path(folder) / "room.wav"
        reel().save(track)
        ffmpeg("-i", ART / "Preview/Rooms050.mp4", "-i", track, "-map", "0:v", "-map", "1:a",
               "-c:v", "copy", "-c:a", "aac", "-ar", "48000", "-b:a", "192k",
               "-movflags", "+faststart", film)
    for media in (mp3, film):
        ffmpeg("-i", media, "-f", "null", "-")

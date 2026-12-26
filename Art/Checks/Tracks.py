"""Check the actual performances loaded by the Mac and PC, without running either app.

python3 Art/Checks/Tracks.py [path to Assets/Cats] [--baseline original/Shadow.cat]
"""
import argparse
from pathlib import Path
import math
import struct
import wave
import zlib

DOGS = ("Biscuit", "Bruno", "Frankie", "Koda", "Pepper", "Sunny")
CATS = ("Atlas", "Chai", "Domino", "Dumpling", "Latte", "Mango", "Miso", "Mochi", "Pebble", "Poppy")
PAWS = (70, 85, 100, 115)  # four groups of fifteen values in live.landmarks
ROW = struct.Struct("<139f")


class File:
    def __init__(self, path, name, baseline=False):
        data = path.read_bytes()
        assert data[16:48].rstrip(b"\0").decode() == name, path
        body = memoryview(data)[128:]
        assert zlib.crc32(body) == struct.unpack_from("<I", data, 12)[0], path
        bones, clips, channels, frames, *other = struct.unpack_from("<20I", data, 48)
        names, rest, length, table, first, mesh, *_ = other[6:]
        assert (bones, clips, channels) == (48, 59, 139), path
        self.skeleton = (body[names:names + 24 * bones], body[rest:rest + 64 * bones], body[length:length + 4 * bones])
        self.geometry = (other[:6], body[mesh:])
        self.layout = {}
        self.tracks = {}
        self.titles = {}
        for i in range(clips):
            key, title, _, secs, n, start, loop, stride, tag, count = struct.unpack_from(
                "<12s24s16sfIIIfII", body, table + i * 80
            )
            key = key.rstrip(b"\0").decode()
            if key == "idle":
                assert bool(tag & 1) == (name in DOGS), (name, "species")
            if key == "purr" and not baseline:
                if name in DOGS:
                    assert tag == count == 0, (name, "a dog has a purr sound")
                else:
                    assert tag == 24000 and count == round(secs * tag), (name, "purr timing")
                    at = first + frames * ROW.size
                    assert at + count * 2 <= mesh, (name, "purr overlaps the vertex buffer")
                    self.audio = body[at:at + count * 2]
                    assert len(self.audio) == count * 2 and any(self.audio), (name, "purr sound")
            self.titles[key] = title.rstrip(b"\0").decode()
            assert key not in self.layout and n > 1 and start + n <= frames, (name, key)
            self.layout[key] = (n, secs, loop, stride)
            values = body[first + start * ROW.size:first + (start + n) * ROW.size]
            assert all(math.isfinite(x) for x in values.cast("f")), (name, key)
            self.tracks[key] = values
            if loop:
                a, b = self.sample(key, 0), self.sample(key, 1)
                assert difference(a, b) < 0.0001, (name, key, "loop")
        assert sum(row[0] for row in self.layout.values()) == frames, name

    def sample(self, key, t):
        frame = t * (self.layout[key][0] - 1)
        i = min(int(frame), self.layout[key][0] - 2)
        a, b = (ROW.unpack_from(self.tracks[key], j * ROW.size) for j in (i, i + 1))
        return [x + (y - x) * (frame - i) for x, y in zip(a, b)]


def difference(a, b):
    delta = [x - y for x, y in zip(a, b)]
    # Turning through 360 degrees is also a closed loop.
    delta[-3:] = [math.remainder(x, 360) for x in delta[-3:]]
    return max(map(abs, delta))


def contacts(pet, original, name):
    assert pet.skeleton == original.skeleton, (name, "rest rig")
    assert pet.layout == original.layout, (name, "contact clock")
    planted = 0
    for key in ("walk", "run", "tiptoe", "trot", "canter"):
        for a, b in zip(ROW.iter_unpack(pet.tracks[key]), ROW.iter_unpack(original.tracks[key])):
            for i in PAWS:
                if b[i + 2] < (0.1690001 if i < 100 else 0.1640001):
                    assert max(abs(a[j] - b[j]) for j in range(i, i + 6)) < 1e-6, (name, key, i)
                    planted += 1
    for key in ("left", "right", "both"):
        a, b = pet.sample(key, 0.4), original.sample(key, 0.4)
        for i in PAWS[:2]:
            assert max(abs(a[j] - b[j]) for j in range(i, i + 6)) < 1e-6, (name, key, "click", i)
    return planted


def check(folder, baseline=None):
    original = File(folder / "Shadow.cat", "Shadow")
    if baseline:
        old = File(baseline, "Shadow", baseline=True)
        assert old.geometry == original.geometry, "Shadow's mesh, weights, materials or textures changed"
        planted = contacts(original, old, "Shadow")
        print("Shadow matches the original model and", planted, "planted paw samples")
    with wave.open(str(Path(__file__).resolve().parents[1] / "Audio/Purr.wav"), "rb") as audio:
        assert (audio.getnchannels(), audio.getsampwidth(), audio.getframerate()) == (1, 2, 24000)
        assert original.audio == audio.readframes(audio.getnframes()), "Repack after editing the purr"
    unique = {key: {data} for key, data in original.tracks.items()}
    for name in DOGS + CATS:
        pet = File(folder / (name + ".cat"), name)
        planted = contacts(pet, original, name)
        for key, data in pet.tracks.items():
            assert data not in unique[key], (name, key, "duplicate performance")
            unique[key].add(data)
        if name in DOGS:
            assert pet.titles["meow"] == "Bark" and pet.titles["purr"] == "Play bow", name
            assert pet.titles["yarn"] == "Chase ball", name
        else:
            assert pet.audio == original.audio, (name, "purr recording")
        for key, edge, t in [("curl", 1, 0.15), ("uncurl", 0, 0.90)]:
            assert difference(pet.sample(key, edge), pet.sample("roll", t)) < 0.031, (name, key)
        print(name, len(pet.layout), "clips,", planted, "planted paw samples")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path, nargs="?", default=Path(__file__).resolve().parents[2] / "Assets/Cats")
    parser.add_argument("--baseline", type=Path, help="Earlier Shadow.cat to compare shape and foot placement")
    args = parser.parse_args()
    check(args.folder, args.baseline)

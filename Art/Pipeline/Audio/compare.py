"""Write a self-contained listening comparison for two verified Shadow banks."""
import base64
import hashlib
import io
import json
import struct
import sys
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
audio = ROOT / "Art/Audio"
index = json.loads((audio / "Companion.json").read_text())
names = "Shadow Biscuit Ember Clover Jun Bandit Brook Noodle Hazel Stripe Nibbles Crumble Timber Honey".split()
prior = "5a81f6aea934cbd51a7dd9702079dde3ea769afc729a313f1b0dd3f03130a142"


def encoded(data):
    return base64.b64encode(data).decode("ascii")


def samples(path, digest):
    bank = path.read_bytes()
    assert hashlib.sha256(bank).hexdigest() == digest
    assert struct.unpack_from("<8sIIII", bank) == (b"SHDWSFX1", 24000, 39, 3, 14)
    result = {}
    for i, (key, desc) in enumerate(index["sounds"].items()):
        offset, frames, _ = struct.unpack_from("<III", bank, 24 + 12*i)
        assert (offset, frames) == (desc["offset"], desc["frames"])
        data = bank[offset:offset+frames*2]
        buffer = io.BytesIO()
        with wave.open(buffer, "wb") as wav:
            wav.setparams((1, 2, 24000, frames, "NONE", "not compressed"))
            wav.writeframes(data)
        result[key] = encoded(buffer.getvalue())
    assert len(result) == 145
    return result


def main(previous, output):
    pictures = {key.split(".")[0]: [pet, encoded((ROOT / "Assets/Cats" / (pet + ".png")).read_bytes())]
                for pet, key in zip(names, list(index["sounds"])[117::2], strict=True)}
    old = samples(previous, prior)
    new = samples(audio / "Companion.sfx", index["sha256"])
    assert [k for k in old if old[k] == new[k]] == ["cat.purr"]
    # Desktop playback keeps the original sample rate for the classic meow.
    new["cat.meow"] = encoded((ROOT / "Assets/Sounds/meow.wav").read_bytes())
    result = Path(__file__).with_name("compare.html").read_text()
    for key, value in [("PICTURES", pictures), ("CLIPS", [old, new])]:
        result = result.replace("%%" + key + "%%", json.dumps(value, separators=(",", ":")))
    with output.open("x", encoding="utf-8") as file:
        file.write(result)
    print("Wrote 145 pairs and 14 portraits")


if __name__ == "__main__":
    main(Path(sys.argv[1]), Path(sys.argv[2]))

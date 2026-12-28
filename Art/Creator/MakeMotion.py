#!/usr/bin/env python3
"""Build one portable pose example and an animation-only GLB.

Run from the project root with an empty output folder. The --test option
also embeds the tracks into a fresh copy of Acorn to test mesh import.
"""

import json
import math
from pathlib import Path
import struct
import sys

TIMES = [0, 0.17, 0.32, 0.45, 0.57, 0.77, 1]
TILTS = [0, 6, 17, 15, 18, 3, 0]
LIFTS = [0, 0, 0.48, 0.33, 0.5, 0, 0]


def make(out, source=None, variant="valid"):
    if source:
        original = source.read_bytes()
        assert original[:4] == b"glTF"
        n = struct.unpack_from("<I", original, 12)[0]
        doc = json.loads(original[20 : 20 + n])
        block = bytearray(original[28 + n :][: doc["buffers"][0]["byteLength"]])
    else:
        doc = {
            "asset": {"version": "2.0"},
            "buffers": [{}],
            "nodes": [{"name": "Head"}, {"name": "Hand.L"}, {"name": "Ear.R"}],
            "bufferViews": [],
            "accessors": [],
        }
        block = bytearray()
    ids = {node.get("name"): i for i, node in enumerate(doc["nodes"])}

    def values(data, width):
        while len(block) % 4:
            block.append(0)
        view = len(doc["bufferViews"])
        doc["bufferViews"].append({"buffer": 0, "byteOffset": len(block), "byteLength": len(data) * 4})
        block.extend(struct.pack("<%df" % len(data), *data))
        value = {
            "bufferView": view,
            "componentType": 5126,
            "count": len(data) // width,
            "type": {1: "SCALAR", 3: "VEC3", 4: "VEC4"}[width],
        }
        if width == 1:
            value.update(min=[min(data)], max=[max(data)])
        doc["accessors"].append(value)
        return len(doc["accessors"]) - 1

    t = [2 * x for x in TIMES]
    if variant == "times":
        t[2] = t[1]
    time = values(t, 1)
    sampler, channels = [], []

    def animate(bone, path, mode, rows):
        index = ids[bone]
        channels.append({"sampler": len(sampler), "target": {"node": index, "path": path}})
        data = [number for row in rows for number in row]
        if variant == "nan":
            data[0] = float("nan")
        sampler.append({"input": time, "output": values(data, len(rows[0])), "interpolation": mode})

    def rotation(bone, axis, degrees):
        x, y, z, w = doc["nodes"][ids[bone]].get("rotation", [0.0, 0.0, 0.0, 1.0])
        a = math.radians(degrees) / 2
        s, c = math.sin(a), math.cos(a)
        if axis == "z":
            return [c * x - s * y, c * y + s * x, c * z + s * w, c * w - s * z]
        return [c * x + s * w, c * y - s * z, c * z + s * y, c * w - s * x]

    animate("Head", "rotation", "LINEAR", [rotation("Head", "z", a) for a in TILTS])
    animate("Ear.R", "rotation", "STEP", [rotation("Ear.R", "x", a) for a in (0, 3, -12, 2, -7, 0, 0)])
    x, y, z = doc["nodes"][ids["Hand.L"]].get("translation", [0, 0, 0])
    keys = []
    for lift in LIFTS:
        keys.extend(([0, 0, 0], [x, y + lift, z + lift * 0.21], [0, 0, 0]))
    animate("Hand.L", "translation", "CUBICSPLINE", keys)
    take = {"name": "Idle", "samplers": sampler, "channels": channels}
    if variant == "target":
        channels[0]["target"]["node"] = 12345678
    if variant == "access":
        sampler[0]["output"] = len(doc["accessors"])
    if variant == "unknown":
        for node in doc["nodes"]:
            node["name"] = "Unmapped"
    if variant == "sparse":
        doc["accessors"][0]["sparse"] = {}
    doc["animations"] = [take] * (2 if variant == "two" else 1)
    doc["buffers"][0]["byteLength"] = len(block)
    data = json.dumps(doc, separators=(",", ":")).encode()
    data += b" " * (-len(data) % 4)
    block += b"\0" * (-len(block) % 4)
    with out.open("xb") as dest:
        dest.write(struct.pack("<4sIII4s", b"glTF", 2, 28 + len(data) + len(block), len(data), b"JSON"))
        dest.write(data)
        dest.write(struct.pack("<I4s", len(block), b"BIN\0"))
        dest.write(block)


def main(dest, test):
    dest.mkdir(exist_ok=False, parents=True)
    make(dest / "Hello.glb")
    pet = {
        "format": "shadow.pet",
        "version": 1,
        "name": "Mittens",
        "template": "Shadow",
        "movement": "cat",
        "coat": "495672",
        "eyes": "94DDC2",
        "beans": "F69D93",
        "animations": [
            {
                "name": "A little hello",
                "slot": "idle",
                "frames": [
                    {
                        "at": t,
                        "values": {
                            "tilt": round(-a / 31, 4),
                            "pawL": round(h / 0.66, 4),
                            "sway": round(-0.82 * h, 4),
                            "reachL": round(h * 0.68, 4),
                        },
                    }
                    for t, a, h in zip(TIMES, TILTS, LIFTS)
                ],
            }
        ],
    }
    (dest / "Mittens.shadowpet").write_text(json.dumps(pet, indent=2) + "\n")
    if test:
        make(dest / "AcornWave.glb", Path(__file__).with_name("Acorn.glb"))
        for v in ["times", "nan", "target", "access", "unknown", "sparse", "two"]:
            make(dest / (v + ".glb"), variant=v)


if __name__ == "__main__":
    main(Path(sys.argv[1]), "--test" in sys.argv)

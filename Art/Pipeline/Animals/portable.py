#!/usr/bin/env python3
"""Make a portable copy of a packed, seekable Blender 5.2 scene.

Relative texture hints replace original workstation paths. Preserve packed
images, animation channels, geometry and every byte outside those strings.
Use a fresh destination and run the pipeline's Blender readback afterwards.
"""

from pathlib import Path
import re
import struct
import subprocess
import sys


def decoded(path):
    return subprocess.check_output(["zstd", "-qdc", str(path)])


def copy(source, target):
    raw = source.read_bytes()
    n, flags, magic = struct.unpack("<IBI", raw[-9:])
    assert magic == 0x8F92EAB1 and flags == 0 and 0 < n < 10000
    start = len(raw) - 17 - 8 * n
    assert start >= 0 and struct.unpack_from("<II", raw, start) == (0x184D2A5E, 8 * n + 9)
    frames = list(struct.iter_unpack("<II", raw[start + 8 : -9]))
    before = decoded(source)
    assert sum(a for a, _ in frames) == start and sum(b for _, b in frames) == len(before)
    edits = []
    for match in re.finditer(rb"/Users/[^\0]{1,1024}(?=\0)", before):
        path = match.group()
        if re.fullmatch(rb"/Users/[^/]+", path):
            name = b"//"
        else:
            assert b"/Textures/" in path and path.endswith(b".png"), source.name
            name = b"//Textures/" + path.rsplit(b"/", 1)[1]
        assert len(name) <= len(path)
        edits.append((match.start(), match.end(), name.ljust(len(path), b"\0")))
    assert len(edits) == before.count(b"/Users/") and b"/var/folders/" not in before
    target.parent.mkdir(exist_ok=True, parents=True)
    index = bytearray()
    i = j = 0
    with target.open("xb") as dest:
        for c, size in frames:
            part = raw[i : i + c]
            replaced = None
            for a, b, name in edits:
                lo, hi = max(j, a), min(j + size, b)
                if lo >= hi:
                    continue
                if replaced is None:
                    replaced = bytearray(before[j : j + size])
                replaced[lo - j : hi - j] = name[lo - a : hi - a]
            if replaced is not None:
                part = subprocess.check_output(
                    ["zstd", "-q", "-3", "--no-check", "--stream-size=" + str(size), "-c"],
                    input=replaced,
                )
            dest.write(part)
            index.extend(struct.pack("<II", len(part), size))
            i += c
            j += size
        dest.write(raw[start : start + 8])
        dest.write(index)
        dest.write(raw[-9:])
    after = decoded(target)
    assert len(before) == len(after) and b"/Users/" not in after
    prev = 0
    for a, b, name in edits:
        assert memoryview(before)[prev:a] == memoryview(after)[prev:a] and after[a:b] == name
        prev = b
    assert memoryview(before)[prev:] == memoryview(after)[prev:]
    print("PORTABLE", target.name, len(edits), "relative references", flush=True)


if __name__ == "__main__":
    output, *folders = map(Path, sys.argv[1:])
    assert folders
    for folder in folders:
        for directory, label in [("Blender", "Animals"), ("Costumes", "Costumes")]:
            for path in sorted((folder / directory).glob("*.blend")):
                copy(path, output / label / path.name)

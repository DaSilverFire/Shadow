#!/usr/bin/env python3
"""Packs the pets for the apps, which open them by themselves. That makes less than a third of them.

script/pack.py mac Assets/Cats <folder>        all of them and their faces, the way macOS opens them best
script/pack.py windows Assets/Cats <folder>    the same for the Windows app
script/pack.py check Assets/Cats <folder>      makes sure that these very pets are in there

What a packed one looks like is said in Sources/ShadowCore/Packed.hpp.
"""

import ctypes
import os
import struct
import sys
import zlib
from array import array
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

HEAD = struct.Struct("<8sII3f9I")
LZFSE, DEFLATE = 1, 2
PAGE = 5  # SCPaintPage in ShadowCore.h


def system(name, data, room):
    f = getattr(ctypes.CDLL("/usr/lib/libcompression.dylib"), name)
    f.restype = ctypes.c_size_t
    f.argtypes = [ctypes.c_char_p, ctypes.c_size_t, ctypes.c_char_p, ctypes.c_size_t, ctypes.c_void_p, ctypes.c_int]
    out = ctypes.create_string_buffer(room)
    made = f(out, room, data, len(data), None, 0x801)  # COMPRESSION_LZFSE in compression.h
    return out.raw[:made]


def page(cat):
    """The colour of his pages, or less than nothing if he brings none."""
    paints, table = struct.unpack_from("<I", cat, 76)[0], struct.unpack_from("<I", cat, 120)[0]
    for i in range(paints):
        kind, _, _, _, *colour = struct.unpack_from("<IIII4f", cat, 128 + table + 32 * i)
        if kind == PAGE:
            return colour[:3]
    return -1.0, -1.0, -1.0


def is_dog(cat):
    """The first bit of a word in the row of his first performance."""
    clips, table = struct.unpack_from("<I", cat, 52)[0], struct.unpack_from("<I", cat, 100)[0]
    for i in range(clips):
        row = 128 + table + 80 * i
        if cat[row : row + 12].rstrip(b"\0") == b"idle":
            return struct.unpack_from("<I", cat, row + 72)[0] & 1
    raise SystemExit("He has no idle performance.")


def windows_pet_id(file):
    """Read just the two idle words. Older dogs predate the separate family word."""
    with file.open("rb") as src:
        header = src.read(128)
        if header[:8] != b"SHDWCAT1":
            raise SystemExit(f"Unexpected pet header in {file.name}")
        src.seek(128 + struct.unpack_from("<I", header, 100)[0])
        idle = src.read(80)
    if idle[:12].rstrip(b"\0") != b"idle":
        raise SystemExit(f"Missing idle row in {file.name}")
    rig, family = struct.unpack_from("<II", idle, 72)
    canine = rig & 1
    if family not in ((2, 4, 5) if canine else (3,)):
        family = canine
    # A prefix also avoids resource compiler keywords like BUTTON.
    return f"PET{family}_{file.stem.upper()}"


def tables(cat):
    """His movements, points and triangles: where they are, and how many columns and rows they have."""
    channels, frames, vertices, indices = struct.unpack_from("<4I", cat, 56)
    tracks, points, triangles = struct.unpack_from("<3I", cat, 104)
    return [(128 + tracks, channels, frames), (128 + points, 10, vertices), (128 + triangles, 3, indices // 3)]


def words(data):
    a = array("I", data)
    assert a.itemsize == 4
    if sys.byteorder == "big":
        a.byteswap()
    return a


def sort(cat):
    """Every number as the difference to the one above it. Then the first bytes of a column, and so on."""
    out = bytearray(cat)
    for at, columns, rows in tables(cat):
        numbers = words(cat[at : at + 4 * columns * rows])
        for c in range(columns):
            column = numbers[c::columns]
            less = array("I", [column[0]] + [b - a & 0xFFFFFFFF for a, b in zip(column, column[1:])])
            if sys.byteorder == "big":
                less.byteswap()
            data = less.tobytes()
            for b in range(4):
                out[at : at + rows] = data[b::4]
                at += rows
    return bytes(out)


def unsort(data, size, places):
    out = bytearray(data)
    for at, columns, rows in places:
        numbers = array("I", bytes(4 * columns * rows))
        here = at
        for c in range(columns):
            less = bytearray(4 * rows)
            for b in range(4):
                less[b::4] = data[here : here + rows]
                here += rows
            total, column = 0, array("I")
            for v in words(bytes(less)):
                total = total + v & 0xFFFFFFFF
                column.append(total)
            numbers[c::columns] = column
        if sys.byteorder == "big":
            numbers.byteswap()
        out[at : at + 4 * columns * rows] = numbers.tobytes()
    return bytes(out)


def pack(cat, method):
    if cat[:8] != b"SHDWCAT1":
        raise SystemExit("That is no pet.")
    data = sort(cat)
    if method == LZFSE:
        small = system("compression_encode_buffer", data, len(data))
    else:
        c = zlib.compressobj(9, zlib.DEFLATED, -15, 9)
        small = c.compress(data) + c.flush()
    if not small:
        raise SystemExit("He can't be packed.")
    places = [n for t in sorted(tables(cat)) for n in t]
    return HEAD.pack(b"SHDWPACK", len(cat), method | is_dog(cat) << 16, *page(cat), *places) + small


def unpack(packed):
    magic, size, method, _, _, _, *places = HEAD.unpack_from(packed)
    if magic != b"SHDWPACK":
        return packed
    small = packed[HEAD.size :]
    if method & 0xFFFF == LZFSE:
        data = system("compression_decode_buffer", small, size + 1)  # one more, to notice if there is too much
    else:
        data = zlib.decompress(small, -15)
    return unsort(data, size, list(zip(*[iter(places)] * 3))) if len(data) == size else b""


def bring(job):
    how, f, to = job
    whole = f.read_bytes()
    if f.suffix != ".cat":
        to.write_bytes(whole)
        return True
    if how == "check":
        return unpack(to.read_bytes()) == whole
    to.write_bytes(pack(whole, LZFSE if how == "mac" else DEFLATE))
    return True


def main(args):
    if len(args) != 3 or args[0] not in ("mac", "windows", "check"):
        raise SystemExit(__doc__)
    how, here, there = args[0], Path(args[1]), Path(args[2])
    files = sorted(f for f in here.iterdir() if f.suffix in (".cat", ".png"))
    if not files:
        raise SystemExit(f"Nobody is in {here}.")
    if how == "check":
        wrong = f"These aren't the pets of {here}."
        if sorted(f.name for f in there.iterdir() if f.suffix != ".rc") != [f.name for f in files]:
            raise SystemExit(wrong)
        if any(f.read_bytes() != (there / f.name).read_bytes() for f in files if f.suffix == ".png"):
            raise SystemExit(wrong)
        files = [f for f in files if f.suffix == ".cat"]
    else:
        there.mkdir(parents=True, exist_ok=True)
        # What is there already and newer than the pet doesn't have to be made again.
        fresh = lambda a, b: b.exists() and b.stat().st_mtime > max(a.stat().st_mtime, Path(__file__).stat().st_mtime)
        for gone in {f.stem for f in there.glob("*.cat")} - {f.stem for f in files}:
            (there / f"{gone}.cat").unlink()
            (there / f"{gone}.png").unlink(missing_ok=True)
        everybody = files
        files = [f for f in files if not fresh(f, there / f.name)]
    with ProcessPoolExecutor(max_workers=min(6, os.cpu_count() or 1)) as many:
        if not all(many.map(bring, [(how, f, there / f.name) for f in files])):
            raise SystemExit(f"These aren't the pets of {here}.")
    if how == "windows":
        kinds = {".cat": "CAT", ".png": "FACE"}
        ids = {f.stem: windows_pet_id(f) for f in everybody if f.suffix == ".cat"}
        rows = [f'{ids.get(f.stem, f.stem.upper())} {kinds[f.suffix]} "{(there / f.name).resolve()}"\n' for f in everybody]
        (there / "Cats.rc").write_text("".join(rows))


if __name__ == "__main__":
    main(sys.argv[1:])

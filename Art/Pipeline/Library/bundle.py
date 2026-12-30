#!/usr/bin/env python3
"""Make a small starting collection and independently verifiable downloadable pets.

From the project root, run
    python3 -B Art/Pipeline/Library/bundle.py make Assets/Cats OUT 0.5.2
    python3 -B Art/Pipeline/Library/bundle.py check Assets/Cats OUT 0.5.2
Append --habitats to both commands to include Lotus, Kiwi and Shelly in
the first 0.7.0 preview or use --playroom for the expanded preview.
Release builds keep the usual twelve starters.
OUT is a fresh directory. Put OUT/Cats in Resources. The single .shadowpack
file is a release asset that can also be opened locally. Byte ranges are
absolute within the pack. Only the index in the signed app is trusted.
"""

import concurrent.futures
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import sys
import tempfile
import zlib

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "script"))
import pack

# Most of the creator's built-in coats fit one of these bodies.
STARTERS = (
    "Shadow",
    "Latte",
    "Miso",
    "Mochi",
    "Atlas",
    "Pebble",
    "Biscuit",
    "Bruno",
    "Frankie",
    "Koda",
    "Pepper",
    "Sunny",
)
ACTORS = (
    "Shadow",
    "Biscuit",
    "Ember",
    "Clover",
    "Jun",
    "Bandit",
    "Brook",
    "Noodle",
    "Hazel",
    "Stripe",
    "Nibbles",
    "Crumble",
    "Timber",
    "Honey",
)
MAGIC = b"SHDWLIB1"


def sha(data):
    return hashlib.sha256(data).hexdigest()


def family(data):
    table = struct.unpack_from("<I", data, 100)[0]
    dog, species = struct.unpack_from("<II", data, 128 + table + 72)
    return species or (dog & 1)


def actor(cat):
    """Discard the drawn model, retain the clock, bind rig and movement.

    SCModel::study uses ear extrema and weighted tail indices. Keep only
    those landmarks, zero triangles, zero materials and zero texture pages.
    An actor can drive a local model even if the other body isn't installed.
    """
    h = list(struct.unpack_from("<20I", cat, 48))
    assert h[:3] == [48, 59, 139]
    count = h[4]
    start = 128 + h[15]
    samples = {}
    high, low = (-1e9, None), (1e9, None)
    for i in range(count):
        off = start + i * 40
        (z,) = struct.unpack_from("<f", cat, off + 8)
        for joint, weight in zip(cat[off + 32 : off + 36], cat[off + 36 : off + 40]):
            if 31 <= joint <= 42 and weight:
                samples[joint] = off
            if joint in (7, 12) and weight >= 158:
                if z > high[0]:
                    high = z, off
                if z < low[0]:
                    low = z, off
    points = sorted(set(samples.values()) | {high[1], low[1]})
    assert None not in points and 2 <= len(points) <= 14
    whole = bytearray(cat[:start] + b"".join(cat[i : i + 40] for i in points))
    h[4:10] = [len(points), 0, 0, 0, 0, 1]
    h[16:] = [len(whole) - 128] * 4
    struct.pack_into("<20I", whole, 48, *h)
    struct.pack_into("<I", whole, 12, zlib.crc32(whole[128:]))
    # Only the two populated tables have columns to transpose. A third
    # empty table is still part of the backwards compatible packed header.
    meta = pack.tables(whole)
    ordered = bytearray(whole)
    from array import array

    for at, n, rows in meta[:2]:
        nums = pack.words(whole[at : at + 4 * n * rows])
        for i in range(n):
            seq = nums[i::n]
            delta = array("I", [seq[0]] + [(b - a) & 0xFFFFFFFF for a, b in zip(seq, seq[1:])])
            if sys.byteorder == "big":
                delta.byteswap()
            bits = delta.tobytes()
            for k in range(4):
                ordered[at : at + rows] = bits[k::4]
                at += rows
    codec = zlib.compressobj(9, zlib.DEFLATED, -15, 9)
    binary = pack.HEAD.pack(
        b"SHDWPACK",
        len(whole),
        pack.DEFLATE | pack.is_dog(whole) << 16,
        *pack.page(cat),
        *(v for entry in meta for v in entry),
    )
    binary += codec.compress(ordered) + codec.flush()
    assert pack.unpack(binary) == whole
    return binary


def prepare(job):
    src, working, name, starters = job
    data = (src / (name + ".cat")).read_bytes()
    assert re.fullmatch("[A-Za-z][A-Za-z0-9]{0,30}", name)
    assert data[:8] == b"SHDWCAT1" and data[16:48].rstrip(b"\0") == name.encode()
    assert struct.unpack_from("<I", data, 12)[0] == zlib.crc32(data[128:])
    assert (src / (name + ".png")).is_file()
    # Use the same packed bytes on both platforms and for offline installs.
    small = pack.pack(data, pack.DEFLATE)
    assert pack.unpack(small) == data
    (working / (name + ".cat")).write_bytes(small)
    if name in ACTORS and name not in starters:
        assert family(data) == ACTORS.index(name)
        (working / (name + ".actor")).write_bytes(actor(data))
    return dict(
        name=name,
        species=family(data),
        length=len(small),
        sha256=sha(small),
        rawHash=sha(data),
        rawSize=len(data),
        included=name in starters,
    )


def filename(version):
    return "Shadow-Pets-" + version + ".shadowpack"


def make(src, out, version, starters=STARTERS):
    assert not out.exists() and set(ACTORS).union(starters) <= set(f.stem for f in src.glob("*.cat"))
    cats = out / "Cats"
    cats.mkdir(parents=True)
    names = sorted(f.stem for f in src.glob("*.cat"))
    for f in sorted(src.glob("*.png")):
        shutil.copyfile(f, cats / f.name)
    with tempfile.TemporaryDirectory(dir=out) as staging:
        folder = Path(staging)
        entries = []
        jobs = [(src, folder, n, starters) for n in names]
        with concurrent.futures.ProcessPoolExecutor(max_workers=min(max(1,int(os.getenv("SHADOW_JOBS", "5"))), 5, os.cpu_count() or 1)) as pool:
            with (out / filename(version)).open("xb") as stream:
                stream.write(MAGIC)
                for row in pool.map(prepare, jobs):
                    name = row["name"]
                    model = folder / (name + ".cat")
                    if row["included"]:
                        model.rename(cats / model.name)
                    else:
                        row["offset"] = stream.tell()
                        stream.write(model.read_bytes())
                    entries.append(row)
                    print(name, row["length"], "starter" if row["included"] else "optional", flush=True)
                size = stream.tell()
        for f in folder.glob("*.actor"):
            f.rename(cats / f.name)
    table = dict(format=1, version=version, filename=filename(version), size=size, pets=entries)
    (cats / "PetCatalog.json").write_text(json.dumps(table, indent=2, sort_keys=True) + "\n")


def check(src, out, version, starters=STARTERS):
    cats = out / "Cats"
    info = json.loads((cats / "PetCatalog.json").read_text())
    assert info["filename"] == filename(version) and info["version"] == version and info["format"] == 1
    assert {p.stem for p in cats.glob("*.cat")} == set(starters)
    assert {p.stem for p in cats.glob("*.actor")} == set(ACTORS) - set(starters)
    assert sorted(p.name for p in cats.glob("*.png")) == sorted(p.name for p in src.glob("*.png"))
    assert all(f.read_bytes() == (src / f.name).read_bytes() for f in cats.glob("*.png"))
    assert [r["name"] for r in info["pets"]] == sorted(f.stem for f in src.glob("*.cat"))
    with (out / info["filename"]).open("rb") as f:
        assert f.read(len(MAGIC)) == MAGIC
        for item in info["pets"]:
            name = item["name"]
            assert item["included"] == (name in starters)
            original = (src / (name + ".cat")).read_bytes()
            if item["included"]:
                payload = (cats / (name + ".cat")).read_bytes()
                assert item.get("offset") is None
            else:
                assert f.tell() == item["offset"]
                payload = f.read(item["length"])
            assert len(payload) == item["length"] and sha(payload) == item["sha256"]
            assert sha(original) == item["rawHash"] and len(original) == item["rawSize"]
            assert family(original) == item["species"] and pack.unpack(payload) == original
            if name in ACTORS and name not in starters:
                assert pack.unpack((cats / (name + ".actor")).read_bytes()) == pack.unpack(
                    actor(original)
                )
        assert f.tell() == info["size"] and not f.read(1)
    print(
        "Passed",
        len(info["pets"]),
        "pets,",
        len(starters),
        "included,",
        len(ACTORS),
        "offline movements",
    )
    print("Bundled bytes", sum(p.stat().st_size for p in cats.iterdir()), "optional bytes", info["size"])


if __name__ == "__main__":
    starters = STARTERS
    if len(sys.argv) == 6 and sys.argv[-1] in ("--habitats", "--playroom") and sys.argv[4] == "0.7.0":
        preview = sys.argv.pop()
        starters += ("Lotus", "Kiwi", "Shelly")
        if preview == "--playroom":
            starters += ("Oat", "Clove", "Nimbus", "Lilac", "Burr", "Posy")
    if (
        len(sys.argv) != 5
        or sys.argv[1] not in ("make", "check")
        or not re.fullmatch(r"\d+(?:\.\d+){1,3}", sys.argv[4])
    ):
        raise SystemExit(__doc__)
    command, src, out, version = sys.argv[1:]
    (make if command == "make" else check)(Path(src), Path(out), version, starters)

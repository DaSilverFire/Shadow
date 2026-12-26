"""Rebuild a Windows tool from an earlier Shadow.exe and a small patch, even when new art
moves the packed pets within the resource table. The reader remains patch.ps1.
"""
from pathlib import Path
import gzip
import struct
import sys


def pieces(old, new, block=16384):
    # Index the old file only at block boundaries. A new group of resources typically shifts
    # the entire next group by a few hundred bytes, so search for the matching old block by
    # content, then copy the whole run. A padded block is a poor anchor.
    anchors = {}
    for i in range(0, len(old) - block + 1, block):
        key = old[i:i + 24]
        if len(set(key)) > 5:
            anchors.setdefault(key, i)
    pos = pending = 0
    while pos + block <= len(new):
        # The embedded RC files are normally DWORD aligned, including when moved.
        at = anchors.get(new[pos:pos + 24])
        if at is None or old[at:at + block] != new[pos:pos + block]:
            pos += 4
            continue
        first = pos
        while first > pending and at > 0 and old[at - 1] == new[first - 1]:
            first -= 1
            at -= 1
        if pending < first:
            yield -1, new[pending:first]
        end = pos + block
        limit = min(len(new), first + len(old) - at)
        while end + block <= limit and old[at + end - first:at + end - first + block] == new[end:end + block]:
            end += block
        while end < limit and old[at + end - first] == new[end]:
            end += 1
        yield at, end - first
        pending = end
        pos = (end + 3) & ~3
    if pending < len(new):
        yield -1, new[pending:]


def main(base, target, patch):
    old, new = Path(base).read_bytes(), Path(target).read_bytes()
    records = list(pieces(old, new))
    with gzip.GzipFile(patch, 'wb', compresslevel=9, mtime=0) as out:
        out.write(struct.pack('<q', len(records)))
        for at, data in records:
            out.write(struct.pack('<qq', at, data if at >= 0 else len(data)))
            if at < 0:
                out.write(data)
    # Read back the serialized patch, just as the PC will.
    with gzip.open(patch, 'rb') as stream:
        (count,) = struct.unpack('<q', stream.read(8))
        result = bytearray()
        for _ in range(count):
            at, size = struct.unpack('<qq', stream.read(16))
            result.extend(old[at:at + size] if at >= 0 else stream.read(size))
        if stream.read(1) or result != new:
            raise ValueError("patch read-back mismatch")
    print(len(records), "pieces,", Path(patch).stat().st_size, "bytes instead of", len(new))


if __name__ == '__main__':
    main(*sys.argv[1:])

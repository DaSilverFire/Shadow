# What is different in a new .exe with the same resources: delta.py <old> <new> <patch.gz>
import sys, struct, gzip, numpy as np
old, new = (open(p, 'rb').read() for p in sys.argv[1:3])
def rsrc(b):
    pe = struct.unpack_from('<I', b, 0x3c)[0]; n = struct.unpack_from('<H', b, pe + 6)[0]; at = pe + 24 + struct.unpack_from('<H', b, pe + 20)[0]
    for i in range(n):
        o = at + 40 * i
        if b[o:o + 5] == b'.rsrc': return struct.unpack_from('<II', b, o + 16)[::-1]
    return len(b), 0
(oa, on), (na, nn) = rsrc(old), rsrc(new)
rec = [(-1, new[:na])]
m = min(on, nn, len(old) - oa, len(new) - na)
a, b = np.frombuffer(old, np.uint8, m, oa), np.frombuffer(new, np.uint8, m, na)
d = np.flatnonzero(a != b); i = 0; at = 0
while i < len(d):
    s = d[i]; e = s + 1; i += 1
    while i < len(d) and d[i] - e < 64: e = d[i] + 1; i += 1
    if s > at: rec.append((oa + at, s - at))
    rec.append((-1, new[na + s:na + e])); at = e
if m > at: rec.append((oa + at, m - at))
if na + m < len(new): rec.append((-1, new[na + m:]))
with gzip.open(sys.argv[3], 'wb', 9) as f:
    f.write(struct.pack('<q', len(rec)))
    for s, x in rec: f.write(struct.pack('<qq', s, x if s >= 0 else len(x))); s < 0 and f.write(x)
back = b''.join(old[s:s + x] if s >= 0 else x for s, x in rec); assert back == new; import os; print(len(rec), 'pieces,', os.path.getsize(sys.argv[3]), 'bytes instead of', len(new))

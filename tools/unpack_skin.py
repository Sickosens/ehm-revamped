#!/usr/bin/env python3
"""unpack_skin.py SKIN.pak FOLDER : writes every file of the skin pack into FOLDER, to look at them.
Format: "EHMSKIN1", version (4 bytes), number of files (4), then for each: length of the name (2), size (4), name, content."""
import os, struct, sys
d = open(sys.argv[1], 'rb').read(); root = os.path.realpath(sys.argv[2]); assert d[:8] == b'EHMSKIN1'
n = struct.unpack('<I', d[12:16])[0]; q = 16
for _ in range(n):
    l, s = struct.unpack('<HI', d[q:q+6]); q += 6
    name = d[q:q+l].decode('latin1').replace('\\', '/'); q += l
    p = os.path.realpath(os.path.join(root, name)); assert p.startswith(root + os.sep), name
    os.makedirs(os.path.dirname(p), exist_ok=True); open(p, 'wb').write(d[q:q+s]); q += s
assert q == len(d); print(n, 'files')

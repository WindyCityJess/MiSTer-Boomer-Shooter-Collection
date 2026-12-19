#!/usr/bin/env python3
"""Pack a stage's collision worlds into the file read by pinedra/as_view.c.

Usage: rwcoll.py <out.bin> <as_mapNNcoli.rp2> <as_mapNNcoli2.rp2>
The first world holds the walls, the second the floor (see docs/logic_stage_player.md).
Layout (little endian): "ASW1", u32 nwall, u32 nfloor, then (nwall + nfloor) triangles of 9 f32 (three x,y,z).
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import rwps2  # noqa: E402


def tris(path):
    with open(path, "rb") as f:
        d = f.read()
    out = []
    for m in rwps2.meshes(d, os.path.basename(path)):
        for a, b, c, _ in m.tris:
            out.append(m.verts[a] + m.verts[b] + m.verts[c])
    return out


def bounds(ts):
    lo = [min(t[i + k] for t in ts for i in (0, 3, 6)) for k in range(3)]
    hi = [max(t[i + k] for t in ts for i in (0, 3, 6)) for k in range(3)]
    return lo, hi


def main():
    out, walls, floor = sys.argv[1], tris(sys.argv[2]), tris(sys.argv[3])
    with open(out, "wb") as f:
        f.write(b"ASW1" + struct.pack("<II", len(walls), len(floor)))
        for t in walls + floor:
            f.write(struct.pack("<9f", *[float(x) for x in t]))
    print("wrote %s: %d wall triangles %s, %d floor triangles %s" % (out, len(walls), bounds(walls), len(floor), bounds(floor)))


if __name__ == "__main__":
    main()

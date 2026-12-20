#!/usr/bin/env python3
"""Packs the cameras of a demo container (docs/logic_demos.md) for the port.

  demopack.py cams <out.bin> <DCam.fbc folder>

Every camera is a pair <name>.dff (a clump whose frame 0 is the camera's base placement) and <name>.anm (one
node of keys); the pairs go out in name order, which is the game's camera index.

File "ASD1" (little endian): u32 cameras; per camera: f32 base[12] (rows right, up, at, pos), f32 seconds,
u32 keys, then per key f32 time, quaternion x y z w, position x y z.
The camera's matrix at a time is (the key's matrix) x base; it looks along the row "at".
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import rwchar          # noqa: E402


def cams(out, folder):
    names = sorted(n[:-4] for n in os.listdir(folder) if n.lower().endswith(".dff"))
    with open(out, "wb") as f:
        f.write(b"ASD1" + struct.pack("<I", len(names)))
        for n in names:
            with open(os.path.join(folder, n + ".dff"), "rb") as g:
                d = g.read()
            base = struct.unpack_from("<12f", d, 0x40)
            _name, dur, anim = rwchar.read_anims(os.path.join(folder, n + ".anm"))[0]
            keys = anim[0]
            f.write(struct.pack("<12ffI", *base, dur, len(keys)))
            for t, q, pos in keys:
                f.write(struct.pack("<8f", t, *q, *pos))
    print("wrote %s: %d cameras (%s)" % (out, len(names), " ".join(names)))


if __name__ == "__main__":
    if len(sys.argv) == 4 and sys.argv[1] == "cams":
        cams(sys.argv[2], sys.argv[3])
    else:
        raise SystemExit(__doc__)

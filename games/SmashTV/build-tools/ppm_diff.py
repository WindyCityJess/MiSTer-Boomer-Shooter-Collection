#!/usr/bin/env python3
"""ppm_diff.py a.ppm b.ppm [out.png]: how two test frames differ: the number of different pixels and their bounding
box; with out.png, picture A with the differing pixels in magenta."""
import struct
import sys
import zlib


def load(path):
    data = open(path, "rb").read()
    parts = data.split(b"\n", 3)
    w, h = map(int, parts[1].split())
    return w, h, parts[3]


def main():
    w, h, a = load(sys.argv[1])
    w2, h2, b = load(sys.argv[2])
    assert (w, h) == (w2, h2)
    out = bytearray(a)
    count = 0
    x0, y0, x1, y1 = w, h, -1, -1
    for i in range(w * h):
        if a[i * 3:i * 3 + 3] != b[i * 3:i * 3 + 3]:
            count += 1
            x, y = i % w, i // w
            x0, y0, x1, y1 = min(x0, x), min(y0, y), max(x1, x), max(y1, y)
            out[i * 3:i * 3 + 3] = b"\xff\x00\xff"
    print(f"{count} of {w * h} pixels differ" + (f", box x {x0}..{x1} y {y0}..{y1}" if count else ""))
    if len(sys.argv) > 3:
        rows = b"".join(b"\0" + bytes(out[y * w * 3:(y + 1) * w * 3]) * 1 for y in range(h) for _ in (0, 1))

        def chunk(kind, body):
            return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))

        png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h * 2, 8, 2, 0, 0, 0))
        png += chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b"")
        open(sys.argv[3], "wb").write(png)


main()

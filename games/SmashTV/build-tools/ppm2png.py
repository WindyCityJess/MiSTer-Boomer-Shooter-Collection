#!/usr/bin/env python3
"""ppm2png.py in.ppm out.png [xscale yscale]: a binary PPM (P6) as a PNG, for looking at test frames. No modules needed."""
import struct
import sys
import zlib


def main():
    data = open(sys.argv[1], "rb").read()
    parts = data.split(b"\n", 3)
    assert parts[0] == b"P6"
    w, h = map(int, parts[1].split())
    pix = parts[3]
    sx = int(sys.argv[3]) if len(sys.argv) > 3 else 1
    sy = int(sys.argv[4]) if len(sys.argv) > 4 else 1
    rows = []
    for y in range(h):
        row = pix[y * w * 3:(y + 1) * w * 3]
        if sx > 1:
            row = b"".join(row[i:i + 3] * sx for i in range(0, len(row), 3))
        rows.extend([b"\0" + row] * sy)

    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))

    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w * sx, h * sy, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(b"".join(rows))) + chunk(b"IEND", b"")
    open(sys.argv[2], "wb").write(png)


main()

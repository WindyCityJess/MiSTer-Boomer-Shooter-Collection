#!/usr/bin/env python3
"""ppm2png.py in.ppm out.png: a binary PPM (P6, 8 bits) as PNG, no packages needed. WindyCityJess, 2026-12-29."""
import struct
import sys
import zlib


def main(src, dst):
    d = open(src, 'rb').read()
    fields = []
    pos = 0
    while len(fields) < 4:
        while d[pos:pos + 1].isspace():
            pos += 1
        if d[pos:pos + 1] == b'#':
            pos = d.index(b'\n', pos) + 1
            continue
        end = pos
        while not d[end:end + 1].isspace():
            end += 1
        fields.append(d[pos:end])
        pos = end
    pos += 1
    if fields[0] != b'P6' or fields[3] != b'255':
        sys.exit('not a binary 8-bit PPM: ' + src)
    w, h = int(fields[1]), int(fields[2])
    rows = b''.join(b'\0' + d[pos + y * w * 3: pos + (y + 1) * w * 3] for y in range(h))

    def chunk(t, b):
        return struct.pack('>I', len(b)) + t + b + struct.pack('>I', zlib.crc32(t + b) & 0xffffffff)

    png = (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0))
           + chunk(b'IDAT', zlib.compress(rows, 6)) + chunk(b'IEND', b''))
    open(dst, 'wb').write(png)


main(sys.argv[1], sys.argv[2])

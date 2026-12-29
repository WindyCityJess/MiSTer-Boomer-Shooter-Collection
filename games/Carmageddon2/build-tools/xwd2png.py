#!/usr/bin/env python3
"""Convert an xwd dump (24/32-bit ZPixmap, as Xvfb writes) to PNG, no dependencies."""
import struct, sys, zlib

def main(src, dst):
    d = open(src, 'rb').read()
    hs, ver, fmt, depth, w, h, xoff, border, unit, bitorder, pad, bpp, bpl, vclass, rm, gm, bm, bprgb, cme, ncol = struct.unpack('>20I', d[:80])
    off = hs + ncol * 12
    rows = []
    nb = bpp // 8
    lsb = (border == 0)  # byte_order field: 0 = LSBFirst
    for y in range(h):
        line = d[off + y * bpl: off + y * bpl + w * nb]
        out = bytearray(w * 3)
        if lsb:
            out[0::3] = line[2::nb]; out[1::3] = line[1::nb]; out[2::3] = line[0::nb]
        else:
            o = nb - 3
            out[0::3] = line[o::nb]; out[1::3] = line[o + 1::nb]; out[2::3] = line[o + 2::nb]
        rows.append(b'\0' + bytes(out))
    raw = zlib.compress(b''.join(rows), 6)
    def chunk(t, b):
        return struct.pack('>I', len(b)) + t + b + struct.pack('>I', zlib.crc32(t + b) & 0xffffffff)
    png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + chunk(b'IDAT', raw) + chunk(b'IEND', b'')
    open(dst, 'wb').write(png)

main(sys.argv[1], sys.argv[2])

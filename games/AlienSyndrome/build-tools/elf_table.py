#!/usr/bin/env python3
"""Dump fixed-size records from AS.ELF's data area, to read the game's built-in tables.

Usage: elf_table.py <AS.ELF> <vaddr-hex> <record-size> <count> [-f]
Each record is printed as 32-bit words; a word that looks like text is shown as a string,
a word in the code range as a code pointer (c:XXXXXX), in the data range as d:XXXXXX.
-f also prints every word as a float when it is a plausible one.
"""
import struct
import sys

BASE = 0x100000 - 0x80     # vaddr = file offset + BASE (single loadable segment)
CODE = (0x100000, 0x2d3000)
DATA = (0x2d3000, 0x3f3000)


def main():
    path, vaddr, rec, count = sys.argv[1], int(sys.argv[2], 16), int(sys.argv[3], 0), int(sys.argv[4], 0)
    floats = "-f" in sys.argv
    with open(path, "rb") as f:
        d = f.read()
    for n in range(count):
        o = vaddr - BASE + n * rec
        r = d[o:o + rec]
        parts = []
        i = 0
        while i + 4 <= len(r):
            w = struct.unpack_from("<I", r, i)[0]
            b = r[i:i + 4]
            if w and all(32 <= c < 127 or c == 0 for c in b) and 32 <= b[0] < 127 and 32 <= b[1] < 127:
                end = r.find(b"\0", i)
                end = len(r) if end < 0 else end
                parts.append('"%s"' % r[i:end].decode("latin-1"))
                i = (end + 4) & ~3
                continue
            if CODE[0] <= w < CODE[1] and not w & 3:
                parts.append("c:%06x" % w)
            elif DATA[0] <= w < DATA[1]:
                parts.append("d:%06x" % w)
            elif floats and w and 0.001 < abs(struct.unpack("<f", b)[0]) < 1e6:
                parts.append("%gf" % struct.unpack("<f", b)[0])
            else:
                parts.append("%x" % w)
            i += 4
        print("%06x [%3d] %s" % (vaddr + n * rec, n, " ".join(parts)))


if __name__ == "__main__":
    main()

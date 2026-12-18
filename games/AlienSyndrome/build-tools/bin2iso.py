#!/usr/bin/env python3
"""Convert a raw CD image (.bin, 2352-byte sectors, MODE1 or MODE2 form 1) to a plain .iso (2048-byte sectors).

Usage: bin2iso.py <in.bin> <out.iso>
The PS2 CD releases (for example Sega Ages 2500 Vol. 14) are MODE2/2352; Windows cannot mount those directly.
"""
import sys

SYNC = b"\x00" + b"\xff" * 10 + b"\x00"


def main():
    src, dst = sys.argv[1], sys.argv[2]
    n = 0
    with open(src, "rb") as f, open(dst, "wb") as o:
        while True:
            s = f.read(2352)
            if len(s) < 2352:
                break
            if s[:12] != SYNC:
                raise SystemExit("sector %d has no sync pattern; not a 2352-byte data track" % n)
            mode = s[15]
            o.write(s[24:24 + 2048] if mode == 2 else s[16:16 + 2048])
            n += 1
    print("wrote %d sectors (%d bytes) to %s" % (n, n * 2048, dst))


if __name__ == "__main__":
    main()

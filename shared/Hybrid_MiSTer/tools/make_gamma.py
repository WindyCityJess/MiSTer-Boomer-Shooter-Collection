#!/usr/bin/env python3
# Make rtl/hybrid_gamma.hex, the table of the OSD's Gamma line
# (rtl/hybrid_gamma.sv, hybrid/README.md "Gamma").
#
# 8 curves of 256 entries, 2048 lines of two hex digits; the address is
# {curve[2:0], input[7:0]}, the curve the line's entry (status bits 112:110):
#
#   0 Off   the input as it is
#   1 1.2   brighter: out = 255 * (in / 255) ^ (1 / g), rounded
#   2 1.4
#   3 1.6
#   4 1.8
#   5 2.0
#   6 0.8   darker (the same formula, 1 / 0.8 = 1.25 > 1)
#   7 Off   no OSD entry; the input as it is, should a status ever say 7
#
# With g > 1 the exponent is below 1 and every value between 0 and 255 comes
# out higher: dark scenes get brighter on an LCD while black stays black and
# white stays white. It is applied in the core, before video_mixer, so
# MiSTer's own gamma (the MiSTer menu's, video_mixer's gamma_bus) still comes
# on top of it.
#
# usage: make_gamma.py [<out.hex>]     (default: rtl/hybrid_gamma.hex)
#        make_gamma.py --check [<hex>]  compare a file with what it should be
#
# This project was developed with the assistance of AI.
import os
import sys

CURVES = [None, 1.2, 1.4, 1.6, 1.8, 2.0, 0.8, None]


def table():
    out = []
    for g in CURVES:
        for i in range(256):
            if g is None:
                out.append(i)
            else:
                out.append(int(255.0 * (i / 255.0) ** (1.0 / g) + 0.5))
    return out


def text():
    return ''.join('%02x\n' % v for v in table())


def main():
    args = sys.argv[1:]
    check = bool(args) and args[0] == '--check'
    if check:
        args = args[1:]
    path = args[0] if args else os.path.join(
        os.path.dirname(os.path.abspath(__file__)), '..', 'rtl', 'hybrid_gamma.hex')
    if check:
        with open(path, newline='') as f:
            same = f.read() == text()
        print('%s: %s' % (path, 'up to date' if same else 'DIFFERENT'))
        return 0 if same else 1
    with open(path, 'w', newline='\n') as f:
        f.write(text())
    t = table()
    for c, g in enumerate(CURVES):
        row = t[c * 256:(c + 1) * 256]
        print('%d %-4s 32->%3d 64->%3d 128->%3d 192->%3d' % (
            c, 'Off' if g is None else g, row[32], row[64], row[128], row[192]))
    return 0


if __name__ == '__main__':
    sys.exit(main())

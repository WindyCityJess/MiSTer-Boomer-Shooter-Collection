#!/usr/bin/env python3
"""Count the PS2-specific instructions in AS.ELF's code, per 64 KB, to judge how hard it is to
translate the program to C: COP2 (VU0 macro mode), MMI (128-bit multimedia), COP0, syscall,
and loads/stores of 128-bit values (lq/sq).

Usage: opcode_stats.py <AS.ELF> [code_start code_end]   (hex; default 0x100000 0x2d3000)
"""
import collections
import struct
import sys

BASE = 0x100000 - 0x80


def main():
    with open(sys.argv[1], "rb") as f:
        d = f.read()
    lo = int(sys.argv[2], 16) if len(sys.argv) > 3 else 0x100000
    hi = int(sys.argv[3], 16) if len(sys.argv) > 3 else 0x2d3000
    per = collections.defaultdict(collections.Counter)
    total = collections.Counter()
    cop2 = collections.Counter()
    mmi = collections.Counter()
    for a in range(lo, hi, 4):
        w = struct.unpack_from("<I", d, a - BASE)[0]
        op = w >> 26
        kind = None
        if op == 0x12:
            kind = "cop2"
            if w & (1 << 25):
                fn = w & 0x3f
                cop2["special %02x" % fn if fn < 0x3c else "special2 %02x" % (((w >> 6) & 0x1f) << 2 | (w & 3))] += 1
            else:
                cop2["move rs=%02x" % ((w >> 21) & 0x1f)] += 1
        elif op == 0x1c:
            kind = "mmi"
            mmi["fn %02x/%02x" % (w & 0x3f, (w >> 6) & 0x1f)] += 1
        elif op == 0x10:
            kind = "cop0"
        elif op == 0x1e:
            kind = "lq"
        elif op == 0x1f:
            kind = "sq"
        elif op in (0x36, 0x3e):
            kind = "lqc2/sqc2"
        elif op == 0 and (w & 0x3f) == 0x0c:
            kind = "syscall"
        if kind:
            per[a >> 16][kind] += 1
            total[kind] += 1
    kinds = ["cop2", "lqc2/sqc2", "mmi", "lq", "sq", "cop0", "syscall"]
    print("bucket  " + "  ".join("%9s" % k for k in kinds))
    for b in sorted(per):
        print("%04x00  " % b + "  ".join("%9d" % per[b][k] for k in kinds))
    print("total   " + "  ".join("%9d" % total[k] for k in kinds))
    print("\ndistinct COP2 operations: %d" % len(cop2))
    print(", ".join("%s x%d" % kv for kv in cop2.most_common(60)))
    print("\ndistinct MMI operations: %d" % len(mmi))
    print(", ".join("%s x%d" % kv for kv in mmi.most_common(40)))


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""ppc_stats.py <image.bin> <functions.txt>

Which PowerPC instructions the unpacked Xbox 360 program uses, counted over its function table: the scope of a
translator of its own (PowerPC to C for a 32-bit ARM host), without any other tool. Prints the instruction
classes by count: primary opcodes, the extended opcodes under 31 (integer), 59 / 63 (floating point), 4 (VMX),
19 (branches to registers), 30 (64-bit rotates), 58 / 62 (64-bit loads and stores).

MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
"""
import struct, sys
from collections import Counter

image = open(sys.argv[1], "rb").read()
BASE = 0x82000000
PRIMARY = {2: "tdi", 3: "twi", 7: "mulli", 8: "subfic", 10: "cmpli", 11: "cmpi", 12: "addic", 13: "addic.", 14: "addi", 15: "addis",
           16: "bc", 17: "sc", 18: "b", 20: "rlwimi", 21: "rlwinm", 23: "rlwnm", 24: "ori", 25: "oris", 26: "xori", 27: "xoris",
           28: "andi.", 29: "andis.", 32: "lwz", 33: "lwzu", 34: "lbz", 35: "lbzu", 36: "stw", 37: "stwu", 38: "stb", 39: "stbu",
           40: "lhz", 41: "lhzu", 42: "lha", 43: "lhau", 44: "sth", 45: "sthu", 46: "lmw", 47: "stmw", 48: "lfs", 49: "lfsu",
           50: "lfd", 51: "lfdu", 52: "stfs", 53: "stfsu", 54: "stfd", 55: "stfdu"}
counts, x31, x19, x59, x63, x4, x30, x58, x62, x5, x6 = (Counter() for _ in range(11))
total = 0
for line in open(sys.argv[2]):
    address, size = line.split()
    at = int(address, 16) - BASE
    for i in range(at, at + int(size), 4):
        w = struct.unpack(">I", image[i:i + 4])[0]
        total += 1
        op = w >> 26
        if op == 31:
            x31[(w >> 1) & 0x3FF] += 1
        elif op == 19:
            x19[(w >> 1) & 0x3FF] += 1
        elif op == 59:
            x59[(w >> 1) & 0x1F] += 1
        elif op == 63:
            x63[(w >> 1) & 0x3FF if ((w >> 1) & 0x10) == 0 else (w >> 1) & 0x1F] += 1
        elif op == 4:
            x4[w & 0x7FF] += 1
        elif op == 5:
            x5[w & 0x7FF] += 1
        elif op == 6:
            x6[(w >> 4) & 0x7F] += 1
        elif op == 30:
            x30[(w >> 1) & 0xF] += 1
        elif op == 58:
            x58[w & 3] += 1
        elif op == 62:
            x62[w & 3] += 1
        counts[PRIMARY.get(op, "op%d" % op)] += 1
print("%d instructions in %d functions" % (total, sum(1 for _ in open(sys.argv[2]))))
print("primary: " + ", ".join("%s %d" % kv for kv in counts.most_common()))
for name, c in (("31 (integer, extended)", x31), ("19 (branch to register, CR logic)", x19), ("59 (single float)", x59),
                ("63 (double float)", x63), ("4 (VMX)", x4), ("5 (VMX128)", x5), ("6 (VMX128)", x6), ("30 (64-bit rotates)", x30),
                ("58 (ld, ldu, lwa)", x58), ("62 (std, stdu)", x62)):
    print("%s: %d instructions, %d kinds: %s" % (name, sum(c.values()), len(c), ", ".join("%d x%d" % kv for kv in c.most_common(40))))

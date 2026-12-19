#!/usr/bin/env python3
"""prof_report.py <unstripped program> <STV_PROF file> [nm] [top] [libdir]: where the CPU time went, by function.

The profile is the front end's (STV_PROF=<file>): the address of its prof_anchor(), a line per sample with the
program counter and the link register, and the "M" lines of /proc/self/maps for the executable mappings.
Functions come from `nm -C -n` of the unstripped program (default nm: arm-linux-gnueabihf-nm). A sample in a
library is named from the library's exported symbols when a copy of it (same file name) is in libdir, taken from
the MiSTer; else by library and offset. Library and helper samples also name the function the link register
points into, which is the caller when the sampled function is a leaf.
"""
import bisect
import collections
import os
import subprocess
import sys

HELPERS = ("__udivmoddi4", "__aeabi_uldivmod", "__aeabi_ldivmod", "__divmoddi4", "__aeabi_uidiv", "__aeabi_idiv",
           "__udivsi3", "__divsi3", "__aeabi_dadd", "__aeabi_ul2d", "__aeabi_l2d", "memcpy", "memset")


def table(nm, path, dynamic=False):
    args = [nm, "-C", "-n"] + (["-D", "--defined-only"] if dynamic else []) + [path]
    symbols = []
    for line in subprocess.run(args, capture_output=True, text=True).stdout.splitlines():
        parts = line.split(" ", 2)
        if len(parts) == 3 and parts[0] and parts[1] in "tTwWiI":
            symbols.append((int(parts[0], 16) & ~1, parts[2]))
    symbols.sort()
    return symbols


def lookup(symbols, address):
    i = bisect.bisect_right(symbols, (address, "\xff")) - 1
    return symbols[i][1] if i >= 0 else None


def main():
    program, profile = sys.argv[1], sys.argv[2]
    nm = sys.argv[3] if len(sys.argv) > 3 else "arm-linux-gnueabihf-nm"
    top = int(sys.argv[4]) if len(sys.argv) > 4 else 40
    libdir = sys.argv[5] if len(sys.argv) > 5 else None
    symbols = table(nm, program)
    first, end = symbols[0][0], symbols[-1][0] + 0x10000
    lines = open(profile).read().splitlines()
    anchor = int(lines[0], 16)
    static_anchor = next(a for a, n in symbols if "prof_anchor" in n)
    base = (anchor & ~1) - static_anchor         # a position-independent program is loaded at an offset
    maps = []                                    # (start, end, file offset, path)
    for text in lines:
        if text.startswith("M "):
            f = text.split()
            lo, hi = (int(v, 16) for v in f[1].split("-"))
            maps.append((lo, hi, int(f[3], 16), f[6] if len(f) > 6 else "?"))
    libraries = {}

    def name(address):
        pc = address - base
        if first <= pc <= end:
            return lookup(symbols, pc)
        return None

    def outside(address):
        for lo, hi, offset, path in maps:
            if lo <= address < hi:
                lib = os.path.basename(path)
                local = os.path.join(libdir, lib) if libdir else None
                if local and os.path.exists(local):
                    if lib not in libraries:
                        libraries[lib] = table(nm, local, dynamic=True)
                    found = lookup(libraries[lib], address - lo + offset) if libraries[lib] else None
                    if found:
                        return f"{lib}:{found}"
                return f"{lib}+{(address - lo + offset) & ~0xfff:x}"
        return "(outside)"

    counts = collections.Counter()
    for text in lines[1:]:
        if text.startswith("M "):
            continue
        fields = text.split()
        pc = int(fields[0], 16)
        here = name(pc)
        caller = name(int(fields[1], 16)) if len(fields) > 1 else None
        if here is None:
            counts[f"{outside(pc)} <- {caller or '?'}"] += 1
        elif here in HELPERS:
            counts[f"{here} <- {caller or '?'}"] += 1
        else:
            counts[here] += 1
    total = sum(counts.values())
    print(f"{total} samples")
    for label, n in counts.most_common(top):
        print(f"{100.0 * n / total:6.2f}%  {label[:150]}")


main()

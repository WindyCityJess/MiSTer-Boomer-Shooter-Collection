#!/usr/bin/env python3
"""Measure how much library code the game logic of AS.ELF depends on.

Usage: lib_boundary.py <decomp-dir> [game_lo game_hi]   (hex addresses; default 0x140000 0x1c0000)

Reads the Ghidra decompile dump (functions.tsv + <addr>.c). Prints, per 64 KB of code, how many
functions there are and how often code in the game range calls into it; then the distinct functions
outside the game range that game code calls directly, with call-site counts and sizes.
"""
import collections
import os
import re
import sys


def main():
    src = sys.argv[1]
    lo = int(sys.argv[2], 16) if len(sys.argv) > 3 else 0x140000
    hi = int(sys.argv[3], 16) if len(sys.argv) > 3 else 0x1c0000
    funcs = {}
    with open(os.path.join(src, "functions.tsv"), encoding="utf-8") as f:
        for line in f:
            a, size, name, callers = line.rstrip("\n").split("\t")
            funcs[int(a, 16)] = (int(size), name)
    calls = collections.Counter()          # (callee) -> call sites from game code
    callers_of = collections.defaultdict(set)
    ptr_refs = collections.Counter()
    tok = re.compile(r"\b(?:thunk_)?FUN_([0-9a-f]{8})\b")
    lit = re.compile(r"\b0x([0-9a-f]{6})\b")
    game_size = 0
    game_n = 0
    for a in sorted(funcs):
        if not (lo <= a < hi):
            continue
        game_n += 1
        game_size += funcs[a][0]
        with open(os.path.join(src, "%08x.c" % a), encoding="utf-8") as f:
            body = f.read().split("\n", 3)[-1]
        for m in tok.finditer(body):
            c = int(m.group(1), 16)
            if c != a:
                calls[c] += 1
                callers_of[c].add(a)
        for m in lit.finditer(body):
            c = int(m.group(1), 16)
            if c in funcs and not (lo <= c < hi):
                ptr_refs[c] += 1

    print("game range %06x-%06x: %d functions, %d bytes of code" % (lo, hi, game_n, game_size))
    buckets = collections.defaultdict(lambda: [0, 0, 0, 0])
    for a, (size, _) in funcs.items():
        b = buckets[a >> 16]
        b[0] += 1
        b[1] += size
    for c, n in calls.items():
        buckets[c >> 16][2] += n
        buckets[c >> 16][3] += 1
    print("\nbucket   funcs   bytes  calls-from-game  distinct-callees")
    for k in sorted(buckets):
        b = buckets[k]
        print("%04x00  %6d %7d  %8d  %8d%s" % (k, b[0], b[1], b[2], b[3], "   <- game" if lo <= (k << 16) < hi else ""))

    ext = sorted(((n, c) for c, n in calls.items() if not (lo <= c < hi)), reverse=True)
    print("\ndistinct outside functions called from game code: %d (%d call sites)"
          % (len(ext), sum(n for n, _ in ext)))
    print("outside functions referenced by address only: %d" % len([c for c in ptr_refs if c not in calls]))
    print("\ncalls  callers  size  address")
    for n, c in ext:
        print("%5d  %5d  %5d  %08x %s" % (n, len(callers_of[c]), funcs.get(c, (0, "?"))[0], c, funcs.get(c, (0, "?"))[1]))


if __name__ == "__main__":
    main()

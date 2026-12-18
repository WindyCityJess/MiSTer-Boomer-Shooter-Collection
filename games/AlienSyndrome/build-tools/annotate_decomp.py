#!/usr/bin/env python3
"""Make the Ghidra decompile dump readable: name functions and show strings.

Usage: annotate_decomp.py <AS.ELF> <decomp-dir> <out-dir> <symbols.tsv>

- Function names come from symbols.tsv (address<TAB>name<TAB>note, hand-maintained) and are found
  automatically from task-creation calls TaskCreate(func, prio, stack, arg, "name") and from the
  enemy procedure table in the program's data.
- Every FUN_xxxxxxxx is replaced by its name; a 0x... literal that is a known function gets the name
  in a comment; a 0x... literal that points at text gets the text in a comment.
- Writes <out-dir>/<address>_<name>.c and <out-dir>/auto_symbols.tsv (the names found automatically).
"""
import os
import re
import struct
import sys

BASE = 0x100000 - 0x80
CODE = (0x100000, 0x2d3000)
DATA = (0x2d3000, 0x3cef00)
TASK_CREATE = "FUN_00147ea0"
ENEMY_TABLE = (0x3a26e0, 0x30, 56)


def cstring(d, vaddr):
    o = vaddr - BASE
    if not (0 <= o < len(d)):
        return None
    e = d.find(b"\0", o)
    s = d[o:e]
    if 4 <= len(s) <= 80 and all(32 <= c < 127 for c in s):
        return s.decode("latin-1")
    return None


def clean(name):
    name = re.sub(r"[^A-Za-z0-9_]+", "_", name.strip()).strip("_")
    return name or "noname"


def main():
    elf, src, out, symfile = sys.argv[1:5]
    with open(elf, "rb") as f:
        d = f.read()
    os.makedirs(out, exist_ok=True)
    names = {}
    auto = {}

    # enemy procedure table: u32 function, char name[]
    start, rec, count = ENEMY_TABLE
    for n in range(count):
        o = start - BASE + n * rec
        fn = struct.unpack_from("<I", d, o)[0]
        if fn:
            nm = d[o + 4:d.find(b"\0", o + 4)].decode("latin-1")
            auto.setdefault(fn, "Enemy%02d_%s" % (n, clean(nm)))

    files = sorted(f for f in os.listdir(src) if f.endswith(".c"))
    texts = {}
    call = re.compile(re.escape(TASK_CREATE) + r"\(\s*0x([0-9a-f]+)\s*,[^;]*?,\s*0x([0-9a-f]+)\s*\)")
    for fn in files:
        with open(os.path.join(src, fn), encoding="utf-8") as f:
            t = f.read()
        texts[fn] = t
        for m in call.finditer(t):
            func, name = int(m.group(1), 16), cstring(d, int(m.group(2), 16))
            if name and CODE[0] <= func < CODE[1]:
                auto.setdefault(func, clean(name))
    names.update(auto)
    if os.path.exists(symfile):
        with open(symfile, encoding="utf-8") as f:
            for line in f:
                p = line.rstrip("\n").split("\t")
                if len(p) >= 2 and not line.startswith("#"):
                    names[int(p[0], 16)] = p[1]

    with open(os.path.join(out, "auto_symbols.tsv"), "w", encoding="utf-8") as f:
        for a in sorted(auto):
            f.write("%08x\t%s\n" % (a, auto[a]))

    def fun(m):
        a = int(m.group(1), 16)
        return names.get(a, m.group(0))

    def lit(m):
        a = int(m.group(1), 16)
        if a in names:
            return "%s /*%s*/" % (m.group(0), names[a])
        if DATA[0] <= a < DATA[1]:
            s = cstring(d, a)
            if s:
                return '%s /*"%s"*/' % (m.group(0), s)
        return m.group(0)

    for fn, t in texts.items():
        a = int(fn[:-2], 16)
        t = re.sub(r"\bFUN_([0-9a-f]{8})\b", fun, t)
        t = re.sub(r"\b0x([0-9a-f]{6})\b", lit, t)
        nm = names.get(a, "")
        with open(os.path.join(out, "%08x%s.c" % (a, "_" + nm if nm else "")), "w", encoding="utf-8") as f:
            f.write(t)
    print("annotated %d functions, %d named (%d automatically)" % (len(texts), len(names), len(auto)))


if __name__ == "__main__":
    main()

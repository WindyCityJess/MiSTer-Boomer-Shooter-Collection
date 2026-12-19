#!/usr/bin/env python3
"""xex_functions.py <image.bin from xex_unpack.py> <out folder>

The function table (.pdata) and the import thunks of an unpacked Xbox 360 program, as the first inputs of a
static recompilation: <out>/functions.txt (address, length in bytes, one per line, largest first in the summary)
and <out>/imports.txt (library, ordinal, address of the thunk the program calls).

.pdata has one 8-byte record per function: its address, then a word whose bits 8..29 are the function's length in
instructions (bits 0..7 the prologue's). The import address table holds, per imported function, a record
0x0100LLOO (library, ordinal) for the function's variable and 0x0000LLOO for its thunk.

MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
"""
import struct, sys
from pathlib import Path

image = Path(sys.argv[1]).read_bytes()
out = Path(sys.argv[2])
out.mkdir(parents=True, exist_ok=True)
BASE = 0x82000000
pe = struct.unpack("<I", image[0x3C:0x40])[0]
count = struct.unpack("<H", image[pe + 6:pe + 8])[0]
table = pe + 24 + struct.unpack("<H", image[pe + 20:pe + 22])[0]
sections = {}
for i in range(count):
    s = image[table + i * 40:table + i * 40 + 40]
    name = s[:8].rstrip(b"\0").decode("latin1")
    vsize, vaddr = struct.unpack("<II", s[8:16])
    sections[name] = (vaddr, vsize)

start, size = sections[".pdata"]
functions = []
for at in range(start, start + size - 7, 8):
    address, info = struct.unpack(">II", image[at:at + 8])
    if not address:
        continue
    functions.append((address, ((info >> 8) & 0x3FFFFF) * 4))
functions.sort()
(out / "functions.txt").write_text("".join("%08x %d\n" % f for f in functions))
total = sum(n for _, n in functions)
text_start, text_size = sections[".text"]
print("%d functions in .pdata, %d bytes of them (the .text section has %d)" % (len(functions), total, text_size))
print("largest:")
for address, n in sorted(functions, key=lambda f: -f[1])[:12]:
    print("  %08x  %6d bytes" % (address, n))

# import thunks: in .text, 16 bytes each: the first word is 0x0000LLOO before the loader patches it
imports = []
text = image[text_start:text_start + text_size]
for at in range(0, len(text) - 15, 4):
    w0, w1, w2, w3 = struct.unpack(">IIII", text[at:at + 16])
    # lis r11 / lwz r11 / mtctr r11 / bctr follows the two record words in an unpatched thunk
    if (w0 >> 24) == 0x01 and w2 == 0x7D6903A6 and w3 == 0x4E800420:
        imports.append((BASE + text_start + at, (w0 >> 16) & 0xFF, w0 & 0xFFFF))
(out / "imports.txt").write_text("".join("%08x library %d ordinal %d\n" % i for i in imports))
by_lib = {}
for _, lib, _ in imports:
    by_lib[lib] = by_lib.get(lib, 0) + 1
print("%d import thunks found in .text: %s" % (len(imports), ", ".join("library %d: %d" % kv for kv in sorted(by_lib.items()))))

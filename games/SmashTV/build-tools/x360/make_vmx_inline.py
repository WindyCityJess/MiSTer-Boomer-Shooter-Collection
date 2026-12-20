#!/usr/bin/env python3
"""make_vmx_inline.py <rt/ppc_vmx.c> <out: ppc_vmx_inline.h>

The vector helpers as inline functions that take pointers to registers, made from rt/ppc_vmx.c line for line so
there is one source (the tested one): every `void vx_...` becomes `static inline`, the register parameters (named
d, a, b, c in that file) become pointers to a PPCVector instead of register numbers, and the two accessors that
went through the state (VR, B) go through the pointer. The translated code includes this header and passes
`&v5` (a function's local copy of register 5): the register numbers and immediates are constants where the
helper is inlined, and a chain of vector instructions stays in the processor's vector registers.

MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
"""
import re, sys

src = open(sys.argv[1], encoding="utf-8").read()
checks = [("#define VR(n) (&s->v[n])", "#define VR(n) (n)"), ("#define B(n) (s->v[n].b)", "#define B(n) ((n)->b)"),
          ("typedef PPCVector V;", "typedef PPCVector V;\ntypedef PPCVector* VREG;")]
for old, new in checks:
    assert src.count(old) == 1, old
    src = src.replace(old, new)
# the NEON load and store helpers name their register n
src, n = re.subn(r"\b(LD[BWHF]|ST[BWHF])\(((?:const )?)PPC\* s, int n\b", r"\1(\2PPC* s, VREG n", src)
assert n == 8, n
assert "s->v[n].b" in src
src = src.replace("s->v[n].b", "n->b")
assert "s->v[" not in src, "a register access this script does not know"
src = re.sub(r"\bint ([dabc])\b", r"VREG \1", src)
src, n = re.subn(r"(?<![A-Za-z_])void vx_", "VXFN void vx_", src)
assert n > 50, n
head = ("// ppc_vmx_inline.h: made by make_vmx_inline.py from rt/ppc_vmx.c; do not edit.\n"
        "#pragma once\n#define VXFN static inline __attribute__((always_inline, unused))\n")
open(sys.argv[2], "w", encoding="utf-8", newline="\n").write(head + src)
print("ppc_vmx_inline.h: %d helper definitions" % n)

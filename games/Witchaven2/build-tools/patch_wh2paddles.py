"""Witchaven II: L4 = quick save (F10), R4 = quick load (F9), the back buttons of an 8BitDo pad in D-input mode, as in
the other ports (WindyCityJess, written with AI assistance, 2026-12-09). processinput() (src/whinp.c) does DOS's
quick save on F10 and quick load on F9 for as long as the key is down; a press of L4 / R4 holds the key down for one
pass only. The keyboard's own F9 / F10 are left alone. Idempotent. usage: patch_wh2paddles.py <jfwhaven2 tree>"""
import os, sys

p = os.path.join(sys.argv[1], 'src', 'whinp.c')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
MARK = 'MH_ReadPaddles(&l4, &r4)'
if MARK in s:
    print('whinp.c already'); sys.exit(0)
anchor = 'processinput(struct player * plr)\n{\n'
assert s.count(anchor) == 1, ('anchor', s.count(anchor))
i = s.index(anchor)
start = s.rindex('\n', 0, i - 1) + 1   # the return type's line
helper = ('#ifdef MISTER_HYBRID\n'
          'int MH_ReadPaddles(int *left, int *right);\n'
          '// L4 alone is the quick save (F10), R4 the quick load (F9): one pass of the key each press (MH_ReadPaddles;\n'
          '// WindyCityJess, 2026-12-09)\n'
          'static void misterPaddles(void)\n{\n'
          '     static int l4Was, r4Was, held;\n'
          '     int l4 = 0, r4 = 0;\n\n'
          '     if (held) { keystatus[held] = 0; held = 0; }\n'
          '     ' + MARK + ';\n'
          '     if (l4 && !l4Was) keystatus[held = 0x44] = 1;\n'
          '     else if (r4 && !r4Was) keystatus[held = 0x43] = 1;\n'
          '     l4Was = l4; r4Was = r4;\n}\n'
          '#endif\n\n')
s = s[:start] + helper + s[start:]
# the call, first in the function (declarations may follow a statement in C99)
s = s.replace(anchor, anchor + '#ifdef MISTER_HYBRID\n     misterPaddles();\n#endif\n', 1)
open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
print('whinp.c patched')

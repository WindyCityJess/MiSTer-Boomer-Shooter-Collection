"""Skilander on the MiSTer (2026-11-19): the pad as the keys the scripts read.
The game reads keystatus[] only (getkeystatus in the Lua scripts): arrows to steer and
pick in the menus, Enter to confirm, Esc back, Space (or V) jump, Left Shift sharper turns,
Backspace restart the run. The engine's MiSTer branch already presses the arrow keys, Enter
and Esc for the d-pad, Menu OK/Start and Menu Back (patch_padkeys.py); this replaces that
table with Skilander's: d-pad arrows, A Space, B Enter, Start Esc, R and L Left Shift,
Select Backspace. A key is down while any button mapped to it is. The core's Menu OK and
Menu Back bits are not used: on a pad without a MiSTer mapping Menu Back is the A button,
so A was jump and Esc at once (Jess, 2026-11-19: "two actions mapped to a single button").
usage: patch_skipad.py <jfbuild>  (idempotent)"""
import os, sys

p = os.path.join(sys.argv[1], 'src/sdlayer2.c')
s = open(p, encoding='utf-8', errors='replace').read()
new = '''\t// Skilander (patch_skipad.py): the pad as the keys the scripts read. Build scan
\t// codes; a key is down while any button mapped to it is.
\t{
\t\tstatic const struct { int bit, key; } padkeys[] = {
\t\t\t{ MISTERJOY_DPADUP, 0xc8 }, { MISTERJOY_DPADDOWN, 0xd0 },
\t\t\t{ MISTERJOY_DPADLEFT, 0xcb }, { MISTERJOY_DPADRIGHT, 0xcd },
\t\t\t{ MISTERJOY_ACTION1 + 2, 0x39 },   // A: Space, jump
\t\t\t{ MISTERJOY_ACTION1 + 1, 0x1c },   // B: Enter
\t\t\t{ MISTERJOY_ACTION1 + 7, 0x01 },   // Start: Esc, back to the menu. Not the core's Menu Back bit:
\t\t\t                                   // on a pad without a MiSTer mapping that is the A button too
\t\t\t{ MISTERJOY_ACTION1 + 0, 0x2a }, { MISTERJOY_ACTION1 + 3, 0x2a },  // R, L: Left Shift, sharper turns
\t\t\t{ MISTERJOY_ACTION1 + 6, 0x0e },   // Select: Backspace, restart the run
\t\t};
\t\tstatic int lastb = 0;
\t\tint k;

\t\tif (b != lastb) {
\t\t\tfor (k = 0; k < (int)(sizeof padkeys / sizeof padkeys[0]); k++) {
\t\t\t\tint j, down = 0;
\t\t\t\tfor (j = 0; j < (int)(sizeof padkeys / sizeof padkeys[0]); j++)
\t\t\t\t\tif (padkeys[j].key == padkeys[k].key && (b & (1 << padkeys[j].bit)))
\t\t\t\t\t\tdown = 1;
\t\t\t\tkeystatus[padkeys[k].key] = down;
\t\t\t}
\t\t}
\t\tlastb = b;
\t}
'''
if new in s:
    print('already patched'); sys.exit(0)
m = '\t// Skilander (patch_skipad.py)'
start = s.index(m) if m in s else s.index('\t// The pad as keys for the game\'s own menus')
end = s.index('\t\tlastb = b;\n\t}\n', start) + len('\t\tlastb = b;\n\t}\n')
s = s[:start] + new + s[end:]
open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('patched sdlayer2.c (Skilander pad keys)')

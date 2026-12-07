"""Fate on the MiSTer (2026-12-02): the pad as the demo's keys. The engine's MiSTer branch
presses keys for the pad (patch_padkeys.py of the jfbuild ports; the Skilander tree this copy
came from has Skilander's table); this puts Fate's table in its place: d-pad the arrows (move
and turn; the left stick strafes, the right one turns), R fire (Left Ctrl), B open/use (Space),
A jump (the demo's A key), L duck (Z), Y the next weapon the player has (scan code 0x5b, which
fplayer.c turns round the weapons: the demo has only the number keys), X smash or punch (Left
Alt), Select the inventory panel and the map (scan code 0x5c, no key of the demo's: finv.c opens
the panel on a tap, the demo's Enter, and holds Tab, the map, while Select is held 0.4 s; since
2026-12-07), Start the menu (Esc: the demo's main menu, fmenu.c; a pause until 2026-12-07).
Jess, 2026-12-02 evening: fire was on X and R strafed, so "I could not draw and fire"; Start
left the game. The sticks reach the game through joyaxis[] (fplayer.c). A key is down while
any button mapped to it is. usage: patch_fatepad.py <jfbuild>  (idempotent)"""
import os, sys

p = os.path.join(sys.argv[1], 'src/sdlayer2.c')
s = open(p, encoding='utf-8', errors='replace').read()
new = '''\t// Fate (patch_fatepad.py): the pad as the demo's keys. Build scan codes; a key is down
\t// while any button mapped to it is. The buttons as the jfSW core's J1 list has them:
\t// R B A L Y X Select Start = actions 0..7.
\t{
\t\tstatic const struct { int bit, key; } padkeys[] = {
\t\t\t{ MISTERJOY_DPADUP, 0xc8 }, { MISTERJOY_DPADDOWN, 0xd0 },
\t\t\t{ MISTERJOY_DPADLEFT, 0xcb }, { MISTERJOY_DPADRIGHT, 0xcd },
\t\t\t{ MISTERJOY_ACTION1 + 0, 0x1d },   // R: Left Ctrl, fire
\t\t\t{ MISTERJOY_ACTION1 + 1, 0x39 },   // B: Space, open and use
\t\t\t{ MISTERJOY_ACTION1 + 2, 0x1e },   // A: jump
\t\t\t{ MISTERJOY_ACTION1 + 3, 0x2c },   // L: Z, duck
\t\t\t{ MISTERJOY_ACTION1 + 4, 0x5b },   // Y: the next weapon (fplayer.c, no key of the demo's)
\t\t\t{ MISTERJOY_ACTION1 + 5, 0x38 },   // X: Left Alt, smash or punch
\t\t\t{ MISTERJOY_ACTION1 + 6, 0x5c },   // Select: the inventory panel (a tap) and the map (held; finv.c)
\t\t\t{ MISTERJOY_ACTION1 + 7, 0x01 },   // Start: Esc, the menu (fmenu.c)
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
for m in ('\t// Fate (patch_fatepad.py)', '\t// Skilander (patch_skipad.py)', '\t// The pad as keys for the game\'s own menus'):
    if m in s:
        start = s.index(m); break
else:
    raise SystemExit('pad key table not found in sdlayer2.c')
end = s.index('\t\tlastb = b;\n\t}\n', start) + len('\t\tlastb = b;\n\t}\n')
s = s[:start] + new + s[end:]
open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('patched sdlayer2.c (Fate pad keys)')

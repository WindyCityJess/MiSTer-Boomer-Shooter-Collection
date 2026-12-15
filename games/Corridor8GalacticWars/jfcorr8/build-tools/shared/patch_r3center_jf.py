"""The jfbuild ports on the MiSTer (TekWar, Witchaven, Witchaven II, Fate, Rock'n Shaolin, Skilander; WindyCityJess,
written with AI assistance, 2026-12-14): R3 centers the view, the collection's house layout (QOL.txt view centering).
Aiming down the barrel (patch_padads.py, a toggle on R3 since 2026-12-04) moves to L3 + R3 clicked together (Jess,
2026-12-14), as in EDuke32 and NBlood (shared/EDuke32/build-tools/patch_r3center.py).

The layer (jfbuild/src/sdlayer2.c): R3 let go alone, not with Start (the quick load), sets misterr3tap; the game takes
it and clears it. L3 + R3 together toggle misterads, and the L3 bit does not reach the game while both are held.
The games: TekWar pulses its AutoCenter bit, Witchaven II presses its Look Center key, Witchaven, Fate and Rock'n
Shaolin set the player's horiz to 100 (level). Skilander has no up / down view: the tap is dropped there.

Idempotent. usage: patch_r3center_jf.py <tier2 game tree, e.g. ~/ionfury/tier2/jftekwar>"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs, must=True):
    p = os.path.join(root, rel)
    if not os.path.exists(p):
        if must:
            raise SystemExit('missing ' + p)
        return False
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
    nl = '\r\n' if '\r\n' in s else '\n'
    for old, new in pairs:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        if new in s:
            continue
        assert s.count(old) == 1, (rel, old[:70], s.count(old))
        s = s.replace(old, new); n += 1
    if n:
        open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched' if n else 'already')
    return True

edit('jfbuild/src/sdlayer2.c', [
    ('int misterads = 0;',
     'int misterr3tap = 0;   // R3 let go alone: the game centers its view and clears it (patch_r3center_jf.py, 2026-12-14)\n'
     'int misterads = 0;'),
    ('''	// R3 alone (not with Start, the quick load) aims down the barrel: a toggle (WindyCityJess, 2026-12-04)
	{
		static int adsR3Was = 0;
		int adsR3 = (misterjoybuttons >> 31) & 1, adsStart = (misterjoybuttons >> 7) & 1;
		if (adsR3 && !adsR3Was && !adsStart) misterads ^= 1;
		adsR3Was = adsR3;
	}
''', '''	// L3 + R3 clicked together aim down the barrel (a toggle; L3 does not reach the game while both are held);
	// R3 let go alone, not with Start (the quick load), centers the view: misterr3tap, taken by the game
	// (WindyCityJess, 2026-12-04; R3 = center view, Jess 2026-12-14, patch_r3center_jf.py)
	{
		static int adsR3Was = 0, both = 0;
		int adsR3 = (misterjoybuttons >> 31) & 1, adsL3 = (misterjoybuttons >> 30) & 1, adsStart = (misterjoybuttons >> 7) & 1;
		if (adsL3 && adsR3 && !both && !adsStart) { both = 1; misterads ^= 1; }
		if (!adsR3 && adsR3Was && !both && !adsStart) misterr3tap = 1;
		if (!adsL3 && !adsR3) both = 0;
		if (both) b &= ~(1 << (MISTERJOY_ACTION1 + 8));
		adsR3Was = adsR3;
	}
'''),
])
TAKE = '{ extern int misterr3tap; if (misterr3tap) { misterr3tap = 0; '
# TekWar: the AutoCenter bit for one frame
edit('src/tekgame.c', [
    ('     locbits |= (keystatus[keys[19]]<<6);                   //AutoCenter     TekWar\n',
     '     locbits |= (keystatus[keys[19]]<<6);                   //AutoCenter     TekWar\n'
     '     ' + TAKE + 'locbits |= 1<<6; } }   // MiSTer: R3 centers the view (patch_r3center_jf.py)\n'),
], must=False)
# Witchaven II: its Look Center key
edit('src/whinp.c', [
    ('     if (keystatus[keys[KEYCNTR]] > 0) {     // home key             Les\n',
     '     ' + TAKE + 'keystatus[keys[KEYCNTR]] = 1; } }   // MiSTer: R3 centers the view (patch_r3center_jf.py)\n'
     '     if (keystatus[keys[KEYCNTR]] > 0) {     // home key             Les\n'),
], must=False) if os.path.basename(root.rstrip('/')) == 'jfwhaven2' else None
# Witchaven: the player's horiz back to level (it has no look-center key on the pad)
if os.path.basename(root.rstrip('/')) == 'jfwhaven':
    edit('src/whinp.c', [
        ('\tif(keystatus[keys[KEYLKDN]] > 0) {\n\t\thorizvel = -(TICSPERFRAME<<2);\n',
         '\t' + TAKE + 'player[pyrn].horiz = 100; horizvel = 0; } }   // MiSTer: R3 centers the view (patch_r3center_jf.py)\n'
         '\tif(keystatus[keys[KEYLKDN]] > 0) {\n\t\thorizvel = -(TICSPERFRAME<<2);\n'),
    ])
# Fate: as its Look Center key does
edit('src/fplayer.c', [
    ('    if (keystatus[gKeys[K_LOOKCENTER]] == 1) { keyclear(K_LOOKCENTER); gPlayer[gLocalPlayer].horiz = 100; }\n',
     '    if (keystatus[gKeys[K_LOOKCENTER]] == 1) { keyclear(K_LOOKCENTER); gPlayer[gLocalPlayer].horiz = 100; }\n'
     '    ' + TAKE + 'gPlayer[gLocalPlayer].horiz = 100; } }   // MiSTer: R3 centers the view (patch_r3center_jf.py)\n'),
], must=False)
# Rock'n Shaolin: the player's horiz back to level
edit('src/lsp_player.c', [
    ('    if ((pl->in.bits & 8) && pl->horiz > 0) pl->horiz -= 8;      // look down\n',
     '    ' + TAKE + 'pl->horiz = 100; } }   // MiSTer: R3 centers the view (patch_r3center_jf.py)\n'
     '    if ((pl->in.bits & 8) && pl->horiz > 0) pl->horiz -= 8;      // look down\n'),
], must=False)

"""The jfbuild ports on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-14): L3 toggles running, the
collection's house layout (QOL.txt "auto-run"). Run after patch_r3center_jf.py, whose stick block it extends.

The layer (jfbuild/src/sdlayer2.c): L3 let go alone, not with R3 (aim down the barrel) and not with Start (the quick
save), sets misterl3tap; the game takes it and clears it.
  Witchaven:      a run lock of its own (misterrunlock), read where the game fills loc.keys.run
  Witchaven II:   its Caps Lock run lock (runlock ^= 1)
  Fate:           its Run Lock key (K_RUNLOCK, gToggledWord)
  Rock'n Shaolin: its auto run (cfg_autorun, as Caps Lock does)
TekWar keeps L3 = Conceal Weapon (its pad layout of 2026-11-24); Skilander has no running.

Idempotent. usage: patch_l3run_jf.py <tier2 game tree>"""
import os, sys
root = sys.argv[1]
game = os.path.basename(root.rstrip('/'))

def edit(rel, pairs, must=True):
    p = os.path.join(root, rel)
    if not os.path.exists(p):
        if must:
            raise SystemExit('missing ' + p)
        return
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

edit('jfbuild/src/sdlayer2.c', [
    ('int misterr3tap = 0;',
     'int misterl3tap = 0;   // L3 let go alone: the game toggles its running and clears it (patch_l3run_jf.py, 2026-12-14)\n'
     'int misterr3tap = 0;'),
    ('''		static int adsR3Was = 0, both = 0;
''', '''		static int adsR3Was = 0, adsL3Was = 0, both = 0;
'''),
    ('''		if (!adsR3 && adsR3Was && !both && !adsStart) misterr3tap = 1;
''', '''		if (!adsR3 && adsR3Was && !both && !adsStart) misterr3tap = 1;
		if (!adsL3 && adsL3Was && !both && !adsStart) misterl3tap = 1;   // L3 alone: run on / off (patch_l3run_jf.py)
'''),
    ('''		if (both) b &= ~(1 << (MISTERJOY_ACTION1 + 8));
		adsR3Was = adsR3;
''', '''		if (both) b &= ~(1 << (MISTERJOY_ACTION1 + 8));
		adsR3Was = adsR3; adsL3Was = adsL3;
'''),
])
TAKE = '{ extern int misterl3tap; if (misterl3tap) { misterl3tap = 0; '
NOTE = '   // MiSTer: L3 toggles running (patch_l3run_jf.py)\n'
if game == 'jfwhaven':
    edit('src/whinp.c', [
        ('\tloc.keys.run = !!keystatus[keys[KEYRUN]];\n',
         '\t{ static int misterrunlock; ' + TAKE + 'misterrunlock ^= 1; } }\n'
         '\t  loc.keys.run = !!keystatus[keys[KEYRUN]] || misterrunlock; }' + NOTE),
    ])
elif game == 'jfwhaven2':
    edit('src/whinp.c', [
        ('     if (keystatus[0x3A] != 0) {   // capslock\n',
         '     ' + TAKE + 'runlock ^= 1; } }' + NOTE +
         '     if (keystatus[0x3A] != 0) {   // capslock\n'),
    ])
elif game == 'jffate':
    edit('src/fplayer.c', [
        ('    if (keystatus[gKeys[K_RUNLOCK]] == 1) { keyclear(K_RUNLOCK); gToggledWord = ~gToggledWord; }\n',
         '    if (keystatus[gKeys[K_RUNLOCK]] == 1) { keyclear(K_RUNLOCK); gToggledWord = ~gToggledWord; }\n'
         '    ' + TAKE + 'gToggledWord = ~gToggledWord; } }' + NOTE),
    ])
elif game == 'jfshaolin':
    edit('src/lsp_input.c', [
        ('    if (lsp_keypressed(SC_CAPSLOCK)) cfg_autorun = !cfg_autorun;\n',
         '    if (lsp_keypressed(SC_CAPSLOCK)) cfg_autorun = !cfg_autorun;\n'
         '    ' + TAKE + 'cfg_autorun = !cfg_autorun; } }' + NOTE),
    ])

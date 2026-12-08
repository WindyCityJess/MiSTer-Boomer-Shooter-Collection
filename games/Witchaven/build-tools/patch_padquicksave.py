"""jfbuild ports on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-03; Jess: "Add Key Combination of
Start+L3 to Quick Save (flash banner at top of screen) and Start+R3 to Quick Load"): the engine layer sets
misterquicksave to 1 when L3 (hybrid SDL button 30) is clicked while Start (action 7) is held, to 2 for R3
(button 31); the game takes it (its own quick save / quick load) and clears it. Start itself reaches the game
(joyb and the Esc key the pad tables press) on its release, and not at all after a combo, so the menu does not
open first. usage: patch_padquicksave.py <tree with jfbuild/>  (idempotent)"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
    nl = '\r\n' if '\r\n' in s else '\n'
    for old, new in pairs:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        if new in s:
            continue
        # the block is in once its own Start + L3 line is: later patches (aim down the barrel, the triggers)
        # rewrite other lines of it, and a check for the whole block put another copy in at every build (2026-12-08)
        if '{ misterquicksave = 1; combo = 1; }' in s and 'misterquicksave = 1' in new and 'int misterquicksave' not in new:
            continue
        assert s.count(old) == 1, (rel, old[:60], s.count(old))
        s = s.replace(old, new); n += 1
    if n:
        open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched' if n else 'already')

edit('jfbuild/include/sdlayer.h', [
    ('void setjoystickdpad(int enable);\n',
     'void setjoystickdpad(int enable);\n'
     '// Start + L3 clicked: 1 (the quick save), Start + R3: 2 (the quick load); the game takes it and clears it\n'
     'extern int misterquicksave;\n'),
])
edit('jfbuild/src/sdlayer2.c', [
    ('static int misterjoybuttons = 0, misterjoyhat = 0, misterjoystickdpad = 1;\n',
     'static int misterjoybuttons = 0, misterjoyhat = 0, misterjoystickdpad = 1;\n'
     'int misterquicksave = 0;   // Start + L3 = 1, Start + R3 = 2 (patch_padquicksave.py)\n'),
    ('\tjoyb = b;\n',
     '\t// Start + L3 is the quick save, Start + R3 the quick load (misterquicksave, taken by the game); Start alone\n'
     '\t// reaches the game on its release, so its menu does not open first (WindyCityJess, 2026-12-03)\n'
     '\t{\n'
     '\t\tstatic int startWas = 0, combo = 0, pulse = 0, l3Was = 0, r3Was = 0;\n'
     '\t\tint start = (b >> (MISTERJOY_ACTION1 + 7)) & 1;\n'
     '\t\tint l3 = (misterjoybuttons >> 30) & 1, r3 = (misterjoybuttons >> 31) & 1;\n'
     '\t\tif (start) {\n'
     '\t\t\tif (l3 && !l3Was) { misterquicksave = 1; combo = 1; }\n'
     '\t\t\tif (r3 && !r3Was) { misterquicksave = 2; combo = 1; }\n'
     '\t\t\tb &= ~(1 << (MISTERJOY_ACTION1 + 7));\n'
     '\t\t} else {\n'
     '\t\t\tif (startWas && !combo) pulse = 2;\n'
     '\t\t\tcombo = 0;\n'
     '\t\t}\n'
     '\t\tif (pulse) { b |= 1 << (MISTERJOY_ACTION1 + 7); pulse--; }\n'
     '\t\tstartWas = start; l3Was = l3; r3Was = r3;\n'
     '\t}\n'
     '\tjoyb = b;\n'),
])

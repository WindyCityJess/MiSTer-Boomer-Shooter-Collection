"""Corridor 7 (EC7Wolf) on the MiSTer: Options > Display gets "View Bob" On/Off (QOL.txt "Motion-comfort toggles", one
of Jess's priority items, 2026-12-16; the same as ECWolf's games/Wolf3D/build-tools/patch_ecdisplay.py). It is
ECWolf's own MoveBob setting (the walking bob, FRACUNIT = on, 0 = off), kept in the config as before, which had no
menu line; it goes under Full-screen Mini HUD. ec7wolf already has its Field of View line. WindyCityJess, written
with AI assistance, 2026-12-16 (claude-ac's OK: ec7wolf is not theirs). Idempotent. usage: patch_ec7viewbob.py <tree>"""
import os, sys
TAG = 'patch_ec7viewbob.py'
p = os.path.join(sys.argv[1], 'src', 'wl_menu.cpp')
s = open(p, encoding='utf-8', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
if TAG in s:
    print('wl_menu.cpp already'); sys.exit(0)

old = 'MENU_LISTENER(ToggleC7MiniHUD)\n'
new = ('// Options > Display: View Bob, ECWolf\'s MoveBob setting (' + TAG + ')\n'
       'static bool ec7MisterBob = true;\n'
       'MENU_LISTENER(SetEc7MisterBob)\n{\n\tmovebob = ec7MisterBob ? FRACUNIT : 0;\n\treturn true;\n}\n\n' + old)
assert s.count(old.replace('\n', nl)) == 1
s = s.replace(old.replace('\n', nl), new.replace('\n', nl))

old = '\t\tdisplayMenu.addItem(new BooleanMenuItem("Full-screen Mini HUD", c7_minihud, ToggleC7MiniHUD));\n'
new = (old +
       '\t\tec7MisterBob = movebob != 0;   // ' + TAG + '\n'
       '\t\tdisplayMenu.addItem(new BooleanMenuItem("View Bob", ec7MisterBob, SetEc7MisterBob));\n')
assert s.count(old.replace('\n', nl)) == 1
s = s.replace(old.replace('\n', nl), new.replace('\n', nl))
open(p, 'w', encoding='utf-8', newline='').write(s)
print('wl_menu.cpp patched')

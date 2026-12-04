"""Corridor 8: Galactic Wars on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-04; Jess's goal: every
game function on the pad): the game picks weapons with the number keys only, so L2 (the engine's MISTERJOY_TRIGGERL
bit 10 of joyb, Witchaven/build-tools/patch_padtriggerl.py) cycles to the next weapon through WEP_changeWeapon(), in
c8_padkeys (c8port.c). Runs after patch_c8joy.py; idempotent. usage: patch_c8triggerl.py <tree>"""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'src', 'c8port.c')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
old = '''    lastb = b;
    {
        static int tracenext;
'''.replace('\n', nl)
new = '''    // L2 (joyb bit 10, the engine's MISTERJOY_TRIGGERL): the next weapon (patch_c8triggerl.py, 2026-12-04)
    if ((changed & (1 << 10)) && (b & (1 << 10))) {
        int ps = PLR_getPlayerSprite(myconnectindex);
        if (ps >= 0) WEP_changeWeapon((currentWeapon[ps] + 1) % MAXWEAPONS);
    }
    lastb = b;
    {
        static int tracenext;
'''.replace('\n', nl)
if 'patch_c8triggerl.py' in s:
    print('c8port.c already')
else:
    assert s.count(old) == 1, ('c8port.c', s.count(old))
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s.replace(old, new))
    print('c8port.c patched')

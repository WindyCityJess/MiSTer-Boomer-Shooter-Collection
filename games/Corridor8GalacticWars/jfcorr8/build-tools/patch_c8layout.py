"""patch_c8layout.py <jfcorr8 tree>: QOL.txt C1 / C9 for Corridor 8: the pad's buttons as the OSD names them and as
the house layout has them (tools/MiSTer_Tools/tools/mappings/Gamepad_Mapping.py, recommendation 2):
  L   crouch          (was run: running is the L3 switch since patch_c8runtoggle.py)
  Y   next weapon     (was crouch)
  L2  previous weapon (was next weapon)
R fire, B use, A jump, X strafe, Select map, R3 aim / center stay. The log says "c8: weapon N (Y / L2)" at a change.
In c8_padkeys (c8port.c), after patch_c8triggerl.py and patch_c8runtoggle.py; idempotent.
WindyCityJess, 2026-12-17, developed with the assistance of AI."""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'src', 'c8port.c')
s = open(p, encoding='utf-8', newline='').read()
if 'weapon %d (Y / L2)' in s:
    print('c8port.c already'); sys.exit(0)


def rep(old, new):
    global s
    assert s.count(old) == 1, (old[:60], s.count(old))
    s = s.replace(old, new)


rep('''        { 2, KEYFIRE }, { 3, KEYUSE }, { 4, KEYJUMP }, { 5, KEYRUN },
        { 6, KEYCROUCH }, { 7, KEYSTRAFE }, { 8, KEYMAP },
''', '''        { 2, KEYFIRE }, { 3, KEYUSE }, { 4, KEYJUMP }, { 5, KEYCROUCH },   // (L crouch, Y next weapon: patch_c8layout.py)
        { 7, KEYSTRAFE }, { 8, KEYMAP },
''')
rep('''    if ((changed & (1 << 10)) && (b & (1 << 10))) {
        int ps = PLR_getPlayerSprite(myconnectindex);
        if (ps >= 0) WEP_changeWeapon((currentWeapon[ps] + 1) % MAXWEAPONS);
    }
''', '''    // (patch_c8layout.py, 2026-12-17: L2 is the previous weapon, Y, joyb bit 6, the next)
    if (((changed & (1 << 10)) && (b & (1 << 10))) || ((changed & (1 << 6)) && (b & (1 << 6)))) {
        int ps = PLR_getPlayerSprite(myconnectindex);
        int step = ((changed & (1 << 6)) && (b & (1 << 6))) ? 1 : MAXWEAPONS - 1;
        if (ps >= 0) {
            WEP_changeWeapon((currentWeapon[ps] + step) % MAXWEAPONS);
            buildprintf("c8: weapon %d (Y / L2)\\n", (currentWeapon[ps] + step) % MAXWEAPONS);
        }
    }
''')
rep('''            if (!run_on) keystatus[(unsigned char)keys[KEYRUN]] = (b >> 5) & 1;
''', '''            if (!run_on) keystatus[(unsigned char)keys[KEYRUN]] = 0;
''')
rep('''        if (run_on) keystatus[(unsigned char)keys[KEYRUN]] = !((b >> 5) & 1);
''', '''        if (run_on) keystatus[(unsigned char)keys[KEYRUN]] = 1;   // (L is crouch now: patch_c8layout.py)
''')
open(p, 'w', encoding='utf-8', newline='').write(s)
print('c8port.c ok')

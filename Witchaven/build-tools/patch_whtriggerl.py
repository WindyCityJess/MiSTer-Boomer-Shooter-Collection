"""Witchaven and Witchaven II on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-04; Jess's goal: every
game function on the pad): the games pick weapons with the number keys only, so L2 (the engine's MISTERJOY_TRIGGERL
bit, patch_padtriggerl.py) cycles to the next weapon the player carries, by pressing its number key for the game:
Witchaven's weapon loop reads keys[KEYWEAP1..10], Witchaven II's weaponchange() reads the scan codes 0x02..0x0b.
Idempotent. usage: patch_whtriggerl.py <tree> <wh|wh2>"""
import os, sys
root, game = sys.argv[1], sys.argv[2]
p = os.path.join(root, 'src', 'whinp.c')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
if game == 'wh':
    old = '\t{ extern int misterjoydpadstrafekey; misterjoydpadstrafekey = keys[KEYSTRAFE]; }   // MiSTer: d-pad left/right strafe (patch_dpadstrafe_game.py)\n'
    press = 'keystatus[keys[KEYWEAP1 + w]] = 1;'
    ind = '\t'
else:
    old = '     { extern int misterjoydpadstrafekey; misterjoydpadstrafekey = (unsigned char)keys[KEYSTRAFE]; }   // MiSTer: d-pad left/right strafe (patch_dpadstrafe_game.py)\n'
    press = 'keystatus[0x02 + w] = 1;'
    ind = '     '
new = old + ind + '{   // MiSTer: L2 (joyb bit MISTERJOY_TRIGGERL) = the next weapon the player carries, as its number key (patch_whtriggerl.py, 2026-12-04)\n' + \
    ind + '    extern int selectedgun; static int l2was; int l2 = (joyb >> 10) & 1;   /* bit 10 = the engine bit MISTERJOY_TRIGGERL */\n' + \
    ind + '    if (l2 && !l2was) { struct player *lp = &player[pyrn]; int n; for (n = 1; n < MAXWEAPONS; n++) { int w = (selectedgun + n) % MAXWEAPONS; if (lp->weapon[w] > 0) { ' + press + ' break; } } }\n' + \
    ind + '    l2was = l2;\n' + ind + '}\n'
old, new = old.replace('\n', nl), new.replace('\n', nl)
if 'patch_whtriggerl.py' in s:
    print('whinp.c already')
else:
    assert s.count(old) == 1, ('whinp.c', s.count(old))
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s.replace(old, new))
    print('whinp.c patched')

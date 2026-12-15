"""Witchaven II on the MiSTer: the right stick's Y looks up and down (QOL.txt twin-stick layout and view centering;
WindyCityJess, written with AI assistance, 2026-12-14). The pad code (src/whinp.c processinput) used the right
stick's X to turn but not its Y, so the view could only be raised with the look keys and R3's center view had
nothing to undo. Axis 3, past the same dead zone, moves plr->horiz within the look keys' range (100 +- YDIM/2),
up to two look-key steps a tic at full tilt. Idempotent. usage: patch_wh2look.py <jfwhaven2 tree>"""
import os, sys
p = os.path.join(sys.argv[1], 'src', 'whinp.c')
s = open(p, encoding='latin1', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
old = '          a += 112 * (jangvel - ksgn(jangvel) * deadzone) / (32767 - deadzone);\n'
new = old + '''          if (joynumaxes >= 4) {   // MiSTer: the right stick's Y looks up and down (patch_wh2look.py, 2026-12-14)
               int jh = -joyaxis[3];
               if (klabs(jh) >= deadzone) {
                    plr->horiz += (synctics << 2) * (jh - ksgn(jh) * deadzone) / (32767 - deadzone);
                    if (plr->horiz > 100 + (YDIM >> 1)) plr->horiz = 100 + (YDIM >> 1);
                    if (plr->horiz < 100 - (YDIM >> 1)) plr->horiz = 100 - (YDIM >> 1);
                    autohoriz = 0;
               }
          }
'''
old, new = old.replace('\n', nl), new.replace('\n', nl)
if 'patch_wh2look.py' in s:
    print('src/whinp.c already')
else:
    assert s.count(old) == 1, s.count(old)
    open(p, 'w', encoding='latin1', newline='').write(s.replace(old, new))
    print('src/whinp.c patched')

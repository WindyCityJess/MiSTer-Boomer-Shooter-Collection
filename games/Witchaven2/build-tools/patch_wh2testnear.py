"""Witchaven II on the MiSTer, a test switch: WH2_TEST_NEAR=1 in the set's eduke32_env.sh puts the player 400 units west
of the level's first monster (status FACE), facing it, when a level is set up, so a scripted run on the SS1 can fight
without walking there (the kill count check, patch_wh2killlog.py). Nothing changes without the switch. WindyCityJess,
written with AI assistance, 2026-12-17. Idempotent. usage: patch_wh2testnear.py <jfwhaven2 tree>"""
import os, sys
TAG = 'patch_wh2testnear.py'
p = os.path.join(sys.argv[1], 'src', 'whaven.c')
s = open(p, encoding='latin1', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
if TAG in s:
    print('whaven.c already'); sys.exit(0)
old = '     for(i=0;i<(MAXSPRITES>>3);i++) show2dsprite[i] = 0x00;\n\n}\n'.replace('\n', nl)
new = ('     for(i=0;i<(MAXSPRITES>>3);i++) show2dsprite[i] = 0x00;\n'
       '\n'
       '     if (getenv("WH2_TEST_NEAR") && atoi(getenv("WH2_TEST_NEAR"))) {   /* test switch (' + TAG + ') */\n'
       '          short m = headspritestat[FACE], sec = plr->sector;\n'
       '          if (m >= 0) {\n'
       '               int tx = sprite[m].x - 400, ty = sprite[m].y;\n'
       '               updatesector(tx, ty, &sec);\n'
       '               if (sec >= 0) {\n'
       '                    plr->x = tx; plr->y = ty; plr->sector = sec;\n'
       '                    plr->z = sector[sec].floorz - (PLAYERHEIGHT << 8);\n'
       '                    plr->ang = 0;\n'
       '                    buildprintf("wh2: test: player put beside monster %d (pic %d)\\n", m, sprite[m].picnum);\n'
       '               }\n'
       '          }\n'
       '     }\n'
       '}\n').replace('\n', nl)
assert s.count(old) == 1, s.count(old)
open(p, 'w', encoding='latin1', newline='').write(s.replace(old, new))
print('whaven.c patched')

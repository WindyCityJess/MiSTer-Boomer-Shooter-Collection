"""Witchaven on the MiSTer, for checking the map's kill line (patch_whstats.py) on the SS1 without a player, as Witchaven
II does (patch_wh2killlog.py, patch_wh2testnear.py):
  - each kill in the log too, "wh: kill 3 of 20", checked once a frame next to the OSD cheats;
  - a test switch, WH_TEST_NEAR=1 in the set's eduke32_env.sh: when a level is set up, the player is put 400 units west
    of the level's first enemy (status FACE, else STAND), facing it, so a scripted run can fight without walking there.
Nothing changes without the switch. WindyCityJess, written with AI assistance, 2026-12-17. Idempotent; runs after
patch_whstats.py. usage: patch_whtest.py <jfwhaven tree>"""
import os, sys

TAG = 'patch_whtest.py'
p = os.path.join(sys.argv[1], 'src', 'whaven.c')
s = open(p, encoding='latin1', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
if TAG in s:
    print('whaven.c already'); sys.exit(0)

# 1. each kill in the log
old = '        mistercheats(gameactivated == 1 && escapetomenu == 0);\n'.replace('\n', nl)
new = (old +
       '        {   /* each kill in the log (' + TAG + ') */\n'
       '            extern int mister_kills, mister_killtotal;\n'
       '            static int lastkills = -1;\n'
       '            if (mister_kills != lastkills) {\n'
       '                if (lastkills >= 0 && mister_kills > lastkills) buildprintf("wh: kill %d of %d\\n", mister_kills, mister_killtotal);\n'
       '                lastkills = mister_kills;\n'
       '            }\n'
       '        }\n').replace('\n', nl)
assert s.count(old) == 1, ('mistercheats', s.count(old))
s = s.replace(old, new)

# 2. the test switch, after the level's enemies are counted
old = ('            if (sprite[si].statnum == FACE || sprite[si].statnum == STAND || sprite[si].statnum == WITCHSIT)\n'
       '                mister_killtotal++;\n'
       '    }\n').replace('\n', nl)
new = (old +
       '    if (getenv("WH_TEST_NEAR") && atoi(getenv("WH_TEST_NEAR"))) {   /* test switch (' + TAG + ') */\n'
       '        short m = headspritestat[FACE] >= 0 ? headspritestat[FACE] : headspritestat[STAND], sec = plr->sector;\n'
       '        if (m >= 0) {\n'
       '            int tx = sprite[m].x - 400, ty = sprite[m].y;\n'
       '            updatesector(tx, ty, &sec);\n'
       '            if (sec >= 0) {\n'
       '                plr->x = tx; plr->y = ty; plr->sector = sec;\n'
       '                plr->z = sector[sec].floorz - (PLAYERHEIGHT << 8);\n'
       '                plr->ang = 0;\n'
       '                setsprite(plr->spritenum, plr->x, plr->y, plr->z + (PLAYERHEIGHT << 8));\n'
       '                buildprintf("wh: test: player put beside enemy %d (pic %d)\\n", m, sprite[m].picnum);\n'
       '            }\n'
       '        }\n'
       '    }\n').replace('\n', nl)
assert s.count(old) == 1, ('killtotal', s.count(old))
s = s.replace(old, new)
open(p, 'w', encoding='latin1', newline='').write(s)
print('whaven.c patched')

"""Witchaven II on the MiSTer: each kill in the log too, "wh2: kill 3 of 20" (the numbers the automap's kills line shows,
patch_wh2stats.py), so a scripted run on the SS1 can show the count going up without the map on screen. Checked once a
frame next to the OSD cheats. WindyCityJess, written with AI assistance, 2026-12-17. Idempotent.
usage: patch_wh2killlog.py <jfwhaven2 tree>"""
import os, sys
TAG = 'patch_wh2killlog.py'
p = os.path.join(sys.argv[1], 'src', 'whaven.c')
s = open(p, encoding='latin1', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
if TAG in s:
    print('whaven.c already'); sys.exit(0)
old = '          mistercheats(gameactivated == 1 && escapetomenu == 0);\n'.replace('\n', nl)
new = (old +
       '          {    /* each kill in the log (' + TAG + ') */\n'
       '               extern int kills, killcnt;\n'
       '               static int lastkills = -1;\n'
       '               if (kills != lastkills) {\n'
       '                    if (lastkills >= 0 && kills > lastkills) buildprintf("wh2: kill %d of %d\\n", kills, killcnt);\n'
       '                    lastkills = kills;\n'
       '               }\n'
       '          }\n').replace('\n', nl)
assert s.count(old) == 1, s.count(old)
open(p, 'w', encoding='latin1', newline='').write(s.replace(old, new))
print('whaven.c patched')

"""Witchaven II on the MiSTer: the level's kills and treasures on the automap (QOL.txt "Detailed end-of-level and live
stats", 2026-12-16). The game already counts them (kills / killcnt, treasuresfound / treasurescnt, set at the level's
start and raised in play) but never shows them; while the overhead map is up, two lines under the game's messages read
"kills 3 of 20" and "treasure 1 of 5" in the game's own font (it has no slash). WindyCityJess, written with AI assistance,
2026-12-16. Idempotent. usage: patch_wh2stats.py <jfwhaven2 tree>"""
import os, sys
TAG = 'patch_wh2stats.py'
p = os.path.join(sys.argv[1], 'src', 'whaven.c')
s = open(p, encoding='latin1', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
if TAG in s:
    print('whaven.c already'); sys.exit(0)
old = '     if (plr->dimension == 2) {\n          drawoverheadmap(plr);\n     }\n'.replace('\n', nl)
new = ('     if (plr->dimension == 2) {\n          drawoverheadmap(plr);\n'
       '          {    /* the level\'s stats over the map (' + TAG + ') */\n'
       '               extern int kills, killcnt, treasuresfound, treasurescnt;\n'
       '               char statbuf[64];\n'
       '               sprintf(statbuf, "kills %d of %d", kills, killcnt);\n'
       '               fancyfontscreen(18, 44, THEFONT, statbuf);   /* under the game messages (18, 24) */\n'
       '               sprintf(statbuf, "treasure %d of %d", treasuresfound, treasurescnt);\n'
       '               fancyfontscreen(18, 64, THEFONT, statbuf);   /* two lines: one ran off the screen */\n'
       '          }\n'
       '     }\n').replace('\n', nl)
assert s.count(old) == 1, s.count(old)
open(p, 'w', encoding='latin1', newline='').write(s.replace(old, new))
print('whaven.c patched')

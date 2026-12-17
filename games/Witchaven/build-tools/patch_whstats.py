"""Witchaven on the MiSTer: the level's kills on the map (QOL.txt "Detailed end-of-level and live stats",
2026-12-16). Witchaven counts nothing, so this counts: the level's enemies when setupboard has placed them (sprites
it set to FACE, STAND or WITCHSIT) and one more kill each time newstatus puts an enemy into DIE; while the overhead
map is up, "kills 3 of 20" is drawn below the game's messages (18, 88; they use y 24 to 64) in its own font (no
slash in it). A loaded save starts the count again from that point. WindyCityJess, written with AI assistance,
2026-12-16. Idempotent. usage: patch_whstats.py <jfwhaven tree>"""
import os, sys
TAG = 'patch_whstats.py'
SRC = os.path.join(sys.argv[1], 'src')

def patch(rel, old, new, done):
    p = os.path.join(SRC, rel)
    s = open(p, encoding='latin1', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    if done in s:
        print(rel, 'already'); return
    old, new = old.replace('\n', nl), new.replace('\n', nl)
    assert s.count(old) == 1, (rel, s.count(old))
    open(p, 'w', encoding='latin1', newline='').write(s.replace(old, new))
    print(rel, 'patched')

patch('whaven.c',
      '    movefifoplc=0;\n    clearbufbyte(&movefifoend,sizeof(movefifoend),0);\n',
      '    {   /* the level\'s enemies, for the kills on the map (' + TAG + ') */\n'
      '        extern int mister_kills, mister_killtotal;\n'
      '        int si;\n'
      '        mister_kills = mister_killtotal = 0;\n'
      '        for (si = 0; si < MAXSPRITES; si++)\n'
      '            if (sprite[si].statnum == FACE || sprite[si].statnum == STAND || sprite[si].statnum == WITCHSIT)\n'
      '                mister_killtotal++;\n'
      '    }\n'
      '    movefifoplc=0;\n    clearbufbyte(&movefifoend,sizeof(movefifoend),0);\n',
      'the level\'s enemies, for the kills on the map')
patch('whaven.c',
      '    if (plr->dimension == 2) {\n        drawoverheadmap(plr);\n    }\n',
      '    if (plr->dimension == 2) {\n        drawoverheadmap(plr);\n'
      '        {   /* the level\'s kills over the map (' + TAG + ') */\n'
      '            extern int mister_kills, mister_killtotal;\n'
      '            char statbuf[48];\n'
      '            sprintf(statbuf, "kills %d of %d", mister_kills, mister_killtotal);\n'
      '            fancyfontscreen(18, 88, THEFONT, statbuf, 7);\n'
      '        }\n'
      '    }\n',
      'the level\'s kills over the map')
patch('whobj.c',
      'void newstatus(short sn, int  seq) {\n',
      'int mister_kills, mister_killtotal;   /* the kills on the map (' + TAG + ') */\n\n'
      'void newstatus(short sn, int  seq) {\n'
      '\t  if (seq == DIE && sprite[sn].statnum != DIE && sprite[sn].statnum != DEAD)\n'
      '\t\t  mister_kills++;\n',
      'int mister_kills, mister_killtotal;')

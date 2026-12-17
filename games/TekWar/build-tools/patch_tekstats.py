"""TekWar on the MiSTer: the level's kills on the map (QOL.txt "Detailed end-of-level and live stats", 2026-12-16).
TekWar keeps no count, so this counts one kill each time killscore scores a hostile (score > 0: spider droids,
burnouts, goons, assassin and security droids, the boss, the Teklord, androids and holograms; police, civilians and
agents cost points and do not count); the count starts again at each level (prepareboard). TekWar brings hostiles
in as the level goes (the first mission's start has none: SS1 log 2026-12-16, 31 extended sprites, classes 0/1/2/4
only), so the total is live: the kills plus the hostiles in a living state now (status 100..399 but not 301,
DEATH). While the 2D map is up, "KILLS 3 OF 20" is drawn at its top left in the engine's small font. A loaded save
starts the kills again. WindyCityJess, written with AI assistance, 2026-12-16. Idempotent.
usage: patch_tekstats.py <jftekwar tree>"""
import os, sys
TAG = 'patch_tekstats.py'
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

HOSTILE = ('CLASS_SPIDERDROID', 'CLASS_TEKBURNOUT', 'CLASS_TEKGOON', 'CLASS_ASSASSINDROID', 'CLASS_SECURITYDROID',
           'CLASS_TEKBOSS', 'CLASS_TEKLORD')
cond = ' || '.join('c == %s' % h for h in HOSTILE)

patch('tekprep.c',
      '     tekpreptags();\n     initspriteXTs();\n',
      '     tekpreptags();\n     initspriteXTs();\n'
      '     {    // the kills on the map start again with the level (' + TAG + ')\n'
      '          extern int mister_kills;\n'
      '          mister_kills = 0;\n'
      '     }\n',
      'the kills on the map start again with the level')
patch('tekgun.c',
      'void\nkillscore(short hs, short snum, char guntype)\n{\n',
      'int mister_kills;   // the kills on the map (' + TAG + ')\n\n'
      '// the hostiles in a living state now, for the map\'s total (' + TAG + ')\n'
      'int\nmister_hostiles_alive(void)\n{\n'
      '     int si, n = 0;\n'
      '     for( si=0; si < MAXSPRITES; si++ ) {\n'
      '          int st = sprite[si].statnum, ext = sprite[si].extra, c;\n'
      '          if( st < 100 || st >= 400 || st == 301 ) continue;   // living states (tekstat.c), not DEATH\n'
      '          if( isanandroid(si) || isahologram(si) ) { n++; continue; }\n'
      '          if( !validext(ext) ) continue;\n'
      '          c = sprXTptr[ext]->class;\n'
      '          if( ' + cond + ' ) n++;\n'
      '     }\n'
      '     return n;\n}\n\n'
      'void\nkillscore(short hs, short snum, char guntype)\n{\n',
      'int mister_kills;   // the kills on the map')
patch('tekgun.c',
      '     if( option[4] != 0 ) {\n          score>>=4;\n     }\n     changescore(snum, score);\n',
      '     if( score > 0 ) {\n          mister_kills++;   // a hostile killed (' + TAG + ')\n     }\n'
      '     if( option[4] != 0 ) {\n          score>>=4;\n     }\n     changescore(snum, score);\n',
      'mister_kills++;   // a hostile killed')
patch('tekgame.c',
      '          drawoverheadmap(cposx,cposy,czoom,cang);\n     }\n',
      '          drawoverheadmap(cposx,cposy,czoom,cang);\n'
      '          {    // the level\'s kills over the map (' + TAG + ')\n'
      '               extern int mister_kills;\n'
      '               extern int mister_hostiles_alive(void);\n'
      '               char statbuf[48];\n'
      '               sprintf(statbuf, "KILLS %d OF %d", mister_kills, mister_kills + mister_hostiles_alive());\n'
      '               printext256(8L, 8L, 31, -1, statbuf, 0);\n'
      '          }\n'
      '     }\n',
      'the level\'s kills over the map')

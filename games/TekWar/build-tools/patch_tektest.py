"""TekWar on the MiSTer, for checking the map's kill line (patch_tekstats.py) on the SS1 without a player: each kill also
in the log ("tek: kill 3"), and a test switch, TEKWAR_TEST_NEAR=1 in the set's eduke32_env.sh, that starts player 0
beside the level's first hostile (living state, statnum 100-399 but not 301, and an android, hologram or hostile class
as patch_tekstats.py counts them): the first of eight spots 400 units around it from which it can be seen, facing it.
TEKWAR_TEST_MISSION=n (0-6) starts the mission screen on mission n. Nothing changes without the switches. WindyCityJess, written with AI assistance, 2026-12-17 (v2: line of sight and
facing; the first try put the player against a wall). Idempotent; replaces the v1 block.
usage: patch_tektest.py <jftekwar tree>"""
import os, re, sys
TAG = 'patch_tektest.py'
V2 = 'patch_tektest.py v2'
root = sys.argv[1]

def load(rel):
    p = os.path.join(root, 'src', rel)
    s = open(p, encoding='latin1', newline='').read()
    return p, s, ('\r\n' if '\r\n' in s else '\n')

# 1. the kill line in the log
p, s, nl = load('tekgun.c')
if TAG not in s:
    old = '          mister_kills++;   // a hostile killed (patch_tekstats.py)\n'.replace('\n', nl)
    assert s.count(old) == 1
    s = s.replace(old, old + ('          buildprintf("tek: kill %d\\n", mister_kills);   // in the log too (' + TAG + ')\n').replace('\n', nl))
    open(p, 'w', encoding='latin1', newline='').write(s); print('tekgun.c patched')
else:
    print('tekgun.c already')

# 2. the test switch (v2), in place of a v1 block
HOSTILE = ('CLASS_SPIDERDROID', 'CLASS_TEKBURNOUT', 'CLASS_TEKGOON', 'CLASS_ASSASSINDROID', 'CLASS_SECURITYDROID',
           'CLASS_TEKBOSS', 'CLASS_TEKLORD')
cond = ' || '.join('c == %s' % h for h in HOSTILE)
block = ('     if( getenv("TEKWAR_TEST_NEAR") && atoi(getenv("TEKWAR_TEST_NEAR")) ) {   // test switch (' + V2 + ')\n'
         '          static const int dx[8] = { -400, 400, 0, 0, -283, 283, -283, 283 };\n'
         '          static const int dy[8] = { 0, 0, -400, 400, -283, -283, 283, 283 };\n'
         '          int si, d, done = 0;\n'
         '          for( si=0; si < MAXSPRITES && !done; si++ ) {\n'
         '               int st = sprite[si].statnum, ext = sprite[si].extra, c, hostile = 0;\n'
         '               if( st < 100 || st >= 400 || st == 301 ) continue;\n'
         '               if( isanandroid(si) || isahologram(si) ) hostile = 1;\n'
         '               else if( validext(ext) ) { c = sprXTptr[ext]->class; hostile = ( ' + cond + ' ); }\n'
         '               if( !hostile ) continue;\n'
         '               for( d=0; d < 8 && !done; d++ ) {\n'
         '                    int tx = sprite[si].x + dx[d], ty = sprite[si].y + dy[d], tz;\n'
         '                    short sec = sprite[si].sectnum;\n'
         '                    updatesector(tx, ty, &sec);\n'
         '                    if( sec < 0 ) continue;\n'
         '                    tz = sector[sec].floorz - (KENSPLAYERHEIGHT<<8);\n'
         '                    if( !cansee(tx, ty, tz, sec, sprite[si].x, sprite[si].y, sprite[si].z - (16<<8), sprite[si].sectnum) ) continue;\n'
         '                    posx[0] = tx; posy[0] = ty; posz[0] = tz; cursectnum[0] = sec;\n'
         '                    ang[0] = getangle(sprite[si].x - tx, sprite[si].y - ty);\n'
         '                    buildprintf("tek: test: player put beside sprite %d (statnum %d, pic %d), spot %d\\n", si, st, sprite[si].picnum, d);\n'
         '                    done = 1;\n'
         '               }\n'
         '          }\n'
         '     }\n')
p, s, nl = load('tekprep.c')
if V2 in s:
    print('tekprep.c already')
else:
    if TAG in s:   # the v1 block: from its line to the closing brace at 5 spaces
        m = re.search(r'     if\( getenv\("TEKWAR_TEST_NEAR"\).*?\r?\n     \}\r?\n', s, re.S)
        assert m
        s = s[:m.start()] + s[m.end():]
    old = '          extern int mister_kills;\n          mister_kills = 0;\n     }\n'.replace('\n', nl)
    assert s.count(old) == 1
    s = s.replace(old, old + block.replace('\n', nl))
    open(p, 'w', encoding='latin1', newline='').write(s); print('tekprep.c patched (v2)')

# 3. TEKWAR_TEST_MISSION=n (0-6): the mission screen starts on mission n instead of the first (2026-12-17), so a test
# can pick a mission whose start has hostiles; A then takes it as usual
p, s, nl = load('tekmsc.c')
MTAG = 'TEKWAR_TEST_MISSION'
if MTAG in s:
    print('tekmsc.c already')
else:
    old = '     mission=0;\n     lastmission=mission;\n'.replace('\n', nl)
    assert s.count(old) == 1
    new = ('     mission=0;\n'
           '     if( getenv("TEKWAR_TEST_MISSION") ) {   // test switch (' + TAG + ')\n'
           '          int tm = atoi(getenv("TEKWAR_TEST_MISSION"));\n'
           '          if( tm >= 0 && tm <= 6 ) mission = tm;\n'
           '     }\n'
           '     lastmission=mission;\n').replace('\n', nl)
    s = s.replace(old, new)
    open(p, 'w', encoding='latin1', newline='').write(s); print('tekmsc.c patched (test mission)')

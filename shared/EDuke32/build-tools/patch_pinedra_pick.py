"""patch_pinedra_pick.py <mister_port.cpp of the Pinedra EDuke32 tree (~/fury-pinedra/eduke32)>
The Pinedra build cannot show the list of games (it needs the hybrid core's screen) and took the first game found
in the folder. The add-ons that share a folder (Duke It Out in D.C., Life's a Beach, Nuclear Winter, Duke!ZONE II,
Penthouse Paradise in Duke Nukem 3D's; Platoon Leader in WWII GI's) therefore all started the main game. With this
the game the menu entry names (run.sh: MISTER_HYBRID_GAME=<id>) is picked when it is there. Seen on the SS1
2026-12-16: each of the six logs its own file. Idempotent. WindyCityJess; developed with the assistance of AI."""
import sys
p = sys.argv[1]
s = open(p, encoding='utf-8', newline='').read()
nl = chr(13) + chr(10) if chr(13) + chr(10) in s else chr(10)
if 'the menu entry names a game' in s:
    print('already'); sys.exit(0)
a = '    int pick = -1;' + nl + '    for (int i = 0; i < entries && pick < 0; i++)' + nl + '        if (of[i])' + nl + '            pick = i;'
assert s.count(a) == 1
b = ('    int pick = -1;' + nl +
     '    // the menu entry names a game by its id (run.sh: MISTER_HYBRID_GAME, for the add-ons that share Duke Nukem' + nl +
     '    // 3D\'s folder): that one, when it is there (2026-12-16: the add-ons\' entries all started Duke Nukem 3D)' + nl +
     '    if (char const *want = getenv("MISTER_HYBRID_GAME"))' + nl +
     '        for (int i = 0; i < entries && pick < 0; i++)' + nl +
     '            if (of[i] && !Bstrcasecmp(games[i].id, want))' + nl +
     '                pick = i;' + nl +
     '    for (int i = 0; i < entries && pick < 0; i++)' + nl + '        if (of[i])' + nl + '            pick = i;')
s = s.replace(a, b)
open(p, 'w', encoding='utf-8', newline='').write(s)
print('ok')

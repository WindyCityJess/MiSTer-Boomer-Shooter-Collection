"""Electric Highways on the MiSTer (2026-11-19): the game's CON scripts were written for its own
2015 EDuke32, which pre-declared the player-prediction gamevars myx, myy and myz; the game uses
them as scratch variables (getactor z -> myz -> setactor z). Today's EDuke32 has no such vars,
so the scripts failed to compile ("symbol 'myz' is not a variable", 64 errors). This declares
the three in the set's DEFS.CON (a copy of the game's; the original stays in Data/).
usage: patch_con.py <set folder>  (idempotent)"""
import os, sys
setdir = sys.argv[1]
p = os.path.join(setdir, 'DEFS.CON'); s = open(p, encoding='latin1', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
mark = '// MiSTer: the prediction gamevars the game\'s 2015 EDuke32 had (build-tools/patch_con.py)'
if mark in s:
    print('already')
else:
    i = s.index('gamevar ')          # before the first gamevar
    s = s[:i] + mark + nl + 'gamevar myx 0 0' + nl + 'gamevar myy 0 0' + nl + 'gamevar myz 0 0' + nl + nl + s[i:]
    open(p, 'w', encoding='latin1', newline='').write(s); print('patched DEFS.CON')

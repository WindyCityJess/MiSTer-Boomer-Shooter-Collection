"""The game's data check and logo on the purple screen (host version 17, Hybrid_MiSTer docs/game_logo.md) for
rottexpr and Taradino on the jfSW core (WindyCityJess, written with AI assistance, 2026-12-08): main() opens the
core and calls MH_PickGame() with the game's DARKWAR.WAD, so the start shows "Checking Game Data...", "Game Data OK"
and the logo (logos/<id>.mhl next to the program: ROTT in jfSW_ROTT, ROTTTARA in jfSW_ROTTTARA; the picture is
package/logos/ROTT.png), or, without the file, the message naming it. The set name's id: jfSW_<id>.
Run by patch_rottmister.py and patch_taradino_mister.py, so the build scripts need no line of their own.
usage: patch_rottlogo.py <tree> <src folder: src (rottexpr) | rott (taradino)> <id>   (idempotent)"""
import os
import sys

root, sub, gid = sys.argv[1], sys.argv[2], sys.argv[3]
p = os.path.join(root, sub, 'rt_main.c')
s = open(p, encoding='latin1', newline='').read()
MARK = 'MiSTer (patch_rottlogo.py)'
if MARK in s:
    print(sub + '/rt_main.c', 'logo already')
    sys.exit(0)
nl = '\r\n' if '\r\n' in s else '\n'
tab = '\t' if '\t_argv = argv;' in s else '    '
anchor = tab + '_argv = argv;' + nl
assert s.count(anchor) == 1, ('rt_main.c: _argv anchor', s.count(anchor))
inc_anchor = '#include "rt_main.h"' + nl
assert s.count(inc_anchor) == 1, 'rt_main.c: include anchor'
code = [
    '',
    '/* ' + MARK + ': the game\'s data check and its logo on the purple screen (MH_PickGame(),',
    '   host version 17): "Checking Game Data...", "Game Data OK", the logo logos/' + gid + '.mhl next to the',
    '   program and "Loading Rise of the Triad..."; without DARKWAR.WAD the message naming it, and out */',
    'if (MH_Open())',
    '{',
    tab + 'static const char *const files[] = { "DARKWAR.WAD", NULL };',
    tab + 'mh_game g = { "' + gid + '", "Rise of the Triad", files, NULL,',
    tab + '              "Rise of the Triad was not found. Copy DARKWAR.WAD and the game\'s other files "',
    tab + '              "(DARKWAR.RTL, DARKWAR.RTC, REMOTE1.RTS, ...) to %s/." };',
    tab + 'int listed = 0;',
    tab + 'if (MH_PickGame(&g, 1, NULL, g.missing, &listed) < 0)',
    tab + tab + 'exit(0);',
    '}',
]
block = ''.join(tab + line + nl if line else nl for line in code)
s = s.replace(anchor, anchor + block, 1)
s = s.replace(inc_anchor, inc_anchor + '#include <mister_hybrid.h>   /* ' + MARK + ' */' + nl, 1)
open(p, 'w', encoding='latin1', newline='').write(s)
print(sub + '/rt_main.c', 'logo patched (' + gid + ')')

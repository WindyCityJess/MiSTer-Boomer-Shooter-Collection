"""The game's data check and logo on the purple screen (host version 17, Hybrid_MiSTer docs/game_logo.md) for
OpenDUNE on the ECWolf core, set ECWolf_DUNE2 (WindyCityJess, written with AI assistance, 2026-12-08): main()
opens the core and calls MH_PickGame() with the game's data/DUNE.PAK, so the start shows "Checking Game Data...",
"Game Data OK", the logo logos/DUNE2.mhl next to the program (package/logos/DUNE2.png) and "Loading Dune II...",
or, without the PAKs, the message naming them.
usage: patch_opendune_logo.py <opendune tree>   (idempotent; opendune_build.sh runs it)"""
import os
import sys

p = os.path.join(sys.argv[1], 'src', 'opendune.c')
s = open(p, encoding='latin1', newline='').read()
MARK = 'MiSTer (patch_opendune_logo.py)'
if MARK in s:
    print('src/opendune.c logo already')
    sys.exit(0)
anchor = '\tCrashLog_Init();\n'
assert s.count(anchor) == 1, ('CrashLog_Init anchor', s.count(anchor))
inc = '#include "opendune.h"\n'
assert s.count(inc) == 1, 'include anchor'
block = (
    '\n'
    '\t/* ' + MARK + ': the game\'s data check and its logo on the purple screen (MH_PickGame(),\n'
    '\t * host version 17); without the PAKs the message naming them, and out */\n'
    '\tif (MH_Open()) {\n'
    '\t\tstatic const char *const files[] = { "data/DUNE.PAK", "data/ENGLISH.PAK", "data/SCENARIO.PAK", NULL };\n'
    '\t\tmh_game g = { "DUNE2", "Dune II", files, NULL,\n'
    '\t\t\t"Dune II was not found. Copy the game\'s files (DUNE.PAK, ENGLISH.PAK, SCENARIO.PAK and the "\n'
    '\t\t\t"other PAK files of version 1.07) to %s/data/." };\n'
    '\t\tint listed = 0;\n'
    '\t\tif (MH_PickGame(&g, 1, NULL, g.missing, &listed) < 0) exit(0);\n'
    '\t}\n'
)
s = s.replace(anchor, anchor + block, 1)
s = s.replace(inc, inc + '#include <mister_hybrid.h>   /* ' + MARK + ' */\n', 1)
open(p, 'w', encoding='latin1', newline='').write(s)
print('src/opendune.c logo patched')

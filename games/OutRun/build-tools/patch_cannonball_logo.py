"""The game's data check and logo on the purple screen (host version 17, Hybrid_MiSTer docs/game_logo.md) for
CannonBall on the ReNFS core, set ReNFS_OUTRUN (WindyCityJess, written with AI assistance, 2026-12-08): main()
opens the core and calls MH_PickGame() with two of the arcade ROMs in roms/, so the start shows "Checking Game
Data...", "Game Data OK", the logo logos/OUTRUN.mhl next to the program (package/logos/OUTRUN.png) and
"Loading OutRun...", or, without the ROMs, the message naming them (CannonBall itself only printed to its log).
usage: patch_cannonball_logo.py <cannonball tree>   (idempotent; cannonball_build.sh runs it)"""
import os
import sys

p = os.path.join(sys.argv[1], 'src', 'main', 'main.cpp')
s = open(p, encoding='latin1', newline='').read()
MARK = 'MiSTer (patch_cannonball_logo.py)'
if MARK in s:
    print('src/main/main.cpp logo already')
    sys.exit(0)
anchor = ('int main(int argc, char* argv[])\n{\n')
assert s.count(anchor) == 1, ('main anchor', s.count(anchor))
block = (
    '    // ' + MARK + ': the game\'s data check and its logo on the purple screen\n'
    '    // (MH_PickGame(), host version 17); without the ROMs the message naming them, and out\n'
    '    if (MH_Open())\n'
    '    {\n'
    '        static const char* const files[] = { "roms/epr-10380*.133", "roms/mpr-10371.9", "roms/opr-10185.11", NULL };\n'
    '        mh_game g = { "OUTRUN", "OutRun", files, NULL,\n'
    '            "OutRun was not found. Copy the arcade ROMs of OutRun (revision B: epr-10380b.133, "\n'
    '            "mpr-10371.9, opr-10185.11 and the rest, unzipped) to %s/roms/." };\n'
    '        int listed = 0;\n'
    '        if (MH_PickGame(&g, 1, NULL, g.missing, &listed) < 0)\n'
    '            return 0;\n'
    '    }\n'
)
s = s.replace(anchor, anchor + block, 1)
open(p, 'w', encoding='latin1', newline='').write(s)
print('src/main/main.cpp logo patched')

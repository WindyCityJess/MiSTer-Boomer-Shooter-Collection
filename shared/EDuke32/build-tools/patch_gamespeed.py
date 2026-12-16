"""EDuke32 on the MiSTer: the OSD Cheats page's Game Speed line (QOL.txt "Fast-forward / turbo" and the cheat menu's
"slower game speed"; WindyCityJess, written with AI assistance, 2026-12-15). Bits 44:42 of the EDuke32 core
(shared/EDuke32/core/EDuke32.sv): 100%, 150%, 200%, 50%, 75%. The game's clock runs at that share of its 120 Hz
(G_InitTimer, the engine's own speed switch, kept from its old keypad +/- debug keys) while a level is played;
menus, demos, the title and multiplayer keep 120 Hz. A CON script's own timer (gameexec's "inittimer") is left
alone while the line is at 100%. Every game of the EDuke32 core (Duke and its add-ons, Ion Fury, NAM, WWII GI, ...).
Idempotent. usage: patch_gamespeed.py <eduke32 tree>"""
import os, sys
p = os.path.join(sys.argv[1], 'source', 'duke3d', 'src', 'mister_port.cpp')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
TAG = 'patch_gamespeed.py'

def edit(old, new):
    global s
    old, new = old.replace('\n', nl), new.replace('\n', nl)
    assert s.count(old) == 1, (old[:60], s.count(old))
    s = s.replace(old, new)

if TAG in s:
    print('mister_port.cpp already')
    sys.exit(0)
edit('#define OPT_HYPER      41\n',
     '#define OPT_HYPER      41\n'
     '#define OPT_SPEED      42 // Game Speed, bits 44:42 (patch_gamespeed.py, 2026-12-15)\n')
edit('static void UpdateCheats(void)\n{\n',
     '// Game Speed (patch_gamespeed.py): the game\'s clock at 100, 150, 200, 50 or 75 % of TICRATE while a level is\n'
     '// played alone; 120 Hz again in the menus, demos and the title\n'
     'static void UpdateSpeed(void)\n'
     '{\n'
     '    static int const percent[8] = { 100, 150, 200, 50, 75, 100, 100, 100 };\n'
     '    static int applied = TICRATE;\n'
     '    int const gm = g_player[myconnectindex].ps->gm;\n'
     '    int const play = (gm & MODE_GAME) && !(gm & (MODE_DEMO | MODE_MENU | MODE_EOL)) && numplayers < 2\n'
     '                     && ud.recstat == 0;\n'
     '    int const want = play ? TICRATE * percent[OSDOption(OPT_SPEED, 3)] / 100 : TICRATE;\n'
     '    if (want == applied)\n'
     '        return;   // (a CON script\'s own inittimer stays while the line is at 100 %)\n'
     '    G_InitTimer(want);\n'
     '    LOG_F(INFO, "mister: game speed %d tics a second", want);\n'
     '    applied = want;\n'
     '}\n\n'
     'static void UpdateCheats(void)\n{\n')
edit('    UpdateCheats();\n', '    UpdateCheats();\n    UpdateSpeed();\n')
open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
print('mister_port.cpp patched')

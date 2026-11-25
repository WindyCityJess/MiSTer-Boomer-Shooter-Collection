"""EC7Wolf (Corridor 7 on ECWolf) for the MiSTer: aiming on the pad (2026-11-25, Jess: "Corridor 7 is impossible to
aim" -> "port the OSD sensitivity plus a response curve"). Runs after patch_ec7cheats.py; idempotent.

Danik's ecwolf scales the right stick's turn by the OSD's Stick Sensitivity (25%..400%) and the mouse by Mouse
Sensitivity; the Corridor 7 fork never got either, so the OSD options did nothing here and the turn ran at the
engine's full rate (doubled while running). Now:
  src/mister/mister.cpp, mister.h   MiSTer_MouseSensitivity() / MiSTer_StickSensitivity(): the OSD bits 24..27 / 28..31
  src/wl_play.cpp                   the turn axis: a response curve (the axis squared over its full-deflection value:
                                    half the stick turns a quarter as fast, full deflection as before) then the OSD
                                    percentage; the mouse: the OSD percentage, the remainder kept as before.
usage: patch_ec7aim.py <EC7Wolf tree>"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel); s = open(p, encoding='utf-8', errors='replace', newline='').read(); crlf = '\r\n' in s
    if crlf: s = s.replace('\r\n', '\n')
    n = 0
    for old, new in pairs:
        if new in s: continue
        assert s.count(old) == 1, (rel, old[:60], s.count(old))
        s = s.replace(old, new); n += 1
    if n:
        if crlf: s = s.replace('\n', '\r\n')
        open(p, 'w', encoding='utf-8', newline='').write(s)
    print(rel, 'patched' if n else 'already')

edit('src/mister/mister.h', [
    ('int MiSTer_GodMode();\n',
     '// OSD options Mouse Sensitivity (bits 24..27) and Stick Sensitivity (28..31), in percent (100 = as the game has it)\n'
     'int MiSTer_MouseSensitivity();\nint MiSTer_StickSensitivity();\n'
     'int MiSTer_GodMode();\n'),
])
edit('src/mister/mister.cpp', [
    ('int MiSTer_GodMode()\n{',
     '// OSD options (CONF_STR in core/ECWolf.sv). The first entry of each is 0, the default.\n'
     'int MiSTer_MouseSensitivity()\n{\n'
     '\tstatic const int percent[16] = { 100, 125, 150, 200, 300, 400, 25, 50, 75, 100, 100, 100, 100, 100, 100, 100 };\n'
     '\treturn percent[MH_OSD_GAME_BITS(MH_OSDStatus(), 24, 4)];\n}\n\n'
     'int MiSTer_StickSensitivity()\n{\n'
     '\tstatic const int percent[16] = { 100, 125, 150, 200, 300, 25, 50, 75, 100, 100, 100, 100, 100, 100, 100, 100 };\n'
     '\treturn percent[MH_OSD_GAME_BITS(MH_OSDStatus(), 28, 4)];\n}\n\n'
     'int MiSTer_GodMode()\n{'),
])
edit('src/wl_play.cpp', [
    # the stick: the curve and the OSD percentage, for the turn axis only (strafe and move stay linear)
    ('\t\t\telse if(control[ConsolePlayer].buttonstate[bt_run])\n\t\t\t\taxis <<= 1;\n\t\t\tif(positive ^ (rawaxis < 0))\n',
     '\t\t\telse if(control[ConsolePlayer].buttonstate[bt_run])\n\t\t\t\taxis <<= 1;\n'
     '#ifdef MISTER_HYBRID\n'
     '\t\t\t// MiSTer (patch_ec7aim.py): turning on the stick. A response curve (the axis squared over its value at\n'
     '\t\t\t// full deflection: half the stick turns a quarter as fast, fine aim; full deflection as before) and the\n'
     '\t\t\t// OSD\'s Stick Sensitivity, as Danik\'s ecwolf applies it\n'
     '\t\t\tif(!useam && scheme->axis == (int)offsetof(TicCmd_t, controlx))\n'
     '\t\t\t{\n'
     '\t\t\t\tconst int full = 5*JoySensitivity[axisnum].sensitivity*(control[ConsolePlayer].buttonstate[bt_run] ? 2 : 1);\n'
     '\t\t\t\tif(full > 0) axis = axis*axis/full;\n'
     '\t\t\t\taxis = axis*MiSTer_StickSensitivity()/100;\n'
     '\t\t\t}\n'
     '#endif\n'
     '\t\t\tif(positive ^ (rawaxis < 0))\n'),
    # the mouse: the OSD percentage, the sub-unit remainder kept
    ('\tconst int64_t scaled = int64_t(dx)*20 + remainder;\n\tremainder = int(scaled % divisor);\n'
     '\tcmd.controlx = int(clamp<int64_t>(int64_t(cmd.controlx) + scaled/divisor,\n',
     '#ifdef MISTER_HYBRID\n'
     '\t// MiSTer (patch_ec7aim.py): Mouse Sensitivity from the core\'s menu, the remainder kept as below\n'
     '\tconst int64_t divisor100 = int64_t(divisor)*100;\n'
     '\tconst int64_t scaled = int64_t(dx)*20*MiSTer_MouseSensitivity() + remainder;\n'
     '\tremainder = int(scaled % divisor100);\n'
     '\tcmd.controlx = int(clamp<int64_t>(int64_t(cmd.controlx) + scaled/divisor100,\n'
     '#else\n'
     '\tconst int64_t scaled = int64_t(dx)*20 + remainder;\n\tremainder = int(scaled % divisor);\n'
     '\tcmd.controlx = int(clamp<int64_t>(int64_t(cmd.controlx) + scaled/divisor,\n'
     '#endif\n'),
])

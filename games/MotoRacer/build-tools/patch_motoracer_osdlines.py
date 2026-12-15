"""Moto Racer (OpenMotoRacer) on the MiSTer: the OSD lines of the collection's standard (Jess, 2026-12-14).
  Rumble 100/125/150/200%, Off, 25/50/75% at status bits 109:107 (was On / Off at bit 29): Off is the game's
  Rumble Off (g_rumble), the others scale the knocks' strength (mister_rumble_percent() reads
  MH_OSDStatusHigh() >> 43). Danik's hybrid library has no MH_RumbleStrength, so the game scales; a library
  that has it (Jess's, in the EDuke32_MiSTer SDL2 prefix the native build links) already scales MH_Rumble()
  by the line, and the game then leaves the strength alone (a weak reference decides: never twice).
  L. Stick Sensitivity 100/125/150/200/300/25/50/75% at bits 39:37: the left stick's steering scaled by it
  (in a race only; the pointer in the menus keeps the stick as it is).
  A racer has no right-stick control, so it gets no R. Stick line.
By WindyCityJess, written with AI assistance, 2026-12-14.
The core's lines: motoracer_core_lines.patch. Idempotent.
usage: patch_motoracer_osdlines.py <OpenMotoRacer_MiSTer tree>"""
import os, sys
root = os.path.join(sys.argv[1], 'openmotoracer', 'port', 'src')


def rep(rel, a, b):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    a, b = a.replace('\n', nl), b.replace('\n', nl)
    if b in s:
        print(rel, 'already'); return
    assert s.count(a) == 1, (rel, a[:60])
    open(p, 'w', encoding='utf-8', newline='').write(s.replace(a, b)); print(rel, 'patched')


rep('mister.c',
    '    FOLLOW(rumble, !MH_OSD_GAME_BITS(s, 29, 1), g_rumble = v_rumble);\n',
    '    /* the collection\'s Rumble line, bits 109:107 (patch_motoracer_osdlines.py, 2026-12-14): Off is the\n'
    '       game\'s Rumble Off, the others its strength (race.c, mister_rumble_percent) */\n'
    '    FOLLOW(rumble, mister_rumble_percent() != 0, g_rumble = v_rumble);\n')
rep('mister.c',
    'int mister_cheat(int which)\n{\n    return (g_cheats & which) != 0;\n}\n',
    'int mister_cheat(int which)\n{\n    return (g_cheats & which) != 0;\n}\n'
    '\n'
    '/* the OSD\'s Rumble line, bits 109:107 (patch_motoracer_osdlines.py, 2026-12-14). A hybrid library\n'
    '   with MH_RumbleStrength() (Jess\'s, in the SDL2 the MiSTer build links) scales MH_Rumble() by the\n'
    '   line itself: then only Off is the game\'s; Danik\'s has none, and the game scales. */\n'
    'static int library_rumble_strength(void) __attribute__((weakref("MH_RumbleStrength")));\n'
    'int mister_rumble_percent(void)\n'
    '{\n'
    '    static const int percent[8] = { 100, 125, 150, 200, 0, 25, 50, 75 };\n'
    '    int pct;\n'
    '    if (!MH_IsOpen())\n'
    '        return 100;\n'
    '    pct = percent[(MH_OSDStatusHigh() >> (107 - 64)) & 7];\n'
    '    return library_rumble_strength && pct ? 100 : pct;\n'
    '}\n')
rep('mister.c',
    '    driving = g_racing && !dialog_holds();\n',
    '    driving = g_racing && !dialog_holds();\n'
    '    if (driving) {     /* the OSD\'s L. Stick Sensitivity, bits 39:37 (patch_motoracer_osdlines.py, 2026-12-14) */\n'
    '        static const int percent[8] = { 100, 125, 150, 200, 300, 25, 50, 75 };\n'
    '        x = x * percent[MH_OSD_GAME_BITS(MH_OSDStatus(), 37, 3)] / 100;\n'
    '        x = x > 32767 ? 32767 : x < -32768 ? -32768 : x;\n'
    '    }\n')
rep('mister.h',
    'int mister_cheat(int which);\n',
    'int mister_cheat(int which);\n'
    '/* the OSD\'s Rumble line: the knocks\' strength in percent, 0 off; 100 without the core */\n'
    'int mister_rumble_percent(void);\n')
rep('race.c',
    '    level = low + high;\n    joy_rumble(low, high, ms);\n',
    '    level = low + high;\n'
    '#ifdef MISTER_HYBRID\n'
    '    {   /* the OSD\'s Rumble strength (patch_motoracer_osdlines.py, 2026-12-14) */\n'
    '        int pct = mister_rumble_percent();\n'
    '        low = low * pct / 100;\n'
    '        high = high * pct / 100;\n'
    '        low = low > 0xffff ? 0xffff : low;\n'
    '        high = high > 0xffff ? 0xffff : high;\n'
    '    }\n'
    '#endif\n'
    '    joy_rumble(low, high, ms);\n')

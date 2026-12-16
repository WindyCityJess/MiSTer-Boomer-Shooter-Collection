"""Crispy Doom, Heretic, Hexen and Strife on the MiSTer: the OSD Cheats page's Game Speed line (QOL.txt "Fast-forward /
turbo" and the cheat menu's "slower game speed"; WindyCityJess, written with AI assistance, 2026-12-15). Bits 45:43
of the CrispyDoom core (games/Doom/core/CrispyDoom.sv): 100%, 150%, 200%, 50%, 75%. The games' clock (I_GetTime and
I_GetTimeMS both come from MiSTer_TimeUS, the core's fields) runs at that share of the fields' time; each step of the
time is scaled as it comes, so a change of the line never makes the clock jump. At a speed other than 100 % the log
says every 10 s how fast the game's clock ran against the fields ("mister: game clock 2.00x real", 2026-12-16).
Idempotent (a tree with the first version, without the log, is updated). usage: patch_doomspeed.py <crispydoom tree>"""
import os, sys
d = os.path.join(sys.argv[1], 'src', 'mister')
TAG = 'patch_doomspeed.py'

FIRST = ('    scaled += (raw - raw_last)\n'
         '              * (uint64_t)percent[MH_IsOpen() ? MH_OSD_GAME_BITS(MH_OSDStatus(), MISTER_OSD_SPEED, 3) : 0] / 100;\n'
         '    raw_last = raw;\n')
MEASURE = ('    {\n'
           '        // every 10 s at a speed other than 100 %: the game\'s clock against the fields (the log\'s proof)\n'
           '        static uint64_t m_raw, m_scaled;\n'
           '        int const pct = percent[MH_IsOpen() ? MH_OSD_GAME_BITS(MH_OSDStatus(), MISTER_OSD_SPEED, 3) & 7 : 0];\n'
           '\n'
           '        scaled += (raw - raw_last) * (uint64_t)pct / 100;\n'
           '        raw_last = raw;\n'
           '        if (raw - m_raw >= 10000000) {\n'
           '            if (pct != 100 && m_raw)\n'
           '                printf("mister: game clock %.2fx real\\n", (double)(scaled - m_scaled) / (double)(raw - m_raw));\n'
           '            fflush(stdout);\n'
           '            m_raw = raw;\n'
           '            m_scaled = scaled;\n'
           '        }\n'
           '    }\n')

def patch(name, old, new, first=None, later=None):
    p = os.path.join(d, name)
    s = open(p, encoding='utf-8', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    if TAG in s:
        if first and first.replace('\n', nl) in s:   # the first version: the measured one
            open(p, 'w', encoding='utf-8', newline='').write(s.replace(first.replace('\n', nl), later.replace('\n', nl)))
            print(name, 'updated'); return
        print(name, 'already'); return
    old, new = old.replace('\n', nl), new.replace('\n', nl)
    assert s.count(old) == 1, (name, s.count(old))
    open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new))
    print(name, 'patched')

patch('mister_port.h', '    MISTER_OSD_LSTICK = 40\n};',   # after patch_doomsticks.py
      '    MISTER_OSD_LSTICK = 40,\n'
      '    // Game Speed, 3 bits: 100, 150, 200, 50, 75 % (' + TAG + ', 2026-12-15)\n'
      '    MISTER_OSD_SPEED = 43\n};')
patch('mister_port.c', 'int MiSTer_TimeUS(uint64_t *us)\n{\n    static uint32_t base, count;',
      '// The OSD Cheats page\'s Game Speed (' + TAG + ', 2026-12-15): the game\'s clock runs at 100, 150, 200, 50\n'
      '// or 75 % of the fields\' time, each step scaled as it comes, so a change of the line never makes it jump\n'
      'static int FieldTimeUS(uint64_t *us);\n\n'
      'int MiSTer_TimeUS(uint64_t *us)\n{\n'
      '    static const int percent[8] = { 100, 150, 200, 50, 75, 100, 100, 100 };\n'
      '    static uint64_t raw_last, scaled;\n'
      '    static int started = 0;\n'
      '    uint64_t raw;\n\n'
      '    if (!FieldTimeUS(&raw))\n'
      '        return 0;\n'
      '    if (!started) {\n'
      '        raw_last = scaled = raw;\n'
      '        started = 1;\n'
      '    }\n'
      + MEASURE +
      '    *us = scaled;\n'
      '    return 1;\n'
      '}\n\n'
      'static int FieldTimeUS(uint64_t *us)\n{\n    static uint32_t base, count;', FIRST, MEASURE)

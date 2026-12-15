"""Quake (ChocolateQuake) on the MiSTer: the OSD lines of the collection's standard (Jess, 2026-12-15).
  Rumble 100/125/150/200%, Off, 25/50/75% at status bits 109:107 (was On / Strong / Off at bits 27:26):
  Off stops the game's jolts, the others scale their strength (RumbleScale() reads MH_OSDStatusHigh() >> 43).
  Danik's hybrid library (hybrid/ at 96756c8) has no MH_RumbleStrength, so the game scales; a library that
  has it (Jess's, in the EDuke32_MiSTer SDL2 prefix the native build links) already scales MH_Rumble() by
  the line, and the game then leaves the strength alone (a weak reference decides: never twice).
  L. Stick Sensitivity 100/125/150/200/300/25/50/75% at bits 33:31: the move / strafe stick scaled by it.
  R. Stick Sensitivity, the same list, at bits 36:34: the turn / look stick scaled by it.
  (Scaled after joy_swapmovelook, so L is always the stick that moves.)
By WindyCityJess, written with AI assistance, 2026-12-15.
The core's lines: chocolatequake_core_lines.patch. Idempotent.
usage: patch_quake_osdlines.py <ChocolateQuake_MiSTer tree>"""
import os, sys
root = os.path.join(sys.argv[1], 'chocolatequake', 'src')


def rep(rel, a, b):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    a, b = a.replace('\n', nl), b.replace('\n', nl)
    if b in s:
        print(rel, 'already'); return
    assert s.count(a) == 1, (rel, a[:60])
    open(p, 'w', encoding='utf-8', newline='').write(s.replace(a, b)); print(rel, 'patched')


rep('mister/src/mister_port.c',
    '// "O[27:26],Rumble,On,Strong,Off;": Strong is twice as strong.\n',
    '// "O[109:107],Rumble,100%,125%,150%,200%,Off,25%,50%,75%;" (patch_quake_osdlines.py,\n'
    '// 2026-12-15): RumbleScale() is the jolts\' strength in percent, 0 off.\n')
rep('mister/src/mister_port.c',
    'static int RumbleScale(void) {\n'
    '    static const int scale[4] = {1, 2, 0, 0};\n'
    '    return MH_IsOpen() ? scale[MH_OSD_GAME_BITS(MH_OSDStatus(), 26, 2)] : 0;\n'
    '}\n',
    '// A hybrid library with MH_RumbleStrength() (Jess\'s, in the SDL2 the MiSTer\n'
    '// build links) scales MH_Rumble() by the line itself: then only Off is the\n'
    '// game\'s. Danik\'s has none, and the game scales.\n'
    'static int library_rumble_strength(void) __attribute__((weakref("MH_RumbleStrength")));\n'
    'static int RumbleScale(void) {\n'
    '    static const int percent[8] = {100, 125, 150, 200, 0, 25, 50, 75};\n'
    '    int pct;\n'
    '    if (!MH_IsOpen()) {\n'
    '        return 0;\n'
    '    }\n'
    '    pct = percent[(MH_OSDStatusHigh() >> (107 - 64)) & 7];\n'
    '    return library_rumble_strength && pct ? 100 : pct;\n'
    '}\n'
    '\n'
    '// "O[33:31],L. Stick Sensitivity" and "O[36:34],R. Stick Sensitivity",\n'
    '// 100/125/150/200/300/25/50/75% (patch_quake_osdlines.py, 2026-12-15)\n'
    'float MiSTer_StickScale(int right) {\n'
    '    static const int percent[8] = {100, 125, 150, 200, 300, 25, 50, 75};\n'
    '    if (!MH_IsOpen()) {\n'
    '        return 1.0f;\n'
    '    }\n'
    '    return percent[MH_OSD_GAME_BITS(MH_OSDStatus(), right ? 34 : 31, 3)] / 100.0f;\n'
    '}\n')
rep('mister/src/mister_port.c',
    '        int level = levels[motor] * scale;\n',
    '        int level = levels[motor] * scale / 100;\n')
rep('mister/include/mister_port.h',
    'void MiSTer_RumbleExplosion(float distance);\n',
    'void MiSTer_RumbleExplosion(float distance);\n'
    '// The OSD\'s L. / R. Stick Sensitivity (right 0: the stick that moves and\n'
    '// strafes, 1: the one that turns and looks), a factor; 1 without the core\n'
    'float MiSTer_StickScale(int right);\n')
rep('input/src/in_gamepad.c',
    '    IN_ReadAnalogSticks(&left, &right);\n'
    '    IN_MovePlayer(cmd, &left);\n',
    '    IN_ReadAnalogSticks(&left, &right);\n'
    '#ifdef MISTER_HYBRID\n'
    '    {   // the OSD\'s stick sensitivities (patch_quake_osdlines.py, 2026-12-15)\n'
    '        const float move_scale = MiSTer_StickScale(0);\n'
    '        const float look_scale = MiSTer_StickScale(1);\n'
    '        left.x *= move_scale;\n'
    '        left.y *= move_scale;\n'
    '        right.x *= look_scale;\n'
    '        right.y *= look_scale;\n'
    '    }\n'
    '#endif\n'
    '    IN_MovePlayer(cmd, &left);\n')

"""Quake II (YQuake2) on the MiSTer: the OSD lines of the collection's standard (Jess, 2026-12-15).
  Rumble 100/125/150/200%, Off, 25/50/75% at status bits 109:107 (was On / Strong / Off at bits 30:29):
  MiSTer_Rumble() is the magnitude Controller_Rumble() uses (in place of joy_haptic_magnitude), 0 off,
  else the percentage / 100 (MH_OSDStatusHigh() >> 43). Danik's hybrid library (hybrid/ at 96756c8) has no
  MH_RumbleStrength, so the game scales; a library that has it (Jess's, in the EDuke32_MiSTer SDL2 prefix
  the native build links) already scales MH_Rumble() by the line, and the game then keeps 1.0 (a weak
  reference decides: never twice).
  L. Stick Sensitivity 100/125/150/200/300/25/50/75% at bits 33:31: the left stick (move / strafe) scaled.
  R. Stick Sensitivity, the same list, at bits 36:34: the right stick (turn / look) scaled.
  (Physical sticks, after the dead zones and the curve; joy_layout swaps what they do, not the lines.)
  The add-on game libraries (xatrix/, rogue/) have no controller code and need nothing.
By WindyCityJess, written with AI assistance, 2026-12-15.
The core's lines: yquake2_core_lines.patch. Idempotent.
usage: patch_yquake2_osdlines.py <YQuake2_MiSTer tree>"""
import os, sys
root = os.path.join(sys.argv[1], 'yquake2', 'src')


def rep(rel, a, b):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    a, b = a.replace('\n', nl), b.replace('\n', nl)
    if b in s:
        print(rel, 'already'); return
    assert s.count(a) == 1, (rel, a[:60])
    open(p, 'w', encoding='utf-8', newline='').write(s.replace(a, b)); print(rel, 'patched')


rep('backends/mister/mister_port.c',
    '// "O[30:29],Rumble,On,Strong,Off;"\n'
    'float MiSTer_Rumble(void)\n'
    '{\n'
    '    static const float level[4] = { 1.0f, 2.0f, 0.0f, 0.0f };\n'
    '\n'
    '    return MH_IsOpen() ? level[MH_OSD_GAME_BITS(MH_OSDStatus(), 29, 2)] : 0.0f;\n'
    '}\n',
    '// "O[109:107],Rumble,100%,125%,150%,200%,Off,25%,50%,75%;" (patch_yquake2_osdlines.py,\n'
    '// 2026-12-15). A hybrid library with MH_RumbleStrength() (Jess\'s, in the SDL2 the\n'
    '// MiSTer build links) scales MH_Rumble() by the line itself: then only Off is the\n'
    '// game\'s. Danik\'s has none, and the game scales.\n'
    'static int library_rumble_strength(void) __attribute__((weakref("MH_RumbleStrength")));\n'
    'float MiSTer_Rumble(void)\n'
    '{\n'
    '    static const int percent[8] = { 100, 125, 150, 200, 0, 25, 50, 75 };\n'
    '    int pct;\n'
    '\n'
    '    if (!MH_IsOpen())\n'
    '        return 0.0f;\n'
    '    pct = percent[(MH_OSDStatusHigh() >> (107 - 64)) & 7];\n'
    '    return library_rumble_strength && pct ? 1.0f : pct / 100.0f;\n'
    '}\n'
    '\n'
    '// "O[33:31],L. Stick Sensitivity" and "O[36:34],R. Stick Sensitivity",\n'
    '// 100/125/150/200/300/25/50/75% (patch_yquake2_osdlines.py, 2026-12-15)\n'
    'float MiSTer_StickScale(int right)\n'
    '{\n'
    '    static const int percent[8] = { 100, 125, 150, 200, 300, 25, 50, 75 };\n'
    '\n'
    '    if (!MH_IsOpen())\n'
    '        return 1.0f;\n'
    '    return percent[MH_OSD_GAME_BITS(MH_OSDStatus(), right ? 34 : 31, 3)] / 100.0f;\n'
    '}\n')
rep('backends/mister/mister_port.h',
    'float MiSTer_Rumble(void);\n',
    'float MiSTer_Rumble(void);\n'
    '// The OSD\'s L. / R. Stick Sensitivity (right 0: the left stick, 1: the right\n'
    '// one), a factor; 1 without the core. Read every frame (IN_JoyMove, sdl2.c).\n'
    'float MiSTer_StickScale(int right);\n')
rep('client/input/sdl2.c',
    '\t\t\tjoy.right = IN_ApplyExpo(joy.right, right_expo);\n'
    '\t\t}\n'
    '\t}\n'
    '\n'
    '\tif (*joy.yaw)\n',
    '\t\t\tjoy.right = IN_ApplyExpo(joy.right, right_expo);\n'
    '\t\t}\n'
    '\t}\n'
    '\n'
    '#ifdef MISTER_HYBRID\n'
    '\t{\t/* the OSD\'s stick sensitivities (patch_yquake2_osdlines.py, 2026-12-15) */\n'
    '\t\tconst float left_scale = MiSTer_StickScale(0);\n'
    '\t\tconst float right_scale = MiSTer_StickScale(1);\n'
    '\n'
    '\t\tjoy.left.x *= left_scale;\n'
    '\t\tjoy.left.y *= left_scale;\n'
    '\t\tjoy.right.x *= right_scale;\n'
    '\t\tjoy.right.y *= right_scale;\n'
    '\t}\n'
    '#endif\n'
    '\n'
    '\tif (*joy.yaw)\n')

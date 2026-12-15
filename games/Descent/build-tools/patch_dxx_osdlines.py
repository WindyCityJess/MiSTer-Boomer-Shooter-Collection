"""Descent and Descent II (DXX-Rebirth) on the MiSTer: the OSD lines of the collection's standard (Jess, 2026-12-14).
  Rumble 100/125/150/200%, Off, 25/50/75% at status bits 109:107 (was On / Off at bit 25): every jolt's strength
  scaled by the percentage, Off as before (MH_OSDStatusHigh() >> 43). Danik's hybrid library has no
  MH_RumbleStrength, so the game scales; a library that has it (Jess's, in the EDuke32_MiSTer SDL2 prefix the
  native build links) already scales MH_Rumble() by the line, and the game then leaves the strength alone
  (a weak reference decides: never twice).
  L. Stick Sensitivity 100/125/150/200/300/25/50/75% at bits 36:34 (axes 0, 1: move and strafe, or as bound) and
  R. Stick Sensitivity at bits 39:37 (axes 2, 3: turn and pitch): each axis scaled by it before the game sees it
  (MiSTer_StickSensitivity(), joy_axis_handler()). Bits 26..33 stay the cheats (MiSTer_CheatOptions).
By WindyCityJess, written with AI assistance, 2026-12-14.
The core's lines: dxx_core_lines.patch. Idempotent.
usage: patch_dxx_osdlines.py <DXXRebirth_MiSTer tree>"""
import os, sys
root = os.path.join(sys.argv[1], 'dxxrebirth', 'common')


def rep(rel, a, b):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    a, b = a.replace('\n', nl), b.replace('\n', nl)
    if b in s:
        print(rel, 'already'); return
    assert s.count(a) == 1, (rel, a[:60])
    open(p, 'w', encoding='utf-8', newline='').write(s.replace(a, b)); print(rel, 'patched')


rep('arch/mister/mister_port.cpp',
    'constexpr bool osd_no_rumble(const uint64_t status)\n'
    '{\n'
    '\treturn (status >> 25) & 1;\n'
    '}\n',
    '/* the collection\'s Rumble line, bits 109:107 (patch_dxx_osdlines.py,\n'
    ' * 2026-12-14): a percentage, 0 off.  A hybrid library with\n'
    ' * MH_RumbleStrength() (Jess\'s, in the SDL2 the MiSTer build links)\n'
    ' * scales MH_Rumble() by the line itself: then only Off is the game\'s;\n'
    ' * Danik\'s has none, and the game scales.\n'
    ' */\n'
    'static int library_rumble_strength() __attribute__((weakref("MH_RumbleStrength")));\n'
    '\n'
    'int osd_rumble_percent()\n'
    '{\n'
    '\tstatic constexpr int percent[8]{100, 125, 150, 200, 0, 25, 50, 75};\n'
    '\tconst int pct{percent[(MH_OSDStatusHigh() >> (107 - 64)) & 7]};\n'
    '\treturn library_rumble_strength && pct ? 100 : pct;\n'
    '}\n'
    '\n'
    'bool osd_no_rumble(uint64_t)\n'
    '{\n'
    '\treturn !osd_rumble_percent();\n'
    '}\n')
rep('arch/mister/mister_port.cpp',
    '\t\tconst int level{std::min(levels[motor], 255)};\n',
    '\t\tconst int level{std::min(levels[motor] * osd_rumble_percent() / 100, 255)};\n')
rep('arch/mister/mister_port.cpp',
    'bool MiSTer_ShowError(const char *const message)\n',
    'int MiSTer_StickSensitivity(const unsigned axis, const int value)\n'
    '{\n'
    '\t/* L. Stick Sensitivity bits 36:34, R. Stick Sensitivity bits 39:37\n'
    '\t * (patch_dxx_osdlines.py, 2026-12-14)\n'
    '\t */\n'
    '\tstatic constexpr int percent[8]{100, 125, 150, 200, 300, 25, 50, 75};\n'
    '\tif (!MH_IsOpen() || axis > 3)\n'
    '\t\treturn value;\n'
    '\tconst int v{value * percent[(MH_OSDStatus() >> (axis < 2 ? 34 : 37)) & 7] / 100};\n'
    '\treturn std::clamp(v, -128, 127);\n'
    '}\n'
    '\n'
    'bool MiSTer_ShowError(const char *const message)\n')
rep('include/mister_port.h',
    'void MiSTer_Rumble(int strong, int weak, int ms);\n',
    'void MiSTer_Rumble(int strong, int weak, int ms);\n'
    '\n'
    '/* The OSD\'s L. / R. Stick Sensitivity: an axis of the left (0, 1) or the\n'
    ' * right stick (2, 3), -128..127, scaled by it; others as they are\n'
    ' */\n'
    'int MiSTer_StickSensitivity(unsigned axis, int value);\n')
rep('arch/sdl/joy.cpp',
    '\tint new_axis_value{jae->value / 256};\n',
    '\tint new_axis_value{MiSTer_StickSensitivity(jae->axis, jae->value / 256)};\n')

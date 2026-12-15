"""Screamer and Screamer 2 (OpenScreamer) on the MiSTer: the OSD lines of the collection's standard (Jess, 2026-12-14).
  Rumble 100/125/150/200%, Off, 25/50/75% at status bits 109:107 (was Off / On / Strong at 27:26):
  mister_rumble_on() returns that percentage (0 off, 100 without the core) and rumble_show() takes it as its gain
  (MH_OSDStatusHigh() >> 43). Danik's hybrid library has no MH_RumbleStrength, so the game scales; a library
  that has it (Jess's, in the EDuke32_MiSTer SDL2 prefix the native build links) already scales MH_Rumble()
  by the line, and the game then leaves the strength alone (a weak reference decides: never twice).
  L. Stick Sensitivity 100/125/150/200/300/25/50/75% at bits 37:35: the left stick's steering word (+-0x3ff)
  scaled by it, after the game's dead zone (mister_l_stick(), controls_read()), in both games.
  A racer has no right-stick control, so it gets no R. Stick line.
By WindyCityJess, written with AI assistance, 2026-12-14.
The core's lines: screamer_core_lines.patch. Idempotent.
usage: patch_screamer_osdlines.py <OpenScreamer_MiSTer tree>"""
import os, sys
root = os.path.join(sys.argv[1], 'openscreamer', 'port', 'src')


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
    '/* "O[27:26],Rumble,Off,On,Strong" in core/OpenScreamer.sv: 0, 1 or 2 */\n'
    'int mister_rumble_on(void)\n'
    '{\n'
    '    int level = MH_Open() ? MH_OSD_GAME_BITS(MH_OSDStatus(), 26, 2) : 1;\n'
    '    return level > 2 ? 2 : level;\n'
    '}\n',
    '/* the collection\'s "O[109:107],Rumble,100%,125%,150%,200%,Off,25%,50%,75%" in core/OpenScreamer.sv\n'
    '   (patch_screamer_osdlines.py, 2026-12-14): a percentage, 0 off; 100 without the core. A hybrid\n'
    '   library with MH_RumbleStrength() (Jess\'s, in the SDL2 the MiSTer build links) scales MH_Rumble()\n'
    '   by the line itself: then only Off is the game\'s; Danik\'s has none, and the game scales. */\n'
    'static int library_rumble_strength(void) __attribute__((weakref("MH_RumbleStrength")));\n'
    'int mister_rumble_on(void)\n'
    '{\n'
    '    static const int percent[8] = { 100, 125, 150, 200, 0, 25, 50, 75 };\n'
    '    int pct;\n'
    '    if (!MH_Open()) return 100;\n'
    '    pct = percent[(MH_OSDStatusHigh() >> (107 - 64)) & 7];\n'
    '    return library_rumble_strength && pct ? 100 : pct;\n'
    '}\n'
    '\n'
    '/* "O[37:35],L. Stick Sensitivity,100%,125%,150%,200%,300%,25%,50%,75%": v (+-max) scaled by it */\n'
    'int mister_l_stick(int v, int max)\n'
    '{\n'
    '    static const int percent[8] = { 100, 125, 150, 200, 300, 25, 50, 75 };\n'
    '    if (MH_Open()) v = v * percent[MH_OSD_GAME_BITS(MH_OSDStatus(), 35, 3)] / 100;\n'
    '    return v > max ? max : v < -max ? -max : v;\n'
    '}\n')
rep('mister.h',
    '/* the core\'s OSD option Rumble: 0 off, 1 on, 2 strong */\n'
    'int      mister_rumble_on(void);\n',
    '/* the core\'s OSD option Rumble: the strength in percent, 0 off (patch_screamer_osdlines.py) */\n'
    'int      mister_rumble_on(void);\n'
    '/* the core\'s OSD option L. Stick Sensitivity: the stick\'s v (+-max) scaled by it */\n'
    'int      mister_l_stick(int v, int max);\n')
rep('main.c',
    '    go = go && mister_rumble_on();\n'
    '    if (mister_rumble_on() == 2) gain = RUMBLE_STRONG;\n',
    '    go = go && mister_rumble_on();\n'
    '    gain = (float)mister_rumble_on() / 100.0f;     /* the OSD\'s Rumble line, a percentage (2026-12-14) */\n')
rep('controls.c',
    '        stick = axis_word(SDL_GameControllerGetAxis(g_pad, SDL_CONTROLLER_AXIS_LEFTX));\n',
    '        stick = axis_word(SDL_GameControllerGetAxis(g_pad, SDL_CONTROLLER_AXIS_LEFTX));\n'
    '#ifdef MISTER_HYBRID\n'
    '        stick = mister_l_stick(stick, 0x3ff);      /* the OSD\'s L. Stick Sensitivity (2026-12-14) */\n'
    '#endif\n')

#!/usr/bin/env python3
"""MISTER_PINEDRA: the hybrid core's screen paths use MISTER_SCREEN() instead of MH_IsOpen()
(mister.h). Each site by its exact line, so a changed source fails loudly. Idempotent."""
import sys, pathlib

ROOT = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else '.') / 'source'

# (file, old line text, occurrence count expected)
SITES = [
    ('build/src/baselayer.cpp', '    if (MH_IsOpen())\n        return !throttle || MH_FieldCounter() != misterShownField;', 1),
    ('build/src/engine.cpp', '    if (MH_IsOpen() && !mister2DClassic)', 1),
    ('build/src/engine.cpp', '    // the core\'s modes as they are, from 320x200: no upscaling\n    if (MH_IsOpen())', 1),
    ('build/src/engine.cpp', '    if (MH_IsOpen() && videoGetRenderMode() == REND_CLASSIC)', 1),
    ('build/src/sdlayer.cpp', '    // on the screen of the core, until the player leaves it\n    if (MH_Open())', 1),
    ('build/src/sdlayer.cpp', '    if (MH_IsOpen())\n    {\n        for (i = 0; i < SDL_GetNumDisplayModes(display); i++)', 1),
    ('build/src/sdlayer.cpp', '    // the size of the window picks the core\'s video mode (hybrid/sdl2)\n    if (MH_IsOpen())\n    {', 1),
    ('build/src/sdlayer.cpp', '        if (MH_IsOpen())\n            sdl_window = SDL_CreateWindow("", 0, 0, x, y, 0);', 1),
    ('build/src/sdlayer.cpp', '    if (MH_IsOpen())\n    {\n        sdl_surface = SDL_GetWindowSurface(sdl_window);\n        if (!sdl_surface || !sdl_surface->format->palette)', 1),
    ('build/src/timer.cpp', '    misterClock = MH_IsOpen();', 1),
    ('duke3d/src/mister_port.cpp', '    if (!MH_IsOpen())\n        return MH_MODE_320x200;', 1),
    ('duke3d/src/mister_port.cpp', '    return ud.statusbarmode || (MH_IsOpen() && ydim > 200);', 1),
    ('duke3d/src/mister_port.cpp', '    MH_SetMenuMask(y > 200 ? 0 : 1);', 1),
    ('duke3d/src/mister_port.cpp', '    misterConXScale   = (MH_IsOpen() && xdim >= 640 && ydim <= 240) ? xdim / 320 : 1;', 1),
    ('duke3d/src/mister_port.cpp', '    misterConYdim     = MH_IsOpen() ? misterConXdim * 3 / 4 : ydim;', 1),
    ('duke3d/src/mister_port.cpp', '        renderOn = (env == NULL || atoi(env) != 0) && MH_IsOpen();', 1),
    ('duke3d/src/game.cpp', '                if (MH_IsOpen() && ydim > 200)\n                    tiltZoom = tiltZoom * ydim / 200;', 1),
    ('duke3d/src/game.cpp', '    if (MH_IsOpen())\n    {\n        MiSTer_ScreenSize(&ud.setup.xdim, &ud.setup.ydim);', 1),
    ('duke3d/src/game.cpp', '        else if (MH_IsOpen())\n            idle(); // a menu: its frame comes with the next field', 1),
]

def conv(s):
    if 'MH_SetMenuMask' in s:
        return s.replace('    MH_SetMenuMask(', '    if (MISTER_SCREEN()) MH_SetMenuMask(')
    return s.replace('MH_IsOpen()', 'MISTER_SCREEN()').replace('if (MH_Open())', 'if (MISTER_SCREEN() && MH_Open())')

bad = 0
for f, old, n in SITES:
    p = ROOT / f
    t = p.read_text()
    new = conv(old)
    if t.count(new) == n:
        continue
    if t.count(old) != n:
        print(f'{f}: expected {n} of {old!r}, found {t.count(old)}'); bad += 1; continue
    p.write_text(t.replace(old, new))
    print(f'{f}: {old.splitlines()[-1].strip()[:70]}')
sys.exit(1 if bad else 0)

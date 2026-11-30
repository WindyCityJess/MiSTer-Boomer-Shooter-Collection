"""turok-port on the MiSTer (2026-11-29): the MiSTer backend wired into the port. Idempotent.

  port/fast3d/gfx_soft.cpp/.h, gfx_mister.cpp/.h   copied in from this folder (the software rasterizer and
                                                   the hybrid-core window manager)
  port/src/turok_gfx.c                             GFX_USE_MISTER: TUROK_WM gfx_mister, TUROK_RAPI gfx_soft_api
  port/src/audio.c                                 the SDL audio sink also under GFX_USE_MISTER
usage: patch_turok_mister.py <turok-port tree>"""
import os, shutil, sys

root = sys.argv[1]
here = os.path.dirname(os.path.abspath(__file__))

def edit(rel, pairs):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
    for old, new, count in pairs:
        if new in s and (count != 'all' or old not in s): continue
        if count == 'all':
            assert old in s, (rel, old[:60])
            s = s.replace(old, new); n += 1
        else:
            assert s.count(old) == 1, (rel, old[:70], s.count(old))
            s = s.replace(old, new); n += 1
    if n: open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched' if n else 'already')

for f in ('gfx_soft.cpp', 'gfx_soft.h', 'gfx_mister.cpp', 'gfx_mister.h'):
    src = os.path.join(here, f); dst = os.path.join(root, 'port', 'fast3d', f)
    if not os.path.exists(dst) or open(src, 'rb').read() != open(dst, 'rb').read():
        shutil.copyfile(src, dst); print('port/fast3d/' + f, 'copied')
    else:
        print('port/fast3d/' + f, 'same')

edit('port/src/turok_gfx.c', [
    ('#elif defined(GFX_USE_EGL)\n',
     '#elif defined(GFX_USE_MISTER)\n'
     '#include "gfx_mister.h"      /* MiSTer hybrid core: the hybrid SDL2 window surface + its joystick */\n'
     '#include "gfx_soft.h"        /* the software rasterizer (no GPU on the MiSTer) */\n'
     '#define TUROK_WM         gfx_mister\n'
     '#define TUROK_RAPI       gfx_soft_api\n'
     '#define TUROK_SAVEPNG(p) gfx_soft_save_ppm(p)\n'
     '#elif defined(GFX_USE_EGL)\n', 1),
])
edit('port/src/audio.c', [
    ('#if defined(GFX_USE_SDL2)\n', '#if defined(GFX_USE_SDL2) || defined(GFX_USE_MISTER)\n', 'all'),
])

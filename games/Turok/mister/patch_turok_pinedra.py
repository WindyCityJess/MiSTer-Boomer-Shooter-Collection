"""turok-port on the Pinedra GPU core (2026-12-07): the Pinedra backend wired into a COPY of the port tree
(tools/build_pinedra.sh makes the copy; the hybrid build's tree is never touched). Idempotent.

  port/fast3d/gfx_pinedra.cpp/.h, gfx_pinedra_wm.cpp   copied in from this folder (the fixed-function GL
                                                       renderer and the SDL2 GL window manager)
  port/src/turok_gfx.c                                 GFX_USE_PINEDRA: TUROK_WM gfx_pinedra_wm,
                                                       TUROK_RAPI gfx_pinedra_api
  port/src/audio.c                                     the SDL audio sink also under GFX_USE_PINEDRA
Run after patch_turok_mister.py (it adds the GFX_USE_MISTER branch this one goes in front of).
usage: patch_turok_pinedra.py <turok-port tree copy>"""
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

for f in ('gfx_pinedra.cpp', 'gfx_pinedra.h', 'gfx_pinedra_wm.cpp'):
    src = os.path.join(here, f); dst = os.path.join(root, 'port', 'fast3d', f)
    if not os.path.exists(dst) or open(src, 'rb').read() != open(dst, 'rb').read():
        shutil.copyfile(src, dst); print('port/fast3d/' + f, 'copied')
    else:
        print('port/fast3d/' + f, 'same')

edit('port/src/turok_gfx.c', [
    ('#elif defined(GFX_USE_MISTER)\n',
     '#elif defined(GFX_USE_PINEDRA)\n'
     '#include "gfx_pinedra.h"     /* the Pinedra GPU core: fixed-function GL 1.4 through its SDL2 */\n'
     '#define TUROK_WM         gfx_pinedra_wm\n'
     '#define TUROK_RAPI       gfx_pinedra_api\n'
     '#define TUROK_SAVEPNG(p) gfx_pinedra_save_ppm(p)\n'
     '#elif defined(GFX_USE_MISTER)\n', 1),
])
edit('port/src/audio.c', [
    ('#if defined(GFX_USE_SDL2) || defined(GFX_USE_MISTER)\n',
     '#if defined(GFX_USE_SDL2) || defined(GFX_USE_MISTER) || defined(GFX_USE_PINEDRA)\n', 'all'),
])

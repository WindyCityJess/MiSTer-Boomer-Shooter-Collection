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

# The pad's A and B in the menus only (2026-12-02): gfx_mister.cpp asserts the raw N64 A / B while a menu is
# up or the game is not in play, and backs out with g_turok_menu_cancel as the 3DS does. The 3DS-only menu
# predicate and the two menu-cancel consumers become port-wide (the PC SDL2 backend never sets the flag).
edit('src/PR/tengine/tengine.c', [
    ('#ifdef PLATFORM_3DS\n/* 3DS: is any pause/options/load menu on screen?',
     '#ifdef PLATFORM_PORT\n/* 3DS and MiSTer: is any pause/options/load menu on screen?', 1),
    ('''	return (pApp->m_Pause.m_Mode != PAUSE_NULL) || pApp->m_bOptions || pApp->m_bLoad;
}
#endif
''', '''	return (pApp->m_Pause.m_Mode != PAUSE_NULL) || pApp->m_bOptions || pApp->m_bLoad;
}
/* MiSTer (gfx_mister.cpp): whether the pad's A / B are the menu's confirm / back now: a menu is up, or the
 * game is not in play (title, gamepak, game over, credits...). In play they would be Turok's next / previous
 * weapon (tcontrol.c SelectWeaponNext / Prev), which the pad's bound actions cover. */
int turokMenuInputWanted(void)
{
	CEngineApp *pApp = GetApp();
	if (!pApp) return 1;
	return turokMenuActive() || pApp->m_Mode != MODE_GAME;
}
#endif
''', 1),
])
edit('src/PR/tengine/pause.c', [
    ('#ifdef PLATFORM_3DS\n		/* 3DS: B (cancel) from the in-game pause menu backs out = resume the game.',
     '#ifdef PLATFORM_PORT\n		/* 3DS and MiSTer: B (cancel) from the in-game pause menu backs out = resume the game.', 1),
])
edit('src/PR/tengine/options.c', [
    ('#ifdef PLATFORM_3DS\n		/* 3DS: B (cancel) backs out of the options screen',
     '#ifdef PLATFORM_PORT\n		/* 3DS and MiSTer: B (cancel) backs out of the options screen', 1),
])

# No "quit game" in the pause menu on the MiSTer (Jess, 2026-12-02: no End Game / Quit in a running game's menu;
# leaving is the OSD's Reset or another core): the PC port's item, under PLATFORM_PORT, is left out when the
# build defines TUROK_MISTER (tools/build_mister.sh, GAME_D). The enum, the text and the case go together.
edit('src/PR/tengine/pause.h', [
    ('#ifdef PLATFORM_PORT\n	PAUSE_QUIT,',
     '#if defined(PLATFORM_PORT) && !defined(TUROK_MISTER) /* MiSTer: no quit item (WindyCityJess, 2026-12-02) */\n	PAUSE_QUIT,', 1),
])
edit('src/PR/tengine/pause.c', [
    ('#ifdef PLATFORM_PORT\nstatic char	text_quit[]',
     '#if defined(PLATFORM_PORT) && !defined(TUROK_MISTER)\nstatic char	text_quit[]', 1),
    ('#ifdef PLATFORM_PORT\n	text_quit,\n#endif',
     '#if defined(PLATFORM_PORT) && !defined(TUROK_MISTER)\n	text_quit,\n#endif', 1),
    ('#ifdef PLATFORM_PORT\n				case PAUSE_QUIT:',
     '#if defined(PLATFORM_PORT) && !defined(TUROK_MISTER)\n				case PAUSE_QUIT:', 1),
])

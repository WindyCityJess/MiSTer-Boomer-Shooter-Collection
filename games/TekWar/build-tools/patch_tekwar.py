"""MiSTer: the hooks in JonoF's TekWar (src/tekgame.c) for the hybrid core.

The game runs in the launcher's folder (its data, settings and saved games
there), prints to the launcher's log, takes its screen mode from the core's
OSD, and checks its data with the core's logo screen (MH_PickGame()) before
the engine loads it.
usage: patch_tekwar.py <jftekwar>
"""
import os, sys

root = sys.argv[1]
p = os.path.join(root, 'src/tekgame.c')
s = open(p, encoding='utf-8', errors='replace').read()

def rep(old, new, what):
    global s
    if new in s:
        return
    assert s.count(old) == 1, f'{what}: {s.count(old)}'
    s = s.replace(old, new)

rep('''#include "tekwar.h"
''', '''#include "tekwar.h"
#ifdef MISTER_HYBRID
#include "mister_port.h"
#endif
''', 'include')

rep('''     if (access("user_profiles_disabled", F_OK) == 0) {
          char cwd[BMAX_PATH+1];
''', '''#ifdef MISTER_HYBRID
     // MiSTer: the game data, the settings and the saved games are all in
     // the folder the launcher starts the game in
     if (1) {
          char cwd[BMAX_PATH+1];
#else
     if (access("user_profiles_disabled", F_OK) == 0) {
          char cwd[BMAX_PATH+1];
#endif
''', 'cwd')

rep('''     buildsetlogfile("tekwar.log");
''', '''#ifdef MISTER_HYBRID
     MiSTer_Init(); // the launcher keeps what the game prints
#else
     buildsetlogfile("tekwar.log");
#endif
''', 'log')

rep('''     lm("initgroupfile");
     initgroupfile("stuff.dat");
''', '''#ifdef MISTER_HYBRID
     // MiSTer: the screen of the core, and its data check with the logo
     fullscreen = 0;
     xdimgame = MiSTer_ScreenWidth();
     ydimgame = MiSTer_ScreenHeight();
     bppgame = 8;
     MiSTer_Loading();
     MiSTer_PickGame();
#endif
     lm("initgroupfile");
     initgroupfile("stuff.dat");
''', 'pick')

open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('patched')

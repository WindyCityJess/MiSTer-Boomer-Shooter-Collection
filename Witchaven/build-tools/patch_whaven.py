"""MiSTer: the hooks in JonoF's Witchaven (src/whaven.c) for the hybrid core,
as patch_tekwar.py does for TekWar.
usage: patch_whaven.py <jfwhaven>
"""
import os, sys

root = sys.argv[1]
p = os.path.join(root, 'src/whaven.c')
s = open(p, encoding='utf-8', errors='replace').read()

def rep(old, new, what):
    global s
    if new in s:
        return
    assert s.count(old) == 1, f'{what}: {s.count(old)}'
    s = s.replace(old, new)

rep('''int app_main(int argc,const char * const argv[]) {
''', '''#ifdef MISTER_HYBRID
#include "mister_port.h"
#endif

int app_main(int argc,const char * const argv[]) {
''', 'include')

rep('''    if (access("user_profiles_disabled", F_OK) == 0) {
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

rep('''    buildsetlogfile("whaven.log");
''', '''#ifdef MISTER_HYBRID
    MiSTer_Init(); // the launcher keeps what the game prints
#else
    buildsetlogfile("whaven.log");
#endif
''', 'log')

rep('''    loadsetup("whaven.ini");
''', '''    loadsetup("whaven.ini");
#ifdef MISTER_HYBRID
    // MiSTer: the screen of the core, and its data check with the logo
    fullscreen = 0;
    xdimgame = MiSTer_ScreenWidth();
    ydimgame = MiSTer_ScreenHeight();
    bppgame = 8;
    MiSTer_Loading();
    MiSTer_PickGame();
#endif
''', 'pick')

open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('patched')

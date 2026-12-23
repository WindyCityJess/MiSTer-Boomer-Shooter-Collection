"""Corridor 8 on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-23): the game leaves when it is told
to.

When another core is loaded, the hybrid SDL video driver sees the core gone and sends SDL's quit event
(SDL_mistervideo.c, MH_CheckAlive), and danik_hybrid_ports.sh sends SIGTERM, which SDL turns into the same event,
and SIGKILL two seconds later. The engine layer sets quitevent on that event (jfbuild/src/sdlayer2.c), but the game
never read it: it played on until it was killed, and its launcher with it, before the launcher had copied the
run log to logs/dnk/jfSW_CORR8/ on the SD card. The control settings, which the game writes on its way out
(writeControlConfigs() in crash()), were not written either.

Every frame and every waiting loop of the game calls handleevents() (c8_nextpage(), KBD_keyPressed(),
GFX_waitFade(), the mission report). icorp.h, which every module includes, now names a wrapper for it: the wrapper
runs the engine's handleevents() and, once quitevent is set and the game is running (gameModeFlag), the game's own
way out, crash("normal shutdown"), which is what follows gameMain() when QUIT is chosen in the title menu: the
control settings written, shutdown(), exit. Under MISTER_HYBRID only. Idempotent. Run it before
patch_c8rename.py, like the other patches.
usage: patch_c8exit.py <jfcorr8 tree>"""
import os, sys

root = sys.argv[1]
MARK = 'patch_c8exit.py'

HEADER = '''
#ifdef MISTER_HYBRID
// MiSTer: the game leaves on the engine's quit event: another core was loaded, or SIGTERM (patch_c8exit.py, 2026-12-23)
int mister_handleevents(void);
#define handleevents mister_handleevents
#endif
'''

WRAPPER = '''
#ifdef MISTER_HYBRID
// MiSTer (patch_c8exit.py, 2026-12-23): every handleevents() of the game comes through here (icorp.h). On the
// engine's quit event (the hybrid SDL driver sends it when the core is gone, SDL on a SIGTERM) the game takes its
// own way out, the crash("normal shutdown") that follows gameMain() when QUIT is chosen in the title menu: the
// control settings written, shutdown(), exit. Before, nothing read quitevent: the game ran on until the
// launcher's SIGKILL, and the run log never reached the SD card.
#undef handleevents
extern int handleevents(void);
void crash(char *fmt,...);
int mister_handleevents(void)
{
    static int leaving;
    int r = handleevents();

    if (quitevent && !leaving && gameModeFlag) {
        leaving = 1;
        buildprintf("mister: quit event (another core was loaded, or SIGTERM): saving the settings and leaving\\n");
        crash("normal shutdown");
        exit(0);
    }
    return r;
}
#endif
'''

def patch(rel, text):
    p = os.path.join(root, rel)
    s = open(p, encoding='latin1', newline='').read()
    if MARK in s:
        print(rel, 'already')
        return
    nl = '\r\n' if '\r\n' in s else '\n'
    if not s.endswith(nl):
        s += nl
    open(p, 'w', encoding='latin1', newline='').write(s + text.replace('\n', nl))
    print(rel, 'patched')

h = open(os.path.join(root, 'src/icorp.h'), encoding='latin1').read()
assert '#include "baselayer.h"' in h and '#include "c8port.h"' in h, 'icorp.h is not as expected'
c = open(os.path.join(root, 'src/c8port.c'), encoding='latin1').read()
assert '#include "icorp.h"' in c and 'void c8_nextpage(void) {' in c, 'c8port.c is not as expected'
eng = [f for f in ('corr7eng.c', 'corr8eng.c') if os.path.exists(os.path.join(root, 'src', f))]
assert eng and 'crash("normal shutdown");' in open(os.path.join(root, 'src', eng[0]), encoding='latin1').read(), 'the game\'s normal shutdown is not where it was'
patch('src/icorp.h', HEADER)
patch('src/c8port.c', WRAPPER)

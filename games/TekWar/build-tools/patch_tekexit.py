"""TekWar on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-23): the game leaves when it is told to.

When another core is loaded, the hybrid SDL video driver sees the core gone and sends SDL's quit event
(SDL_mistervideo.c, MH_CheckAlive), and danik_hybrid_ports.sh sends SIGTERM, which SDL turns into the same event,
and SIGKILL two seconds later. The engine layer sets quitevent on that event (jfbuild/src/sdlayer2.c). JonoF's port
reads it in the mission choice and on the copyright screen only; in a mission and in the films nothing did, so
the game played on until it was killed, and its launcher with it, before the launcher had copied the run log to
logs/dnk/jfSW_TEKWAR/ on the SD card. tekwar.ini, which the game writes only on its way out, was not written
either.

tekwar.h, which the modules with a handleevents() call include, now names a wrapper for it: the wrapper runs the
engine's handleevents() and, once quitevent is set, the steps the game takes at its own end (app_main's
"gameends:" without the copyright screen; the same list as crashgame()): music off, sound, timer, input and
engine closed, tekwar.ini written, exit. Under MISTER_HYBRID only. Idempotent.
usage: patch_tekexit.py <jftekwar tree>"""
import os, sys

root = sys.argv[1]
MARK = 'patch_tekexit.py'

HEADER = '''
#ifdef MISTER_HYBRID
// MiSTer: the game leaves on the engine's quit event: another core was loaded, or SIGTERM (patch_tekexit.py, 2026-12-23)
int mister_handleevents(void);
#define handleevents mister_handleevents
#endif
'''

WRAPPER = '''
#ifdef MISTER_HYBRID
// MiSTer (patch_tekexit.py, 2026-12-23): every handleevents() of the game comes through here (tekwar.h). On the
// engine's quit event (the hybrid SDL driver sends it when the core is gone, SDL on a SIGTERM) the game takes the
// steps of its own end (app_main's "gameends:" without the copyright screen, the list crashgame() has too):
// tekwar.ini written, sound and engine closed, exit. Before, a mission and the films did not read quitevent: the
// game ran on until the launcher's SIGKILL, and the run log never reached the SD card.
#undef handleevents
extern int handleevents(void);
int mister_handleevents(void)
{
    static int leaving;
    int r = handleevents();

    if (quitevent && !leaving) {
        leaving = 1;
        buildprintf("mister: quit event (another core was loaded, or SIGTERM): saving the settings and leaving\\n");
        musicoff();
        sendlogoff();
        uninitmultiplayers();
        uninitsb();
        cduninit();
        uninittimer();
        uninitinput();
        uninitengine();
        uninitgroupfile();
        teksavesetup();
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

h = open(os.path.join(root, 'src/tekwar.h'), encoding='latin1').read()
assert 'void teksavesetup(void);' in h and 'void crashgame(char *s,...);' in h, 'tekwar.h is not as expected'
c = open(os.path.join(root, 'src/tekgame.c'), encoding='latin1').read()
assert '#include "tekwar.h"' in c and '\ngameends:' in c and 'teksavesetup();' in c, 'tekgame.c is not as expected'
# every module that calls handleevents() must see the wrapper's name
for f in sorted(os.listdir(os.path.join(root, 'src'))):
    if f.endswith('.c'):
        t = open(os.path.join(root, 'src', f), encoding='latin1').read()
        assert 'handleevents(' not in t or '#include "tekwar.h"' in t, f + ' calls handleevents() without tekwar.h'
patch('src/tekwar.h', HEADER)
patch('src/tekgame.c', WRAPPER)

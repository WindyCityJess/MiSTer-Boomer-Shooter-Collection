"""Witchaven II on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-23): the game leaves when it is
told to.

When another core is loaded, the hybrid SDL video driver sees the core gone and sends SDL's quit event
(SDL_mistervideo.c, MH_CheckAlive), and danik_hybrid_ports.sh sends SIGTERM, which SDL turns into the same event,
and SIGKILL two seconds later. The engine layer sets quitevent on that event (jfbuild/src/sdlayer2.c), but the game
never read it: it played on until it was killed, and its launcher with it, before the launcher had copied the
run log to logs/dnk/jfSW_WHAVEN2/ on the SD card. pref.dat, which the game writes only on its way out, was not
written either.

Every frame and every waiting loop of the game calls handleevents() (most through wh2_nextpage()). icorp.h, which
every module includes, now names a wrapper for it, the way it already makes nextpage() the port's own: the
wrapper runs the engine's handleevents() and, once quitevent is set, the game's own way out, shutdowngame()
(pref.dat written, sound and engine closed, exit), as Quit in the menu does. Under MISTER_HYBRID only. Idempotent.
usage: patch_wh2exit.py <jfwhaven2 tree>"""
import os, sys

root = sys.argv[1]
MARK = 'patch_wh2exit.py'

HEADER = '''
#ifdef MISTER_HYBRID
// MiSTer: the game leaves on the engine's quit event: another core was loaded, or SIGTERM (patch_wh2exit.py, 2026-12-23)
int mister_handleevents(void);
#define handleevents mister_handleevents
#endif
'''

WRAPPER = '''
#ifdef MISTER_HYBRID
// MiSTer (patch_wh2exit.py, 2026-12-23): every handleevents() of the game comes through here (icorp.h). On the
// engine's quit event (the hybrid SDL driver sends it when the core is gone, SDL on a SIGTERM) the game takes its
// own way out, as Quit in the menu does: pref.dat written, sound and engine closed, exit. Before, nothing read
// quitevent: the game ran on until the launcher's SIGKILL, and the run log never reached the SD card.
#undef handleevents
extern int handleevents(void);
int mister_handleevents(void)
{
    static int leaving;
    int r = handleevents();

    if (quitevent && !leaving) {
        leaving = 1;
        buildprintf("mister: quit event (another core was loaded, or SIGTERM): saving the settings and leaving\\n");
        shutdowngame();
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
assert '#include "baselayer.h"' in h and 'void shutdowngame(void);' in h, 'icorp.h is not as expected'
c = open(os.path.join(root, 'src/whaven.c'), encoding='latin1').read()
assert '#include "icorp.h"' in c and '\nvoid shutdowngame(void) {' in c and 'writepref();' in c, 'whaven.c is not as expected'
patch('src/icorp.h', HEADER)
patch('src/whaven.c', WRAPPER)

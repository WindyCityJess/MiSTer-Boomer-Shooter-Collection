"""EDuke32 MiSTer (WindyCityJess, written with AI assistance, 2026-12-04; the perf goal): the game tic's phases in the
CON profiler's line. Electric Highways' tic takes 18 ms of which the CON actors are 6 (the "mister con:" line of
patch_conprofile.py), so the rest of G_MoveWorld is timed too, phase by phase, and appended to that line every 2 s:
  ...; world 2 s: pre 12 zombie 3 weapons 1 transports 0 players 2 fallers 0 misc 40 actors 180 effectors 9 standables 2 events 1 sectors 0 fx 1 ms
(ms over the 2 s, inclusive of the CON code run inside each phase). Only with MISTER_HYBRID_CONPROFILE=1, as the rest.
usage: patch_worldprofile.py <eduke32 tree>  (idempotent; after patch_conprofile.py)"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel); s = open(p, encoding='utf-8', newline='').read(); crlf = '\r\n' in s; n = 0
    for old, new in pairs:
        if crlf: old, new = old.replace('\n', '\r\n'), new.replace('\n', '\r\n')
        if new in s: continue
        assert s.count(old) == 1, f'{rel}: {old[:70]!r} x{s.count(old)}'
        s = s.replace(old, new); n += 1
    if n: open(p, 'w', encoding='utf-8', newline='').write(s)
    print(rel, 'patched' if n else 'already')

PHASES = ['pre', 'zombie', 'weapons', 'transports', 'players', 'fallers', 'misc', 'actors', 'effectors', 'standables', 'events', 'sectors', 'fx', 'aexec', 'vmmove', 'serve']

# the accumulators live in gameexec.cpp next to the CON profiler and are printed from its log function
edit('source/duke3d/src/gameexec.cpp', [
    ('''static int     misterConProfile = -1;
''', '''static int     misterConProfile = -1;
// the phases of G_MoveWorld (actors.cpp), ms over the 2 s: patch_worldprofile.py (2026-12-04)
double         misterWorldMs[16];
static const char *const misterWorldNames[16] = { %s };
''' % ', '.join('"%s"' % n for n in PHASES)),
    ('''    Bsnprintf(buf + len, sizeof(buf) - len, "; update avg %.1f ms, frame %.1f ms", updateMs, frameMs);
''', '''    len += Bsnprintf(buf + len, sizeof(buf) - len, "; update avg %.1f ms, frame %.1f ms", updateMs, frameMs);
    len += Bsnprintf(buf + len, sizeof(buf) - len, "; world 2 s:");
    for (int i = 0; i < 16 && len < (int)sizeof(buf) - 24; i++)
        len += Bsnprintf(buf + len, sizeof(buf) - len, " %s %.0f", misterWorldNames[i], misterWorldMs[i]);
    len += Bsnprintf(buf + len, sizeof(buf) - len, " ms");
    Bmemset(misterWorldMs, 0, sizeof(misterWorldMs));
'''),
])

# the phase stamps in G_MoveWorld: a running clock, each stamp adds the time since the last to its phase
STAMP = '''#ifdef MISTER_HYBRID
    MISTER_WORLD_STAMP(%d);
#endif
'''
edit('source/duke3d/src/actors.cpp', [
    ('''#include "screens.h"
''', '''#include "screens.h"
#ifdef MISTER_HYBRID
// the tic's phases for the CON profiler's line (patch_worldprofile.py, 2026-12-04)
extern double misterWorldMs[16];
static double misterWorldT;
static int    misterWorldOn;
#define MISTER_WORLD_STAMP(i) do { if (misterWorldOn) { double const t_ = timerGetFractionalTicks(); misterWorldMs[i] += t_ - misterWorldT; misterWorldT = t_; } } while (0)
#endif
'''),
    ('''void G_MoveWorld(void)
{
''', '''void G_MoveWorld(void)
{
#ifdef MISTER_HYBRID
    misterWorldOn = getenv("MISTER_HYBRID_CONPROFILE") && atoi(getenv("MISTER_HYBRID_CONPROFILE"));
    if (misterWorldOn) misterWorldT = timerGetFractionalTicks();
#endif
'''),
    ('''    G_RecordOldSpritePos();
    MISTER_RENDER_POLL();
    MISTER_TRACE(mainWorldPhase, 1);
''', '''    G_RecordOldSpritePos();
    MISTER_RENDER_POLL();
    MISTER_TRACE(mainWorldPhase, 1);
''' + STAMP % 0),
    ('''        G_MoveZombieActors();  //ST 2
    }
''', '''        G_MoveZombieActors();  //ST 2
    }
''' + STAMP % 1),
    ('''        G_MoveWeapons();  //ST 4
    }
''', '''        G_MoveWeapons();  //ST 4
    }
''' + STAMP % 2),
    ('''        G_MoveTransports();  //ST 9
    }
''', '''        G_MoveTransports();  //ST 9
    }
''' + STAMP % 3),
    ('''        G_MovePlayers();  //ST 10
    }
''', '''        G_MovePlayers();  //ST 10
    }
''' + STAMP % 4),
    ('''        G_MoveFallers();  //ST 12
    }
''', '''        G_MoveFallers();  //ST 12
    }
''' + STAMP % 5),
    ('''        G_MoveMisc();  //ST 5
    }
''', '''        G_MoveMisc();  //ST 5
    }
''' + STAMP % 6),
    ('''        G_MoveActors();  //ST 1
    }
''', '''        G_MoveActors();  //ST 1
    }
''' + STAMP % 7),
    ('''        G_MoveEffectors();  //ST 3
    }
''', '''        G_MoveEffectors();  //ST 3
    }
''' + STAMP % 8),
    ('''        G_MoveStandables();  //ST 6
    }
''', '''        G_MoveStandables();  //ST 6
    }
''' + STAMP % 9),
    ('''    G_DoEventGame(EVENT_GAME);

    G_RefreshLights();
    G_DoSectorAnimations();
''', '''    G_DoEventGame(EVENT_GAME);
''' + STAMP % 10 + '''
    G_RefreshLights();
    G_DoSectorAnimations();
''' + STAMP % 11),
    ('''        G_MoveFX();  //ST 11
    }
''', '''        G_MoveFX();  //ST 11
    }
''' + STAMP % 12),
    ('''            int const playerNum = A_FindPlayer(pSprite, &playerDist);
            A_Execute(spriteNum, playerNum, playerDist);
        }
next_sprite:
        A_MaybeAwakenBadGuys(spriteNum);
''', '''            int const playerNum = A_FindPlayer(pSprite, &playerDist);
#ifdef MISTER_HYBRID
            double const misterTa = misterWorldOn ? timerGetFractionalTicks() : 0;
#endif
            A_Execute(spriteNum, playerNum, playerDist);
#ifdef MISTER_HYBRID
            if (misterWorldOn) misterWorldMs[13] += timerGetFractionalTicks() - misterTa;
#endif
        }
next_sprite:
        A_MaybeAwakenBadGuys(spriteNum);
'''),
])
edit('source/duke3d/src/gameexec.cpp', [
    ('''    if ((vm.flags & VM_KILL) == 0)
    {
        VM_Move();
''', '''    if ((vm.flags & VM_KILL) == 0)
    {
#ifdef MISTER_HYBRID
        double const misterTm = MiSTer_ConProfile() ? timerGetFractionalTicks() : 0;
#endif
        VM_Move();
#ifdef MISTER_HYBRID
        if (MiSTer_ConProfile()) { double const dt_ = timerGetFractionalTicks() - misterTm; misterWorldMs[14] += dt_; misterMoveMs[vm.pSprite->picnum] += dt_; misterMoveCalls[vm.pSprite->picnum]++; }
#endif
'''),
    # the actors whose VM_Move (the engine's movement) cost the most, after the world phases
    ('''    len += Bsnprintf(buf + len, sizeof(buf) - len, " ms");
    Bmemset(misterWorldMs, 0, sizeof(misterWorldMs));
''', '''    len += Bsnprintf(buf + len, sizeof(buf) - len, " ms");
    Bmemset(misterWorldMs, 0, sizeof(misterWorldMs));
    len += Bsnprintf(buf + len, sizeof(buf) - len, "; moves:");
    for (int n = 0; n < 5 && len < (int)sizeof(buf) - 40; n++)
    {
        int best = -1;
        for (int i = 0; i < MAXTILES; i++)
            if (misterMoveMs[i] > 0 && (best < 0 || misterMoveMs[i] > misterMoveMs[best]))
                best = i;
        if (best < 0)
            break;
        len += Bsnprintf(buf + len, sizeof(buf) - len, " (%d) %.0f ms/%d", best, misterMoveMs[best], misterMoveCalls[best]);
        misterMoveMs[best] = 0;
    }
    Bmemset(misterMoveMs, 0, sizeof(misterMoveMs));
    Bmemset(misterMoveCalls, 0, sizeof(misterMoveCalls));
'''),
    ('''double         misterWorldMs[16];
''', '''double         misterWorldMs[16];
static double  misterMoveMs[MAXTILES];     // VM_Move per tile (the engine's movement of each actor kind)
static int32_t misterMoveCalls[MAXTILES];
'''),
])
# the render thread's calls served on the game thread (MiSTer_RenderPoll): how much of the tic they take
edit('source/duke3d/src/mister_port.cpp', [
    ('''void MiSTer_RenderPoll(void)
{
    if (!renderWanted)
        return;
    pthread_mutex_lock(&renderLock);
    if (renderWanted)
        RenderServe();
    pthread_mutex_unlock(&renderLock);
}''', '''void MiSTer_RenderPoll(void)
{
    if (!renderWanted)
        return;
    // the time serving the render thread, for the CON profiler's world line (patch_worldprofile.py, 2026-12-04)
    extern double misterWorldMs[16];
    static int serveTimed = -1;
    if (serveTimed < 0) serveTimed = getenv("MISTER_HYBRID_CONPROFILE") && atoi(getenv("MISTER_HYBRID_CONPROFILE"));
    double const t0 = serveTimed ? timerGetFractionalTicks() : 0;
    pthread_mutex_lock(&renderLock);
    if (renderWanted)
        RenderServe();
    pthread_mutex_unlock(&renderLock);
    if (serveTimed) misterWorldMs[15] += timerGetFractionalTicks() - t0;
}'''),
])
print('world profiler OK')

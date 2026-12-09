"""EDuke32 MiSTer (2026-11-18 16:00): a CON profiler for the slowdowns (Jess: "AWOL
large slowdown with 4 enemies in a room"). MISTER_HYBRID_CONPROFILE=1 in the set's
eduke32_env.sh logs every 2 s the actors (by tile label) and the events whose CON
code took the most time, inclusive (an event run from an actor's code counts for
both), with the game's average update time and the last frame time:
  mister con: 2 s: actors 812 ms: INSURGENT(5100) 600 ms/240 ...; events 90 ms: EVENT_GAME 60 ms/4800 ...; update avg 27.1 ms, frame 41.0 ms
usage: patch_conprofile.py <eduke32 tree>  (idempotent)"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel); s = open(p, encoding='utf-8', newline='').read(); crlf = '\r\n' in s
    for old, new in pairs:
        if crlf: old, new = old.replace('\n', '\r\n'), new.replace('\n', '\r\n')
        if new in s: continue
        assert s.count(old) == 1, f'{rel}: {old[:70]!r} x{s.count(old)}'
        s = s.replace(old, new)
    open(p, 'w', encoding='utf-8', newline='').write(s); print('patched', rel)

PROFILER = '''#ifdef MISTER_HYBRID
// MISTER_HYBRID_CONPROFILE=1: every 2 s the log gets the actors and the events whose
// CON code took the most time (inclusive: an event run from an actor's code counts for
// both), with the game's average update time and the last frame time. For the
// slowdowns ("AWOL: large slowdown with 4 enemies in a room", 2026-11-18).
static double  misterActorMs[MAXTILES];
static int32_t misterActorCalls[MAXTILES];
static double  misterEventMs[MAXEVENTS];
static int32_t misterEventCalls[MAXEVENTS];
static int     misterConProfile = -1;

static inline int MiSTer_ConProfile(void)
{
    if (misterConProfile < 0)
        misterConProfile = getenv("MISTER_HYBRID_CONPROFILE") ? atoi(getenv("MISTER_HYBRID_CONPROFILE")) : 0;
    return misterConProfile;
}

void MiSTer_ConProfileLog(double updateMs, double frameMs)
{
    if (!MiSTer_ConProfile())
        return;
    static uint32_t last;
    uint32_t const now = timerGetTicks();
    if (now - last < 2000)
        return;
    last = now;

    char buf[1536];
    int len = 0;
    double total = 0;
    for (int i = 0; i < MAXTILES; i++)
        total += misterActorMs[i];
    len += Bsnprintf(buf + len, sizeof(buf) - len, "mister con: 2 s: actors %.0f ms:", total);
    for (int n = 0; n < 8 && len < (int)sizeof(buf) - 64; n++)
    {
        int best = -1;
        for (int i = 0; i < MAXTILES; i++)
            if (misterActorMs[i] > 0 && (best < 0 || misterActorMs[i] > misterActorMs[best]))
                best = i;
        if (best < 0)
            break;
        len += Bsnprintf(buf + len, sizeof(buf) - len, " %s(%d) %.0f ms/%d", g_tileLabels[best] ? g_tileLabels[best] : "?",
                         best, misterActorMs[best], misterActorCalls[best]);
        misterActorMs[best] = 0;
    }
    total = 0;
    for (int i = 0; i < MAXEVENTS; i++)
        total += misterEventMs[i];
    len += Bsnprintf(buf + len, sizeof(buf) - len, "; events %.0f ms:", total);
    for (int n = 0; n < 6 && len < (int)sizeof(buf) - 64; n++)
    {
        int best = -1;
        for (int i = 0; i < MAXEVENTS; i++)
            if (misterEventMs[i] > 0 && (best < 0 || misterEventMs[i] > misterEventMs[best]))
                best = i;
        if (best < 0)
            break;
        len += Bsnprintf(buf + len, sizeof(buf) - len, " %s %.0f ms/%d", EventNames[best], misterEventMs[best], misterEventCalls[best]);
        misterEventMs[best] = 0;
    }
    Bsnprintf(buf + len, sizeof(buf) - len, "; update avg %.1f ms, frame %.1f ms", updateMs, frameMs);
    LOG_F(INFO, "%s", buf);
    Bmemset(misterActorMs, 0, sizeof(misterActorMs));
    Bmemset(misterActorCalls, 0, sizeof(misterActorCalls));
    Bmemset(misterEventMs, 0, sizeof(misterEventMs));
    Bmemset(misterEventCalls, 0, sizeof(misterEventCalls));
}
#endif

'''

edit('source/duke3d/src/gameexec.cpp', [
    ('''// verification that the event actually exists happens elsewhere
static FORCE_INLINE int32_t VM_EventInlineInternal__(''', PROFILER + '''// verification that the event actually exists happens elsewhere
static FORCE_INLINE int32_t VM_EventInlineInternal__('''),
    ('''    if ((unsigned)playerNum >= (unsigned)g_mostConcurrentPlayers)
        vm.pPlayer = g_player[0].ps;

    VM_Execute(true);
    vm.flags &= ~VM_TERMINATE;

    if (vm.flags & VM_KILL)
        VM_DeleteSprite(vm.spriteNum, vm.playerNum);
''', '''    if ((unsigned)playerNum >= (unsigned)g_mostConcurrentPlayers)
        vm.pPlayer = g_player[0].ps;

#ifdef MISTER_HYBRID
    double const misterT0 = MiSTer_ConProfile() ? timerGetFractionalTicks() : 0;
#endif
    VM_Execute(true);
#ifdef MISTER_HYBRID
    if (MiSTer_ConProfile())
    {
        misterEventMs[eventNum] += timerGetFractionalTicks() - misterT0;
        misterEventCalls[eventNum]++;
    }
#endif
    vm.flags &= ~VM_TERMINATE;

    if (vm.flags & VM_KILL)
        VM_DeleteSprite(vm.spriteNum, vm.playerNum);
'''),
    ('''    insptr = 4 + (g_tile[vm.pSprite->picnum].execPtr);
    VM_Execute(true);
    vm.flags &= ~VM_TERMINATE;
    insptr = NULL;
''', '''    insptr = 4 + (g_tile[vm.pSprite->picnum].execPtr);
#ifdef MISTER_HYBRID
    int const    misterPic = vm.pSprite->picnum;
    double const misterT0  = MiSTer_ConProfile() ? timerGetFractionalTicks() : 0;
#endif
    VM_Execute(true);
#ifdef MISTER_HYBRID
    if (MiSTer_ConProfile())
    {
        misterActorMs[misterPic] += timerGetFractionalTicks() - misterT0;
        misterActorCalls[misterPic]++;
    }
#endif
    vm.flags &= ~VM_TERMINATE;
    insptr = NULL;
'''),
])

edit('source/duke3d/src/game.cpp', [
    ('''        g_gameUpdateAndDrawTime = g_gameUpdateTime + (double)g_lastFrameDuration * 1000.0 / (double)timerGetNanoTickRate();
''', '''        g_gameUpdateAndDrawTime = g_gameUpdateTime + (double)g_lastFrameDuration * 1000.0 / (double)timerGetNanoTickRate();
#ifdef MISTER_HYBRID
        {
            extern void MiSTer_ConProfileLog(double updateMs, double frameMs);
            MiSTer_ConProfileLog(g_gameUpdateAvgTime, (double)g_lastFrameDuration * 1000.0 / (double)timerGetNanoTickRate());
        }
#endif
'''),
])
print('CON profiler OK')

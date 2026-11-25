"""MiSTer, debugging the renderer's thread: progress markers in a shared file
(/tmp/fury_trace.bin, mmap'd) that survive the game's death, from both
threads: what each was doing when it died. MISTER_HYBRID_CRASHTEST=N makes
the renderer crash on purpose at its Nth view, to check the crash trace.
usage: patch_trace.py <eduke32/source>
"""
import os, sys

root = sys.argv[1]

def load(rel):
    p = os.path.join(root, rel)
    return p, open(p, encoding='utf-8').read()

def save(p, s):
    open(p, 'w', encoding='utf-8', newline='\n').write(s)

def replace_once(s, old, new, what):
    if new in s:
        return s
    assert s.count(old) == 1, f'{what}: expected 1 occurrence, got {s.count(old)}'
    return s.replace(old, new)

# ---- mister_port.h: the trace record ----
p, s = load('duke3d/src/mister_port.h')
s = replace_once(s, '''#define MISTER_RENDER_POLL() MiSTer_RenderPoll()
''', '''#define MISTER_RENDER_POLL() MiSTer_RenderPoll()

// Debugging: what each thread was doing, in /tmp/fury_trace.bin, which
// survives the game's death (od -An -tu4 /tmp/fury_trace.bin)
struct MiSTerTrace
{
    uint32_t mainFrame, mainPhase, mainWorldPhase, mainActor, mainRpcDepth;
    uint32_t renderFrame, renderPhase, renderYaxLevel;
    int32_t  rpcArgs[5];
    uint32_t renderPending, renderBusy, renderWanted;
};
extern MiSTerTrace *misterTrace;
#define MISTER_TRACE(field, value) do { if (misterTrace) misterTrace->field = (value); } while (0)
''', 'trace struct')
s = replace_once(s, '''#define MISTER_RENDER_POLL() ((void)0)
''', '''#define MISTER_RENDER_POLL() ((void)0)
#define MISTER_TRACE(field, value) ((void)0)
''', 'trace stub')
save(p, s)

# ---- mister_port.cpp ----
p, s = load('duke3d/src/mister_port.cpp')
s = replace_once(s, '''static pthread_t renderThread;
static int renderThreadStarted;
''', '''#include <sys/mman.h>
#include <fcntl.h>

MiSTerTrace *misterTrace;

static void TraceOpen(void)
{
    int const fd = open("/tmp/fury_trace.bin", O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (fd < 0)
        return;
    if (ftruncate(fd, 4096) == 0)
    {
        void *m = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        if (m != MAP_FAILED)
            misterTrace = (MiSTerTrace *)m;
    }
    close(fd);
}

static pthread_t renderThread;
static int renderThreadStarted;
''', 'trace open')
s = replace_once(s, '''        int32_t const smooth = renderSmooth;
        pthread_mutex_unlock(&renderLock);
#ifdef MISTER_PROFILE
        uint64_t const t0 = misterProfNow();
#endif
        G_DrawRoomsView(smooth);
''', '''        int32_t const smooth = renderSmooth;
        pthread_mutex_unlock(&renderLock);
#ifdef MISTER_PROFILE
        uint64_t const t0 = misterProfNow();
#endif
        {
            static int views, crashAt = -1;
            if (crashAt < 0)
                crashAt = getenv("MISTER_HYBRID_CRASHTEST") ? atoi(getenv("MISTER_HYBRID_CRASHTEST")) : 0;
            MISTER_TRACE(renderFrame, ++views);
            MISTER_TRACE(renderPhase, 1);
            if (crashAt && views == crashAt)
                *(volatile int *)8 = views;
        }
        G_DrawRoomsView(smooth);
        MISTER_TRACE(renderPhase, 0);
''', 'render trace')
s = replace_once(s, '''    if (!renderThreadStarted)
    {
        CrashTraceInstall();
''', '''    if (!renderThreadStarted)
    {
        TraceOpen();
        CrashTraceInstall();
''', 'trace open call')
s = replace_once(s, '''    memcpy(a, renderArgs, sizeof(a));
    renderWanted = 0;
    pthread_mutex_unlock(&renderLock);
    G_DoSpriteAnimations(a[0], a[1], a[2], a[3], a[4]);
    pthread_mutex_lock(&renderLock);
''', '''    memcpy(a, renderArgs, sizeof(a));
    renderWanted = 0;
    pthread_mutex_unlock(&renderLock);
    if (misterTrace)
    {
        memcpy(misterTrace->rpcArgs, a, sizeof(a));
        misterTrace->mainRpcDepth++;
    }
    G_DoSpriteAnimations(a[0], a[1], a[2], a[3], a[4]);
    MISTER_TRACE(mainRpcDepth, misterTrace->mainRpcDepth - 1);
    pthread_mutex_lock(&renderLock);
''', 'rpc trace')
s = replace_once(s, '''    pthread_mutex_lock(&renderLock);
    while (renderBusy)
    {
        if (renderWanted)
            RenderServe();
        else
            pthread_cond_wait(&renderToGame, &renderLock);
    }
    pthread_mutex_unlock(&renderLock);
}
''', '''    pthread_mutex_lock(&renderLock);
    MISTER_TRACE(mainPhase, 4);
    while (renderBusy)
    {
        if (renderWanted)
            RenderServe();
        else
            pthread_cond_wait(&renderToGame, &renderLock);
    }
    MISTER_TRACE(mainPhase, 5);
    pthread_mutex_unlock(&renderLock);
}
''', 'wait trace')
s = replace_once(s, '''    RenderWorldCopy();
    pthread_mutex_lock(&renderLock);
    renderBusy = 1;
''', '''    MISTER_TRACE(mainPhase, 2);
    RenderWorldCopy();
    MISTER_TRACE(mainPhase, 3);
    pthread_mutex_lock(&renderLock);
    renderBusy = 1;
''', 'kick trace')
s = replace_once(s, '''    renderServed = 0;
    renderWanted = 1;
    pthread_cond_broadcast(&renderToGame);
    while (!renderServed)
        pthread_cond_wait(&gameToRender, &renderLock);
    pthread_mutex_unlock(&renderLock);
''', '''    renderServed = 0;
    renderWanted = 1;
    MISTER_TRACE(renderPhase, 4);
    pthread_cond_broadcast(&renderToGame);
    while (!renderServed)
        pthread_cond_wait(&gameToRender, &renderLock);
    MISTER_TRACE(renderPhase, 5);
    pthread_mutex_unlock(&renderLock);
''', 'rpc wait trace')
save(p, s)

# ---- game.cpp: the view's steps, the main loop's ----
p, s = load('duke3d/src/game.cpp')
s = replace_once(s, '''void G_DrawRoomsView(int32_t smoothRatio)
{
    G_HandleMirror(CAMERA(pos.x), CAMERA(pos.y), CAMERA(pos.z), CAMERA(q16ang), CAMERA(q16horiz), smoothRatio);
    G_ClearGotMirror();
''', '''void G_DrawRoomsView(int32_t smoothRatio)
{
    MISTER_TRACE(renderPhase, 11);
    G_HandleMirror(CAMERA(pos.x), CAMERA(pos.y), CAMERA(pos.z), CAMERA(q16ang), CAMERA(q16horiz), smoothRatio);
    G_ClearGotMirror();
    MISTER_TRACE(renderPhase, 12);
''', 'view trace 1')
s = replace_once(s, '''    yax_preparedrawrooms();
    renderDrawRoomsQ16(CAMERA(pos.x),CAMERA(pos.y),CAMERA(pos.z),CAMERA(q16ang),CAMERA(q16horiz),CAMERA(sect));
    yax_drawrooms(G_DoSpriteAnimations, CAMERA(sect), 0, smoothRatio);
#ifdef LEGACY_ROR
    if ((unsigned)ror_sprite < MAXSPRITES && drawing_ror == 1)  // viewing from bottom
        G_OROR_DupeSprites(&sprite[ror_sprite]);
#endif
    G_DoSpriteAnimations(CAMERA(pos.x),CAMERA(pos.y),CAMERA(pos.z),fix16_to_int(CAMERA(q16ang)),smoothRatio);
#ifdef LEGACY_ROR
    drawing_ror = 0;
#endif
    renderDrawMasks();
''', '''    yax_preparedrawrooms();
    MISTER_TRACE(renderPhase, 13);
    renderDrawRoomsQ16(CAMERA(pos.x),CAMERA(pos.y),CAMERA(pos.z),CAMERA(q16ang),CAMERA(q16horiz),CAMERA(sect));
    MISTER_TRACE(renderPhase, 14);
    yax_drawrooms(G_DoSpriteAnimations, CAMERA(sect), 0, smoothRatio);
    MISTER_TRACE(renderPhase, 15);
#ifdef LEGACY_ROR
    if ((unsigned)ror_sprite < MAXSPRITES && drawing_ror == 1)  // viewing from bottom
        G_OROR_DupeSprites(&sprite[ror_sprite]);
#endif
    G_DoSpriteAnimations(CAMERA(pos.x),CAMERA(pos.y),CAMERA(pos.z),fix16_to_int(CAMERA(q16ang)),smoothRatio);
    MISTER_TRACE(renderPhase, 16);
#ifdef LEGACY_ROR
    drawing_ror = 0;
#endif
    renderDrawMasks();
    MISTER_TRACE(renderPhase, 17);
''', 'view trace 2')
s = replace_once(s, '''#ifdef MISTER_HYBRID
        int misterTics = 0;
#endif
''', '''#ifdef MISTER_HYBRID
        int misterTics = 0;
        MISTER_TRACE(mainFrame, misterTrace->mainFrame + 1);
        MISTER_TRACE(mainPhase, 1);
#endif
''', 'main loop trace')
s = replace_once(s, '''    if (G_MiSTerViewPending())
    {
        G_MiSTerViewFinish();
        G_DisplayRest(calc_smoothratio(totalclock, ototalclock));
''', '''    if (G_MiSTerViewPending())
    {
        G_MiSTerViewFinish();
        MISTER_TRACE(mainPhase, 6);
        G_DisplayRest(calc_smoothratio(totalclock, ototalclock));
        MISTER_TRACE(mainPhase, 7);
''', 'hud trace')
save(p, s)

# ---- actors.cpp / gameexec.cpp: where in the tic ----
p, s = load('duke3d/src/actors.cpp')
phases = ['    G_RecordOldSpritePos();\n    MISTER_RENDER_POLL();\n',
          '        G_MovePlayers();  //ST 10\n    }\n    MISTER_RENDER_POLL();\n',
          '        G_MoveMisc();  //ST 5\n    }\n    MISTER_RENDER_POLL();\n',
          '        G_MoveActors();  //ST 1\n    }\n    MISTER_RENDER_POLL();\n',
          '        G_MoveEffectors();  //ST 3\n    }\n    MISTER_RENDER_POLL();\n',
          '        G_MoveStandables();  //ST 6\n    }\n    MISTER_RENDER_POLL();\n',
          '    VM_OnEvent(EVENT_WORLD);\n    MISTER_RENDER_POLL();\n',
          '    G_DoSectorAnimations();\n    MISTER_RENDER_POLL();\n']
for i, anchor in enumerate(phases):
    s = replace_once(s, anchor, anchor + f'    MISTER_TRACE(mainWorldPhase, {i + 1});\n', f'world phase {i + 1}')
save(p, s)
p, s = load('duke3d/src/gameexec.cpp')
s = replace_once(s, 'void A_Execute(int const spriteNum, int const playerNum, int const playerDist)\n{\n    MISTER_RENDER_POLL();\n',
                    'void A_Execute(int const spriteNum, int const playerNum, int const playerDist)\n{\n    MISTER_RENDER_POLL();\n    MISTER_TRACE(mainActor, spriteNum);\n', 'actor trace')
save(p, s)
print('patched')

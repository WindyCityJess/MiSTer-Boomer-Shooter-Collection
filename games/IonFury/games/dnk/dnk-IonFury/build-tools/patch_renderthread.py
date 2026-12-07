"""MiSTer: draw the 3D view on the second CPU while the game moves on.

The game's thread (CPU0) runs the tics, the HUD and the frame hand-off; a
renderer thread (CPU1) draws the 3D view of a frame while the tics of the next
one run. The renderer only reads the world (a sprite is drawn where it was a
moment ago at worst) and writes none of it: the sector/wall interpolation of
G_DrawRooms() is skipped for views drawn this way. G_DoSpriteAnimations()
and its scripts (EVENT_ANIMATESPRITES, which Ion Fury uses) must run on the
game's thread: the renderer asks for it and the game's thread serves the
request when it polls (A_Execute(), G_MoveWorld()) or waits. File reads and
the tile cache are shared by both threads: one at a time (vfs.cpp, cache1d.cpp).
MISTER_HYBRID_RENDERTHREAD=0 turns it off.
usage: patch_renderthread.py <eduke32/source>
"""
import os, re, sys

root = sys.argv[1]

def load(rel):
    p = os.path.join(root, rel)
    return p, open(p, encoding='utf-8').read()

def save(p, s):
    open(p, 'w', encoding='utf-8', newline='\n').write(s)

def replace_once(s, old, new, what):
    if new in s:
        return s  # already applied (new always contains or replaces old)
    assert s.count(old) == 1, f'{what}: expected 1 occurrence, got {s.count(old)}'
    return s.replace(old, new)

# ---- build/include/mister.h: the IO lock and the profile parts ----
p, s = load('build/include/mister.h')
if 'misterIoLock' not in s:
  s = replace_once(s, '''enum { MPROF_TICS, MPROF_DRAWROOMS, MPROF_ROOMS, MPROF_MASKS, MPROF_SPRITEANIM, MPROF_HUD, MPROF_COPY, MPROF_PRESENT, MPROF_NUM };''',
'''enum { MPROF_TICS, MPROF_DRAWROOMS, MPROF_ROOMS, MPROF_MASKS, MPROF_SPRITEANIM, MPROF_HUD, MPROF_COPY, MPROF_PRESENT, MPROF_RWAIT, MPROF_RTHREAD, MPROF_NUM };''', 'mister.h enum')
  s = replace_once(s, '''// The game's clock is the core's field counter (timer.cpp)''',
'''// The game's thread and the renderer's (duke3d/src/mister_port.cpp) both read
// files (tiles, sounds) and take blocks of the cache: one at a time (vfs.cpp,
// cache1d.cpp). The thread that holds it may take it again.
void misterIoLock(void);
void misterIoUnlock(void);
struct MisterIoGuard
{
    MisterIoGuard() { misterIoLock(); }
    ~MisterIoGuard() { misterIoUnlock(); }
};
#define MISTER_IO_GUARD MisterIoGuard misterIoGuard_

// The game's clock is the core's field counter (timer.cpp)''', 'mister.h lock')
  save(p, s)

# ---- build/src/sdlayer.cpp: profile part names ----
p, s = load('build/src/sdlayer.cpp')
if '"rthread"' not in s:
  s = replace_once(s, '''{ "tics", "drawrooms", "rooms", "masks", "spriteanim", "hud", "copy", "present" };''',
                      '''{ "tics", "drawrooms", "rooms", "masks", "spriteanim", "hud", "copy", "present", "rwait", "rthread" };''', 'profNames')
  save(p, s)

# ---- build/src/vfs.cpp: the lock, held for each call of the file API ----
p, s = load('build/src/vfs.cpp')
if 'misterIoMutex' not in s:
 s = replace_once(s, '#include "vfs.h"\n#include "cache1d.h"\n',
'''#include "vfs.h"
#include "cache1d.h"

#ifdef MISTER_HYBRID
// Two threads read files (mister.h): the tables of open files, the group
// files' positions and kplib's one open zip entry are shared
# include <pthread.h>
# include "mister.h"
static pthread_mutex_t misterIoMutex = PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP;
void misterIoLock(void) { pthread_mutex_lock(&misterIoMutex); }
void misterIoUnlock(void) { pthread_mutex_unlock(&misterIoMutex); }
#else
# define MISTER_IO_GUARD ((void)0)
#endif
''', 'vfs includes')
 for sig in ['buildvfs_kfd kopen4load(const char *filename, char searchfirst)\n{\n',
            'int32_t kread(int32_t handle, void *buffer, int32_t leng)\n{\n',
            'int32_t klseek(int32_t handle, int32_t offset, int32_t whence)\n{\n',
            'int32_t kfilelength(int32_t handle)\n{\n',
            'int32_t ktell(int32_t handle)\n{\n',
            'void kclose(int32_t handle)\n{\n']:
    s = replace_once(s, sig, sig + '    MISTER_IO_GUARD;\n', 'vfs ' + sig.split('(')[0])
 save(p, s)

# ---- build/src/cache1d.cpp: the lock for the cache ----
p, s = load('build/src/cache1d.cpp')
s = replace_once(s, 'void cache1d::allocateBlock(intptr_t *newhandle, int32_t newbytes, char *newlockptr)\n{\n    int i, z, zz, bestz=0, daval, bestval, besto=0, o1, o2, sucklen, suckz;\n',
'''#ifdef MISTER_HYBRID
# include "mister.h"
#else
# define MISTER_IO_GUARD ((void)0)
#endif

void cache1d::allocateBlock(intptr_t *newhandle, int32_t newbytes, char *newlockptr)
{
    MISTER_IO_GUARD;
    int i, z, zz, bestz=0, daval, bestval, besto=0, o1, o2, sucklen, suckz;
''', 'cache1d allocateBlock')
s = replace_once(s, 'void cache1d::ageBlocks(void)\n{\n    static int agecount;\n',
                    'void cache1d::ageBlocks(void)\n{\n    MISTER_IO_GUARD;\n    static int agecount;\n', 'cache1d ageBlocks')
save(p, s)

# ---- build/src/engine.cpp: a sprite the game moved or deleted meanwhile ----
p, s = load('build/src/engine.cpp')
s = replace_once(s, '''    auto const tspr = tspriteptr[snum];
    const int32_t sectnum = tspr->sectnum;

    if (sectnum < 0 || bad_tspr(tspr))
        return;
''', '''    auto const tspr = tspriteptr[snum];
    const int32_t sectnum = tspr->sectnum;

    // >= MAXSECTORS: deleted while the renderer's thread copied it (MiSTer)
    if ((unsigned)sectnum >= MAXSECTORS || bad_tspr(tspr))
        return;
''', 'classicDrawSprite guard')
s = replace_once(s, '''        for (bssize_t i=headspritesect[sectnum]; i>=0; i=nextspritesect[i])
        {
            auto const spr = (uspriteptr_t)&sprite[i];

            if (((spr->cstat & 0x8000) && !showinvisibility) || spr->xrepeat == 0 || spr->yrepeat == 0)
                continue;
''', '''        for (bssize_t i=headspritesect[sectnum]; i>=0; i=nextspritesect[i])
        {
            auto const spr = (uspriteptr_t)&sprite[i];

#ifdef MISTER_HYBRID
            if (spr->sectnum != sectnum)  // moved or deleted by the game's thread meanwhile
                continue;
#endif
            if (((spr->cstat & 0x8000) && !showinvisibility) || spr->xrepeat == 0 || spr->yrepeat == 0)
                continue;
''', 'classicScanSector guard')
save(p, s)

# ---- duke3d/src/mister_port.h: the API ----
p, s = load('duke3d/src/mister_port.h')
s = replace_once(s, '''// The 2D art drawn in `stmt` (the HUD) moved down the screen by `lines`
#define MISTER_HUD(lines, stmt) do { rotatesprite_mister_yofs = (lines); stmt; rotatesprite_mister_yofs = 0; } while (0)

#else

#define MISTER_HUD(lines, stmt) do { stmt; } while (0)
''', '''// The 3D view drawn on the second CPU while the game moves on to the next
// frame (mister_port.cpp, "The renderer's thread"). 1 when it is on
// (MISTER_HYBRID_RENDERTHREAD=0 turns it off) and the core is there.
int MiSTer_RenderThreaded(void);
// Draw the view (G_DrawRoomsView()) with the camera as it is set (ud.camera*)
void MiSTer_RenderKick(int32_t smoothRatio);
// Until it is drawn; the sprite animations it asks for meanwhile are run
void MiSTer_RenderWait(void);
// Often, in the game's loops: the sprite animation the renderer may wait for
void MiSTer_RenderPoll(void);
// Before the world changes under the renderer (a level, a saved game, the
// video mode, the exit): the view in flight is finished (G_MiSTerViewFinish())
void MiSTer_RenderSync(void);
// 1 on the renderer's thread
int MiSTer_OnRenderThread(void);
// From the renderer's thread: G_DoSpriteAnimations() run by the game's thread
void MiSTer_RenderAnimateSprites(int32_t x, int32_t y, int32_t z, int32_t a, int32_t smoothratio);
// game.cpp: the 3D view of G_DrawRooms() once the camera is set; whether one
// is being drawn on the other CPU, and finishing it (the rest of G_DrawRooms())
void G_DrawRoomsView(int32_t smoothRatio);
int G_MiSTerViewPending(void);
void G_MiSTerViewFinish(void);
#define MISTER_RENDER_POLL() MiSTer_RenderPoll()

// The 2D art drawn in `stmt` (the HUD) moved down the screen by `lines`
#define MISTER_HUD(lines, stmt) do { rotatesprite_mister_yofs = (lines); stmt; rotatesprite_mister_yofs = 0; } while (0)

#else

#define MISTER_HUD(lines, stmt) do { stmt; } while (0)
#define MISTER_RENDER_POLL() ((void)0)
''', 'mister_port.h API')
save(p, s)

# ---- duke3d/src/mister_port.cpp: the thread ----
p, s = load('duke3d/src/mister_port.cpp')
s = replace_once(s, '''    if (!in3dmode() || (x == xdim && y == ydim))
        return;
    if (videoSetGameMode(ud.setup.fullscreen, x, y, 8, 1) < 0)
''', '''    if (!in3dmode() || (x == xdim && y == ydim))
        return;
    MiSTer_RenderSync();
    if (videoSetGameMode(ud.setup.fullscreen, x, y, 8, 1) < 0)
''', 'UpdateResolution sync')
s = replace_once(s, '''// Runs after everything else of exit(), whichever of the game's ways out was
// taken
static void ExitWithCode(void)
''', '''// ---- The renderer's thread ----
// The 3D view of a frame is drawn on the second CPU while the game's thread
// moves the world on for the next one (game.cpp: drawframe_do(),
// G_DrawRooms()); the view is shown with the next frame. The renderer reads
// the world as it changes (a sprite is drawn where it was a moment ago at
// worst, see classicDrawSprite()) and writes nothing of it; the game's thread
// draws nothing while a view is in flight. G_DoSpriteAnimations() and its
// scripts (EVENT_ANIMATESPRITES), which the renderer needs between the walls
// and the sprites of each layer, run on the game's thread: the renderer asks
// and waits, the game's thread serves the request when it polls
// (MiSTer_RenderPoll(): A_Execute(), G_MoveWorld()) or waits for the view.
// Files and the tile cache are shared, one thread at a time (misterIoLock()).
#include <pthread.h>

static pthread_t renderThread;
static int renderThreadStarted;
static pthread_mutex_t renderLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t renderToGame = PTHREAD_COND_INITIALIZER; // the view is drawn, or an animation is wanted
static pthread_cond_t gameToRender = PTHREAD_COND_INITIALIZER; // a view to draw, or the animation is done
static int renderOn = -1;
static int renderBusy;             // a view is being drawn
static int32_t renderSmooth;
static volatile int renderWanted;  // the renderer waits for G_DoSpriteAnimations(renderArgs)
static int32_t renderArgs[5];
static int renderServed;

int MiSTer_RenderThreaded(void)
{
    if (renderOn < 0)
    {
        char const *env = getenv("MISTER_HYBRID_RENDERTHREAD");
        renderOn = (env == NULL || atoi(env) != 0) && MH_IsOpen();
        LOG_F(INFO, "mister: the 3D view is drawn %s", renderOn ? "on the second CPU while the game moves on (MISTER_HYBRID_RENDERTHREAD=1)"
                                                                : "by the game's thread (MISTER_HYBRID_RENDERTHREAD=0)");
    }
    return renderOn;
}

int MiSTer_OnRenderThread(void)
{
    return renderThreadStarted && pthread_equal(pthread_self(), renderThread);
}

static void *RenderMain(void *)
{
    MH_PinThreadToCPU1();
    pthread_mutex_lock(&renderLock);
    for (;;)
    {
        while (!renderBusy)
            pthread_cond_wait(&gameToRender, &renderLock);
        int32_t const smooth = renderSmooth;
        pthread_mutex_unlock(&renderLock);
#ifdef MISTER_PROFILE
        uint64_t const t0 = misterProfNow();
#endif
        G_DrawRoomsView(smooth);
#ifdef MISTER_PROFILE
        misterProfAdd(MPROF_RTHREAD, misterProfNow() - t0);
#endif
        pthread_mutex_lock(&renderLock);
        renderBusy = 0;
        pthread_cond_broadcast(&renderToGame);
    }
    return NULL;
}

void MiSTer_RenderKick(int32_t smoothRatio)
{
    if (!renderThreadStarted)
    {
        if (pthread_create(&renderThread, NULL, RenderMain, NULL) != 0)
        {
            LOG_F(ERROR, "mister: no thread for the renderer: the game's thread draws");
            renderOn = 0;
            G_DrawRoomsView(smoothRatio);
            return;
        }
        renderThreadStarted = 1;
    }
    pthread_mutex_lock(&renderLock);
    renderBusy = 1;
    renderSmooth = smoothRatio;
    pthread_cond_broadcast(&gameToRender);
    pthread_mutex_unlock(&renderLock);
}

// With the lock held: the sprite animation the renderer asked for, which goes on
static void RenderServe(void)
{
    int32_t a[5];

    memcpy(a, renderArgs, sizeof(a));
    renderWanted = 0;
    pthread_mutex_unlock(&renderLock);
    G_DoSpriteAnimations(a[0], a[1], a[2], a[3], a[4]);
    pthread_mutex_lock(&renderLock);
    renderServed = 1;
    pthread_cond_broadcast(&gameToRender);
}

void MiSTer_RenderWait(void)
{
#ifdef MISTER_PROFILE
    MISTER_PROF_SCOPE(MPROF_RWAIT);
#endif
    pthread_mutex_lock(&renderLock);
    while (renderBusy)
    {
        if (renderWanted)
            RenderServe();
        else
            pthread_cond_wait(&renderToGame, &renderLock);
    }
    pthread_mutex_unlock(&renderLock);
}

void MiSTer_RenderPoll(void)
{
    if (!renderWanted)
        return;
    pthread_mutex_lock(&renderLock);
    if (renderWanted)
        RenderServe();
    pthread_mutex_unlock(&renderLock);
}

void MiSTer_RenderSync(void)
{
    G_MiSTerViewFinish();
}

void MiSTer_RenderAnimateSprites(int32_t x, int32_t y, int32_t z, int32_t a, int32_t smoothratio)
{
    pthread_mutex_lock(&renderLock);
    renderArgs[0] = x;
    renderArgs[1] = y;
    renderArgs[2] = z;
    renderArgs[3] = a;
    renderArgs[4] = smoothratio;
    renderServed = 0;
    renderWanted = 1;
    pthread_cond_broadcast(&renderToGame);
    while (!renderServed)
        pthread_cond_wait(&gameToRender, &renderLock);
    pthread_mutex_unlock(&renderLock);
}

// Runs after everything else of exit(), whichever of the game's ways out was
// taken
static void ExitWithCode(void)
''', 'mister_port.cpp thread')
save(p, s)

# ---- duke3d/src/game.cpp ----
p, s = load('duke3d/src/game.cpp')
# dr_viewingrange must be usable above G_DrawRooms
i_draw = s.index('void G_DrawRooms(int32_t playerNum, int32_t smoothRatio)\n{\n')

# the view: moved out of G_DrawRooms into G_DrawRoomsView
view_start = '            G_HandleMirror(CAMERA(pos.x), CAMERA(pos.y), CAMERA(pos.z), CAMERA(q16ang), CAMERA(q16horiz), smoothRatio);\n'
view_end = '            renderDrawMasks();\n#endif\n'
a = s.index(view_start, i_draw)
b = s.index(view_end, a) + len(view_end)
view = s[a:b]
assert 'yax_drawrooms(G_DoSpriteAnimations' in view and view.count('renderDrawMasks();') == 1
view_dedented = '\n'.join(l[8:] if l.startswith('            ') else l for l in view.split('\n'))
s = s[:a] + '''#ifdef MISTER_HYBRID
            if (misterThreaded)
            {
                // drawn on the other CPU: G_MiSTerViewFinish() does the rest
                misterView.pending      = 1;
                misterView.playerNum    = playerNum;
                misterView.viewingRange = viewingRange;
                MiSTer_RenderKick(smoothRatio);
                return;
            }
#endif
            G_DrawRoomsView(smoothRatio);
''' + s[b:]

# the epilogue: moved out into G_DrawRoomsEpilogue
epi_start = '''    G_RestoreInterpolations();
    G_ResetConveyorInterp();

    {
        // Totalclock count of last step of p->visibility converging towards
'''
epi_end = '''    VM_OnEvent(EVENT_DISPLAYROOMSEND, g_player[screenpeek].ps->i, screenpeek);
}
'''
a = s.index(epi_start, i_draw)
b = s.index(epi_end, a) + len(epi_end)
epilogue = s[a + len('    G_RestoreInterpolations();\n    G_ResetConveyorInterp();\n\n'):b - len('}\n')]
s = s[:a] + '''#ifdef MISTER_HYBRID
    if (!misterThreaded)  // nothing was put back in time
#endif
    {
        G_RestoreInterpolations();
        G_ResetConveyorInterp();
    }
    G_DrawRoomsEpilogue(playerNum, viewingRange);
}
''' + s[b:]

# the interpolations: not for a view drawn on the other CPU
s = replace_once(s, '''    G_DoInterpolations(smoothRatio);
    G_AnimateCamSprite(smoothRatio);
    G_DoConveyorInterp(smoothRatio);
    G_InterpolateLights(smoothRatio);
''', '''#ifdef MISTER_HYBRID
    // Drawn on the other CPU: the moving sectors as they are now. The game
    // moves on meanwhile and must not find them put back in time.
    if (!misterThreaded)
#endif
    G_DoInterpolations(smoothRatio);
    G_AnimateCamSprite(smoothRatio);
#ifdef MISTER_HYBRID
    if (!misterThreaded)
#endif
    {
        G_DoConveyorInterp(smoothRatio);
        G_InterpolateLights(smoothRatio);
    }
''', 'interpolations')

# the decision, after the dedicated-server return at the top of G_DrawRooms
s = replace_once(s, '''    int const viewingRange = viewingrange;

    if (g_networkMode == NET_DEDICATED_SERVER) return;
''', '''    int const viewingRange = viewingrange;

    if (g_networkMode == NET_DEDICATED_SERVER) return;

#ifdef MISTER_HYBRID
    // A view still being drawn on the other CPU is finished first. This one
    // is drawn there while the game moves on (mister_port.cpp) when it is the
    // game's own frame (drawframe_do()) and nothing needs the view at once:
    // the screenshot of a saved game, the camera view, the tilted screen.
    G_MiSTerViewFinish();
    bool const misterThreaded = misterDrawRoomsThreadable && !g_screenCapture && ud.camerasprite < 0
                                && videoGetRenderMode() == REND_CLASSIC && !(ud.screen_tilting && pPlayer->rotscrnang)
                                && MiSTer_RenderThreaded();
#endif
''', 'decision')

# the new functions, before G_DrawRooms
s = replace_once(s, 'void G_DrawRooms(int32_t playerNum, int32_t smoothRatio)\n{\n', '''#ifdef MISTER_HYBRID
// The view drawn on the other CPU (mister_port.cpp): G_DrawRooms() of the
// game's frame (misterDrawRoomsThreadable: drawframe_do()) hands the view over
// once the camera is set and returns; G_MiSTerViewFinish() waits for it and
// does the rest of G_DrawRooms(), before the HUD is drawn over it.
static int misterDrawRoomsThreadable;
static struct { int pending, playerNum, viewingRange; } misterView;

int G_MiSTerViewPending(void)
{
    return misterView.pending;
}
#endif

// The rest of G_DrawRooms() once the view is drawn
static void G_DrawRoomsEpilogue(int32_t playerNum, int32_t viewingRange)
{
    auto const pPlayer = g_player[playerNum].ps;

''' + epilogue + '''}

#ifdef MISTER_HYBRID
void G_MiSTerViewFinish(void)
{
    if (!misterView.pending)
        return;
    MiSTer_RenderWait();
    misterView.pending = 0;
    G_DrawRoomsEpilogue(misterView.playerNum, misterView.viewingRange);
}
#endif

// The 3D view with the camera as set (ud.camera*): mirrors, TROR, walls and
// floors, the sprites. The part of G_DrawRooms() the renderer's thread draws.
void G_DrawRoomsView(int32_t smoothRatio)
{
''' + view_dedented + '''}

void G_DrawRooms(int32_t playerNum, int32_t smoothRatio)
{
''', 'new functions')

# G_DoSpriteAnimations from the renderer's thread: by the game's thread
s = replace_once(s, '''void G_DoSpriteAnimations(int32_t ourx, int32_t oury, int32_t ourz, int32_t oura, int32_t smoothratio)
{
    MICROPROFILE_SCOPEI("Game", EDUKE32_FUNCTION, MP_YELLOWGREEN);
''', '''void G_DoSpriteAnimations(int32_t ourx, int32_t oury, int32_t ourz, int32_t oura, int32_t smoothratio)
{
    MICROPROFILE_SCOPEI("Game", EDUKE32_FUNCTION, MP_YELLOWGREEN);
#ifdef MISTER_HYBRID
    // Asked by the renderer on the other CPU: done by the game's thread,
    // which runs the scripts (EVENT_ANIMATESPRITES) and alone may
    if (MiSTer_OnRenderThread())
    {
        MiSTer_RenderAnimateSprites(ourx, oury, ourz, oura, smoothratio);
        return;
    }
#endif
''', 'G_DoSpriteAnimations hook')

# drawframe_do: the view drawn since the last frame is shown, this one's started
s = replace_once(s, '''    g_lastFrameStartTime = timerGetNanoTicks();

    if (!g_saveRequested)
    {
        // only allow binds to function if the player is actually in a game (not in a menu, typing, et cetera) or demo
''', '''    g_lastFrameStartTime = timerGetNanoTicks();

#ifdef MISTER_HYBRID
    // The view the other CPU drew since the last frame: finished, the HUD
    // over it, shown. This frame's view is then started there (G_DrawRooms())
    // and is shown with the next frame.
    if (G_MiSTerViewPending())
    {
        G_MiSTerViewFinish();
        G_DisplayRest(calc_smoothratio(totalclock, ototalclock));
        g_frameJustDrawn = true;
        g_lastFrameEndTime = timerGetNanoTicks();
        g_lastFrameDuration = g_lastFrameEndTime - g_lastFrameStartTime;
        g_frameCounter++;
        videoNextPage();
        S_Update();
    }
#endif

    if (!g_saveRequested)
    {
        // only allow binds to function if the player is actually in a game (not in a menu, typing, et cetera) or demo
''', 'drawframe_do finish')
s = replace_once(s, '''    int const smoothratio = calc_smoothratio(totalclock, ototalclock);

    G_DrawRooms(screenpeek, smoothratio);

    if (videoGetRenderMode() >= REND_POLYMOST)
''', '''    int const smoothratio = calc_smoothratio(totalclock, ototalclock);

#ifdef MISTER_HYBRID
    misterDrawRoomsThreadable = (g_player[myconnectindex].ps->gm & MODE_GAME) && !g_saveRequested;
#endif
    G_DrawRooms(screenpeek, smoothratio);
#ifdef MISTER_HYBRID
    misterDrawRoomsThreadable = 0;
    if (G_MiSTerViewPending())
    {
        // being drawn on the other CPU: shown with the next frame
        g_lastFrameEndTime2 = timerGetNanoTicks();
        g_lastFrameDuration2 = g_lastFrameEndTime2 - g_lastFrameStartTime;
        return;
    }
#endif

    if (videoGetRenderMode() >= REND_POLYMOST)
''', 'drawframe_do kick')
# the exit
s = replace_once(s, '''    LOG_F(INFO, "mister: PGO counts written");
#endif
''', '''    LOG_F(INFO, "mister: PGO counts written");
#endif
#ifdef MISTER_HYBRID
    MiSTer_RenderSync();
#endif
''', 'G_GameExit sync')
save(p, s)

# ---- duke3d/src/actors.cpp: polls between the parts of a tic ----
p, s = load('duke3d/src/actors.cpp')
for anchor in ['    G_RecordOldSpritePos();\n',
               '        G_MovePlayers();  //ST 10\n    }\n',
               '        G_MoveMisc();  //ST 5\n    }\n',
               '        G_MoveActors();  //ST 1\n    }\n',
               '        G_MoveEffectors();  //ST 3\n    }\n',
               '        G_MoveStandables();  //ST 6\n    }\n',
               '    VM_OnEvent(EVENT_WORLD);\n',
               '    G_DoSectorAnimations();\n']:
    s = replace_once(s, anchor, anchor + '    MISTER_RENDER_POLL();\n', 'G_MoveWorld ' + anchor.strip())
# the loops of the effectors and of the actors
for fn in ['ACTOR_STATIC void G_MoveEffectors(void)', 'ACTOR_STATIC void G_MoveActors(void)']:
    i = s.index(fn)
    loop = '    while (spriteNum >= 0)\n    {\n'
    j = s.index(loop, i)
    if not s[j + len(loop):].startswith('        MISTER_RENDER_POLL();'):
        s = s[:j] + loop + '        MISTER_RENDER_POLL();\n' + s[j + len(loop):]
save(p, s)

# ---- duke3d/src/gameexec.cpp: a poll for every scripted actor ----
p, s = load('duke3d/src/gameexec.cpp')
s = replace_once(s, 'void A_Execute(int const spriteNum, int const playerNum, int const playerDist)\n{\n',
                    'void A_Execute(int const spriteNum, int const playerNum, int const playerDist)\n{\n    MISTER_RENDER_POLL();\n', 'A_Execute poll')
save(p, s)

# ---- the world replaced: not under the renderer ----
p, s = load('duke3d/src/premap.cpp')
s = replace_once(s, 'int G_EnterLevel(int gameMode)\n{\n', '''int G_EnterLevel(int gameMode)
{
#ifdef MISTER_HYBRID
    MiSTer_RenderSync();  // the renderer's thread reads the world being replaced
#endif
''', 'G_EnterLevel sync')
save(p, s)
p, s = load('duke3d/src/savegame.cpp')
for sig in ['int32_t G_LoadPlayer(savebrief_t & sv)\n{\n', 'int32_t G_SavePlayer(savebrief_t & sv, bool isAutoSave)\n{\n']:
    s = replace_once(s, sig, sig + '#ifdef MISTER_HYBRID\n    MiSTer_RenderSync();\n#endif\n', 'savegame ' + sig.split('(')[0])
save(p, s)
print('patched')

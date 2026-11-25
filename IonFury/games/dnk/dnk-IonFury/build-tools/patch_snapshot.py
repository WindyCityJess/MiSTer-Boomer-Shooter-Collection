"""MiSTer, the renderer's thread: a consistent copy of the world to draw from.

The renderer reading the world while the game moves it crashed (torn walls,
a sector lookup through a wall index being written). The world arrays
(sector, wall, sprite and the sector sprite lists) become thread-local
pointers: the game's thread reads the arrays themselves, the renderer's
thread a copy of its own that the game's thread fills before each view
(~1.3 MB, MiSTer_RenderKick()). Everything the renderer writes to the world
(TROR picnum tweaks) now stays in its copy too.
usage: patch_snapshot.py <eduke32/source>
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

# ---- build/include/build.h ----
p, s = load('build/include/build.h')
s = replace_once(s, '''EXTERN sectortype sector[MAXSECTORS + M32_FIXME_SECTORS];
EXTERN walltype wall[MAXWALLS + M32_FIXME_WALLS];
EXTERN spritetype sprite[MAXSPRITES];
''', '''#ifdef MISTER_HYBRID
// The world: the arrays, and the pointers each thread reads them through.
// The game's thread reads the arrays themselves; the renderer's thread
// (duke3d/src/mister_port.cpp) a copy of its own, filled before each view it
// draws, so that it sees the world of one moment while the game moves on.
EXTERN sectortype sectorStorage[MAXSECTORS + M32_FIXME_SECTORS];
EXTERN walltype wallStorage[MAXWALLS + M32_FIXME_WALLS];
EXTERN spritetype spriteStorage[MAXSPRITES];
extern __thread sectortype *sector;
extern __thread walltype *wall;
extern __thread spritetype *sprite;
#else
EXTERN sectortype sector[MAXSECTORS + M32_FIXME_SECTORS];
EXTERN walltype wall[MAXWALLS + M32_FIXME_WALLS];
EXTERN spritetype sprite[MAXSPRITES];
#endif
''', 'build.h world arrays')
s = replace_once(s, '''EXTERN int16_t headspritesect[MAXSECTORS+1], headspritestat[MAXSTATUS+1];
EXTERN int16_t prevspritesect[MAXSPRITES], prevspritestat[MAXSPRITES];
EXTERN int16_t nextspritesect[MAXSPRITES], nextspritestat[MAXSPRITES];
''', '''#ifdef MISTER_HYBRID
// the sector lists with the world (above); the status lists are the game's
EXTERN int16_t headspritesectStorage[MAXSECTORS+1], headspritestat[MAXSTATUS+1];
EXTERN int16_t prevspritesectStorage[MAXSPRITES], prevspritestat[MAXSPRITES];
EXTERN int16_t nextspritesectStorage[MAXSPRITES], nextspritestat[MAXSPRITES];
extern __thread int16_t *headspritesect, *prevspritesect, *nextspritesect;
#else
EXTERN int16_t headspritesect[MAXSECTORS+1], headspritestat[MAXSTATUS+1];
EXTERN int16_t prevspritesect[MAXSPRITES], prevspritestat[MAXSPRITES];
EXTERN int16_t nextspritesect[MAXSPRITES], nextspritestat[MAXSPRITES];
#endif
''', 'build.h sprite lists')
save(p, s)

# ---- build/src/engine.cpp: the game's thread reads the arrays themselves ----
p, s = load('build/src/engine.cpp')
assert s.index('#include "build.h"') < s.index('#include "mister.h"\n')
s = replace_once(s, '#include "mister.h"\n', '''#include "mister.h"

#ifdef MISTER_HYBRID
// The world as each thread reads it (build.h): the arrays for every thread
// but the renderer's, which points these at its copy (mister_port.cpp)
__thread sectortype *sector = sectorStorage;
__thread walltype *wall = wallStorage;
__thread spritetype *sprite = spriteStorage;
__thread int16_t *headspritesect = headspritesectStorage;
__thread int16_t *prevspritesect = prevspritesectStorage;
__thread int16_t *nextspritesect = nextspritesectStorage;
#endif
''', 'engine.cpp definitions')
save(p, s)

# ---- duke3d/src/gameexec.cpp: sizes of the lists, now pointers ----
p, s = load('duke3d/src/gameexec.cpp')
for name in ['headspritesect', 'prevspritesect', 'nextspritesect']:
    s = replace_once(s, f'Bmemcpy(&save->{name}[0],&{name}[0],sizeof({name}));',
                        f'Bmemcpy(&save->{name}[0],&{name}[0],sizeof(save->{name}));', 'mapstate save ' + name)
    s = replace_once(s, f'Bmemcpy(&{name}[0],&pSavedState->{name}[0],sizeof({name}));',
                        f'Bmemcpy(&{name}[0],&pSavedState->{name}[0],sizeof(pSavedState->{name}));', 'mapstate restore ' + name)
assert 'sizeof(headspritesect)' not in s and 'sizeof(nextspritesect)' not in s and 'sizeof(prevspritesect)' not in s
save(p, s)

# ---- duke3d/src/mister_port.cpp: the renderer's copy ----
p, s = load('duke3d/src/mister_port.cpp')
s = replace_once(s, '''static int32_t renderArgs[5];
static int renderServed;
''', '''static int32_t renderArgs[5];
static int renderServed;

// The renderer's copy of the world (build.h): what it reads through sector,
// wall, sprite and the sector sprite lists on its thread. Filled by the
// game's thread before each view, while the renderer waits for it.
static struct
{
    sectortype *sector;
    walltype   *wall;
    spritetype *sprite;
    int16_t    *headspritesect, *prevspritesect, *nextspritesect;
} renderWorld;

static void RenderWorldAllocate(void)
{
    renderWorld.sector         = (sectortype *)Xcalloc(MAXSECTORS + M32_FIXME_SECTORS, sizeof(sectortype));
    renderWorld.wall           = (walltype *)Xcalloc(MAXWALLS + M32_FIXME_WALLS, sizeof(walltype));
    renderWorld.sprite         = (spritetype *)Xcalloc(MAXSPRITES, sizeof(spritetype));
    renderWorld.headspritesect = (int16_t *)Xcalloc(MAXSECTORS + 1, sizeof(int16_t));
    renderWorld.prevspritesect = (int16_t *)Xcalloc(MAXSPRITES, sizeof(int16_t));
    renderWorld.nextspritesect = (int16_t *)Xcalloc(MAXSPRITES, sizeof(int16_t));
}

// the game's thread, the renderer idle: the world of this moment
static void RenderWorldCopy(void)
{
    Bmemcpy(renderWorld.sector, sectorStorage, sizeof(sectortype) * min<int>(numsectors + 1, MAXSECTORS + M32_FIXME_SECTORS));
    Bmemcpy(renderWorld.wall, wallStorage, sizeof(walltype) * min<int>(numwalls + 1, MAXWALLS + M32_FIXME_WALLS));
    Bmemcpy(renderWorld.sprite, spriteStorage, sizeof(spritetype) * MAXSPRITES);
    Bmemcpy(renderWorld.headspritesect, headspritesectStorage, sizeof(int16_t) * (MAXSECTORS + 1));
    Bmemcpy(renderWorld.prevspritesect, prevspritesectStorage, sizeof(int16_t) * MAXSPRITES);
    Bmemcpy(renderWorld.nextspritesect, nextspritesectStorage, sizeof(int16_t) * MAXSPRITES);
}
''', 'render world')
s = replace_once(s, '''static void *RenderMain(void *)
{
    MH_PinThreadToCPU1();
''', '''static void *RenderMain(void *)
{
    MH_PinThreadToCPU1();
    // this thread reads the world from its copy
    sector         = renderWorld.sector;
    wall           = renderWorld.wall;
    sprite         = renderWorld.sprite;
    headspritesect = renderWorld.headspritesect;
    prevspritesect = renderWorld.prevspritesect;
    nextspritesect = renderWorld.nextspritesect;
''', 'render thread pointers')
s = replace_once(s, '''    if (!renderThreadStarted)
    {
        CrashTraceInstall();
        if (pthread_create(&renderThread, NULL, RenderMain, NULL) != 0)
''', '''    if (!renderThreadStarted)
    {
        CrashTraceInstall();
        RenderWorldAllocate();
        if (pthread_create(&renderThread, NULL, RenderMain, NULL) != 0)
''', 'allocate')
s = replace_once(s, '''    pthread_mutex_lock(&renderLock);
    renderBusy = 1;
    renderSmooth = smoothRatio;
''', '''    RenderWorldCopy();
    pthread_mutex_lock(&renderLock);
    renderBusy = 1;
    renderSmooth = smoothRatio;
''', 'copy before kick')
save(p, s)
print('patched')

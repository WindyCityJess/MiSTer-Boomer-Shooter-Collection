"""Correction to patch_snapshot.py: sector, wall and sprite are already
pointers in the engine (build.h, !DEBUG_MAIN_ARRAYS; engine.cpp points them at
its arrays at init). They become thread-local pointers; the renderer's copy is
taken from the game's thread's pointers.
usage: patch_snapshot2.py <eduke32/source>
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

p, s = load('build/include/build.h')
# the debug-arrays branch back as it was
s = replace_once(s, '''#ifdef MISTER_HYBRID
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
''', '''EXTERN sectortype sector[MAXSECTORS + M32_FIXME_SECTORS];
EXTERN walltype wall[MAXWALLS + M32_FIXME_WALLS];
EXTERN spritetype sprite[MAXSPRITES];
''', 'debug branch back')
s = replace_once(s, '''EXTERN sectortype *sector;
EXTERN walltype *wall;
EXTERN spritetype *sprite;
EXTERN tspriteptr_t tsprite;
''', '''#ifdef MISTER_HYBRID
// Thread-local: the game's thread reads the engine's arrays through these,
// the renderer's thread (duke3d/src/mister_port.cpp) a copy of its own that
// the game's thread fills before each view, so that the renderer sees the
// world of one moment while the game moves on.
# define MISTER_WORLD_THREAD __thread
#else
# define MISTER_WORLD_THREAD
#endif
EXTERN MISTER_WORLD_THREAD sectortype *sector;
EXTERN MISTER_WORLD_THREAD walltype *wall;
EXTERN MISTER_WORLD_THREAD spritetype *sprite;
EXTERN tspriteptr_t tsprite;
''', 'thread-local pointers')
save(p, s)

p, s = load('build/src/engine.cpp')
s = replace_once(s, '''#ifdef MISTER_HYBRID
// The world as each thread reads it (build.h): the arrays for every thread
// but the renderer's, which points these at its copy (mister_port.cpp)
__thread sectortype *sector = sectorStorage;
__thread walltype *wall = wallStorage;
__thread spritetype *sprite = spriteStorage;
__thread int16_t *headspritesect = headspritesectStorage;
''', '''#ifdef MISTER_HYBRID
// The sector sprite lists as each thread reads them (build.h): the arrays
// for every thread but the renderer's, which points these at its copy
// (mister_port.cpp), as it does sector, wall and sprite
__thread int16_t *headspritesect = headspritesectStorage;
''', 'engine.cpp definitions')
save(p, s)

p, s = load('duke3d/src/mister_port.cpp')
s = replace_once(s, '''    Bmemcpy(renderWorld.sector, sectorStorage, sizeof(sectortype) * min<int>(numsectors + 1, MAXSECTORS + M32_FIXME_SECTORS));
    Bmemcpy(renderWorld.wall, wallStorage, sizeof(walltype) * min<int>(numwalls + 1, MAXWALLS + M32_FIXME_WALLS));
    Bmemcpy(renderWorld.sprite, spriteStorage, sizeof(spritetype) * MAXSPRITES);
''', '''    // sector, wall, sprite: the game's thread's, the engine's arrays
    Bmemcpy(renderWorld.sector, sector, sizeof(sectortype) * min<int>(numsectors + 1, MAXSECTORS + M32_FIXME_SECTORS));
    Bmemcpy(renderWorld.wall, wall, sizeof(walltype) * min<int>(numwalls + 1, MAXWALLS + M32_FIXME_WALLS));
    Bmemcpy(renderWorld.sprite, sprite, sizeof(spritetype) * MAXSPRITES);
''', 'copy source')
save(p, s)
print('patched')

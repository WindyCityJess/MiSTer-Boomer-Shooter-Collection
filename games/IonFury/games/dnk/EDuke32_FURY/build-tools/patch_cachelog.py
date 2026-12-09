"""EDuke32 MiSTer (2026-11-18): a cache statistics line. AWOL's walls, floors
and sprites flash in and out about once a second, worse at corners, with a
slowdown when many enemies are in the room: the signature of the tile cache
(cache1d, 60% of the box's RAM) evicting tiles still in view. To see it,
MISTER_HYBRID_CACHELOG=1 (the set's eduke32_env.sh) logs every 2 seconds:
tile loads and cache allocations in the interval, the cache's blocks and how
many bytes of it are held by locked, unlocked and free blocks.
usage: patch_cachelog.py <eduke32 tree>  (idempotent)"""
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

edit('source/build/include/cache1d.h', [
    ('''    int numBlocks(void) { return m_numBlocks; }
''', '''    int numBlocks(void) { return m_numBlocks; }
#ifdef MISTER_HYBRID
    // MISTER_HYBRID_CACHELOG=1: a statistics line every 2 seconds (ageBlocks)
    void    misterLog(void);
    int32_t misterAllocs{};   // allocateBlock() calls since the last line
#endif
'''),
])

edit('source/build/src/cache1d.cpp', [
    ('''void cache1d::allocateBlock(intptr_t *newhandle, int32_t newbytes, char *newlockptr)
{
    MISTER_IO_GUARD;
''', '''void cache1d::allocateBlock(intptr_t *newhandle, int32_t newbytes, char *newlockptr)
{
    MISTER_IO_GUARD;
#ifdef MISTER_HYBRID
    misterAllocs++;
#endif
'''),
    ('''void cache1d::ageBlocks(void)
{
    MISTER_IO_GUARD;
''', '''#ifdef MISTER_HYBRID
int32_t g_misterTileLoads;   // tiles.cpp: tileLoad() calls that read data

void cache1d::misterLog(void)
{
    static int enabled = -1;
    static uint32_t last;
    if (enabled < 0)
    {
        char const *env = getenv("MISTER_HYBRID_CACHELOG");
        enabled = env ? atoi(env) != 0 : 0;
    }
    if (!enabled)
        return;
    uint32_t now = timerGetTicks();
    if (now - last < 2000)
        return;
    last = now;

    int64_t lockedBytes = 0, unlockedBytes = 0, freeBytes = 0, biggestFree = 0;
    int locked = 0, unlocked = 0, freeb = 0;
    for (int i = 0; i < m_numBlocks; i++)
    {
        unsigned char const l = *m_index[i].lock;
        int32_t const len = m_index[i].leng;
        if (l == 0 || l == 1) { freeb++; freeBytes += len; if (len > biggestFree) biggestFree = len; }
        else if (l >= CACHE1D_LOCKED) { locked++; lockedBytes += len; }
        else { unlocked++; unlockedBytes += len; }
    }
    LOG_F(INFO, "mister: cache %d MB: locked %d blocks %d MB, unlocked %d blocks %d MB, free %d blocks %d MB (largest %d KB); %d tile loads, %d allocations in 2 s",
          m_totalSize >> 20, locked, (int)(lockedBytes >> 20), unlocked, (int)(unlockedBytes >> 20), freeb, (int)(freeBytes >> 20), (int)(biggestFree >> 10),
          g_misterTileLoads, misterAllocs);
    g_misterTileLoads = 0;
    misterAllocs = 0;
}
#endif

void cache1d::ageBlocks(void)
{
    MISTER_IO_GUARD;
#ifdef MISTER_HYBRID
    misterLog();
#endif
'''),
])

edit('source/build/src/tiles.cpp', [
    ('''    tileLoadData(tileNum, dasiz, (char *) waloff[tileNum]);

#ifdef USE_OPENGL
''', '''#ifdef MISTER_HYBRID
    { extern int32_t g_misterTileLoads; g_misterTileLoads++; }
#endif
    tileLoadData(tileNum, dasiz, (char *) waloff[tileNum]);

#ifdef USE_OPENGL
'''),
])
print('cache log OK')

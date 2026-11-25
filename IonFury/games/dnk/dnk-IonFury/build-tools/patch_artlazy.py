"""MiSTer: read ART tiles inside the GRP on demand instead of preloading them.

EDuke32 reads ART files that live inside a zip GRP whole at startup and keeps
every tile LZ4-compressed in memory, because a deflated zip cannot be seeked
cheaply. Ion Fury's 241 MB of ART takes ~9 s to compress on the MiSTer and
~150 MB of RAM for the rest of the run. The MiSTer fury.grp is stored
uncompressed, so the tiles are read on demand like loose ART files instead
(MISTER_HYBRID_ARTPRELOAD=1 restores the preload). Per-map ART keeps the
preload: it has to replace tiles safely.
usage: patch_artlazy.py <path to build/src/tiles.cpp>
"""
import sys

path = sys.argv[1]
src = open(path, encoding='utf-8').read()
if 'misterArtPreload' in src:
    print('already patched'); sys.exit(0)

anchor = 'void artPreloadFile(buildvfs_kfd const fil, artheader_t * const local)\n{\n'
helper = '''#ifdef MISTER_HYBRID
// ART inside a GRP is normally read whole at startup and kept LZ4-compressed
// in memory, since a deflated zip cannot be seeked cheaply. The MiSTer's
// fury.grp is stored uncompressed, so its tiles are read on demand like loose
// ART files: ~9 s less startup and ~150 MB less memory with Ion Fury.
// MISTER_HYBRID_ARTPRELOAD=1 restores the preload (needed for a deflated GRP).
static int misterArtPreload(void)
{
    static int preload = -1;
    if (preload < 0)
    {
        char const *env = getenv("MISTER_HYBRID_ARTPRELOAD");
        preload = env ? atoi(env) != 0 : 0;
        LOG_F(INFO, "mister: ART tiles in the GRP are %s", preload ? "preloaded into memory (MISTER_HYBRID_ARTPRELOAD=1)"
                                                                   : "read on demand (MISTER_HYBRID_ARTPRELOAD=0)");
    }
    return preload;
}
#endif

'''
assert src.count(anchor) == 1
src = src.replace(anchor, helper + anchor)

old = '''#ifndef USE_PHYSFS
        if (cache1d_file_fromzip(fil))
#else
        if (1)
#endif
        {
            if (permap)
                artPreloadFileSafe(fil, &local);'''
new = '''#ifndef USE_PHYSFS
        if (cache1d_file_fromzip(fil)
#ifdef MISTER_HYBRID
            && (permap || misterArtPreload())
#endif
            )
#else
        if (1)
#endif
        {
            if (permap)
                artPreloadFileSafe(fil, &local);'''
assert src.count(old) == 1
src = src.replace(old, new)
open(path, 'w', encoding='utf-8').write(src)
print('patched')

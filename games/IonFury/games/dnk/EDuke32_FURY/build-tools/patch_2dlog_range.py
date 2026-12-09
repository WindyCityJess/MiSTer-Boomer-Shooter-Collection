"""EDuke32 MiSTer (2026-11-18 23:00): the 2D trace takes a tile range and prints the tile's size.
MISTER_HYBRID_2DLOGTILE=12000-12199 traces every tile of the range (one tile as before), and
each line now ends with the tile size, for sizing the AWOL comic captions.
usage: patch_2dlog_range.py <eduke32 tree>  (idempotent)"""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'source/build/src/engine.cpp'); s = open(p, encoding='utf-8', newline='').read()
old = '''    static int logtile = -1;
    if (logtile < 0)
        logtile = getenv("MISTER_HYBRID_2DLOGTILE") ? atoi(getenv("MISTER_HYBRID_2DLOGTILE")) : 0;
    if (log2d > 0 && (logtile == 0 || misterRotPicnum == logtile || (logtile < 0 && ydim > 0)))
    {
        log2d--;
        LOG_F(INFO, "mister 2d: tile %d in %d,%d stat %x aspect %d yofs %d vh %d vscale %d -> out %d,%d z %d (screen %dx%d, window y %d..%d)",
              misterRotPicnum, sx >> 16, sy >> 16, dastat, rotatesprite_yxaspect, rotatesprite_mister_yofs, vh, vscale,
              *sxptr >> 16, *syptr >> 16, *z, xdim, ydim, windowxy1.y, windowxy2.y);
    }'''
new = '''    static int logtile = -1, logtile2 = -1;
    if (logtile < 0)
    {
        // one tile, or a range "first-last"
        char const *env = getenv("MISTER_HYBRID_2DLOGTILE");
        logtile = env ? atoi(env) : 0;
        logtile2 = (env && strchr(env, '-')) ? atoi(strchr(env, '-') + 1) : logtile;
    }
    if (log2d > 0 && (logtile == 0 || (misterRotPicnum >= logtile && misterRotPicnum <= logtile2) || (logtile < 0 && ydim > 0)))
    {
        log2d--;
        LOG_F(INFO, "mister 2d: tile %d in %d,%d stat %x aspect %d yofs %d vh %d vscale %d -> out %d,%d z %d (screen %dx%d, window y %d..%d) size %dx%d",
              misterRotPicnum, sx >> 16, sy >> 16, dastat, rotatesprite_yxaspect, rotatesprite_mister_yofs, vh, vscale,
              *sxptr >> 16, *syptr >> 16, *z, xdim, ydim, windowxy1.y, windowxy2.y, tilesiz[misterRotPicnum].x, tilesiz[misterRotPicnum].y);
    }'''
if new in s: print('already'); sys.exit()
assert s.count(old) == 1, 'trace code not found'
s = s.replace(old, new); open(p, 'w', encoding='utf-8', newline='').write(s); print('patched engine.cpp')

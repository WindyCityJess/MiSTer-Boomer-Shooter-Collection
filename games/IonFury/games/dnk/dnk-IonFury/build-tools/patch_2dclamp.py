"""EDuke32 MiSTer (2026-11-18 23:55): 2D draws kept inside the screen for a tile range.
MISTER_HYBRID_2DCLAMP=first-last (the set's eduke32_env.sh): a rotatesprite of a tile in the
range whose right or bottom edge would fall past the clip rectangle is moved left or up so it
fits, and one wider or taller than the rectangle is scaled down to fit. For A.W.O.L.'s comic captions
(tiles 12000-12199), laid out for a 16:9 page and drawn larger here so they can be read:
the game's own clamp in CON could not know the engine's x scale (ourxyaspect), so it fell short.
usage: patch_2dclamp.py <eduke32 tree>  (idempotent)"""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'source/build/src/engine.cpp'); s = open(p, encoding='utf-8', newline='').read()
old = '''    nrx1[0] = sx - (xv2*xoff - yv2*yoff);
    nrx1[1] = nrx1[0] + xv2*xsiz;
    nrx1[3] = nrx1[0] - yv2*ysiz;
    nrx1[2] = nrx1[1]+nrx1[3]-nrx1[0];
    i = (cx1<<16); if ((nrx1[0]<i) && (nrx1[1]<i) && (nrx1[2]<i) && (nrx1[3]<i)) return;
'''
new = '''    nrx1[0] = sx - (xv2*xoff - yv2*yoff);
    nrx1[1] = nrx1[0] + xv2*xsiz;
    nrx1[3] = nrx1[0] - yv2*ysiz;
    nrx1[2] = nrx1[1]+nrx1[3]-nrx1[0];
#ifdef MISTER_HYBRID
    // MISTER_HYBRID_2DCLAMP=first-last: a draw of a tile in the range is kept inside the clip
    // rectangle (moved left / up when its right / bottom edge would fall past it; one wider
    // than the rectangle is scaled down). A.W.O.L.'s comic captions, drawn larger to be read.
    {
        static int clampFirst = -2, clampLast = -2;
        if (clampFirst == -2)
        {
            char const *env = getenv("MISTER_HYBRID_2DCLAMP");
            clampFirst = env ? atoi(env) : -1;
            clampLast = (env && strchr(env, '-')) ? atoi(strchr(env, '-') + 1) : clampFirst;
        }
        if (picnum >= clampFirst && picnum <= clampLast)
        {
            int32_t minx = nrx1[0], maxx = nrx1[0], miny = nry1[0], maxy = nry1[0];
            for (int k = 1; k < 4; k++)
            {
                minx = min(minx, nrx1[k]); maxx = max(maxx, nrx1[k]);
                miny = min(miny, nry1[k]); maxy = max(maxy, nry1[k]);
            }
            int32_t const limx = (cx2+1)<<16, limy = (cy2+1)<<16;
            if (maxx - minx > limx - (cx1<<16) || maxy - miny > limy - (cy1<<16))
            {
                // wider or taller than the rectangle: scaled down to fit, about its origin
                int32_t const fx = divscale16(limx - (cx1<<16), maxx - minx), fy = divscale16(limy - (cy1<<16), maxy - miny);
                int32_t const f = min(fx, fy) - 256;
                xv = mulscale16(xv, f); yv = mulscale16(yv, f); xv2 = mulscale16(xv2, f); yv2 = mulscale16(yv2, f);
                nry1[0] = sy - (yv*xoff + xv*yoff);
                nry1[1] = nry1[0] + yv*xsiz;
                nry1[3] = nry1[0] + xv*ysiz;
                nry1[2] = nry1[1]+nry1[3]-nry1[0];
                nrx1[0] = sx - (xv2*xoff - yv2*yoff);
                nrx1[1] = nrx1[0] + xv2*xsiz;
                nrx1[3] = nrx1[0] - yv2*ysiz;
                nrx1[2] = nrx1[1]+nrx1[3]-nrx1[0];
                minx = maxx = nrx1[0]; miny = maxy = nry1[0];
                for (int k = 1; k < 4; k++)
                {
                    minx = min(minx, nrx1[k]); maxx = max(maxx, nrx1[k]);
                    miny = min(miny, nry1[k]); maxy = max(maxy, nry1[k]);
                }
            }
            if (maxx > limx && minx - (maxx - limx) >= (cx1<<16))
                for (int k = 0; k < 4; k++) nrx1[k] -= maxx - limx;
            if (maxy > limy && miny - (maxy - limy) >= (cy1<<16))
                for (int k = 0; k < 4; k++) nry1[k] -= maxy - limy;
        }
    }
#endif
    i = (cx1<<16); if ((nrx1[0]<i) && (nrx1[1]<i) && (nrx1[2]<i) && (nrx1[3]<i)) return;
'''
if new in s: print('already'); sys.exit()
if old not in s:   # the v1 block (without the shrink) is already in: take it out first
    a = s.index('#ifdef MISTER_HYBRID' + chr(10) + '    // MISTER_HYBRID_2DCLAMP'); b = s.index('#endif' + chr(10), a) + 7
    s = s[:a] + s[b:]
assert s.count(old) == 1, 'rotatesprite extents not found'
s = s.replace(old, new); open(p, 'w', encoding='utf-8', newline='').write(s); print('patched engine.cpp (2D clamp)')

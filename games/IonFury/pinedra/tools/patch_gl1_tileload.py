#!/usr/bin/env python3
"""Polymost: a tile's texture is never made before the tile is loaded (enemies drawn as boxes of streaked garbage).

renderDrawMasks asks polymost_spriteHasTranslucency (and polymost_maskWallHasTranslucency for masked walls) whether a
sprite has translucent texels before it is drawn, with usehightile on; that fetches the sprite's texture (DAMETH_MASK |
DAMETH_CLAMPED) without loading the tile first. Upstream EDuke32 gets away with it because the map's tiles are
precached; this build runs with r_precache 0 and reads ART on demand, so the first sight of an enemy's frame made its
texture from a tile not yet in memory. gloadtile_art's placeholder for that case ("an almost purely transparent
texture") filled one texel but uploaded the tile's full size from an uninitialized buffer: a box of whatever memory
held (on the Pinedra driver: other textures' rows, streaked; on Mesa: noise), opaque in places, cached for good -
tileLoad invalidates only the indexed textures, which this build does not use. Seen on the SS1 and reproduced on the
PC build (Mesa), 2026-12-19: Ion Fury's cultists in E1L2, palette 102, texture made with waloff 0.

Fixes: both checks load the tile before the fetch (as polymost_drawpoly does before its own), and the placeholder is a
real 1 x 1 texture. Idempotent."""
import pathlib, sys

p = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else '.') / 'source/build/src/polymost.cpp'
t = p.read_text()
bad = 0


def rep(old, new, marker):
    global t, bad
    if marker in t:
        print('already:', marker)
        return
    if t.count(old) != 1:
        print('NOT FOUND:', repr(old[:70]))
        bad = 1
        return
    t = t.replace(old, new)
    print('ok:', marker)


rep('''    pthtyp* pth = texcache_fetch(wall->picnum, pal, 0, DAMETH_MASK | DAMETH_WALL);''',
    '''    // the tile loaded first: a texture made of a tile not in memory is a box of garbage, kept (2026-12-19)
    if (!waloff[wall->picnum])
        tileLoad(wall->picnum);
    pthtyp* pth = texcache_fetch(wall->picnum, pal, 0, DAMETH_MASK | DAMETH_WALL);''',
    'if (!waloff[wall->picnum])')
rep('''    pthtyp* pth = texcache_fetch(tspr->picnum, pal, 0, DAMETH_MASK | DAMETH_CLAMPED);''',
    '''    // the tile loaded first (r_precache 0, ART read on demand): this fetch came before polymost_drawpoly's
    // tileLoad, and the texture made of the tile not in memory stayed a box of garbage (2026-12-19)
    if (!waloff[tspr->picnum])
        tileLoad(tspr->picnum);
    pthtyp* pth = texcache_fetch(tspr->picnum, pal, 0, DAMETH_MASK | DAMETH_CLAMPED);''',
    'if (!waloff[tspr->picnum])')
rep('''            pic[0].r = pic[0].g = pic[0].b = 0; pic[0].a = 1;
            tsiz.x = tsiz.y = 1; hasalpha = 1;''',
    '''            pic[0].r = pic[0].g = pic[0].b = 0; pic[0].a = 1;
            tsiz.x = tsiz.y = 1; hasalpha = 1;
            siz.x = siz.y = 1; // that one texel alone: not the tile's size from a buffer holding nothing else (2026-12-19)''',
    'that one texel alone')
p.write_text(t)
sys.exit(bad)

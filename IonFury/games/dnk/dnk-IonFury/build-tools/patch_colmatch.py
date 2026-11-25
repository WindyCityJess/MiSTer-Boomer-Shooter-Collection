"""Closest-color cache: a direct-mapped hash table instead of a linear scan.

paletteGetClosestColorWithBlacklist remembers results in a 4096-entry list
that it scans from the start on every call, so an image with many colors
(Ion Fury's 640x480 tilefromtexture PNG: ~12 s on the MiSTer) or the 6 MB of
voxel data (~16 s) pays up to 4096 compares a pixel. A direct-mapped table
answers in one probe; the results, flush rules (lastokcol / blacklist
change) and fallbacks are unchanged. Not MiSTer-specific.
usage: patch_colmatch.py <path to build/src/colmatch.cpp>
"""
import sys

path = sys.argv[1]
src = open(path, encoding='utf-8').read()
if 'colmatchkeys' in src:
    print('already patched'); sys.exit(0)

old_decl = '''#define COLRESULTSIZ 4096

static uint32_t colmatchresults[COLRESULTSIZ];
static int32_t numcolmatchresults;
static int32_t cache_lastokcol = 255;
static uint32_t cache_blacklist[8];

void paletteFlushClosestColor(void)
{
    Bmemset(colmatchresults, 0, COLRESULTSIZ * sizeof(uint32_t));
    numcolmatchresults = 0;
}
'''
new_decl = '''// Direct-mapped cache of (r,g,b) -> index. A key is the 24-bit color; the
// empty key is ~0, which no color equals.
#define COLRESULTSIZ 16384

static uint32_t colmatchkeys[COLRESULTSIZ];
static uint8_t colmatchvals[COLRESULTSIZ];
static int32_t cache_lastokcol = 255;
static uint32_t cache_blacklist[8];

void paletteFlushClosestColor(void)
{
    Bmemset(colmatchkeys, 0xff, sizeof(colmatchkeys));
}
'''
assert src.count(old_decl) == 1
src = src.replace(old_decl, new_decl)

start = '    uint32_t const col = r | (g<<8) | (b<<16);\n\n    int mindist = -1;\n'
end = '''skip:
    i = paletteGetClosestColorWithBlacklistNoCache(r, g, b, lastokcol, blacklist);
    colmatchresults[numcolmatchresults++ & (COLRESULTSIZ-1)] = col | (i << 24);
    return i;
}
'''
a, b = src.find(start), src.find(end)
assert a > 0 and b > a
new_lookup = '''    uint32_t const col = r | (g<<8) | (b<<16);
    uint32_t const slot = (col * 2654435761u) >> (32 - 14);  // 14 bits: COLRESULTSIZ

    if (colmatchkeys[slot] == col)
    {
        uint32_t const idx = colmatchvals[slot];
        if (idx <= (unsigned)lastokcol && (blacklist == nullptr || !bitmap_test(blacklist, idx)))
            return idx;
    }

    int const i = paletteGetClosestColorWithBlacklistNoCache(r, g, b, lastokcol, blacklist);
    colmatchkeys[slot] = col;
    colmatchvals[slot] = i;
    return i;
}
'''
src = src[:a] + new_lookup + src[b + len(end):]
# the table starts empty: the first call flushes (cache_lastokcol check) only when
# lastokcol != 255, so initialize explicitly in the map init, which runs first
old_init = '    paletteFlushClosestColor();\n}\nvoid paletteInitClosestColorGrid(void)'
assert src.count(old_init) == 1
open(path, 'w', encoding='utf-8').write(src)
print('patched')

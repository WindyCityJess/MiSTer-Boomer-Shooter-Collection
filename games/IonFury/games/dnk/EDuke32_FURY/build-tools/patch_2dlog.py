"""MiSTer, debugging: MISTER_HYBRID_2DLOG=<n> logs the first n 2D draws
(rotatesprite): tile, the coordinates in, the screen's out.
usage: patch_2dlog.py <eduke32/source>
"""
import os, sys

root = sys.argv[1]
p = os.path.join(root, 'build/src/engine.cpp')
s = open(p, encoding='utf-8').read()

def replace_once(s, old, new, what):
    if new in s:
        return s
    assert s.count(old) == 1, f'{what}: expected 1 occurrence, got {s.count(old)}'
    return s.replace(old, new)

s = replace_once(s, '''    *syptr += rotatesprite_mister_yofs<<16;
    *z = mulscale16(*z, zoomsc);
    *ret_yxaspect = mulscale16(yx2d, vscale);
    *ret_xyaspect = divscale16(xy2d, vscale);
}
''', '''    *syptr += rotatesprite_mister_yofs<<16;
    *z = mulscale16(*z, zoomsc);
    *ret_yxaspect = mulscale16(yx2d, vscale);
    *ret_xyaspect = divscale16(xy2d, vscale);

    static int log2d = -1;
    if (log2d < 0)
        log2d = getenv("MISTER_HYBRID_2DLOG") ? atoi(getenv("MISTER_HYBRID_2DLOG")) : 0;
    if (log2d > 0)
    {
        log2d--;
        LOG_F(INFO, "mister 2d: tile %d in %d,%d stat %x aspect %d yofs %d vh %d vscale %d -> out %d,%d z %d (screen %dx%d, window y %d..%d)",
              misterRotPicnum, sx >> 16, sy >> 16, dastat, rotatesprite_yxaspect, rotatesprite_mister_yofs, vh, vscale,
              *sxptr >> 16, *syptr >> 16, *z, xdim, ydim, windowxy1.y, windowxy2.y);
    }
}
''', 'log')
s = replace_once(s, '''#ifdef MISTER_HYBRID
int32_t rotatesprite_mister_yofs;
''', '''#ifdef MISTER_HYBRID
int32_t rotatesprite_mister_yofs;
static int32_t misterRotPicnum;  // the tile of the 2D draw being placed (MISTER_HYBRID_2DLOG)
''', 'picnum global')
# dorotatesprite: remember the tile before the placement
import re
m = re.search(r'\n(\s*)dorotspr_handle_bit2\(&sx, &sy, &z, dastat, cx1\+cx2, cy1\+cy2, &ouryxaspect, &ourxyaspect\);', s)
assert m, 'dorotspr_handle_bit2 call'
if 'misterRotPicnum = picnum;' not in s:
    s = s[:m.start()] + '\n' + m.group(1) + '#ifdef MISTER_HYBRID\n' + m.group(1) + 'misterRotPicnum = picnum;\n' + m.group(1) + '#endif' + s[m.start():]
open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('patched')

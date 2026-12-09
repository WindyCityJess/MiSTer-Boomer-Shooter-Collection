"""MiSTer: Ion Fury's 2D art fits the screen at 200 lines.

Ion Fury lays its HUD, menus and text out in a 320x240 space (draw_yxaspect
54613 = 200/240: a 4:3 screen of square pixels) and the port drew its lines
one to one from a 200-line space: the bottom 40 lines, the HUD among them,
fell off the screen at 200 lines (at 240 lines they fit by coincidence).
The 2D space is now as high as rotatesprite_yxaspect makes it (200 for Duke
Nukem 3D, 240 for Ion Fury), its lines one to one where they fit and squeezed
to the screen's height where they don't. Nothing changes for a 200-line space.
usage: patch_hud200.py <eduke32/source>
"""
import os, sys

root = sys.argv[1]
p = os.path.join(root, 'build/src/engine.cpp')
s = open(p, encoding='utf-8').read()
old = '''    int32_t const sx = *sxptr, sy = *syptr + rotatesprite_y_offset;
    int32_t const normxofs = sx-(320<<15), normyofs = sy-(200<<15);
    int32_t zoomsc;

    if (!(dastat & RS_NOCLIP))
    {
        // in the view's window, scaled as it is
        zoomsc = mulscale16(scale(xdimen, yx2d, 320), rotatesprite_yxaspect);
        *sxptr = ((cx1_plus_cx2+2)<<15) + scale(normxofs, xdimen, 320);
        *syptr = ((cy1_plus_cy2+2)<<15) + mulscale16(normyofs, zoomsc);
    }
    else
    {
        zoomsc = mulscale16(scale(xdim, yx2d, 320), rotatesprite_yxaspect);
        *sxptr = (xdim<<15)+32768 + scale(normxofs, xdim, 320);
        *syptr = (ydim<<15)+32768 + mulscale16(normyofs, zoomsc);
        if (dastat & RS_CENTERORIGIN)
            *sxptr += xdim<<15;
    }

    *syptr += rotatesprite_mister_yofs<<16;
    *z = mulscale16(*z, zoomsc);
    *ret_yxaspect = mulscale16(yx2d, rotatesprite_yxaspect);
    *ret_xyaspect = divscale16(xy2d, rotatesprite_yxaspect);
}
'''
new = '''    // The game's 2D space is 320 wide and 200 lines high, or as high as
    // rotatesprite_yxaspect makes it (Ion Fury: 240, its art laid out for a
    // 4:3 screen of square pixels). Its lines are the screen's one to one
    // where they fit (200 at 200 lines, 240 at 240) and squeezed to the
    // screen's height where they do not (Ion Fury at 200 lines).
    int32_t const vh     = rotatesprite_yxaspect == 65536 ? 200 : divscale16(200, rotatesprite_yxaspect);
    int32_t const vscale = divscale16(min(ydim, vh), vh);

    int32_t const sx = *sxptr, sy = *syptr + rotatesprite_y_offset;
    int32_t const normxofs = sx-(320<<15), normyofs = sy-(vh<<15);
    int32_t zoomsc;

    if (!(dastat & RS_NOCLIP))
    {
        // in the view's window, scaled as it is
        zoomsc = mulscale16(scale(xdimen, yx2d, 320), vscale);
        *sxptr = ((cx1_plus_cx2+2)<<15) + scale(normxofs, xdimen, 320);
        *syptr = ((cy1_plus_cy2+2)<<15) + mulscale16(normyofs, zoomsc);
    }
    else
    {
        zoomsc = mulscale16(scale(xdim, yx2d, 320), vscale);
        *sxptr = (xdim<<15)+32768 + scale(normxofs, xdim, 320);
        *syptr = (ydim<<15)+32768 + mulscale16(normyofs, zoomsc);
        if (dastat & RS_CENTERORIGIN)
            *sxptr += xdim<<15;
    }

    *syptr += rotatesprite_mister_yofs<<16;
    *z = mulscale16(*z, zoomsc);
    *ret_yxaspect = mulscale16(yx2d, vscale);
    *ret_xyaspect = divscale16(xy2d, vscale);
}
'''
if new in s:
    print('already patched'); sys.exit(0)
assert s.count(old) == 1
s = s.replace(old, new)
open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('patched')

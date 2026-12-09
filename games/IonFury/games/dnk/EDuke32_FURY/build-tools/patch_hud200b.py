"""MiSTer: Ion Fury's 2D art at 200 lines, second take.

The 240-line picture is right (Ion Fury's HUD sits at the bottom there, as
seen): at 200 lines the whole 2D layout is that picture squeezed to the
screen's height, keeping the center where it is. The 2D space is 200 lines
high, or 200/draw_yxaspect (Ion Fury: 240); where the screen has fewer lines
than that, the draws are scaled down by the ratio. Nothing changes for Duke
Nukem 3D (a 200-line space), nor for Ion Fury at 240 lines.
usage: patch_hud200b.py <eduke32/source>
"""
import os, sys

root = sys.argv[1]
p = os.path.join(root, 'build/src/engine.cpp')
s = open(p, encoding='utf-8').read()
old = '''    int32_t const vh     = rotatesprite_yxaspect == 65536 ? 200 : divscale16(200, rotatesprite_yxaspect);
    int32_t const vscale = divscale16(min(ydim, vh), vh);

    int32_t const sx = *sxptr, sy = *syptr + rotatesprite_y_offset;
    int32_t const normxofs = sx-(320<<15), normyofs = sy-(vh<<15);
'''
new = '''    int32_t const vh     = rotatesprite_yxaspect == 65536 ? 200 : divscale16(200, rotatesprite_yxaspect);
    int32_t const vscale = mulscale16(rotatesprite_yxaspect, divscale16(min(ydim, vh), vh));

    int32_t const sx = *sxptr, sy = *syptr + rotatesprite_y_offset;
    int32_t const normxofs = sx-(320<<15), normyofs = sy-(200<<15);
'''
if new in s:
    print('already patched'); sys.exit(0)
assert s.count(old) == 1
s = s.replace(old, new)
s = s.replace('''    // The game's 2D space is 320 wide and 200 lines high, or as high as
    // rotatesprite_yxaspect makes it (Ion Fury: 240, its art laid out for a
    // 4:3 screen of square pixels). Its lines are the screen's one to one
    // where they fit (200 at 200 lines, 240 at 240) and squeezed to the
    // screen's height where they do not (Ion Fury at 200 lines).
''', '''    // The game's 2D space is 320 wide and 200 lines high, or as high as
    // draw_yxaspect makes it (Ion Fury: 240, its art laid out for a 4:3
    // screen of square pixels, and right at 240 lines). Where the screen has
    // fewer lines than that (Ion Fury at 200 lines), the draws are scaled
    // down by the ratio around the center, so that the picture of the taller
    // mode is squeezed to the screen and nothing falls off the bottom.
''')
open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('patched')

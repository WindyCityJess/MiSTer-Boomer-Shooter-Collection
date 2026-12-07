"""MiSTer: the scripts see a 320x240 screen in every mode.

The core shows every mode 4:3. The scripts read xdim/ydim and lay the HUD
out for the ratio they make: at 320x200 that is 1.6, a 16:10 monitor to Ion
Fury, which shifts its left-aligned HUD 32 pixels off the left edge and 20
lines down (seen with MISTER_HYBRID_2DLOG). With the width already reported
as 320 (patch_conscreen.py), the height is now reported as 240, the 4:3
height for it, and the pixel y coordinates the scripts pass to the drawing
commands (clip rectangles, lines) are scaled back to the screen, as the x
coordinates are. At 240 lines nothing changes.
usage: patch_conscreen2.py <eduke32/source>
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

p, s = load('duke3d/src/mister_port.h')
s = replace_once(s, '''extern int32_t misterConXdim, misterConWindowX1, misterConWindowX2, misterConXScale;
void MiSTer_UpdateConScreen(void);
#define MISTER_CON_XDIM misterConXdim
#define MISTER_CON_WINDOWX1 misterConWindowX1
#define MISTER_CON_WINDOWX2 misterConWindowX2
#define MISTER_CON_X1(x) ((x) * misterConXScale)
#define MISTER_CON_X2(x) (((x) + 1) * misterConXScale - 1)
''', '''extern int32_t misterConXdim, misterConWindowX1, misterConWindowX2, misterConXScale;
extern int32_t misterConYdim, misterConWindowY1, misterConWindowY2;
void MiSTer_UpdateConScreen(void);
#define MISTER_CON_XDIM misterConXdim
#define MISTER_CON_YDIM misterConYdim
#define MISTER_CON_WINDOWX1 misterConWindowX1
#define MISTER_CON_WINDOWX2 misterConWindowX2
#define MISTER_CON_WINDOWY1 misterConWindowY1
#define MISTER_CON_WINDOWY2 misterConWindowY2
#define MISTER_CON_X1(x) ((x) * misterConXScale)
#define MISTER_CON_X2(x) (((x) + 1) * misterConXScale - 1)
#define MISTER_CON_Y1(y) ((y) * ydim / misterConYdim)
#define MISTER_CON_Y2(y) (((y) + 1) * ydim / misterConYdim - 1)
''', 'header')
s = replace_once(s, '''#define MISTER_CON_XDIM xdim
#define MISTER_CON_WINDOWX1 windowxy1.x
#define MISTER_CON_WINDOWX2 windowxy2.x
#define MISTER_CON_X1(x) (x)
#define MISTER_CON_X2(x) (x)
''', '''#define MISTER_CON_XDIM xdim
#define MISTER_CON_YDIM ydim
#define MISTER_CON_WINDOWX1 windowxy1.x
#define MISTER_CON_WINDOWX2 windowxy2.x
#define MISTER_CON_WINDOWY1 windowxy1.y
#define MISTER_CON_WINDOWY2 windowxy2.y
#define MISTER_CON_X1(x) (x)
#define MISTER_CON_X2(x) (x)
#define MISTER_CON_Y1(y) (y)
#define MISTER_CON_Y2(y) (y)
''', 'header stub')
save(p, s)

p, s = load('duke3d/src/mister_port.cpp')
s = replace_once(s, '''int32_t misterConXdim = 320, misterConWindowX1, misterConWindowX2 = 319, misterConXScale = 1;
''', '''int32_t misterConXdim = 320, misterConWindowX1, misterConWindowX2 = 319, misterConXScale = 1;
int32_t misterConYdim = 240, misterConWindowY1, misterConWindowY2 = 239;
''', 'ydim vars')
s = replace_once(s, '''    misterConWindowX1 = windowxy1.x / misterConXScale;
    misterConWindowX2 = (windowxy2.x + 1) / misterConXScale - 1;
''', '''    misterConWindowX1 = windowxy1.x / misterConXScale;
    misterConWindowX2 = (windowxy2.x + 1) / misterConXScale - 1;
    // the 4:3 height for that width (240 for 320): the lines of a 200-line
    // mode are 1.2 pixels tall, and the layout the scripts make for 320x240
    // is squeezed to them by the engine (dorotspr_mister)
    misterConYdim     = MH_IsOpen() ? misterConXdim * 3 / 4 : ydim;
    misterConWindowY1 = windowxy1.y * misterConYdim / ydim;
    misterConWindowY2 = (windowxy2.y + 1) * misterConYdim / ydim - 1;
''', 'ydim update')
s = replace_once(s, '''        LOG_F(INFO, "mister: the screen is %dx%d, the scripts see %dx%d with the view at x %d..%d (y %d..%d)", xdim, ydim,
              misterConXdim, ydim, misterConWindowX1, misterConWindowX2, windowxy1.y, windowxy2.y);
''', '''        LOG_F(INFO, "mister: the screen is %dx%d, the scripts see %dx%d with the view at x %d..%d, y %d..%d", xdim, ydim,
              misterConXdim, misterConYdim, misterConWindowX1, misterConWindowX2, misterConWindowY1, misterConWindowY2);
''', 'log')
save(p, s)

p, s = load('duke3d/src/gamevars.cpp')
for old, new in [('Gv_NewVar("windowy1",              (intptr_t)&windowxy1.y,', 'Gv_NewVar("windowy1",              (intptr_t)&MISTER_CON_WINDOWY1,'),
                 ('Gv_NewVar("windowy2",              (intptr_t)&windowxy2.y,', 'Gv_NewVar("windowy2",              (intptr_t)&MISTER_CON_WINDOWY2,'),
                 ('Gv_NewVar("ydim",                  (intptr_t)&ydim,', 'Gv_NewVar("ydim",                  (intptr_t)&MISTER_CON_YDIM,'),
                 ('aGameVars[Gv_GetVarIndex("windowy1")].global          = (intptr_t)&windowxy1.y;', 'aGameVars[Gv_GetVarIndex("windowy1")].global          = (intptr_t)&MISTER_CON_WINDOWY1;'),
                 ('aGameVars[Gv_GetVarIndex("windowy2")].global          = (intptr_t)&windowxy2.y;', 'aGameVars[Gv_GetVarIndex("windowy2")].global          = (intptr_t)&MISTER_CON_WINDOWY2;'),
                 ('aGameVars[Gv_GetVarIndex("ydim")].global              = (intptr_t)&ydim;', 'aGameVars[Gv_GetVarIndex("ydim")].global              = (intptr_t)&MISTER_CON_YDIM;')]:
    s = replace_once(s, old, new, 'gamevars ' + old[:30])
save(p, s)

p, s = load('duke3d/src/gameexec.cpp')
s = replace_once(s, '''                                  blendidx, MISTER_CON_X1(bound[0].x), bound[0].y, MISTER_CON_X2(bound[1].x), bound[1].y);''',
                    '''                                  blendidx, MISTER_CON_X1(bound[0].x), MISTER_CON_Y1(bound[0].y), MISTER_CON_X2(bound[1].x), MISTER_CON_Y2(bound[1].y));''', 'rotatesprite')
s = replace_once(s, '''                                    MISTER_CON_X1(v.bound[0].x), v.bound[0].y, MISTER_CON_X2(v.bound[1].x), v.bound[1].y, z, 0);''',
                    '''                                    MISTER_CON_X1(v.bound[0].x), MISTER_CON_Y1(v.bound[0].y), MISTER_CON_X2(v.bound[1].x), MISTER_CON_Y2(v.bound[1].y), z, 0);''', 'gametext')
s = replace_once(s, '''v.orientation & (ROTATESPRITE_MAX - 1), MISTER_CON_X1(v.bound[0].x),
                                     v.bound[0].y, MISTER_CON_X2(v.bound[1].x), v.bound[1].y, nZoom);''',
                    '''v.orientation & (ROTATESPRITE_MAX - 1), MISTER_CON_X1(v.bound[0].x),
                                     MISTER_CON_Y1(v.bound[0].y), MISTER_CON_X2(v.bound[1].x), MISTER_CON_Y2(v.bound[1].y), nZoom);''', 'digitalnumber')
s = replace_once(s, '''v.nFlags,
                                 MISTER_CON_X1(v.bound[0].x), v.bound[0].y, MISTER_CON_X2(v.bound[1].x), v.bound[1].y);''',
                    '''v.nFlags,
                                 MISTER_CON_X1(v.bound[0].x), MISTER_CON_Y1(v.bound[0].y), MISTER_CON_X2(v.bound[1].x), MISTER_CON_Y2(v.bound[1].y));''', 'screentext')
s = replace_once(s, '''renderDrawLine(MISTER_CON_X1(v.pos[0].x), v.pos[0].y, MISTER_CON_X1(v.pos[1].x), v.pos[1].y, v.index);''',
                    '''renderDrawLine(MISTER_CON_X1(v.pos[0].x), MISTER_CON_Y1(v.pos[0].y), MISTER_CON_X1(v.pos[1].x), MISTER_CON_Y1(v.pos[1].y), v.index);''', 'drawline256')
s = replace_once(s, '''drawlinergb(MISTER_CON_X1(v.pos[0].x), v.pos[0].y, MISTER_CON_X1(v.pos[1].x), v.pos[1].y, p);''',
                    '''drawlinergb(MISTER_CON_X1(v.pos[0].x), MISTER_CON_Y1(v.pos[0].y), MISTER_CON_X1(v.pos[1].x), MISTER_CON_Y1(v.pos[1].y), p);''', 'drawlinergb')
save(p, s)
print('patched')

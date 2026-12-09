"""MiSTer: the scripts see a 320-wide screen in the 640-wide modes.

The core shows every mode 4:3 (640x200 has half-width pixels), but the
scripts read xdim/ydim and take 640x200 for a 3.2:1 monitor: Ion Fury's HUD
code shifts its elements outward for "widescreen" and they leave the screen
(at 640x240 they sit at the far edges). The xdim, windowx1 and windowx2 the
scripts read are divided by 2 in those modes, and the pixel x coordinates
the scripts hand to the drawing commands (clip rectangles, lines) are
multiplied back. rotatesprite's own coordinates are 320-based already.
usage: patch_conscreen.py <eduke32/source>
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

# ---- mister_port.h ----
p, s = load('duke3d/src/mister_port.h')
s = replace_once(s, '''// The 2D art drawn in `stmt` (the HUD) moved down the screen by `lines`
#define MISTER_HUD(lines, stmt) do { rotatesprite_mister_yofs = (lines); stmt; rotatesprite_mister_yofs = 0; } while (0)
''', '''// The screen as the scripts see it (gamevars.cpp: xdim, windowx1, windowx2):
// 320 wide in the 640-wide modes, which the core shows 4:3 like the others,
// so that scripts laying the HUD out for the aspect ratio do it for 4:3.
// The pixel x coordinates they pass to the drawing commands are scaled back.
extern int32_t misterConXdim, misterConWindowX1, misterConWindowX2, misterConXScale;
void MiSTer_UpdateConScreen(void);
#define MISTER_CON_XDIM misterConXdim
#define MISTER_CON_WINDOWX1 misterConWindowX1
#define MISTER_CON_WINDOWX2 misterConWindowX2
#define MISTER_CON_X1(x) ((x) * misterConXScale)
#define MISTER_CON_X2(x) (((x) + 1) * misterConXScale - 1)

// The 2D art drawn in `stmt` (the HUD) moved down the screen by `lines`
#define MISTER_HUD(lines, stmt) do { rotatesprite_mister_yofs = (lines); stmt; rotatesprite_mister_yofs = 0; } while (0)
''', 'header')
s = replace_once(s, '''#define MISTER_HUD(lines, stmt) do { stmt; } while (0)
#define MISTER_RENDER_POLL() ((void)0)
''', '''#define MISTER_HUD(lines, stmt) do { stmt; } while (0)
#define MISTER_RENDER_POLL() ((void)0)
#define MISTER_CON_XDIM xdim
#define MISTER_CON_WINDOWX1 windowxy1.x
#define MISTER_CON_WINDOWX2 windowxy2.x
#define MISTER_CON_X1(x) (x)
#define MISTER_CON_X2(x) (x)
''', 'header stub')
save(p, s)

# ---- mister_port.cpp ----
p, s = load('duke3d/src/mister_port.cpp')
s = replace_once(s, '''// ---- The renderer's thread ----''', '''// ---- The screen as the scripts see it (mister_port.h) ----
int32_t misterConXdim = 320, misterConWindowX1, misterConWindowX2 = 319, misterConXScale = 1;

void MiSTer_UpdateConScreen(void)
{
    misterConXScale   = (MH_IsOpen() && xdim >= 640 && ydim <= 240) ? xdim / 320 : 1;
    misterConXdim     = xdim / misterConXScale;
    misterConWindowX1 = windowxy1.x / misterConXScale;
    misterConWindowX2 = (windowxy2.x + 1) / misterConXScale - 1;
}

// ---- The renderer's thread ----''', 'con screen')
save(p, s)

# ---- gamevars.cpp: what the scripts read ----
p, s = load('duke3d/src/gamevars.cpp')
for old, new in [('Gv_NewVar("windowx1",              (intptr_t)&windowxy1.x,', 'Gv_NewVar("windowx1",              (intptr_t)&MISTER_CON_WINDOWX1,'),
                 ('Gv_NewVar("windowx2",              (intptr_t)&windowxy2.x,', 'Gv_NewVar("windowx2",              (intptr_t)&MISTER_CON_WINDOWX2,'),
                 ('Gv_NewVar("xdim",                  (intptr_t)&xdim,', 'Gv_NewVar("xdim",                  (intptr_t)&MISTER_CON_XDIM,'),
                 ('aGameVars[Gv_GetVarIndex("windowx1")].global          = (intptr_t)&windowxy1.x;', 'aGameVars[Gv_GetVarIndex("windowx1")].global          = (intptr_t)&MISTER_CON_WINDOWX1;'),
                 ('aGameVars[Gv_GetVarIndex("windowx2")].global          = (intptr_t)&windowxy2.x;', 'aGameVars[Gv_GetVarIndex("windowx2")].global          = (intptr_t)&MISTER_CON_WINDOWX2;'),
                 ('aGameVars[Gv_GetVarIndex("xdim")].global              = (intptr_t)&xdim;', 'aGameVars[Gv_GetVarIndex("xdim")].global              = (intptr_t)&MISTER_CON_XDIM;')]:
    s = replace_once(s, old, new, 'gamevars ' + old[:30])
save(p, s)

# ---- gameexec.cpp: pixel x coordinates from the scripts ----
p, s = load('duke3d/src/gameexec.cpp')
s = replace_once(s, '''                                  blendidx, bound[0].x, bound[0].y, bound[1].x, bound[1].y);''',
                    '''                                  blendidx, MISTER_CON_X1(bound[0].x), bound[0].y, MISTER_CON_X2(bound[1].x), bound[1].y);''', 'rotatesprite')
s = replace_once(s, '''                                    v.bound[0].x, v.bound[0].y, v.bound[1].x, v.bound[1].y, z, 0);''',
                    '''                                    MISTER_CON_X1(v.bound[0].x), v.bound[0].y, MISTER_CON_X2(v.bound[1].x), v.bound[1].y, z, 0);''', 'gametext')
s = replace_once(s, '''v.orientation & (ROTATESPRITE_MAX - 1), v.bound[0].x,
                                     v.bound[0].y, v.bound[1].x, v.bound[1].y, nZoom);''',
                    '''v.orientation & (ROTATESPRITE_MAX - 1), MISTER_CON_X1(v.bound[0].x),
                                     v.bound[0].y, MISTER_CON_X2(v.bound[1].x), v.bound[1].y, nZoom);''', 'digitalnumber')
s = replace_once(s, '''v.nFlags,
                                 v.bound[0].x, v.bound[0].y, v.bound[1].x, v.bound[1].y);''',
                    '''v.nFlags,
                                 MISTER_CON_X1(v.bound[0].x), v.bound[0].y, MISTER_CON_X2(v.bound[1].x), v.bound[1].y);''', 'screentext')
s = replace_once(s, '''renderDrawLine(v.pos[0].x, v.pos[0].y, v.pos[1].x, v.pos[1].y, v.index);''',
                    '''renderDrawLine(MISTER_CON_X1(v.pos[0].x), v.pos[0].y, MISTER_CON_X1(v.pos[1].x), v.pos[1].y, v.index);''', 'drawline256')
s = replace_once(s, '''drawlinergb(v.pos[0].x, v.pos[0].y, v.pos[1].x, v.pos[1].y, p);''',
                    '''drawlinergb(MISTER_CON_X1(v.pos[0].x), v.pos[0].y, MISTER_CON_X1(v.pos[1].x), v.pos[1].y, p);''', 'drawlinergb')
save(p, s)

# ---- kept current: after the view area changes, and every frame ----
p, s = load('duke3d/src/premap.cpp')
s = replace_once(s, '''    videoSetViewableArea(v1.x, v1.y, v2.x-1, v2.y-1);

    G_GetCrosshairColor();''', '''    videoSetViewableArea(v1.x, v1.y, v2.x-1, v2.y-1);
#ifdef MISTER_HYBRID
    MiSTer_UpdateConScreen();
#endif

    G_GetCrosshairColor();''', 'screen area')
save(p, s)
p, s = load('duke3d/src/game.cpp')
s = replace_once(s, '''    g_lastFrameStartTime = timerGetNanoTicks();

#ifdef MISTER_HYBRID
    // The view the other CPU drew since the last frame''', '''    g_lastFrameStartTime = timerGetNanoTicks();

#ifdef MISTER_HYBRID
    MiSTer_UpdateConScreen();
    // The view the other CPU drew since the last frame''', 'drawframe')
save(p, s)
print('patched')

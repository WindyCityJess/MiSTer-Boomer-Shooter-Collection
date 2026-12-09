"""EDuke32 MiSTer (2026-11-19 03:10, Jess: "Ion Fury only half the You Died screen displays"):
when the view rolls (the death fall, the tilt of a kick) the game renders the 3D view into
TILE_TILT (a square tile, 320x320 here) and draws that tile rotated over the whole screen
(game.cpp, rotatesprite_win with RS_AUTO). The hybrid 2D path (dorotspr_mister) scales such
a draw like HUD art, by the game's aspect and the 240-line squeeze, so the tile covered the
left half of a 640-wide screen. That one draw now goes through the classic full-screen
path (mister2DClassic around it): xdim/320 by ydim/200, as on a PC.
usage: patch_tilt.py <eduke32 tree>  (idempotent)"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel); s = open(p, encoding='utf-8', newline='').read(); crlf = '\r\n' in s
    for old, new in pairs:
        if crlf: old, new = old.replace('\n', '\r\n'), new.replace('\n', '\r\n')
        if new in s: continue
        assert s.count(old) == 1, f'{rel}: {old[:70]!r} x{s.count(old)}'
        s = s.replace(old, new)
    open(p, 'w', encoding='utf-8', newline='').write(s); print('patched', rel)

edit('source/build/src/engine.cpp', [
    ('''int32_t mister2DForcePlain;
''', '''int32_t mister2DForcePlain;
// set by the game around a 2D draw that must be laid out as on a PC (the classic
// xdim/320 by ydim/200 of RS_AUTO): the rolled view drawn from TILE_TILT over the screen
int32_t mister2DClassic;
'''),
    ('''#ifdef MISTER_HYBRID
    if (MH_IsOpen())
    {
        dorotspr_mister(sxptr, syptr, z, dastat, cx1_plus_cx2, cy1_plus_cy2, ret_yxaspect, ret_xyaspect);
        return;
    }
#endif
    if ((dastat & RS_AUTO) == 0)
''', '''#ifdef MISTER_HYBRID
    if (MH_IsOpen() && !mister2DClassic)
    {
        dorotspr_mister(sxptr, syptr, z, dastat, cx1_plus_cx2, cy1_plus_cy2, ret_yxaspect, ret_xyaspect);
        return;
    }
#endif
    if ((dastat & RS_AUTO) == 0)
'''),
])

edit('source/duke3d/src/game.cpp', [
    ('''                rotatesprite_win(160 << 16, 100 << 16, tiltZoom, tang + 512, TILE_TILT, 0, 0, 4 + 2 + 64 + 1024);
''', '''#ifdef MISTER_HYBRID
                // MiSTer: the rolled view over the whole screen as on a PC (engine.cpp
                // dorotspr_handle_bit2), not scaled like HUD art (it covered half the screen)
                extern int32_t mister2DClassic;
                mister2DClassic = 1;
#endif
                rotatesprite_win(160 << 16, 100 << 16, tiltZoom, tang + 512, TILE_TILT, 0, 0, 4 + 2 + 64 + 1024);
#ifdef MISTER_HYBRID
                mister2DClassic = 0;
#endif
'''),
])
print('tilt OK')

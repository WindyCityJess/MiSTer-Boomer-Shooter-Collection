"""ECWolf (Wolfenstein 3D, Spear of Destiny) and EC7Wolf (Corridor 7) on the MiSTer (WindyCityJess, written with AI
assistance, 2026-12-04; Jess: "Give all games a projected crosshair"): a small cross in the middle of the view.
Wolfenstein's shots go along the view's center column with no vertical aim and hit the first thing there, so the
middle of the view is where a shot lands on the screen: the projected crosshair of these games is a center cross.
Drawn into the 8-bit frame right after the view is rendered (ThreeDRefresh, wl_draw.cpp), before the weapon,
in a light color; not while a menu or the automap is up (ThreeDRefresh is not called then). Under MISTER_HYBRID.
Idempotent. usage: patch_eccrosshair.py <ecwolf or ec7wolf tree>"""
import os, sys
p = os.path.join(sys.argv[1], 'src/wl_draw.cpp')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
old = '''#ifdef MISTER_HYBRID
	InterpolateActors();
	R_RenderView();
	RestoreActors();
#else
	R_RenderView();
#endif

	VL_UnlockSurface();
	vbuf = NULL;
'''.replace('\n', nl)
new = '''#ifdef MISTER_HYBRID
	InterpolateActors();
	R_RenderView();
	RestoreActors();
	// The projected crosshair (WindyCityJess, 2026-12-04): Wolfenstein's shots go along the center column of
	// the view, so the point a shot lands on the screen is its middle: a small cross there, in the 8-bit frame
	{
		const int cx = viewwidth / 2, cy = viewheight / 2, s = viewheight >= 400 ? 2 : 1;
		const byte col = 0x1c;   // a light gray of the Wolfenstein palette
		for(int i = 4 * s; i <= 10 * s; i++)
		{
			if(cx - i >= 0) vbuf[cy * vbufPitch + cx - i] = col;
			if(cx + i < viewwidth) vbuf[cy * vbufPitch + cx + i] = col;
			if(cy - i >= 0) vbuf[(cy - i) * vbufPitch + cx] = col;
			if(cy + i < viewheight) vbuf[(cy + i) * vbufPitch + cx] = col;
		}
	}
#else
	R_RenderView();
#endif

	VL_UnlockSurface();
	vbuf = NULL;
'''.replace('\n', nl)
CROSS = new[new.index('\t// The projected crosshair'):new.index('#else')]
# EC7Wolf (Corridor 7) has no actor interpolation block: the plain render call
old7 = '''	R_RenderView();

	VL_UnlockSurface();
	vbuf = NULL;
'''.replace('\n', nl)
new7 = ('''	R_RenderView();
#ifdef MISTER_HYBRID
'''.replace('\n', nl) + CROSS + '''#endif

	VL_UnlockSurface();
	vbuf = NULL;
'''.replace('\n', nl))
if new in s or new7 in s:
    print('wl_draw.cpp already')
elif s.count(old) == 1:
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s.replace(old, new))
    print('wl_draw.cpp patched')
else:
    assert s.count(old7) == 1, ('wl_draw.cpp', s.count(old), s.count(old7))
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s.replace(old7, new7))
    print('wl_draw.cpp patched (Corridor 7)')

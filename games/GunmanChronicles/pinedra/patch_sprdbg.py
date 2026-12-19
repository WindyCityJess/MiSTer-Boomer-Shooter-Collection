"""A test build's client only (build_gamelibs.sh with SPRDBG=1): every HUD sprite draw (SPR_Draw, SPR_DrawHoles,
SPR_DrawAdditive) at least 50 pixels wide or with the whole sprite (no rectangle), and every FillRGBA at least 100
wide, is logged with its source file and line, place and size ("[sprdbg] ...", once in 2 s per call site). To find
what draws a picture on the screen. WindyCityJess, 2026-12-18. Written with the assistance of AI.
usage: patch_sprdbg.py <tree>"""
import pathlib, sys

p = pathlib.Path(sys.argv[1]) / "cl_dll/cl_util.h"
t = p.read_text(encoding="utf-8")
if "GM_SPRDBG" in t:
    print("already cl_dll/cl_util.h"); sys.exit()
anchor = "#define SPR_DrawAdditive (*gEngfuncs.pfnSPR_DrawAdditive)\n"
assert t.count(anchor) == 1
dbg = r'''
// MiSTer Pinedra test build: what draws large HUD pictures (patch_sprdbg.py)
#define GM_SPRDBG(kind, x, y, w, h) do { static float s_t = -10.0f; const float now = gEngfuncs.GetClientTime(); \
	if (now - s_t > 2.0f || now < s_t) { s_t = now; gEngfuncs.Con_Printf("[sprdbg] %s %s:%d x=%d y=%d w=%d h=%d\n", \
	kind, __FILE__, __LINE__, (int)(x), (int)(y), (int)(w), (int)(h)); } } while (0)
// a rect_s is int left, right, top, bottom; call sites pass 0 / nullptr for the whole sprite
static inline int GmRcW(const void* rc) { return rc ? ((const int*)rc)[1] - ((const int*)rc)[0] : -1; }
static inline int GmRcH(const void* rc) { return rc ? ((const int*)rc)[3] - ((const int*)rc)[2] : -1; }
#define GM_RCW(rc) GmRcW(rc)
#define GM_RCH(rc) GmRcH(rc)
#undef SPR_Draw
#undef SPR_DrawHoles
#undef SPR_DrawAdditive
#define SPR_Draw(f, x, y, rc) do { if (!(rc) || GM_RCW(rc) >= 50) GM_SPRDBG("draw", x, y, GM_RCW(rc), GM_RCH(rc)); (*gEngfuncs.pfnSPR_Draw)(f, x, y, rc); } while (0)
#define SPR_DrawHoles(f, x, y, rc) do { if (!(rc) || GM_RCW(rc) >= 50) GM_SPRDBG("holes", x, y, GM_RCW(rc), GM_RCH(rc)); (*gEngfuncs.pfnSPR_DrawHoles)(f, x, y, rc); } while (0)
#define SPR_DrawAdditive(f, x, y, rc) do { if (!(rc) || GM_RCW(rc) >= 50) GM_SPRDBG("additive", x, y, GM_RCW(rc), GM_RCH(rc)); (*gEngfuncs.pfnSPR_DrawAdditive)(f, x, y, rc); } while (0)
'''
t = t.replace(anchor, anchor + dbg)
fill = "#define FillRGBA (*gEngfuncs.pfnFillRGBA)\n"
assert t.count(fill) == 1
t = t.replace(fill, fill + r'''#undef FillRGBA
#define FillRGBA(x, y, w, h, r, g, b, a) do { if ((w) >= 100) GM_SPRDBG("fill", x, y, w, h); (*gEngfuncs.pfnFillRGBA)(x, y, w, h, r, g, b, a); } while (0)
''')
p.write_text(t, encoding="utf-8", newline="\n")
print("ok cl_dll/cl_util.h (sprite draw log)")

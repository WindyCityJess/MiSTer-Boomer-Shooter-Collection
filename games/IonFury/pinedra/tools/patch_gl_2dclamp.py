"""EDuke32 on the Pinedra GPU core: MISTER_HYBRID_2DCLAMP=first-last also in the OpenGL path.

The hybrid build keeps a 2D draw of a tile in the range inside the clip rectangle (patch_2dclamp.py: A.W.O.L.'s
comic captions, tiles 12000-12199, drawn larger than their 16:9 page to be read on a 4:3 screen). That code sits in
the software rotatesprite; with Polymost the draw left for polymost_dorotatesprite() before it, and on Pinedra the
captions ran off the right edge of the screen (seen on the SS1, 2026-12-14).

Here the same is done on the draw's own coordinates before it is handed to Polymost, for an unrotated tile (the
captions are): the draw's place on the screen is worked out as the software path does, a tile wider or taller than
the rectangle gets a smaller zoom, and one past the right or bottom edge is moved left or up.
Idempotent. WindyCityJess, 2026-12-14; written with the assistance of AI.

usage: patch_gl_2dclamp.py <eduke32 tree>"""
import os, sys

p = os.path.join(sys.argv[1], "source/build/src/engine.cpp")
s = open(p, encoding="utf-8", newline="").read()
nl = "\r\n" if "\r\n" in s else "\n"
old = """    if (videoGetRenderMode() >= REND_POLYMOST && in3dmode())
    {
        polymost_dorotatesprite(sx,sy,z,a,picnum,dashade,dapalnum,dastat,daalpha,dablend,cx1,cy1,cx2,cy2,uniqid);
        return;
    }
""".replace("\n", nl)
new = """    if (videoGetRenderMode() >= REND_POLYMOST && in3dmode())
    {
#ifdef MISTER_HYBRID
        // MISTER_HYBRID_2DCLAMP=first-last, as in the software path below (patch_gl_2dclamp.py): an unrotated
        // tile of the range is kept inside the clip rectangle
        {
            static int clampFirst = -2, clampLast = -2;
            if (clampFirst == -2)
            {
                char const *env = getenv("MISTER_HYBRID_2DCLAMP");
                clampFirst = env ? atoi(env) : -1;
                clampLast = (env && strchr(env, '-')) ? atoi(strchr(env, '-') + 1) : clampFirst;
            }
            if (picnum >= clampFirst && picnum <= clampLast && (a & 2047) == 0)
            {
                int32_t const kx1 = clamp(cx1, 0, xdim-1), ky1 = clamp(cy1, 0, ydim-1);
                int32_t const kx2 = clamp(cx2, 0, xdim-1), ky2 = clamp(cy2, 0, ydim-1);
                int32_t const limw = (kx2+1-kx1)<<16, limh = (ky2+1-ky1)<<16;
                int32_t const xs = tilesiz[picnum].x, ys = tilesiz[picnum].y;
                int32_t const xo = (dastat & RS_TOPLEFT) ? 0 : picanm[picnum].xofs + (xs>>1);
                int32_t yo = (dastat & RS_TOPLEFT) ? 0 : picanm[picnum].yofs + (ys>>1);
                if (dastat & RS_YFLIP) yo = ys-yo;

                for (int pass = 0; pass < 2 && xs > 0 && ys > 0; pass++)
                {
                    // where the draw lands: its origin, and one unit further (the scale of a move)
                    int32_t tx = sx, ty = sy, tz = z, ux = sx+65536, uy = sy+65536, uz = z, ya, xa, ya2, xa2;
                    dorotspr_handle_bit2(&tx, &ty, &tz, dastat, kx1+kx2, ky1+ky2, &ya, &xa);
                    dorotspr_handle_bit2(&ux, &uy, &uz, dastat, kx1+kx2, ky1+ky2, &ya2, &xa2);
                    int32_t const yv = tz;
                    int32_t const xv = ((dastat&RS_AUTO) || (dastat&RS_NOCLIP) == 0) ? mulscale16(tz, xa) : tz;
                    int64_t const w = (int64_t)xv*xs, h = (int64_t)yv*ys;
                    int64_t const left = tx - (int64_t)xv*xo, top = ty - (int64_t)yv*yo;

                    if (pass == 0 && (w > limw || h > limh) && w > 0 && h > 0)
                    {
                        // wider or taller than the rectangle: a smaller zoom, then placed again
                        int64_t const fx = ((int64_t)limw<<16)/w, fy = ((int64_t)limh<<16)/h;
                        z = (int32_t)(((int64_t)z * (min(fx, fy) - 256)) >> 16);
                        continue;
                    }
                    int64_t const overx = left + w - ((int64_t)(kx2+1)<<16), overy = top + h - ((int64_t)(ky2+1)<<16);
                    if (overx > 0 && left - overx >= ((int64_t)kx1<<16) && ux != tx)
                        sx -= (int32_t)((overx<<16) / (ux - tx));
                    if (overy > 0 && top - overy >= ((int64_t)ky1<<16) && uy != ty)
                        sy -= (int32_t)((overy<<16) / (uy - ty));
                    break;
                }
            }
        }
#endif
        polymost_dorotatesprite(sx,sy,z,a,picnum,dashade,dapalnum,dastat,daalpha,dablend,cx1,cy1,cx2,cy2,uniqid);
        return;
    }
""".replace("\n", nl)
if "patch_gl_2dclamp.py" in s:
    print("engine.cpp already (GL 2D clamp)")
else:
    assert s.count(old) == 1, s.count(old)
    open(p, "w", encoding="utf-8", newline="").write(s.replace(old, new))
    print("patched engine.cpp (GL 2D clamp)")

/* f3dtest.cpp — the Fast3D interpreter (port/fast3d/gfx_pc.cpp) A/B-checked and timed without the game, for both
 * Turok builds: display lists like Turok's (its combiners, the two-texture blend by the LOD fraction, fog, shading,
 * lighting, G_TRI1 / G_TRI2 / G_TRI4, texture and fill rectangles, matrices, a moving camera) run through gfx_run.
 *   - every call Fast3D makes into its renderer is fingerprinted (the "interpreter" hash: each batch's floats, the
 *     shaders, depth / blend modes, viewport, scissor, textures and their images, sampler settings, clears);
 *   - built with the Pinedra renderer (gfx_pinedra.cpp + pndbench.cpp's stub GL): the GL fingerprint as pndbench's;
 *   - built with the software rasterizer (gfx_soft.cpp, the hybrid build's): a checksum of each finished frame.
 * Two builds of gfx_pc.cpp that print the same numbers drive both renderers the same way. Display-list addresses are
 * 32-bit words, so it runs as ARM code (qemu-arm, or the MiSTer):
 *   f3dtest [frames (3)] [repeat (1)]        the scene's frames, drawn `repeat` times (the timing: qemu's counts)
 * Built by tools/f3dtest.sh. Pinedra port, 2026-12-09 (WindyCityJess, written with AI assistance).
 * GPL-2.0-or-later like the rest of port/fast3d. */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <cmath>
#include <vector>
#include <PR/ultratypes.h>
#include <PR/gbi.h>
#include "gbi_ext.h"
extern "C" {
#include <PR/gu.h>
#include "gfx_api.h"
}
#include "gfx_cc.h"
#if defined(F3DTEST_PINEDRA)
#define PNDBENCH_NO_MAIN 1
#include "pndbench.cpp"
#else
#include "gfx_soft.h"
#endif

/* ------------------------------------------------------------------ what gfx_pc.cpp needs from the game */
extern "C" {
int g_cfg_widescreen = 0;
float g_turok_aspect = 4.f / 3.f;
int g_turok_cur_node = 0, g_turok_cur_obj_type = 0;
int g_turok_internal_w = 0, g_turok_internal_h = 0;
void sysFatalError(const char *fmt, ...) { fprintf(stderr, "f3dtest: fatal error: %s\n", fmt); exit(2); }
void sysLogPrintf(s32 level, const char *fmt, ...) { (void)level; (void)fmt; }
}

/* ------------------------------------------------------------------ the fingerprint of the renderer calls */
static uint64_t ifp = 1469598103934665603ULL;
static inline void imix(uint64_t v) { ifp ^= v; ifp *= 1099511628211ULL; ifp ^= ifp >> 29; }
static inline void imixf(float f) { uint32_t u; memcpy(&u, &f, 4); imix(u); }
static unsigned long n_batches = 0, n_tris = 0;

static GfxRenderingAPI *R;      /* the real renderer */
static GfxRenderingAPI W;       /* the wrapper Fast3D talks to */
static struct ShaderProgram *w_create(uint64_t a, uint32_t b) { imix(0x51); imix(a); imix(b); return R->create_and_load_new_shader(a, b); }
static struct ShaderProgram *w_lookup(uint64_t a, uint32_t b) { return R->lookup_shader(a, b); }
static void w_load(struct ShaderProgram *p) {
    /* the shader by its ids (the renderer's pointer differs between builds) */
    imix(0x52); imix((uint64_t)(uintptr_t)p != 0); R->load_shader(p);
}
static uint32_t w_newtex(void) { imix(0x53); return R->new_texture(); }
static void w_select(int t, uint32_t id, bool lin) { imix(0x54); imix(t); imix(id); imix(lin); R->select_texture(t, id, lin); }
static void w_upload(const uint8_t *px, uint32_t w, uint32_t h, bool mip) {
    imix(0x55); imix(w); imix(h); imix(mip);
    for (uint32_t i = 0; i < w * h * 4; i++) { ifp ^= px[i]; ifp *= 1099511628211ULL; }
    R->upload_texture(px, w, h, mip);
}
static void w_sampler(int t, bool lin, uint32_t s, uint32_t tt, bool mip) { imix(0x56); imix(t); imix(lin); imix(s); imix(tt); imix(mip); R->set_sampler_parameters(t, lin, s, tt, mip); }
static void w_depth(bool a, bool b, bool c, bool d, uint16_t z) { imix(0x57); imix(a | b << 1 | c << 2 | d << 3); imix(z); R->set_depth_mode(a, b, c, d, z); }
static void w_range(float n, float f) { imix(0x58); imixf(n); imixf(f); R->set_depth_range(n, f); }
static void w_vp(int x, int y, int w, int h) { imix(0x59); imix(x); imix(y); imix(w); imix(h); R->set_viewport(x, y, w, h); }
static void w_sc(int x, int y, int w, int h) { imix(0x5a); imix(x); imix(y); imix(w); imix(h); R->set_scissor(x, y, w, h); }
static void w_alpha(bool a, bool m) { imix(0x5b); imix(a | m << 1); R->set_use_alpha(a, m); }
static void w_draw(float *buf, size_t len, size_t ntri) {
    imix(0x5c); imix(len); imix(ntri);
    for (size_t i = 0; i < len; i++) imixf(buf[i]);
    n_batches++; n_tris += ntri;
    R->draw_triangles(buf, len, ntri);
}
static void w_clear(bool c, bool d) { imix(0x5d); imix(c | d << 1); R->clear_framebuffer(c, d); }
static void w_delete(uint32_t id) { imix(0x5e); imix(id); R->delete_texture(id); }

/* ------------------------------------------------------------------ the window manager: none */
static void wm_init(const struct GfxWindowInitSettings *) {}
static void wm_get_dimensions(uint32_t *w, uint32_t *h, int32_t *x, int32_t *y) { *w = 320; *h = 240; if (x) *x = 0; if (y) *y = 0; }
static void wm_events(void) {}
static bool wm_start_frame(void) { return true; }
static void wm_swap(void) {}
static void wm_set_fps(int) {}
static uint32_t wm_screen_fb(void) { return 0; }
static GfxWindowManagerAPI wm;

/* ------------------------------------------------------------------ the scene */
static uint32_t srng = 0x1234567u;
static inline uint32_t srnd(void) { srng ^= srng << 13; srng ^= srng >> 17; srng ^= srng << 5; return srng; }
static inline float sfrnd(void) { return (srnd() & 0xffffff) / 16777216.f; }

static Gfx dl[200000];
static Vtx vtx[120000];
static Mtx mtx[2048];
static Vp scene_vp;
static Lights1 lights;
static uint16_t tex16[6][32 * 32];

struct Obj { int kind, nverts; float x, y, z, rot, size; bool light, cull, use_tri4; uint8_t prim[4], env[4]; int tex0, tex1; };
static std::vector<Obj> objs;

static void make_scene(void) {
    for (int t = 0; t < 6; t++) for (int i = 0; i < 32 * 32; i++) {
        const int x = i & 31, y = i >> 5;
        const uint16_t r = (uint16_t)((x * (t + 3) + y) & 31), g = (uint16_t)((y * (t + 1) + 7) & 31), b = (uint16_t)((x ^ y ^ (t * 5)) & 31);
        const uint16_t c = (uint16_t)(r << 11 | g << 6 | b << 1 | (((x + y + t) & 7) ? 1 : 0));
        tex16[t][i] = (uint16_t)(c >> 8 | c << 8);   /* big-endian, as the cartridge's */
    }
    lights = gdSPDefLights1(60, 60, 60, 200, 180, 160, 40, 80, 40);
    scene_vp.vp.vscale[0] = 320 * 2; scene_vp.vp.vscale[1] = 240 * 2; scene_vp.vp.vscale[2] = G_MAXZ / 2; scene_vp.vp.vscale[3] = 0;
    scene_vp.vp.vtrans[0] = 320 * 2; scene_vp.vp.vtrans[1] = 240 * 2; scene_vp.vp.vtrans[2] = G_MAXZ / 2; scene_vp.vp.vtrans[3] = 0;
    for (int i = 0; i < 230; i++) {
        Obj o;
        const uint32_t k = srnd() % 100;
        o.kind = k < 50 ? 0 : (k < 70 ? 1 : (k < 80 ? 2 : (k < 88 ? 3 : (k < 94 ? 4 : 5))));
        o.nverts = 16 + (int)(srnd() % 3) * 8;
        o.x = (sfrnd() - 0.5f) * 3000.f; o.y = (sfrnd() - 0.6f) * 400.f; o.z = -200.f - sfrnd() * 2600.f;
        o.rot = sfrnd() * 6.28f; o.size = 40.f + sfrnd() * 220.f;
        o.light = o.kind == 1 && (srnd() & 1); o.cull = (srnd() % 4) != 0; o.use_tri4 = (srnd() % 3) != 0;
        for (int c = 0; c < 4; c++) { o.prim[c] = (uint8_t)srnd(); o.env[c] = (uint8_t)srnd(); }
        o.prim[3] = (uint8_t)(128 + (srnd() & 127));
        o.tex0 = (int)(srnd() % 6); o.tex1 = (int)(srnd() % 6);
        objs.push_back(o);
    }
}

static void mtx_of(float m[4][4], float x, float y, float z, float rot, float s) {
    const float c = cosf(rot) * s, sn = sinf(rot) * s;
    float r[4][4] = { { c, 0, -sn, 0 }, { 0, s, 0, 0 }, { sn, 0, c, 0 }, { x, y, z, 1 } };
    memcpy(m, r, sizeof r);
}

/* one frame's display list; cam: the camera's sideways position */
static Gfx *build_frame(float cam) {
    Gfx *g = dl;
    Vtx *v = vtx;
    Mtx *m = mtx;
    u16 pn;
    gDPPipeSync(g++);
    gDPSetScissor(g++, G_SC_NON_INTERLACE, 0, 0, 320, 240);
    gSPViewport(g++, &scene_vp);
    gSPClearGeometryMode(g++, 0xffffffff);
    gSPTexture(g++, 0xffff, 0xffff, 0, G_TX_RENDERTILE, G_ON);
    guPerspective(m, &pn, 60.f, 320.f / 240.f, 10.f, 5000.f, 1.f);
    gSPPerspNormalize(g++, pn);
    gSPMatrix(g++, m++, G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH);
    gSPFogPosition(g++, 960, 1000);
    gDPSetFogColor(g++, 0x58, 0x6c, 0x80, 0xff);
    const int lod_frac = 140;
    for (size_t oi = 0; oi < objs.size(); oi++) {
        const Obj &o = objs[oi];
        gDPPipeSync(g++);
        /* the combiner and the modes of the kind */
        switch (o.kind) {
            case 0:   /* level geometry: (tex0 + (tex1 - tex0) * LOD fraction) * shade, fog */
                gDPSetCycleType(g++, G_CYC_2CYCLE);
                gDPSetTextureLOD(g++, G_TL_LOD);
                gDPSetCombineLERP(g++, TEXEL1, TEXEL0, LOD_FRACTION, TEXEL0, 0, 0, 0, TEXEL0, COMBINED, 0, SHADE, 0, 0, 0, 0, COMBINED);
                gDPSetRenderMode(g++, G_RM_FOG_SHADE_A, G_RM_AA_ZB_OPA_SURF2);
                break;
            case 1:   /* objects: texture * shade, fog */
                gDPSetCycleType(g++, G_CYC_2CYCLE);
                gDPSetTextureLOD(g++, G_TL_TILE);
                gDPSetCombineLERP(g++, TEXEL0, 0, SHADE, 0, TEXEL0, 0, SHADE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
                gDPSetRenderMode(g++, G_RM_FOG_SHADE_A, G_RM_AA_ZB_OPA_SURF2);
                break;
            case 2:   /* cut-outs */
                gDPSetCycleType(g++, G_CYC_2CYCLE);
                gDPSetCombineLERP(g++, TEXEL0, 0, SHADE, 0, TEXEL0, 0, SHADE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
                gDPSetRenderMode(g++, G_RM_FOG_SHADE_A, G_RM_AA_ZB_TEX_EDGE2);
                break;
            case 3:   /* mix(prim, env, tex) * shade, translucent */
                gDPSetCycleType(g++, G_CYC_2CYCLE);
                gDPSetCombineLERP(g++, PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, TEXEL0, 0, PRIMITIVE, 0, COMBINED, 0, SHADE, 0, 0, 0, 0, COMBINED);
                gDPSetRenderMode(g++, G_RM_FOG_SHADE_A, G_RM_AA_ZB_XLU_SURF2);
                break;
            case 4:   /* prim * shade, untextured */
                gDPSetCycleType(g++, G_CYC_2CYCLE);
                gDPSetCombineLERP(g++, PRIMITIVE, 0, SHADE, 0, 0, 0, 0, SHADE, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
                gDPSetRenderMode(g++, G_RM_FOG_SHADE_A, G_RM_AA_ZB_OPA_SURF2);
                break;
            default:  /* shade only, 1 cycle, no fog */
                gDPSetCycleType(g++, G_CYC_1CYCLE);
                gDPSetCombineMode(g++, G_CC_SHADE, G_CC_SHADE);
                gDPSetRenderMode(g++, G_RM_AA_ZB_OPA_SURF, G_RM_AA_ZB_OPA_SURF2);
                break;
        }
        gDPSetTextureFilter(g++, (oi & 3) ? G_TF_BILERP : G_TF_POINT);
        gDPSetTexturePersp(g++, G_TP_PERSP);
        gDPSetPrimColor(g++, 0, lod_frac, o.prim[0], o.prim[1], o.prim[2], o.prim[3]);
        gDPSetEnvColor(g++, o.env[0], o.env[1], o.env[2], o.env[3]);
        if (o.kind <= 3) {
            gDPLoadMultiBlockS(g++, tex16[o.tex0], 0, G_TX_RENDERTILE, G_IM_FMT_RGBA, G_IM_SIZ_16b, 32, 32, 0,
                               G_TX_WRAP | ((oi & 4) ? G_TX_MIRROR : 0), G_TX_WRAP, 5, 5, G_TX_NOLOD, G_TX_NOLOD);
            if (o.kind == 0)
                gDPLoadMultiBlockS(g++, tex16[o.tex1], 256, G_TX_RENDERTILE + 1, G_IM_FMT_RGBA, G_IM_SIZ_16b, 32, 32, 0,
                                   G_TX_WRAP, G_TX_WRAP, 5, 5, 1, 1);
        }
        u32 geo = G_ZBUFFER | G_SHADE | G_SHADING_SMOOTH;
        if (o.kind != 5) geo |= G_FOG;
        if (o.cull) geo |= G_CULL_BACK;
        if (o.light) geo |= G_LIGHTING;
        gSPClearGeometryMode(g++, 0xffffffff);
        gSPSetGeometryMode(g++, geo);
        if (o.light) gSPSetLights1(g++, lights);
        float mf[4][4];
        mtx_of(mf, o.x - cam, o.y, o.z, o.rot, o.size / 100.f);
        guMtxF2L(mf, m);
        gSPMatrix(g++, m++, G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH);
        /* a grid of vertices, loaded 16 (G_TRI4) or up to 32 (G_TRI2 / G_TRI1) at a time; its quads drawn */
        const int cols = 4, rows_per_load = o.use_tri4 ? 4 : o.nverts / 4;
        const int loads = o.use_tri4 ? (o.nverts + 15) / 16 : 1;
        uint32_t vr = srnd();
        for (int ld = 0; ld < loads; ld++) {
            const int n = o.use_tri4 ? 16 : rows_per_load * cols;
            Vtx *vb = v;
            for (int i = 0; i < n; i++, v++) {
                const int cx = i % cols, cy = i / cols + ld * 3;
                vr = vr * 1664525u + 1013904223u;
                v->v.ob[0] = (short)(cx * 100 - 150 + (int)(vr >> 28)); v->v.ob[1] = (short)((vr >> 20) & 63);
                v->v.ob[2] = (short)(cy * 100 - 150);
                v->v.flag = 0;
                v->v.tc[0] = (short)(cx * 32 * 32); v->v.tc[1] = (short)(cy * 32 * 32);
                if (o.light) { v->n.n[0] = (signed char)((vr >> 8) & 63); v->n.n[1] = 100; v->n.n[2] = (signed char)(((vr >> 16) & 63) - 32); v->n.a = 255; }
                else { v->v.cn[0] = (uint8_t)(vr >> 24); v->v.cn[1] = (uint8_t)(vr >> 16); v->v.cn[2] = (uint8_t)(vr >> 8); v->v.cn[3] = (uint8_t)(200 + (vr & 55)); }
            }
            gSPVertex(g++, vb, n, 0);
            const int qrows = n / cols - 1;
            if (o.use_tri4) {
                /* G_TRI4: four triangles of 4-bit indices (gfx_sp_tri4): tri k = (w1 >> 8k & 15, w1 >> 8k+4 & 15, w0 >> 4k & 15) */
                std::vector<int> t;
                for (int r = 0; r < qrows; r++) for (int c = 0; c < cols - 1; c++) {
                    const int a = r * cols + c, b = a + 1, d = a + cols, e = d + 1;
                    t.push_back(a); t.push_back(b); t.push_back(e); t.push_back(a); t.push_back(e); t.push_back(d);
                }
                for (size_t q = 0; q < t.size(); q += 12) {
                    uint32_t w0 = (uint32_t)G_TRI4 << 24, w1 = 0;
                    for (int k = 0; k < 4 && q + k * 3 < t.size(); k++) {
                        w1 |= (uint32_t)t[q + k * 3] << (8 * k) | (uint32_t)t[q + k * 3 + 1] << (8 * k + 4);
                        w0 |= (uint32_t)t[q + k * 3 + 2] << (4 * k);
                    }
                    g->words.w0 = w0; g->words.w1 = w1; g++;
                }
            } else {
                for (int r = 0; r < qrows; r++) for (int c = 0; c < cols - 1; c++) {
                    const int a = r * cols + c, b = a + 1, d = a + cols, e = d + 1;
                    if ((r + c) % 3 == 0) { gSP1Triangle(g++, a, b, e, 0); gSP1Triangle(g++, a, e, d, 0); }
                    else gSP2Triangles(g++, a, b, e, 0, a, e, d, 0);
                }
            }
        }
    }
    /* the HUD: texture rectangles and a fill rectangle, 1 cycle */
    gDPPipeSync(g++);
    gDPSetCycleType(g++, G_CYC_1CYCLE);
    gDPSetCombineMode(g++, G_CC_DECALRGBA, G_CC_DECALRGBA);
    gDPSetRenderMode(g++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    gDPLoadMultiBlockS(g++, tex16[2], 0, G_TX_RENDERTILE, G_IM_FMT_RGBA, G_IM_SIZ_16b, 32, 32, 0, G_TX_CLAMP, G_TX_CLAMP, 5, 5, G_TX_NOLOD, G_TX_NOLOD);
    for (int i = 0; i < 12; i++)
        gSPTextureRectangle(g++, (10 + i * 24) << 2, 200 << 2, (30 + i * 24) << 2, 220 << 2, G_TX_RENDERTILE, 0, 0, 1 << 10, 1 << 10);
    gDPPipeSync(g++);
    gDPSetCycleType(g++, G_CYC_FILL);
    gDPSetFillColor(g++, 0x10011001);
    gDPFillRectangle(g++, 300, 10, 310, 20);
    gDPFullSync(g++);
    gSPEndDisplayList(g++);
    if (g - dl > (long)(sizeof dl / sizeof dl[0]) || v - vtx > (long)(sizeof vtx / sizeof vtx[0])) { fprintf(stderr, "f3dtest: scene too big\n"); exit(2); }
    return dl;
}

int main(int argc, char **argv) {
    const int frames = argc > 1 ? atoi(argv[1]) : 3, repeat = argc > 2 ? atoi(argv[2]) : 1;
#if defined(F3DTEST_PINEDRA)
    g_hash = getenv("F3DTEST_NOGL") == nullptr;   /* the stub GL keeps the state (the GL fingerprint) */
    setenv("TUROK_PND_LOG", "0", 1);
    R = &gfx_pinedra_api;
    gfx_pinedra_set_window_size(320, 240);
    const char *which = "pinedra";
#else
    R = &gfx_soft_api;
    const char *which = "soft";
#endif
    W = *R;
    W.create_and_load_new_shader = w_create; W.lookup_shader = w_lookup; W.load_shader = w_load; W.new_texture = w_newtex;
    W.select_texture = w_select; W.upload_texture = w_upload; W.set_sampler_parameters = w_sampler; W.set_depth_mode = w_depth;
    W.set_depth_range = w_range; W.set_viewport = w_vp; W.set_scissor = w_sc; W.set_use_alpha = w_alpha; W.draw_triangles = w_draw;
    W.clear_framebuffer = w_clear; W.delete_texture = w_delete;
    memset(&wm, 0, sizeof wm);
    wm.init = wm_init; wm.get_dimensions = wm_get_dimensions; wm.handle_events = wm_events; wm.start_frame = wm_start_frame;
    wm.swap_buffers_begin = wm_swap; wm.swap_buffers_end = wm_swap; wm.set_target_fps = wm_set_fps; wm.get_screen_framebuffer = wm_screen_fb;
    GfxInitSettings st;
    memset(&st, 0, sizeof st);
    st.wapi = &wm; st.rapi = &W;
    st.window_settings.title = "f3dtest"; st.window_settings.width = 320; st.window_settings.height = 240;
    gfx_init(&st);
    gfx_framebuffers_enabled = 0;
    make_scene();
    uint64_t soft_fp = 1469598103934665603ULL;
    for (int rep = 0; rep < repeat; rep++) {
        for (int f = 0; f < frames; f++) {
            Gfx *d = build_frame(f * 37.f);
            gfx_start_frame();
            gfx_run(d);
            gfx_end_frame();
#if !defined(F3DTEST_PINEDRA)
            int w = 0, h = 0;
            const uint32_t *px = gfx_soft_color_buffer(&w, &h);
            if (px && rep == 0) for (long i = 0; i < (long)w * h; i++) { soft_fp ^= px[i]; soft_fp *= 1099511628211ULL; }
#endif
        }
    }
    printf("f3dtest %s: %d frames x %d: %lu batches, %lu triangles a pass; interpreter %016llx", which, frames, repeat,
           n_batches / repeat, n_tris / repeat, (unsigned long long)ifp);
#if defined(F3DTEST_PINEDRA)
    printf(", Pinedra GL %016llx\n", (unsigned long long)g_fp);
#else
    printf(", gfx_soft frames %016llx\n", (unsigned long long)soft_fp);
#endif
    return 0;
}

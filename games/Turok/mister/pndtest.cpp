/* pndtest.cpp — the Pinedra backend (gfx_pinedra.cpp) checked on the PC against the software rasterizer
 * (gfx_soft.cpp, the reference: the GL backend's fragment shader on the CPU), without the game and without a
 * MiSTer. Both draw the same frames through Fast3D's GfxRenderingAPI: every combiner of the game's logs
 * (gfx_soft's "[soft] shader" lines: titles, menus, attract mode, level 1's two-texture shaders), one cell
 * of a 6 x 4 grid each, textured, shaded, fogged, blended and cut out as Fast3D hands them over.
 *   frame A: input 1 varies per vertex (shade), inputs 2 and 3 are constant (primitive, environment)
 *   frame B: all inputs vary per vertex (what a batch of several prim colors looks like to the backend)
 * Built two ways (PINEDRA.md "Checking on the PC"):
 *   Windows (MSVC, opengl32: the PC's GL driver runs the same fixed-function calls as Pinedra's): -> pnd_A.ppm, pnd_B.ppm
 *   Linux (g++, with gfx_soft.cpp):                                                         -> soft_A.ppm, soft_B.ppm
 * tools/pndtest_compare.py compares them cell by cell. Pinedra port, 2026-12-07 (WindyCityJess, written with
 * AI assistance). GPL-2.0-or-later like the rest of port/fast3d. */
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <GL/gl.h>
#endif
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <cmath>
#include <vector>
#include "gfx_rendering_api.h"
#include "gfx_cc.h"
#ifdef _WIN32
#include "gfx_pinedra.h"
#else
#include "gfx_soft.h"
#endif

#ifndef G_TX_WRAP
#define G_TX_WRAP 0
#endif
#ifndef ZMODE_OPA
#define ZMODE_OPA 0
#define ZMODE_XLU 0x800
#endif

static const int W = 640, H = 480, COLS = 6, ROWS = 4;

struct Case { int c0[4], a0[4], c1[4], a1[4]; uint32_t opt; const char *what; };
#define AL SHADER_OPT_ALPHA
#define FG SHADER_OPT_FOG
#define C2 SHADER_OPT_2CYC
#define ED SHADER_OPT_TEXTURE_EDGE
#define TH SHADER_OPT_ALPHA_THRESHOLD
#define PASS { 0, 0, 0, 13 }
#define NONE { 0, 0, 0, 0 }
static const Case cases[] = {
    { { 1, 2, 10, 2 }, { 8, 0, 1, 0 }, PASS, PASS, AL | C2, "mix(in1,in2,tex1), a tex0*in1" },
    { { 8, 0, 1, 0 }, { 8, 0, 1, 0 }, PASS, PASS, FG | C2, "tex0*in1 fog" },
    { { 1, 2, 8, 2 }, { 8, 0, 1, 0 }, { 13, 0, 3, 0 }, PASS, AL | FG | C2, "mix(in1,in2,tex0)*in3 fog" },
    { { 1, 2, 8, 2 }, { 8, 0, 1, 0 }, NONE, NONE, AL, "mix(in1,in2,tex0), a tex0*in1" },
    { { 1, 0, 2, 0 }, { 0, 0, 0, 1 }, PASS, PASS, AL | FG | C2, "in1*in2 fog alpha" },
    { { 1, 0, 2, 0 }, { 0, 0, 0, 1 }, PASS, PASS, FG | C2, "in1*in2 fog" },
    { { 0, 0, 0, 8 }, { 8, 0, 1, 0 }, PASS, PASS, FG | C2, "tex0 fog" },
    { { 0, 0, 0, 1 }, { 0, 0, 0, 1 }, NONE, NONE, AL, "in1 alpha" },
    { { 0, 0, 0, 1 }, { 0, 0, 0, 1 }, NONE, NONE, 0, "in1" },
    { { 0, 0, 0, 0 }, { 8, 0, 1, 0 }, PASS, PASS, AL | FG | C2, "black, a tex0*in1, fog" },
    { { 8, 0, 1, 0 }, { 8, 0, 1, 0 }, { 2, 13, 3, 13 }, PASS, FG | C2, "mix(tex0*in1,in2,in3) fog" },
    { { 8, 0, 1, 0 }, { 8, 0, 1, 0 }, PASS, { 13, 0, 2, 0 }, AL | FG | C2, "tex0*in1, a *in2, fog" },
    { { 8, 0, 1, 0 }, { 8, 0, 1, 0 }, PASS, PASS, AL | FG | C2 | ED | TH, "tex0*in1 cut-out fog" },
    { { 8, 0, 1, 0 }, { 8, 0, 1, 0 }, PASS, PASS, AL | FG | C2, "tex0*in1 alpha fog" },
    { { 8, 0, 1, 0 }, { 10, 0, 1, 0 }, PASS, PASS, AL | C2, "tex0*in1, a tex1*in1" },
    { { 8, 0, 1, 0 }, { 0, 0, 0, 1 }, NONE, NONE, AL, "tex0*in1, a in1" },
    { { 10, 8, 1, 8 }, { 0, 0, 0, 0 }, { 13, 0, 2, 0 }, { 0, 0, 0, 1 }, FG | C2, "mix(tex0,tex1,in1)*in2 fog (level 1)" },
    { { 1, 2, 8, 2 }, { 1, 0, 8, 0 }, NONE, NONE, AL, "mix(in1,in2,tex0), a in1*tex0" },
    { { 1, 0, 2, 0 }, { 0, 0, 0, 1 }, PASS, { 13, 0, 2, 0 }, AL | FG | C2, "in1*in2, a in1*in2, fog" },
    { { 0, 0, 0, 8 }, { 8, 0, 1, 0 }, { 1, 13, 2, 13 }, PASS, FG | C2, "mix(tex0,in1,in2) fog" },
    { { 0, 0, 0, 8 }, { 8, 0, 1, 0 }, PASS, { 13, 0, 2, 0 }, AL | FG | C2, "tex0, a tex0*in1*in2, fog" },
    { { 0, 0, 0, 8 }, { 8, 0, 1, 0 }, PASS, PASS, AL | FG | C2 | ED | TH, "tex0 cut-out fog" },
    { { 0, 0, 0, 8 }, { 8, 0, 1, 0 }, NONE, NONE, AL, "tex0, a tex0*in1" },
    { { 0, 0, 0, 1 }, { 0, 0, 0, 1 }, PASS, PASS, FG | C2, "in1 fog" },
};
static const int NCASES = (int)(sizeof cases / sizeof cases[0]);

static uint64_t id_of(const Case &c) {
    uint64_t id = 0;
    for (int k = 0; k < 4; k++) {
        id |= (uint64_t)c.c0[k] << (k * 4); id |= (uint64_t)c.a0[k] << (16 + k * 4);
        id |= (uint64_t)c.c1[k] << (32 + k * 4); id |= (uint64_t)c.a1[k] << (48 + k * 4);
    }
    return id;
}

/* the inputs at a quad corner (u, v in 0..1); frame B makes every input vary */
static void inputs_at(int frame, int ci, float u, float v, float in[7][4]) {
    const float s = (float)ci / NCASES;
    in[0][0] = 0.3f + 0.7f * u; in[0][1] = 0.9f - 0.6f * v; in[0][2] = 0.2f + 0.6f * u * v + 0.2f * s; in[0][3] = 0.35f + 0.65f * v;
    in[1][0] = 0.2f; in[1][1] = 0.5f; in[1][2] = 0.9f; in[1][3] = 0.6f;
    in[2][0] = 0.9f; in[2][1] = 0.8f; in[2][2] = 0.3f; in[2][3] = 0.7f;
    if (frame == 1) {
        in[1][0] = 0.1f + 0.8f * v; in[1][1] = 0.5f; in[1][2] = 0.9f - 0.7f * u; in[1][3] = 0.3f + 0.6f * u;
        in[2][0] = 0.5f + 0.5f * u; in[2][1] = 0.8f - 0.5f * v; in[2][2] = 0.3f + 0.4f * v; in[2][3] = 0.4f + 0.5f * v;
    }
    for (int j = 3; j < 7; j++) for (int k = 0; k < 4; k++) in[j][k] = 0.5f;
}

/* one quad of a shader, the floats laid out as gfx_pc lays them out for it */
static void quad(GfxRenderingAPI *r, uint64_t id0, uint32_t id1, float x0, float y0, float x1, float y1, float z,
                 int frame, int ci) {
    CCFeatures cc;
    gfx_cc_get_features(id0, id1, &cc);
    ShaderProgram *p = r->lookup_shader(id0, id1);
    if (!p) p = r->create_and_load_new_shader(id0, id1);
    r->load_shader(p);
    uint8_t ninputs; bool used[2];
    r->shader_get_info(p, &ninputs, used);
    const float cu[6] = { 0, 1, 1, 0, 1, 0 }, cv[6] = { 0, 0, 1, 0, 1, 1 };
    /* PNDTEST_TESS=n: the quad as n x n quads in the one batch (n <= 11: Fast3D's batches hold 256 triangles) */
    static int tess = -1;
    if (tess < 0) { const char *e = getenv("PNDTEST_TESS"); tess = e ? atoi(e) : 1; if (tess < 1) tess = 1; if (tess > 11) tess = 11; }
    std::vector<float> b;
    for (int i = 0; i < 6 * tess * tess; i++) {
        const int q = i / 6, qx = q % tess, qy = q / tess;
        const float u = (qx + cu[i % 6]) / tess, v = (qy + cv[i % 6]) / tess;
        b.push_back(x0 + (x1 - x0) * u); b.push_back(y0 + (y1 - y0) * v); b.push_back(z); b.push_back(1.f);
        for (int t = 0; t < 2; t++) if (used[t]) { b.push_back(u * 2.f); b.push_back(v * 2.f); }
        if (cc.opt_fog) { b.push_back(0.55f); b.push_back(0.6f); b.push_back(0.75f); b.push_back(0.7f * u); }
        float in[7][4];
        inputs_at(frame, ci, u, v, in);
        for (int j = 0; j < ninputs; j++) {
            b.push_back(in[j][0]); b.push_back(in[j][1]); b.push_back(in[j][2]);
            if (cc.opt_alpha) b.push_back(in[j][3]);
        }
    }
    r->draw_triangles(b.data(), b.size(), 2 * tess * tess);
}

static uint32_t tex[2];

static void make_textures(GfxRenderingAPI *r) {
    uint8_t a[8 * 8 * 4], b[16 * 16 * 4];
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {     /* a checker with a cut-out ring */
        uint8_t *p = &a[(y * 8 + x) * 4];
        const bool on = ((x ^ y) & 1) != 0;
        p[0] = on ? 255 : 40; p[1] = on ? 200 : 60; p[2] = on ? 60 : 210;
        const int dx = x - 4, dy = y - 4, d = dx * dx + dy * dy;
        p[3] = (d >= 4 && d <= 9) ? 20 : (d < 4 ? 140 : 255);
    }
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {   /* a smooth gradient, different alpha */
        uint8_t *p = &b[(y * 16 + x) * 4];
        p[0] = (uint8_t)(x * 16); p[1] = (uint8_t)(255 - y * 16); p[2] = (uint8_t)(128 + (x - y) * 4); p[3] = (uint8_t)(64 + y * 12);
    }
    for (int t = 0; t < 2; t++) {
        tex[t] = r->new_texture();
        r->select_texture(t, tex[t], true);
        r->set_sampler_parameters(t, false, 0, 0, false);
        if (t == 0) r->upload_texture(a, 8, 8, false); else r->upload_texture(b, 16, 16, false);
        r->set_sampler_parameters(t, true, G_TX_WRAP, G_TX_WRAP, false);
    }
}

static void draw_frame(GfxRenderingAPI *r, int frame) {
    r->start_frame();
    r->start_draw_to_framebuffer(0, 1.f);
    r->clear_framebuffer(true, true);
    r->set_viewport(0, 0, W, H);
    r->set_scissor(0, 0, W, H);
    r->select_texture(0, tex[0], true);
    r->select_texture(1, tex[1], true);
    const uint64_t backdrop = id_of(Case{ { 0, 0, 0, 1 }, { 0, 0, 0, 1 }, NONE, NONE, 0, "" });
    for (int ci = 0; ci < NCASES; ci++) {
        const int cx = ci % COLS, cy = ci / COLS;
        const float x0 = -1.f + 2.f * cx / COLS, x1 = -1.f + 2.f * (cx + 1) / COLS;
        const float y1 = 1.f - 2.f * cy / ROWS, y0 = 1.f - 2.f * (cy + 1) / ROWS;
        const float mx = (x1 - x0) * 0.08f, my = (y1 - y0) * 0.08f;
        /* the backdrop: an opaque shaded quad behind (blending and cut-outs show over it) */
        r->set_depth_mode(true, true, true, false, ZMODE_OPA);
        r->set_use_alpha(false, false);
        quad(r, backdrop, 0, x0, y0, x1, y1, 0.9f, frame, ci);
        const Case &c = cases[ci];
        const bool alpha = (c.opt & AL) != 0;
        r->set_depth_mode(true, !alpha, true, false, alpha ? ZMODE_XLU : ZMODE_OPA);
        r->set_use_alpha(alpha, false);
        quad(r, id_of(c), c.opt, x0 + mx, y0 + my, x1 - mx, y1 - my, 0.5f, frame, ci);
    }
    r->end_frame();
}

#ifdef _WIN32
static LRESULT CALLBACK wndproc(HWND h, UINT m, WPARAM w, LPARAM l) { return DefWindowProcA(h, m, w, l); }
static bool open_gl(void) {
    WNDCLASSA wc = {};
    wc.style = CS_OWNDC; wc.lpfnWndProc = wndproc; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = "pndtest";
    RegisterClassA(&wc);
    HWND hw = CreateWindowA("pndtest", "pndtest", WS_OVERLAPPEDWINDOW, 0, 0, W + 64, H + 64, NULL, NULL, wc.hInstance, NULL);
    if (!hw) return false;
    HDC dc = GetDC(hw);
    PIXELFORMATDESCRIPTOR pfd = {};
    pfd.nSize = sizeof pfd; pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA; pfd.cColorBits = 32; pfd.cAlphaBits = 8; pfd.cDepthBits = 24; pfd.cStencilBits = 8;
    const int pf = ChoosePixelFormat(dc, &pfd);
    if (!pf || !SetPixelFormat(dc, pf, &pfd)) return false;
    HGLRC rc = wglCreateContext(dc);
    if (!rc || !wglMakeCurrent(dc, rc)) return false;
    /* an offscreen W x H target (a hidden window's own pixels are not owned): EXT_framebuffer_object */
    typedef void (APIENTRY *GenF)(GLsizei, GLuint *);
    typedef void (APIENTRY *BindF)(GLenum, GLuint);
    typedef void (APIENTRY *StoreF)(GLenum, GLenum, GLsizei, GLsizei);
    typedef void (APIENTRY *AttachF)(GLenum, GLenum, GLenum, GLuint);
    typedef GLenum (APIENTRY *CheckF)(GLenum);
    GenF genfb = (GenF)wglGetProcAddress("glGenFramebuffersEXT"), genrb = (GenF)wglGetProcAddress("glGenRenderbuffersEXT");
    BindF bindfb = (BindF)wglGetProcAddress("glBindFramebufferEXT"), bindrb = (BindF)wglGetProcAddress("glBindRenderbufferEXT");
    StoreF store = (StoreF)wglGetProcAddress("glRenderbufferStorageEXT");
    AttachF attach = (AttachF)wglGetProcAddress("glFramebufferRenderbufferEXT");
    CheckF check = (CheckF)wglGetProcAddress("glCheckFramebufferStatusEXT");
    if (!genfb || !genrb || !bindfb || !bindrb || !store || !attach || !check) { fprintf(stderr, "pndtest: no EXT_framebuffer_object\n"); return false; }
    GLuint fb, rb[2];
    genfb(1, &fb); genrb(2, rb);
    bindfb(0x8D40 /* GL_FRAMEBUFFER_EXT */, fb);
    bindrb(0x8D41 /* GL_RENDERBUFFER_EXT */, rb[0]); store(0x8D41, GL_RGBA8, W, H);
    attach(0x8D40, 0x8CE0 /* COLOR_ATTACHMENT0 */, 0x8D41, rb[0]);
    bindrb(0x8D41, rb[1]); store(0x8D41, 0x88F0 /* DEPTH24_STENCIL8 */, W, H);
    attach(0x8D40, 0x8D00 /* DEPTH_ATTACHMENT */, 0x8D41, rb[1]);
    attach(0x8D40, 0x8D20 /* STENCIL_ATTACHMENT */, 0x8D41, rb[1]);
    const GLenum st = check(0x8D40);
    fprintf(stderr, "pndtest: GL %s, %s, framebuffer object %s\n", (const char *)glGetString(GL_VERSION),
            (const char *)glGetString(GL_RENDERER), st == 0x8CD5 ? "complete" : "INCOMPLETE");
    return st == 0x8CD5;
}
#endif

int main(int argc, char **argv) {
    const char *prefix = argc > 1 ? argv[1] : nullptr;
#ifdef _WIN32
    if (!open_gl()) { fprintf(stderr, "pndtest: no GL context\n"); return 1; }
    GfxRenderingAPI *r = &gfx_pinedra_api;
    if (!prefix) prefix = "pnd";
    _putenv_s("TUROK_PND_STATS", "1");   /* the backend times its repack */
    gfx_pinedra_set_window_size(W, H);
#else
    GfxRenderingAPI *r = &gfx_soft_api;
    if (!prefix) prefix = "soft";
#endif
    r->init();
    r->update_framebuffer_parameters(0, W, H, 1, false, true, true, true);
    r->set_texture_filter(FILTER_LINEAR);
    make_textures(r);
#ifdef _WIN32
    /* PNDTEST_BENCH=N: frame A N times, the backend's repack time a vertex (the CPU work besides the GL calls) */
    if (const char *e = getenv("PNDTEST_BENCH")) {
        const int n = atoi(e);
        double us = 0, verts = 0, draws = 0;
        for (int i = 0; i < n; i++) {
            draw_frame(r, 0);
            GfxPinedraStats s; r->start_frame(); gfx_pinedra_stats(&s);
            us += s.prep_us; verts += s.vertices; draws += s.draws;
        }
        fprintf(stderr, "pndtest: bench %d frames: %.3f us a vertex (repack, PC), %.1f draws a frame\n", n, us / verts, draws / n);
    }
#endif
    for (int frame = 0; frame < 2; frame++) {
        draw_frame(r, frame);
        char path[256];
        snprintf(path, sizeof path, "%s_%c.ppm", prefix, 'A' + frame);
#ifdef _WIN32
        const int rc = gfx_pinedra_save_ppm(path);
        GfxPinedraStats s; r->start_frame(); gfx_pinedra_stats(&s);
        fprintf(stderr, "pndtest: frame %c: %u draws from %u batches (%u merged), %u vertices, %u fog-coordinate draws, %u approximated batches\n",
                'A' + frame, s.draws, s.batches, s.merged, s.vertices, s.fogcoord, s.approx);
#else
        const int rc = gfx_soft_save_ppm(path);
#endif
        if (rc) { fprintf(stderr, "pndtest: could not write %s\n", path); return 1; }
        fprintf(stderr, "pndtest: wrote %s\n", path);
    }
    for (int i = 0; i < NCASES; i++) fprintf(stderr, "cell %2d: %s\n", i, cases[i].what);
    return 0;
}

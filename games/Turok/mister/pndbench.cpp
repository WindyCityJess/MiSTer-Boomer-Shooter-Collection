/* pndbench.cpp — the Pinedra backend (gfx_pinedra.cpp) timed and fingerprinted without a GPU, on the PC and on the
 * MiSTer's ARM (or qemu-arm). It links the backend against a stub libGL (below) and draws a synthetic frame modeled
 * on level 1's start as the SS1 logged it (2026-12-08: 268 batches, ~16,400 vertices, the level's two-texture
 * shader with the LOD fraction a vertex, objects, cut-outs, the HUD): the same combiners (shader ids from the log),
 * Fast3D's vertex layout and its 8-bit inputs (k / 255), meshes whose triangles share vertices.
 *   pndbench time [frames]   the frame drawn N times (default 200), the stub GL doing nothing: ms a frame, us a vertex
 *   pndbench hash            one frame, the stub GL keeping the whole GL state: one fingerprint of everything that
 *                            decides the picture (the state at each draw and clear, the vertices each draw reads,
 *                            texture images), and the GL call counts. Two builds of the backend that print the same
 *                            fingerprint draw the same picture.
 *   ... <capture>            either mode on a frame the backend captured in the game instead of the synthetic one
 *                            (TUROK_PND_DUMP=<file>[:<frame>], PINEDRA.md "Speed"); its textures are stand-ins.
 * PNDBENCH_LOG=1 prints the backend's plan lines; TUROK_PND_CHECK=1 compares its vector code with the scalar code.
 * Built by tools/pndbench.sh. Pinedra port, 2026-12-08 (WindyCityJess, written with AI assistance).
 * GPL-2.0-or-later like the rest of port/fast3d. */
#define GL_GLEXT_PROTOTYPES 1
#include <GL/gl.h>
#include <GL/glext.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <cmath>
#include <ctime>
#include <vector>
#include "gfx_rendering_api.h"
#include "gfx_cc.h"
#include "gfx_pinedra.h"
#if defined(__x86_64__) || defined(__i386__)
#include <xmmintrin.h>
#endif

/* ------------------------------------------------------------------ the stub GL */

static bool g_hash = false;          /* keep the state and fingerprint (hash mode); otherwise every call is a no-op */
static uint64_t g_fp = 1469598103934665603ULL;
static unsigned long g_calls = 0, g_draws = 0, g_draw_verts = 0;

static inline void mix(uint64_t v) { g_fp ^= v; g_fp *= 1099511628211ULL; g_fp ^= g_fp >> 29; }
static inline void mixf(float f) { uint32_t u; memcpy(&u, &f, 4); mix(u); }

namespace stub {
struct Env { GLint mode = GL_MODULATE, crgb = GL_MODULATE, ca = GL_MODULATE, src[6] = { GL_TEXTURE, GL_PREVIOUS, GL_CONSTANT, GL_TEXTURE, GL_PREVIOUS, GL_CONSTANT },
             op[6] = { GL_SRC_COLOR, GL_SRC_COLOR, GL_SRC_ALPHA, GL_SRC_ALPHA, GL_SRC_ALPHA, GL_SRC_ALPHA }; float col[4] = { 0, 0, 0, 0 }; };
struct Tex { GLint minf = GL_NEAREST_MIPMAP_LINEAR, magf = GL_LINEAR, ws = GL_REPEAT, wt = GL_REPEAT; uint64_t img = 0; };
struct Arr { bool on = false; GLint size = 4; GLenum type = GL_FLOAT; GLsizei stride = 0; const void *ptr = nullptr; };
int unit = 0, cunit = 0;
GLuint bound[2] = { 0, 0 };
bool tex2d[2] = { false, false };
Env env[2];
std::vector<Tex> texs(1);
GLuint next_tex = 1;
bool depth_test = false, blend = false, alpha_test = false, fog = false, poly_off = false, scissor = false;
GLboolean depth_mask = GL_TRUE, cmask[4] = { 1, 1, 1, 1 };
GLenum depth_func = GL_LESS, bsrc = GL_ONE, bdst = GL_ZERO, afunc = GL_ALWAYS;
float aref = 0, fogc[4] = { 0, 0, 0, 0 }, fog_start = 0, fog_end = 1, po_f = 0, po_u = 0, dr_n = 0, dr_f = 1;
GLint fog_mode = GL_EXP, fog_src = GL_FRAGMENT_DEPTH;
int vp[4] = { 0, 0, 0, 0 }, sc[4] = { 0, 0, 0, 0 };
float clear_col[4] = { 0, 0, 0, 0 }; double clear_depth = 1;
Arr va, ca, ta[2], fa;

Tex &tex_of(GLuint id) { if (id >= texs.size()) texs.resize(id + 1); return texs[id]; }
bool *cap_of(GLenum c) {
    switch (c) {
        case GL_DEPTH_TEST: return &depth_test; case GL_BLEND: return &blend; case GL_ALPHA_TEST: return &alpha_test;
        case GL_FOG: return &fog; case GL_POLYGON_OFFSET_FILL: return &poly_off; case GL_SCISSOR_TEST: return &scissor;
        case GL_TEXTURE_2D: return &tex2d[unit];
        default: return nullptr;
    }
}
Arr *arr_of(GLenum a) {
    switch (a) {
        case GL_VERTEX_ARRAY: return &va; case GL_COLOR_ARRAY: return &ca; case GL_TEXTURE_COORD_ARRAY: return &ta[cunit];
        case GL_FOG_COORDINATE_ARRAY: return &fa; default: return nullptr;
    }
}
void mix_env(const Env &e) {
    mix(e.mode);
    if (e.mode == GL_COMBINE) { mix(e.crgb); mix(e.ca); for (int i = 0; i < 6; i++) { mix(e.src[i]); mix(e.op[i]); } }
    for (int i = 0; i < 4; i++) mixf(e.col[i]);
}
void mix_fixed(void) {
    mix(cmask[0] | cmask[1] << 1 | cmask[2] << 2 | cmask[3] << 3);
    for (int i = 0; i < 4; i++) mix(vp[i]);
    mix(scissor); if (scissor) for (int i = 0; i < 4; i++) mix(sc[i]);
    mixf(dr_n); mixf(dr_f);
}
}
using namespace stub;

#define CALL() do { g_calls++; if (!g_hash) return; } while (0)
extern "C" {
void glActiveTexture(GLenum t) { CALL(); unit = (int)(t - GL_TEXTURE0); }
void glClientActiveTexture(GLenum t) { CALL(); cunit = (int)(t - GL_TEXTURE0); }
void glBindTexture(GLenum, GLuint t) { CALL(); bound[unit] = t; tex_of(t); }
void glTexParameteri(GLenum, GLenum p, GLint v) {
    CALL(); Tex &x = tex_of(bound[unit]);
    if (p == GL_TEXTURE_MIN_FILTER) x.minf = v; else if (p == GL_TEXTURE_MAG_FILTER) x.magf = v;
    else if (p == GL_TEXTURE_WRAP_S) x.ws = v; else if (p == GL_TEXTURE_WRAP_T) x.wt = v;
}
void glTexEnvi(GLenum, GLenum p, GLint v) {
    CALL(); Env &e = env[unit];
    switch (p) {
        case GL_TEXTURE_ENV_MODE: e.mode = v; break; case GL_COMBINE_RGB: e.crgb = v; break; case GL_COMBINE_ALPHA: e.ca = v; break;
        case GL_SOURCE0_RGB: e.src[0] = v; break; case GL_SOURCE1_RGB: e.src[1] = v; break; case GL_SOURCE2_RGB: e.src[2] = v; break;
        case GL_SOURCE0_ALPHA: e.src[3] = v; break; case GL_SOURCE1_ALPHA: e.src[4] = v; break; case GL_SOURCE2_ALPHA: e.src[5] = v; break;
        case GL_OPERAND0_RGB: e.op[0] = v; break; case GL_OPERAND1_RGB: e.op[1] = v; break; case GL_OPERAND2_RGB: e.op[2] = v; break;
        case GL_OPERAND0_ALPHA: e.op[3] = v; break; case GL_OPERAND1_ALPHA: e.op[4] = v; break; case GL_OPERAND2_ALPHA: e.op[5] = v; break;
    }
}
void glTexEnvfv(GLenum, GLenum p, const GLfloat *v) { CALL(); if (p == GL_TEXTURE_ENV_COLOR) memcpy(env[unit].col, v, 16); }
void glEnable(GLenum c) { CALL(); if (bool *b = cap_of(c)) *b = true; }
void glDisable(GLenum c) { CALL(); if (bool *b = cap_of(c)) *b = false; }
void glEnableClientState(GLenum a) { CALL(); if (Arr *x = arr_of(a)) x->on = true; }
void glDisableClientState(GLenum a) { CALL(); if (Arr *x = arr_of(a)) x->on = false; }
void glVertexPointer(GLint s, GLenum t, GLsizei st, const void *p) { CALL(); va.size = s; va.type = t; va.stride = st; va.ptr = p; }
void glColorPointer(GLint s, GLenum t, GLsizei st, const void *p) { CALL(); ca.size = s; ca.type = t; ca.stride = st; ca.ptr = p; }
void glTexCoordPointer(GLint s, GLenum t, GLsizei st, const void *p) { CALL(); Arr &x = ta[cunit]; x.size = s; x.type = t; x.stride = st; x.ptr = p; }
void glFogCoordPointer(GLenum t, GLsizei st, const void *p) { CALL(); fa.size = 1; fa.type = t; fa.stride = st; fa.ptr = p; }
void glFogfv(GLenum p, const GLfloat *v) { CALL(); if (p == GL_FOG_COLOR) memcpy(fogc, v, 16); }
void glFogf(GLenum p, GLfloat v) { CALL(); if (p == GL_FOG_START) fog_start = v; else if (p == GL_FOG_END) fog_end = v; }
void glFogi(GLenum p, GLint v) { CALL(); if (p == GL_FOG_MODE) fog_mode = v; else if (p == GL_FOG_COORDINATE_SOURCE) fog_src = v; }
void glDepthMask(GLboolean m) { CALL(); depth_mask = m; }
void glDepthFunc(GLenum f) { CALL(); depth_func = f; }
void glBlendFunc(GLenum s, GLenum d) { CALL(); bsrc = s; bdst = d; }
void glAlphaFunc(GLenum f, GLclampf r) { CALL(); afunc = f; aref = r; }
void glColorMask(GLboolean r, GLboolean g, GLboolean b, GLboolean a) { CALL(); cmask[0] = r; cmask[1] = g; cmask[2] = b; cmask[3] = a; }
void glViewport(GLint x, GLint y, GLsizei w, GLsizei h) { CALL(); vp[0] = x; vp[1] = y; vp[2] = w; vp[3] = h; }
void glScissor(GLint x, GLint y, GLsizei w, GLsizei h) { CALL(); sc[0] = x; sc[1] = y; sc[2] = w; sc[3] = h; }
void glPolygonOffset(GLfloat f, GLfloat u) { CALL(); po_f = f; po_u = u; }
void glDepthRange(GLclampd n, GLclampd f) { CALL(); dr_n = (float)n; dr_f = (float)f; }
void glGenTextures(GLsizei n, GLuint *t) { g_calls++; for (int i = 0; i < n; i++) { t[i] = next_tex++; tex_of(t[i]); } }
void glDeleteTextures(GLsizei, const GLuint *) { CALL(); }
void glTexImage2D(GLenum, GLint, GLint, GLsizei w, GLsizei h, GLint, GLenum, GLenum, const void *px) {
    CALL();
    uint64_t f = 1469598103934665603ULL ^ (uint64_t)w << 20 ^ (uint64_t)h;
    const uint8_t *p = (const uint8_t *)px;
    for (long i = 0; i < (long)w * h * 4; i++) { f ^= p[i]; f *= 1099511628211ULL; }
    tex_of(bound[unit]).img = f;
}
void glMatrixMode(GLenum) { CALL(); }
void glLoadIdentity(void) { CALL(); }
void glShadeModel(GLenum m) { CALL(); mix(0x5bade ^ m); }
void glClearColor(GLclampf r, GLclampf g, GLclampf b, GLclampf a) { CALL(); clear_col[0] = r; clear_col[1] = g; clear_col[2] = b; clear_col[3] = a; }
void glClearDepth(GLclampd d) { CALL(); clear_depth = d; }
void glPixelStorei(GLenum, GLint) { CALL(); }
const GLubyte *glGetString(GLenum) { g_calls++; return (const GLubyte *)"stub"; }
void glReadPixels(GLint, GLint, GLsizei w, GLsizei h, GLenum, GLenum, void *px) { g_calls++; memset(px, 0, (size_t)w * h * 4); }
void glClear(GLbitfield m) {
    CALL();
    mix(0xc1ea7 ^ m); mix_fixed();
    if (m & GL_COLOR_BUFFER_BIT) for (int i = 0; i < 4; i++) mixf(clear_col[i]);
    if (m & GL_DEPTH_BUFFER_BIT) { mix(depth_mask); mixf((float)clear_depth); }
}
static void draw_hash(GLenum mode, GLsizei count, GLint first, const GLushort *idx);
void glDrawArrays(GLenum mode, GLint first, GLsizei count) {
    g_calls++; g_draws++; g_draw_verts += count;
    if (g_hash) draw_hash(mode, count, first, nullptr);
}
/* an indexed draw fingerprinted as the same triangles drawn from an array: the same picture */
void glDrawElements(GLenum mode, GLsizei count, GLenum type, const void *indices) {
    g_calls++; g_draws++; g_draw_verts += count;
    if (type != GL_UNSIGNED_SHORT) { fprintf(stderr, "pndbench: index type %x\n", type); exit(1); }
    if (g_hash) draw_hash(mode, count, 0, (const GLushort *)indices);
}
}
static void draw_hash(GLenum mode, GLsizei count, GLint first, const GLushort *idx) {
    mix(0xd7a3 ^ mode); mix(count); mix_fixed();
    mix(depth_test); if (depth_test) { mix(depth_func); mix(depth_mask); }
    mix(blend); if (blend) { mix(bsrc); mix(bdst); }
    mix(alpha_test); if (alpha_test) { mix(afunc); mixf(aref); }
    mix(poly_off); if (poly_off) { mixf(po_f); mixf(po_u); }
    mix(fog); if (fog) { mix(fog_mode); mix(fog_src); mixf(fog_start); mixf(fog_end); for (int i = 0; i < 4; i++) mixf(fogc[i]); }
    for (int u = 0; u < 2; u++) {
        mix(tex2d[u]);
        if (!tex2d[u]) continue;
        mix_env(env[u]);
        const Tex &x = texs[bound[u]];
        mix(x.minf); mix(x.magf); mix(x.ws); mix(x.wt); mix(x.img);
    }
    const bool fog_arr = fog && fog_src == GL_FOG_COORDINATE && fa.on;
    for (int n = 0; n < count; n++) {
        const int i = idx ? idx[n] : first + n;
        const float *p = (const float *)((const uint8_t *)va.ptr + (size_t)i * va.stride);
        for (int k = 0; k < 4; k++) mixf(p[k]);
        if (ca.on) { const uint8_t *c = (const uint8_t *)ca.ptr + (size_t)i * ca.stride; mix(c[0] | c[1] << 8 | c[2] << 16 | (uint32_t)c[3] << 24); }
        for (int u = 0; u < 2; u++) {
            if (!tex2d[u] || !ta[u].on) continue;
            const float *t = (const float *)((const uint8_t *)ta[u].ptr + (size_t)i * ta[u].stride);
            mixf(t[0]); mixf(t[1]);
        }
        if (fog_arr) mixf(*(const float *)((const uint8_t *)fa.ptr + (size_t)i * fa.stride));
    }
}

/* ------------------------------------------------------------------ the synthetic frame */

static uint32_t rng = 1;
static inline uint32_t rnd(void) { rng = rng * 1664525u + 1013904223u; return rng >> 8; }
static inline float frand(void) { return (float)(rnd() & 0xffff) / 65535.f; }
static const float k_inv255 = 1.0f / 255.0f;

enum Role : uint8_t { SHADE, PRIM, ENV, LOD };
struct Kind {
    uint64_t id0; uint32_t id1;
    Role role[3];                 /* inputs 1..3 */
    bool blend, xlu;              /* set_use_alpha, depth mode */
    const char *what;
};
/* the shaders of the SS1's level-1 log (2026-12-08) */
static const Kind kinds[] = {
    { 0x1000020d0000818aULL, 0x12, { LOD, SHADE, SHADE }, false, false, "level: mix(tex0,tex1,lod)*shade fog" },     /* 0 */
    { 0xd000d00001080108ULL, 0x12, { SHADE, PRIM, PRIM }, false, false, "tex0*shade fog" },                          /* 1 */
    { 0xd000d00001080108ULL, 0x37, { SHADE, PRIM, PRIM }, false, false, "tex0*shade cut-out fog" },                  /* 2 */
    { 0xd000d00010000201ULL, 0x12, { PRIM, SHADE, PRIM }, false, false, "prim*shade fog" },                          /* 3 */
    { 0xd000d00001080000ULL, 0x13, { SHADE, PRIM, PRIM }, true, true, "black, a tex0*shade, fog" },                  /* 4 */
    { 0xd000d00001088000ULL, 0x12, { SHADE, PRIM, PRIM }, false, false, "tex0 fog" },                                /* 5 */
    { 0xd000030d01082821ULL, 0x13, { PRIM, ENV, SHADE }, true, true, "mix(prim,env,tex0)*shade fog alpha" },         /* 6 */
    { 0x0000000001082821ULL, 0x01, { PRIM, ENV, SHADE }, true, true, "HUD: mix(prim,env,tex0), a tex0*prim" },       /* 7 */
    { 0x0000000010001000ULL, 0x00, { SHADE, PRIM, PRIM }, false, false, "shade" },                                   /* 8 */
    { 0x0000000010000108ULL, 0x01, { PRIM, PRIM, PRIM }, true, true, "tex0, a prim" },                               /* 9 */
    { 0xd000d000010a0108ULL, 0x11, { SHADE, PRIM, PRIM }, true, true, "tex0, a tex1*shade" },                        /* 10 */
};
struct BatchSpec { int kind, ntri; float wnear, wfar; int fogmode; /* 0 varies, 1 all 0, 2 all 255 */ bool shade_const, gray; };
static std::vector<BatchSpec> frame_spec;

/* ~268 batches, ~16,400 vertices: mostly the level's geometry (near: the LOD fraction varies; far: it is 1) */
static void make_spec(void) {
    rng = 12345;
    auto add = [](int k, int n, int ntri, float wn, float wf, int fm, bool sc, bool gray = false) {
        for (int i = 0; i < n; i++) frame_spec.push_back(BatchSpec{ k, ntri + (int)(rnd() % (unsigned)(ntri / 2 + 1)), wn, wf, fm, sc, gray });
    };
    add(0, 56, 26, 40.f, 900.f, 0, false, true);    /* level geometry near: LOD and fog vary, gray shade */
    add(0, 4, 26, 40.f, 900.f, 0, false);           /* the same, colored shade (approximated) */
    add(0, 40, 26, 600.f, 2400.f, 0, false, true);  /* across 1024: LOD partly 1 */
    add(0, 30, 20, 1100.f, 3000.f, 0, false, true); /* far: LOD 1 */
    add(0, 6, 20, 1100.f, 3000.f, 0, true);         /* far, flat shade */
    add(1, 40, 14, 60.f, 900.f, 0, false);      /* objects */
    add(1, 12, 10, 60.f, 400.f, 1, false);      /* objects, no fog */
    add(2, 24, 8, 60.f, 900.f, 0, false);       /* foliage cut-outs */
    add(3, 10, 8, 60.f, 900.f, 0, false);
    add(4, 6, 4, 60.f, 400.f, 0, false);
    add(5, 8, 6, 60.f, 900.f, 2, false);
    add(6, 8, 4, 60.f, 400.f, 0, false);
    add(7, 14, 2, 1.f, 1.f, 1, true);           /* HUD */
    add(8, 4, 30, 2000.f, 3000.f, 1, false);    /* backdrop */
    add(9, 3, 2, 1.f, 1.f, 1, true);
    add(10, 3, 4, 60.f, 400.f, 1, false);
}

struct Vert { float x, y, z, w, u, v; uint8_t shade[4], fog, lod; };

static void draw_batch(GfxRenderingAPI *r, const BatchSpec &b, uint32_t tex[2], int bi) {
    const Kind &k = kinds[b.kind];
    CCFeatures cc;
    gfx_cc_get_features(k.id0, k.id1, &cc);
    ShaderProgram *p = r->lookup_shader(k.id0, k.id1);
    if (!p) p = r->create_and_load_new_shader(k.id0, k.id1);
    r->load_shader(p);
    uint8_t ninputs; bool used[2];
    r->shader_get_info(p, &ninputs, used);
    r->set_depth_mode(true, !k.xlu, true, false, k.xlu ? 0x800 : 0);
    r->set_use_alpha(k.blend, false);
    r->select_texture(0, tex[bi & 1], true);
    r->select_texture(1, tex[(bi + 1) & 1], true);
    /* a strip mesh: (ntri / 2 + 1) x 2 vertices, the triangles sharing them as Fast3D's loaded vertices do */
    const int cols = b.ntri / 2 + 1;
    std::vector<Vert> mesh((size_t)cols * 2);
    const uint8_t prim[4] = { (uint8_t)(rnd() & 255), (uint8_t)(rnd() & 255), (uint8_t)(rnd() & 255), (uint8_t)(128 + (rnd() & 127)) };
    const uint8_t envc[4] = { (uint8_t)(rnd() & 255), (uint8_t)(rnd() & 255), (uint8_t)(rnd() & 255), 255 };
    const uint8_t flat = (uint8_t)(64 + (rnd() & 127));
    for (size_t i = 0; i < mesh.size(); i++) {
        Vert &v = mesh[i];
        v.w = b.wnear + (b.wfar - b.wnear) * frand();
        v.x = (frand() * 2.f - 1.f) * v.w; v.y = (frand() * 2.f - 1.f) * v.w; v.z = v.w * (0.2f + 0.79f * frand());
        v.u = (float)(int)(frand() * 2048.f) / 32.f; v.v = (float)(int)(frand() * 2048.f) / 32.f;
        for (int c = 0; c < 4; c++) v.shade[c] = b.shade_const ? flat : (uint8_t)(rnd() & 255);
        if (b.gray) v.shade[1] = v.shade[2] = v.shade[0];
        v.fog = b.fogmode == 1 ? 0 : (b.fogmode == 2 ? 255 : (uint8_t)(rnd() & 255));
        const float df = std::fmax(0.f, std::fmin(v.w / 1024.f, 1.f));
        v.lod = (uint8_t)((0.7f + df * 0.3f) * 255.f);
    }
    std::vector<float> buf;
    const uint8_t fogcol[3] = { 0x58, 0x6c, 0x80 };
    for (int t = 0; t < b.ntri; t++) {
        const int c = t / 2;
        const int idx[3] = { (t & 1) ? c * 2 + 1 : c * 2, (t & 1) ? c * 2 + 3 : c * 2 + 1, (t & 1) ? c * 2 + 2 : c * 2 + 2 };
        for (int i = 0; i < 3; i++) {
            const Vert &v = mesh[(size_t)idx[i] % mesh.size()];
            buf.push_back(v.x); buf.push_back(v.y); buf.push_back(v.z); buf.push_back(v.w);
            for (int tt = 0; tt < 2; tt++) if (used[tt]) {
                buf.push_back((v.u + 0.5f) * (1.f / 32.f)); buf.push_back((v.v + 0.5f) * (1.f / 64.f));
                if (cc.clamp[tt][0]) buf.push_back(0.97f);
                if (cc.clamp[tt][1]) buf.push_back(0.97f);
            }
            if (cc.opt_fog) { for (int q = 0; q < 3; q++) buf.push_back(fogcol[q] * k_inv255); buf.push_back(v.fog * k_inv255); }
            if (cc.opt_grayscale) for (int q = 0; q < 4; q++) buf.push_back(0.5f);
            for (int j = 0; j < ninputs; j++) {
                const Role ro = j < 3 ? k.role[j] : PRIM;
                uint8_t col[4];
                switch (ro) {
                    case SHADE: memcpy(col, v.shade, 4); break;
                    case PRIM: memcpy(col, prim, 4); break;
                    case ENV: memcpy(col, envc, 4); break;
                    default: col[0] = col[1] = col[2] = col[3] = v.lod; break;
                }
                buf.push_back(col[0] * k_inv255); buf.push_back(col[1] * k_inv255); buf.push_back(col[2] * k_inv255);
                if (cc.opt_alpha) buf.push_back(col[3] * k_inv255);
            }
        }
    }
    r->draw_triangles(buf.data(), buf.size(), (size_t)b.ntri);
}

/* the frame's batches made once (their float arrays and state), then handed over the same each frame: the
 * synthetic frame, or a frame the backend captured in the game (TUROK_PND_DUMP, PINEDRA.md "Speed") */
struct Recorded {
    int type = 1;                 /* 1 a batch, 2 a clear */
    uint64_t id0 = 0; uint32_t id1 = 0;
    uint8_t dm[6] = { 1, 1, 1, 0, 0, 0 };   /* depth test, mask, compare, source prim; blend, modulate */
    uint32_t zmode = 0;
    int vp[4] = { 0, 0, 640, 480 }, sc[4] = { 0, 0, 640, 480 };
    uint32_t tex[2] = { 0, 0 };
    bool samp = false; uint8_t lin[2] = { 0, 0 }; uint32_t cms[2] = { 0, 0 }, cmt[2] = { 0, 0 };
    std::vector<float> buf; size_t ntri = 0;
    bool cc = false, cd = false;
};
static std::vector<Recorded> rec;
static Recorded *rec_cur;
static void rec_draw(float *b, size_t len, size_t ntri) { rec_cur->buf.assign(b, b + len); rec_cur->ntri = ntri; }
static bool replaying = false;

static uint32_t g_tex[2];
static void draw_frame(GfxRenderingAPI *r) {
    r->start_frame();
    r->start_draw_to_framebuffer(0, 1.f);
    if (!replaying) { r->clear_framebuffer(true, true); r->set_viewport(0, 0, 640, 480); r->set_scissor(0, 0, 640, 480); }
    for (const Recorded &b : rec) {
        if (b.type == 2) { r->clear_framebuffer(b.cc, b.cd); continue; }
        ShaderProgram *p = r->lookup_shader(b.id0, b.id1);
        if (!p) p = r->create_and_load_new_shader(b.id0, b.id1);
        r->load_shader(p);
        r->set_depth_mode(b.dm[0], b.dm[1], b.dm[2], b.dm[3], (uint16_t)b.zmode);
        r->set_use_alpha(b.dm[4], b.dm[5]);
        if (replaying) { r->set_viewport(b.vp[0], b.vp[1], b.vp[2], b.vp[3]); r->set_scissor(b.sc[0], b.sc[1], b.sc[2], b.sc[3]); }
        for (int t = 0; t < 2; t++) {
            r->select_texture(t, b.tex[t], true);
            if (b.samp) r->set_sampler_parameters(t, b.lin[t], b.cms[t], b.cmt[t], false);
        }
        r->draw_triangles((float *)b.buf.data(), b.buf.size(), b.ntri);
    }
    r->end_frame();
}

/* a captured frame (gfx_pinedra.cpp dump_draw): its textures made here (a 16 x 16 image each) */
static bool load_dump(GfxRenderingAPI *r, const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "pndbench: cannot read %s\n", path); return false; }
    std::vector<uint8_t> d;
    uint8_t chunk[65536]; size_t n;
    while ((n = fread(chunk, 1, sizeof chunk, f)) > 0) d.insert(d.end(), chunk, chunk + n);
    fclose(f);
    size_t o = 8;
    if (d.size() < 8 || memcmp(d.data(), "PNDDUMP1", 8)) { fprintf(stderr, "pndbench: %s is not a capture\n", path); return false; }
    auto get = [&](void *p, size_t k) { if (o + k > d.size()) return false; memcpy(p, &d[o], k); o += k; return true; };
    auto u32 = [&]() { uint32_t v = 0; get(&v, 4); return v; };
    std::vector<std::pair<uint32_t, uint32_t>> texmap;
    auto map_tex = [&](uint32_t id) -> uint32_t {
        for (auto &e : texmap) if (e.first == id) return e.second;
        std::vector<uint8_t> px(16 * 16 * 4);
        for (size_t i = 0; i < px.size(); i++) px[i] = (uint8_t)(i * 29 + id * 13);
        const uint32_t t = r->new_texture();
        r->select_texture(0, t, true);
        r->upload_texture(px.data(), 16, 16, false);
        texmap.push_back({ id, t });
        return t;
    };
    for (;;) {
        const uint32_t type = u32();
        if (type == 3 || o >= d.size()) break;
        Recorded b;
        b.type = (int)type;
        if (type == 2) { uint8_t c[2]; get(c, 2); b.cc = c[0]; b.cd = c[1]; rec.push_back(b); continue; }
        if (type != 1) { fprintf(stderr, "pndbench: bad record %u\n", type); return false; }
        get(&b.id0, 8); b.id1 = u32();
        get(b.dm, 6); b.zmode = u32();
        for (int i = 0; i < 4; i++) b.vp[i] = (int)u32();
        for (int i = 0; i < 4; i++) b.sc[i] = (int)u32();
        b.samp = true;
        for (int t = 0; t < 2; t++) { b.tex[t] = map_tex(u32()); get(&b.lin[t], 1); b.cms[t] = u32(); b.cmt[t] = u32(); }
        b.ntri = u32();
        const uint32_t len = u32();
        b.buf.resize(len);
        if (!get(b.buf.data(), (size_t)len * 4)) { fprintf(stderr, "pndbench: %s is cut short\n", path); return false; }
        rec.push_back(std::move(b));
    }
    replaying = true;
    return true;
}

#ifndef PNDBENCH_NO_MAIN   /* f3dtest.cpp includes the stub GL and the replay without the main */
static double now_s(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return ts.tv_sec + ts.tv_nsec * 1e-9; }

int main(int argc, char **argv) {
    const char *mode = argc > 1 ? argv[1] : "time";
    g_hash = !strcmp(mode, "hash");
#if defined(__x86_64__) || defined(__i386__)
    if (getenv("PNDBENCH_FTZ")) _mm_setcsr(_mm_getcsr() | 0x8040);   /* denormals flushed: a test of their cost */
#endif
    /* pndbench time [frames] [capture], pndbench hash [capture] */
    const char *dump = nullptr;
    int frames = g_hash ? 1 : 200;
    for (int i = 2; i < argc; i++) { if (argv[i][0] >= '0' && argv[i][0] <= '9') frames = atoi(argv[i]); else dump = argv[i]; }
    setenv("TUROK_PND_LOG", getenv("PNDBENCH_LOG") ? getenv("PNDBENCH_LOG") : "0", 1);
    setenv("TUROK_PND_STATS", "1", 1);
    GfxRenderingAPI *r = &gfx_pinedra_api;
    gfx_pinedra_set_window_size(640, 480);
    r->init();
    r->update_framebuffer_parameters(0, 640, 480, 1, false, true, true, true);
    r->set_texture_filter(FILTER_LINEAR);
    /* two textures */
    for (int t = 0; t < 2; t++) {
        std::vector<uint8_t> px(32 * 32 * 4);
        for (size_t i = 0; i < px.size(); i++) px[i] = (uint8_t)(i * 37 + t * 101);
        g_tex[t] = r->new_texture();
        r->select_texture(t, g_tex[t], true);
        r->set_sampler_parameters(t, true, 0, 0, false);
        r->upload_texture(px.data(), 32, 32, false);
    }
    if (dump) {
        if (!load_dump(r, dump)) return 1;
    } else {
        /* record the synthetic frame: each batch's floats as Fast3D lays them out */
        make_spec();
        GfxRenderingAPI cap = *r;
        cap.draw_triangles = rec_draw;
        for (size_t i = 0; i < frame_spec.size(); i++) {
            const Kind &k = kinds[frame_spec[i].kind];
            Recorded b;
            b.id0 = k.id0; b.id1 = k.id1;
            b.dm[1] = !k.xlu; b.dm[4] = k.blend; b.zmode = k.xlu ? 0x800 : 0;
            b.tex[0] = g_tex[i & 1]; b.tex[1] = g_tex[(i + 1) & 1];
            rec.push_back(b);
            rec_cur = &rec.back();
            draw_batch(&cap, frame_spec[i], g_tex, (int)i);
        }
    }
    size_t verts = 0, batches = 0;
    for (const Recorded &b : rec) if (b.type == 1) { verts += b.ntri * 3; batches++; }
    if (g_hash) {
        g_fp = 1469598103934665603ULL; g_calls = g_draws = g_draw_verts = 0;
        for (int f = 0; f < frames; f++) draw_frame(r);
        GfxPinedraStats s; r->start_frame(); gfx_pinedra_stats(&s);
        printf("pndbench hash: %016llx  (%lu GL calls a frame, %lu draws, %lu vertices drawn; backend: %u draws, %u batches, %u merged, %u fog-coordinate, %u approximated)\n",
               (unsigned long long)g_fp, g_calls / frames, g_draws / frames, g_draw_verts / frames, s.draws, s.batches, s.merged, s.fogcoord, s.approx);
        return 0;
    }
    draw_frame(r);                /* the plans made outside the timing */
    double prep = 0;
    const double t0 = now_s();
    for (int f = 0; f < frames; f++) {
        draw_frame(r);
        GfxPinedraStats s; gfx_pinedra_stats(&s);
        prep += s.prep_us;
    }
    const double t = now_s() - t0;
    g_calls = 0; draw_frame(r);
    GfxPinedraStats s1; r->start_frame(); gfx_pinedra_stats(&s1);
    printf("pndbench time: %d frames of %zu batches, %zu vertices (%u computed): %.3f ms a frame (repack %.3f ms), %.4f us a vertex, %lu GL calls a frame\n",
           frames, batches, verts, s1.unique, t * 1e3 / frames, prep / 1e3 / frames, t * 1e6 / frames / verts, g_calls);
    return 0;
}
#endif

/* gfx_soft.cpp — a software rasterizer behind Fast3D's GfxRenderingAPI, for the MiSTer hybrid core
 * (Turok: Dinosaur Hunter, turok-port). The MiSTer's ARM has no GPU: the OpenGL backend's fragment
 * shader (gfx_opengl.cpp) is replicated here on the CPU, per pixel, at the game's own 320x240.
 *
 * What gfx_pc.cpp hands in: triangles in GL clip space (x, y, z, w per vertex, z in [-w, w]), the
 * texture coordinates normalised to the texture size, the optional clamp limits, fog colour + factor,
 * grayscale colour + factor and up to four combiner inputs, laid out exactly as the GL vertex shader
 * attributes are (see create_and_load_new_shader there). Viewport and scissor arrive in GL window
 * coordinates (y up); the frame here is stored top row first.
 *
 * The combiner: gfx_cc.h's CCFeatures (two cycles, the "single / multiply / mix / (a-b)*c+d" forms,
 * the inputs TEXEL0/0A, TEXEL1/1A, INPUT_1..4, COMBINED, NOISE, 0, 1), then fog, texture edge (alpha
 * test), dithered noise alpha, grayscale, the alpha threshold and "invisible", then blending: source
 * alpha over, or multiply with the destination (the N64's "modulate" mode).
 *
 * The pixel work is integer (2026-11-30): colours are 0..255 per channel, texture coordinates 16.16
 * fixed point in texels, the combiner's wrap-arounds (the shader's WRAP(-1.01, 1.01) after cycle 0 and
 * WRAP(-0.51, 1.51) at the end) kept as integer thresholds, no division (the Cortex-A9 has none in
 * hardware: a texture that is not a power of two wraps with a float reciprocal) and no libm call per
 * pixel. Each row is walked only across the triangle's span, not its bounding box. The combiner's
 * items are resolved to pointers once per triangle. The edge functions, depth and perspective stay
 * float; the attributes step along a row by one addition each. The first build spent 930 ns a pixel
 * in floating point with some twenty floor() calls each; the title screen at 270,000 shaded pixels a
 * frame ran at 4 frames a second.
 *
 * MiSTer port, 2026-11-29 (Jess Anderson with Claude). GPL-2.0-or-later like the rest of port/fast3d. */
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <map>
#include <vector>
#include <utility>
#include <algorithm>

#include <PR/gbi.h>
#include "gfx_rendering_api.h"
#include "gfx_cc.h"
#include "gfx_soft.h"

/* gfx_rendering_api.h forward-declares this in the global namespace: define it there */
struct ShaderProgram {
    uint64_t id0;
    uint32_t id1;
    struct CCFeatures cc;
    uint8_t num_floats;
    int off_tc[2];          /* attribute offsets (from the start of a vertex), -1 = absent */
    int off_clamp[2][2];
    int off_fog;
    int off_gray;
    int off_in[4];
    int in_size;            /* 3 or 4 floats per input */
    bool used_textures[2];
    uint8_t num_inputs;
    bool needs_noise;       /* the dithered alpha or a NOISE item: the hash per pixel */
    bool needs_tex0a, needs_tex1a;   /* a TEXELnA item: the alpha replicated per pixel */
};

namespace {

enum { MAX_ATTR = 32 };   /* floats per vertex after x,y,z,w: 2x(2 tc + 2 clamp) + 4 fog + 4 gray + 4x4 inputs */

struct Texture {
    int w = 0, h = 0;
    int wmask = -1, hmask = -1;   /* w - 1 / h - 1 when a power of two, else -1 */
    float inv_pw = 0.f, inv_ph = 0.f;   /* 1 / the wrap period (w or 2w) for the others */
    std::vector<uint32_t> px;     /* R | G<<8 | B<<16 | A<<24 */
    bool linear = false;
    uint32_t cms = 0, cmt = 0;
};

std::map<std::pair<uint64_t, uint32_t>, ShaderProgram> shader_pool;
ShaderProgram *cur_prg = nullptr;

std::map<uint32_t, Texture> textures;
uint32_t next_texture_id = 1;
uint32_t cur_tex[2] = { 0, 0 };
int active_tile = 0;

/* the frame */
int fb_w = 320, fb_h = 240;
std::vector<uint32_t> color_buf;
std::vector<float> depth_buf;

/* state */
bool st_depth_test = false, st_depth_update = false;
int st_depth_func = 0;              /* 0 LESS, 1 LEQUAL, 2 ALWAYS */
bool st_depth_decal = false;        /* ZMODE_DEC: polygon offset */
float st_znear = 0.f, st_zfar = 1.f;
int vp_x = 0, vp_y = 0, vp_w = 320, vp_h = 240;       /* GL window coordinates */
int sc_x = 0, sc_y = 0, sc_w = 320, sc_h = 240;
bool st_blend = false, st_modulate = false;
enum FilteringMode filter_mode = FILTER_LINEAR;
enum MipmapFilteringMode mipmap_mode = MIPMAP_DISABLED;
int frame_count = 0;
float noise_scale = 1.f;
int num_framebuffers = 0;

/* statistics: the last frame's */
int debug_env = 0, debug_pixels = 0;   /* TUROK_SOFT_DEBUGPIX=n: the first n shaded pixels of every triangle logged */
/* the PC port's blurred menu background (SHADER_OPT_BLUR) is 16 bilinear samples a pixel: at 320x240 it
 * is invisible and it cost the title screen 4 frames a second. Off unless TUROK_SOFT_BLUR=1. */
bool blur_enabled = false;
unsigned stat_tris = 0, stat_pixels = 0, stat_uploads = 0, stat_span = 0;   /* span: pixels walked */
unsigned last_tris = 0, last_pixels = 0, last_uploads = 0, last_span = 0;

inline uint32_t pack_rgba(int r, int g, int b, int a) {
    return (uint32_t)r | ((uint32_t)g << 8) | ((uint32_t)b << 16) | ((uint32_t)a << 24);
}

inline int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

/* round(x / 255) for -65535 <= x <= 65535, without a division (exact for the positive range) */
inline int div255(int x) {
    if (x >= 0) return (x + 128 + ((x + 128) >> 8)) >> 8;
    x = -x;
    return -((x + 128 + ((x + 128) >> 8)) >> 8);
}

/* a 0..1 float to 0..255 (the attributes are in [0, 1] but for the combiner's own arithmetic) */
inline int to255(float f) { return (int)(f * 255.f + 0.5f); }

/* floor to int for |x| < 2^22 or so: no libm call */
inline int ifloor(float x) {
    const int i = (int)x;
    return (float)i > x ? i - 1 : i;
}

/* i modulo period (period >= 1) without an integer division: a float reciprocal and a correction */
inline int fmod_period(int i, int period, float inv_period) {
    int m = i - (int)((float)i * inv_period) * period;
    if (m < 0) m += period; else if (m >= period) m -= period;
    return m;
}

/* ------------------------------------------------------------------ textures */

/* the texel index of coordinate i and of its neighbour i + 1 along one axis, in the wrap mode */
inline void axis_indices(int i, int n, int mask, uint32_t cm, float inv_period, int &i0, int &i1) {
    switch (cm) {
        case G_TX_NOMIRROR | G_TX_WRAP: {           /* GL_REPEAT */
            const int m = mask >= 0 ? (i & mask) : fmod_period(i, n, inv_period);
            i0 = m; i1 = m + 1 == n ? 0 : m + 1;
            return;
        }
        case G_TX_MIRROR | G_TX_WRAP: {             /* GL_MIRRORED_REPEAT: the period is 2n */
            const int period = 2 * n;
            const int m = mask >= 0 ? (i & (period - 1)) : fmod_period(i, period, inv_period);
            const int m1 = m + 1 == period ? 0 : m + 1;
            i0 = m >= n ? period - 1 - m : m;
            i1 = m1 >= n ? period - 1 - m1 : m1;
            return;
        }
        case G_TX_MIRROR | G_TX_CLAMP: {            /* mirror once, then clamp */
            if (i < 0) { const int j = -i - 1; i0 = j >= n ? n - 1 : j; i1 = j > 0 ? (j - 1 >= n ? n - 1 : j - 1) : 0; }
            else { i0 = i >= n ? n - 1 : i; i1 = i + 1 >= n ? n - 1 : i + 1; }
            return;
        }
        default:                                    /* GL_CLAMP_TO_EDGE */
            i0 = i < 0 ? 0 : (i >= n ? n - 1 : i);
            i1 = i + 1 < 0 ? 0 : (i + 1 >= n ? n - 1 : i + 1);
            return;
    }
}

inline void unpack(uint32_t p, int out[4]) {
    out[0] = p & 255; out[1] = (p >> 8) & 255; out[2] = (p >> 16) & 255; out[3] = p >> 24;
}

/* fu, fv: 16.16 texel coordinates (u * w, v * h) */
inline void sample_nearest(const Texture &t, int fu, int fv, int out[4]) {
    int x0, x1, y0, y1;
    axis_indices(fu >> 16, t.w, t.wmask, t.cms, t.inv_pw, x0, x1);
    axis_indices(fv >> 16, t.h, t.hmask, t.cmt, t.inv_ph, y0, y1);
    unpack(t.px[(size_t)y0 * t.w + x0], out);
}

/* bilinear, texel centres at (i + 0.5): weights with 8 bits */
inline void sample_bilinear(const Texture &t, int fu, int fv, int out[4]) {
    fu -= 32768; fv -= 32768;
    int x0, x1, y0, y1;
    axis_indices(fu >> 16, t.w, t.wmask, t.cms, t.inv_pw, x0, x1);
    axis_indices(fv >> 16, t.h, t.hmask, t.cmt, t.inv_ph, y0, y1);
    const int ax = (fu >> 8) & 255, ay = (fv >> 8) & 255;
    const uint32_t *r0 = &t.px[(size_t)y0 * t.w], *r1 = &t.px[(size_t)y1 * t.w];
    int c00[4], c10[4], c01[4], c11[4];
    unpack(r0[x0], c00); unpack(r0[x1], c10); unpack(r1[x0], c01); unpack(r1[x1], c11);
    for (int k = 0; k < 4; k++) {
        const int top = c00[k] + (((c10[k] - c00[k]) * ax) >> 8);
        const int bot = c01[k] + (((c11[k] - c01[k]) * ax) >> 8);
        out[k] = top + (((bot - top) * ay) >> 8);
    }
}

/* the N64's three-point filter, as the GL shader's filter3point(): the texel the coordinate falls
 * in and, in the triangle half it is in, the two neighbours */
inline void sample_threepoint(const Texture &t, int fu, int fv, int out[4]) {
    fu -= 32768; fv -= 32768;
    int x0, x1, y0, y1;
    axis_indices(fu >> 16, t.w, t.wmask, t.cms, t.inv_pw, x0, x1);
    axis_indices(fv >> 16, t.h, t.hmask, t.cmt, t.inv_ph, y0, y1);
    int ox = fu & 0xFFFF, oy = fv & 0xFFFF;   /* the fraction, 0..65535 */
    const uint32_t *r0 = &t.px[(size_t)y0 * t.w], *r1 = &t.px[(size_t)y1 * t.w];
    int c0[4], c1[4], c2[4];
    if (ox + oy >= 65536) {                   /* the upper triangle: from the far corner back */
        ox = 65536 - ox; oy = 65536 - oy;
        unpack(r1[x1], c0); unpack(r1[x0], c1); unpack(r0[x1], c2);
    } else {
        unpack(r0[x0], c0); unpack(r0[x1], c1); unpack(r1[x0], c2);
    }
    ox >>= 8; oy >>= 8;                       /* 8-bit weights */
    for (int k = 0; k < 4; k++) out[k] = c0[k] + ((ox * (c1[k] - c0[k]) + oy * (c2[k] - c0[k])) >> 8);
}

inline void sample(const Texture &t, int fu, int fv, int out[4]) {
    if (!t.linear) { sample_nearest(t, fu, fv, out); return; }
    switch (filter_mode) {
        case FILTER_LINEAR:      sample_bilinear(t, fu, fv, out); break;
        case FILTER_THREE_POINT: sample_threepoint(t, fu, fv, out); break;
        default:                 sample_nearest(t, fu, fv, out); break;
    }
}

/* the menu-background blur of the GL shader: 16 taps around the coordinate (rare: float weights) */
inline void sample_blur(const Texture &t, int fu, int fv, int out[4]) {
    float acc[3] = { 0, 0, 0 }, wsum = 0.f;
    for (int i = 0; i < 16; i++) {
        const int xo = i & 3, yo = i >> 2;
        const float w = 0.009947f - std::sqrt((float)(xo * xo + yo * yo)) * 0.001f;
        int c[4];
        sample(t, fu + ((xo * 2 - 3) << 15), fv + ((yo * 2 - 3) << 15), c);   /* (-1.5 + xo) texels */
        acc[0] += c[0] * w; acc[1] += c[1] * w; acc[2] += c[2] * w; wsum += w;
    }
    const float inv = 1.f / wsum;
    out[0] = clampi((int)(acc[0] * inv + 0.5f), 0, 255);
    out[1] = clampi((int)(acc[1] * inv + 0.5f), 0, 255);
    out[2] = clampi((int)(acc[2] * inv + 0.5f), 0, 255);
    out[3] = 255;
}

/* ------------------------------------------------------------------ the combiner */

/* everything an item can be, per pixel; the items are pointers into this (CombPlan) */
struct Frag {
    int tex[2][4];
    int in[4][4];
    int fog[4];
    int gray[4];
    int tex0a[4], tex1a[4];   /* TEXEL0A / TEXEL1A: the alpha in every channel */
    int noise4[4];
    int combined[4];          /* cycle 0's result, for cycle 1 */
    int noise;
};

const int ITEM_ZERO[4] = { 0, 0, 0, 0 };
const int ITEM_ONE[4] = { 255, 255, 255, 255 };

inline int noise_rand(int x, int y, int frame) {
    uint32_t h = (uint32_t)x * 73856093u ^ (uint32_t)y * 19349663u ^ (uint32_t)frame * 83492791u;
    h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
    return (int)(h & 255);
}

inline const int *item_ptr(int item, const Frag &f) {
    switch (item) {
        case SHADER_0:        return ITEM_ZERO;
        case SHADER_1:        return ITEM_ONE;
        case SHADER_INPUT_1:  return f.in[0];
        case SHADER_INPUT_2:  return f.in[1];
        case SHADER_INPUT_3:  return f.in[2];
        case SHADER_INPUT_4:  return f.in[3];
        case SHADER_TEXEL0:   return f.tex[0];
        case SHADER_TEXEL1:   return f.tex[1];
        case SHADER_TEXEL0A:  return f.tex0a;
        case SHADER_TEXEL1A:  return f.tex1a;
        case SHADER_COMBINED: return f.combined;
        case SHADER_NOISE:    return f.noise4;
        default:              return ITEM_ZERO;
    }
}

/* the combiner resolved for one triangle: the items as pointers into the Frag */
struct CombPlan {
    int cycles;
    const int *it[2][2][4];   /* [cycle][colour 0 / alpha 1][a b c d] */
    int mode[2][2];           /* 0 (a-b)*c+d, 1 single (d), 2 multiply (a*c), 3 mix (b + (a-b)*c) */
    bool alpha_sep[2];
};

inline void make_plan(const ShaderProgram &p, const Frag &f, CombPlan &pl) {
    const struct CCFeatures &cc = p.cc;
    pl.cycles = cc.opt_2cyc ? 2 : 1;
    for (int c = 0; c < 2; c++) {
        pl.alpha_sep[c] = !cc.color_alpha_same[c] && cc.opt_alpha;
        for (int j = 0; j < 2; j++) {
            for (int k = 0; k < 4; k++) pl.it[c][j][k] = item_ptr(cc.c[c][j][k], f);
            pl.mode[c][j] = cc.do_single[c][j] ? 1 : (cc.do_multiply[c][j] ? 2 : (cc.do_mix[c][j] ? 3 : 0));
        }
    }
}

/* one channel of a formula; the values are x255, a product needs one div255 */
inline int formula1(const int *a, const int *b, const int *c, const int *d, int mode, int k) {
    switch (mode) {
        case 1:  return d[k];
        case 2:  return div255(a[k] * c[k]);
        case 3:  return b[k] + div255((a[k] - b[k]) * c[k]);
        default: return div255((a[k] - b[k]) * c[k]) + d[k];
    }
}

/* the shader's WRAP(x, -1.01, 1.01) after cycle 0: x255, 1.01 -> 257.55, the range 2.02 -> 515.1 */
inline int wrap_cycle0(int v) { return v > 257 ? v - 515 : (v < -257 ? v + 515 : v); }
/* WRAP(x, -0.51, 1.51) then clamp(0, 1) at the end */
inline int wrap_final(int v) {
    if (v < -130) v += 515; else if (v > 385) v -= 515;
    return clampi(v, 0, 255);
}

/* the fragment shader; false = discarded */
inline bool shade(const ShaderProgram &p, const CombPlan &pl, Frag &f, int out[4]) {
    const struct CCFeatures &cc = p.cc;
    int texel[4];
    for (int c = 0; c < pl.cycles; c++) {
        const int *const *ic = pl.it[c][0];
        const int mc = pl.mode[c][0];
        int res[4];
        if (pl.alpha_sep[c]) {
            for (int k = 0; k < 3; k++) res[k] = formula1(ic[0], ic[1], ic[2], ic[3], mc, k);
            const int *const *ia = pl.it[c][1];
            res[3] = formula1(ia[0], ia[1], ia[2], ia[3], pl.mode[c][1], 3);
        } else {
            for (int k = 0; k < 4; k++) res[k] = formula1(ic[0], ic[1], ic[2], ic[3], mc, k);
        }
        if (c == 0 && pl.cycles == 2) for (int k = 0; k < 4; k++) f.combined[k] = wrap_cycle0(res[k]);
        else if (c == 0) for (int k = 0; k < 4; k++) texel[k] = wrap_cycle0(res[k]);
        else memcpy(texel, res, sizeof(res));
    }
    for (int k = 0; k < 4; k++) texel[k] = wrap_final(texel[k]);
    if (!cc.opt_alpha) texel[3] = 255;

    if (cc.opt_fog) {
        const int t = f.fog[3];
        for (int k = 0; k < 3; k++) texel[k] += div255((f.fog[k] - texel[k]) * t);
    }
    if (cc.opt_texture_edge && cc.opt_alpha) {
        if (texel[3] > 48) texel[3] = 255; else return false;   /* 0.19 */
    }
    if (cc.opt_alpha && cc.opt_noise) {
        if (f.noise + texel[3] < 255) texel[3] = 0;             /* alpha *= floor(clamp(noise + alpha)) */
    }
    if (cc.opt_grayscale) {
        const int intensity = (texel[0] + texel[1] + texel[2]) / 3;
        const int t = f.gray[3];
        for (int k = 0; k < 3; k++) texel[k] += div255((div255(f.gray[k] * intensity) - texel[k]) * t);
    }
    if (cc.opt_alpha) {
        if (cc.opt_alpha_threshold && texel[3] < 8) return false;
        if (cc.opt_invisible) texel[3] = 0;
    }
    memcpy(out, texel, sizeof(int) * 4);
    return true;
}

/* ------------------------------------------------------------------ rasterizer */

struct Vtx {
    float x, y, z, w;
    float a[MAX_ATTR];
};

inline void lerp_vtx(const Vtx &p, const Vtx &q, float t, int nattr, Vtx &out) {
    out.x = p.x + (q.x - p.x) * t;
    out.y = p.y + (q.y - p.y) * t;
    out.z = p.z + (q.z - p.z) * t;
    out.w = p.w + (q.w - p.w) * t;
    for (int i = 0; i < nattr; i++) out.a[i] = p.a[i] + (q.a[i] - p.a[i]) * t;
}

/* clip a polygon against w > W_EPS (the eye plane); returns the vertex count */
const float W_EPS = 1e-4f;
int clip_near(const Vtx *in, int n, int nattr, Vtx *out) {
    int m = 0;
    for (int i = 0; i < n; i++) {
        const Vtx &cur = in[i];
        const Vtx &nxt = in[(i + 1) % n];
        const bool cin = cur.w > W_EPS, nin = nxt.w > W_EPS;
        if (cin) out[m++] = cur;
        if (cin != nin) {
            const float t = (W_EPS - cur.w) / (nxt.w - cur.w);
            lerp_vtx(cur, nxt, t, nattr, out[m++]);
        }
    }
    return m;
}

struct ScreenVtx {
    float sx, sy;      /* window pixels, y down */
    float d;           /* depth 0..1 (after the depth range) */
    float iw;          /* 1 / w */
    float a[MAX_ATTR]; /* attribute / w */
};

inline void project(const Vtx &v, int nattr, ScreenVtx &s) {
    const float iw = 1.f / v.w;
    const float nx = v.x * iw, ny = v.y * iw, nz = v.z * iw;
    s.sx = (float)vp_x + (nx + 1.f) * 0.5f * (float)vp_w;
    const float sy_gl = (float)vp_y + (ny + 1.f) * 0.5f * (float)vp_h;
    s.sy = (float)fb_h - sy_gl;
    float d = clampf((nz + 1.f) * 0.5f, 0.f, 1.f);     /* GL_DEPTH_CLAMP */
    s.d = st_znear + d * (st_zfar - st_znear);
    s.iw = iw;
    for (int i = 0; i < nattr; i++) s.a[i] = v.a[i] * iw;
}

inline bool depth_pass(float d, float zb) {
    switch (st_depth_func) {
        case 0: return d < zb;
        case 1: return d <= zb;
        default: return true;
    }
}

/* a quantity linear in screen space: value = A x + B y + C (the attributes are attribute / w) */
struct Plane { float A, B, C; };

inline Plane make_plane(float q0, float q1, float q2, const float A[3], const float B[3], const float C[3]) {
    Plane p;
    p.A = A[0] * q0 + A[1] * q1 + A[2] * q2;
    p.B = B[0] * q0 + B[1] * q1 + B[2] * q2;
    p.C = C[0] * q0 + C[1] * q1 + C[2] * q2;
    return p;
}

void raster_triangle(const ShaderProgram &p, const ScreenVtx &v0, const ScreenVtx &v1, const ScreenVtx &v2) {
    const int nattr = p.num_floats - 4;
    float area = (v1.sx - v0.sx) * (v2.sy - v0.sy) - (v2.sx - v0.sx) * (v1.sy - v0.sy);
    if (std::fabs(area) < 1e-6f) return;
    const float inv_area = 1.f / area;

    /* the bounding box within the viewport, the scissor and the frame (GL rectangles are y-up) */
    int minx = ifloor(std::min(v0.sx, std::min(v1.sx, v2.sx)));
    int maxx = ifloor(std::max(v0.sx, std::max(v1.sx, v2.sx))) + 1;
    int miny = ifloor(std::min(v0.sy, std::min(v1.sy, v2.sy)));
    int maxy = ifloor(std::max(v0.sy, std::max(v1.sy, v2.sy))) + 1;
    const int vp_top = fb_h - (vp_y + vp_h), vp_bot = fb_h - vp_y;       /* rows [vp_top, vp_bot) */
    const int sc_top = fb_h - (sc_y + sc_h), sc_bot = fb_h - sc_y;
    minx = std::max(minx, std::max(0, std::max(vp_x, sc_x)));
    maxx = std::min(maxx, std::min(fb_w, std::min(vp_x + vp_w, sc_x + sc_w)));
    miny = std::max(miny, std::max(0, std::max(vp_top, sc_top)));
    maxy = std::min(maxy, std::min(fb_h, std::min(vp_bot, sc_bot)));
    if (minx >= maxx || miny >= maxy) return;

    /* edge functions e_i(x, y) = A_i x + B_i y + C_i, normalised so that they sum to 1 inside */
    const float A[3] = { (v1.sy - v2.sy) * inv_area, (v2.sy - v0.sy) * inv_area, (v0.sy - v1.sy) * inv_area };
    const float B[3] = { (v2.sx - v1.sx) * inv_area, (v0.sx - v2.sx) * inv_area, (v1.sx - v0.sx) * inv_area };
    const float C[3] = { (v1.sx * v2.sy - v2.sx * v1.sy) * inv_area, (v2.sx * v0.sy - v0.sx * v2.sy) * inv_area,
                         (v0.sx * v1.sy - v1.sx * v0.sy) * inv_area };

    /* every interpolated quantity as a plane: depth, 1/w and the attributes (already / w) */
    const Plane pd = make_plane(v0.d, v1.d, v2.d, A, B, C);
    const Plane piw = make_plane(v0.iw, v1.iw, v2.iw, A, B, C);
    Plane pa[MAX_ATTR];
    for (int i = 0; i < nattr; i++) pa[i] = make_plane(v0.a[i], v1.a[i], v2.a[i], A, B, C);
    const bool const_w = v0.iw == v1.iw && v1.iw == v2.iw;   /* 2D: no perspective division per pixel */
    const float const_w_val = const_w ? 1.f / v0.iw : 0.f;

    /* polygon offset for decals: GL glPolygonOffset(-2, -2) */
    float zoff = 0.f;
    if (st_depth_decal) zoff = -(2.f * std::max(std::fabs(pd.A), std::fabs(pd.B)) + 2.f * (1.f / 16777216.f));

    const bool use_tex[2] = { p.used_textures[0], p.used_textures[1] };
    const Texture *tex[2] = { nullptr, nullptr };
    float tex_scale[2][2] = { { 0, 0 }, { 0, 0 } };   /* u -> 16.16 texels */
    for (int t = 0; t < 2; t++) {
        if (!use_tex[t]) continue;
        auto it = textures.find(cur_tex[t]);
        if (it != textures.end() && it->second.w > 0 && it->second.h > 0) {
            tex[t] = &it->second;
            tex_scale[t][0] = 65536.f * (float)tex[t]->w;
            tex_scale[t][1] = 65536.f * (float)tex[t]->h;
        }
    }

    Frag f;
    memset(&f, 0, sizeof(f));
    CombPlan plan;
    make_plan(p, f, plan);
    const bool blend = st_blend;
    const bool depth_test = st_depth_test, depth_update = st_depth_update;
    const bool needs_noise = p.needs_noise, needs_tex0a = p.needs_tex0a, needs_tex1a = p.needs_tex1a;
    const bool blur = p.cc.opt_blur && blur_enabled;
    stat_tris++;
    debug_pixels = debug_env;

    /* the span of each row: where all three edge functions are >= 0, from the edges themselves
     * (a triangle partly off screen has a bounding box as big as the screen: walking that box
     * was the title screen's whole frame time) */
    float invA[3];
    for (int k = 0; k < 3; k++) invA[k] = std::fabs(A[k]) > 1e-12f ? 1.f / A[k] : 0.f;
    float e[3], d, iw, av[MAX_ATTR];
    for (int py = miny; py < maxy; py++) {
        const float yc = (float)py + 0.5f;
        float lo = (float)minx, hi = (float)maxx;   /* pixels [lo, hi) */
        bool empty = false;
        for (int k = 0; k < 3; k++) {
            const float ek = B[k] * yc + C[k];       /* e_k(x) = A_k (px + 0.5) + ek */
            if (invA[k] > 0.f) lo = std::max(lo, std::ceil(-ek * invA[k] - 0.5f));
            else if (invA[k] < 0.f) hi = std::min(hi, std::floor(-ek * invA[k] - 0.5f) + 1.f);
            else if (ek < 0.f) { empty = true; break; }
        }
        if (empty) continue;
        /* a pixel wider each side: the exact edge test below decides, the span only skips the box */
        const int x0 = std::max(minx, (int)lo - 1), x1 = std::min(maxx, (int)hi + 1);
        if (x0 >= x1) continue;
        stat_span += (unsigned)(x1 - x0);
        const float xc = (float)x0 + 0.5f;
        for (int k = 0; k < 3; k++) e[k] = A[k] * xc + B[k] * yc + C[k];
        d = pd.A * xc + pd.B * yc + pd.C + zoff;
        iw = piw.A * xc + piw.B * yc + piw.C;
        for (int i = 0; i < nattr; i++) av[i] = pa[i].A * xc + pa[i].B * yc + pa[i].C;
        uint32_t *crow = &color_buf[(size_t)py * fb_w];
        float *zrow = &depth_buf[(size_t)py * fb_w];
        for (int px = x0; px < x1; px++,
             e[0] += A[0], e[1] += A[1], e[2] += A[2], d += pd.A, iw += piw.A) {
            /* the attributes step with the pixel whatever happens to it */
            if (px > x0) for (int i = 0; i < nattr; i++) av[i] += pa[i].A;
            if (e[0] < 0.f || e[1] < 0.f || e[2] < 0.f) continue;   /* the span's ends are rounded: the exact test decides */
            if (depth_test && !depth_pass(d, zrow[px])) continue;

            const float w = const_w ? const_w_val : 1.f / iw;
            #define ATTR(i) (av[i] * w)

            for (int t = 0; t < 2; t++) {
                if (!use_tex[t]) continue;
                if (!tex[t]) { f.tex[t][0] = f.tex[t][1] = f.tex[t][2] = 0; f.tex[t][3] = 255; continue; }
                float u = ATTR(p.off_tc[t]), v = ATTR(p.off_tc[t] + 1);
                if (p.off_clamp[t][0] >= 0) u = clampf(u, 0.5f / tex[t]->w, ATTR(p.off_clamp[t][0]));
                if (p.off_clamp[t][1] >= 0) v = clampf(v, 0.5f / tex[t]->h, ATTR(p.off_clamp[t][1]));
                const int fu = ifloor(u * tex_scale[t][0]), fv = ifloor(v * tex_scale[t][1]);
                if (blur) sample_blur(*tex[t], fu, fv, f.tex[t]);
                else sample(*tex[t], fu, fv, f.tex[t]);
            }
            if (needs_tex0a) f.tex0a[0] = f.tex0a[1] = f.tex0a[2] = f.tex0a[3] = f.tex[0][3];
            if (needs_tex1a) f.tex1a[0] = f.tex1a[1] = f.tex1a[2] = f.tex1a[3] = f.tex[1][3];
            for (int i = 0; i < p.num_inputs; i++) {
                const int o = p.off_in[i];
                f.in[i][0] = to255(ATTR(o)); f.in[i][1] = to255(ATTR(o + 1)); f.in[i][2] = to255(ATTR(o + 2));
                f.in[i][3] = p.in_size == 4 ? to255(ATTR(o + 3)) : 255;
            }
            if (p.off_fog >= 0) {
                f.fog[0] = to255(ATTR(p.off_fog)); f.fog[1] = to255(ATTR(p.off_fog + 1));
                f.fog[2] = to255(ATTR(p.off_fog + 2)); f.fog[3] = to255(ATTR(p.off_fog + 3));
            }
            if (p.off_gray >= 0) {
                f.gray[0] = to255(ATTR(p.off_gray)); f.gray[1] = to255(ATTR(p.off_gray + 1));
                f.gray[2] = to255(ATTR(p.off_gray + 2)); f.gray[3] = to255(ATTR(p.off_gray + 3));
            }
            if (needs_noise) {
                f.noise = noise_rand(ifloor(px * noise_scale), ifloor(py * noise_scale), frame_count);
                f.noise4[0] = f.noise4[1] = f.noise4[2] = f.noise4[3] = f.noise;
            }
            #undef ATTR

            int out[4];
            if (!shade(p, plan, f, out)) continue;
            if (debug_pixels > 0) {
                debug_pixels--;
                fprintf(stderr, "[soft] px %d,%d e=%.3f,%.3f,%.3f iw=%.3f in0=%d,%d,%d,%d tex0=%d,%d,%d,%d out=%d,%d,%d,%d\n",
                        px, py, e[0], e[1], e[2], iw, f.in[0][0], f.in[0][1], f.in[0][2], f.in[0][3],
                        f.tex[0][0], f.tex[0][1], f.tex[0][2], f.tex[0][3], out[0], out[1], out[2], out[3]);
            }

            int r = out[0], g = out[1], b = out[2];
            const int a = out[3];
            if (blend) {
                const uint32_t dst = crow[px];
                const int dr = dst & 255, dg = (dst >> 8) & 255, db = (dst >> 16) & 255;
                if (st_modulate) {
                    r = div255(r * dr); g = div255(g * dg); b = div255(b * db);
                } else {
                    const int ia = 255 - a;
                    r = div255(r * a + dr * ia);
                    g = div255(g * a + dg * ia);
                    b = div255(b * a + db * ia);
                }
            }
            crow[px] = pack_rgba(r, g, b, 255);
            if (depth_test && depth_update) zrow[px] = d;
            stat_pixels++;
        }
    }
}

void draw_one(const ShaderProgram &p, const Vtx in[3]) {
    const int nattr = p.num_floats - 4;
    Vtx clipped[8];
    const Vtx *poly = in;
    int n = 3;
    if (in[0].w <= W_EPS || in[1].w <= W_EPS || in[2].w <= W_EPS) {
        n = clip_near(in, 3, nattr, clipped);
        poly = clipped;
        if (n < 3) return;
    }
    ScreenVtx s[8];
    for (int i = 0; i < n; i++) project(poly[i], nattr, s[i]);
    for (int i = 1; i + 1 < n; i++) raster_triangle(p, s[0], s[i], s[i + 1]);
}

/* ------------------------------------------------------------------ the API */

const char *soft_get_name(void) { return "Software rasterizer (MiSTer)"; }
int soft_get_max_texture_size(void) { return 1024; }
struct GfxClipParameters soft_get_clip_parameters(void) { return { false, false }; }

void soft_unload_shader(struct ShaderProgram *old_prg) { (void)old_prg; }
void soft_load_shader(struct ShaderProgram *new_prg) { cur_prg = new_prg; }

struct ShaderProgram *soft_create_and_load_new_shader(uint64_t shader_id0, uint32_t shader_id1) {
    ShaderProgram &prg = shader_pool[std::make_pair(shader_id0, shader_id1)];
    memset(&prg, 0, sizeof(prg));
    prg.id0 = shader_id0;
    prg.id1 = shader_id1;
    gfx_cc_get_features(shader_id0, shader_id1, &prg.cc);
    const struct CCFeatures &cc = prg.cc;
    int off = 0;   /* offsets into the attributes after x,y,z,w (Vtx::a / ScreenVtx::a) */
    for (int t = 0; t < 2; t++) {
        prg.off_tc[t] = -1;
        prg.off_clamp[t][0] = prg.off_clamp[t][1] = -1;
        if (!cc.used_textures[t]) continue;
        prg.off_tc[t] = off; off += 2;
        for (int j = 0; j < 2; j++) if (cc.clamp[t][j]) { prg.off_clamp[t][j] = off; off += 1; }
    }
    prg.off_fog = -1;
    if (cc.opt_fog) { prg.off_fog = off; off += 4; }
    prg.off_gray = -1;
    if (cc.opt_grayscale) { prg.off_gray = off; off += 4; }
    prg.in_size = cc.opt_alpha ? 4 : 3;
    for (int i = 0; i < 4; i++) prg.off_in[i] = -1;
    for (int i = 0; i < cc.num_inputs && i < 4; i++) { prg.off_in[i] = off; off += prg.in_size; }
    prg.num_floats = (uint8_t)(off + 4);
    prg.num_inputs = (uint8_t)std::min(cc.num_inputs, 4);
    prg.used_textures[0] = cc.used_textures[0];
    prg.used_textures[1] = cc.used_textures[1];
    prg.needs_noise = cc.opt_noise;
    prg.needs_tex0a = prg.needs_tex1a = false;
    for (int c = 0; c < 2; c++) for (int j = 0; j < 2; j++) for (int k = 0; k < 4; k++) {
        const int item = cc.c[c][j][k];
        if (item == SHADER_NOISE) prg.needs_noise = true;
        if (item == SHADER_TEXEL0A) prg.needs_tex0a = true;
        if (item == SHADER_TEXEL1A) prg.needs_tex1a = true;
    }
    if (getenv("TUROK_SOFT_LOG")) {
        fprintf(stderr, "[soft] shader %016llx:%08x floats=%d tex=%d%d inputs=%d alpha=%d fog=%d 2cyc=%d edge=%d noise=%d gray=%d blur=%d\n",
                (unsigned long long)shader_id0, shader_id1, prg.num_floats, cc.used_textures[0], cc.used_textures[1],
                cc.num_inputs, cc.opt_alpha, cc.opt_fog, cc.opt_2cyc, cc.opt_texture_edge, cc.opt_noise,
                cc.opt_grayscale, cc.opt_blur);
    }
    cur_prg = &prg;
    return &prg;
}

struct ShaderProgram *soft_lookup_shader(uint64_t shader_id0, uint32_t shader_id1) {
    auto it = shader_pool.find(std::make_pair(shader_id0, shader_id1));
    return it == shader_pool.end() ? nullptr : &it->second;
}

void soft_shader_get_info(struct ShaderProgram *prg, uint8_t *num_inputs, bool used_textures[2]) {
    *num_inputs = prg->num_inputs;
    used_textures[0] = prg->used_textures[0];
    used_textures[1] = prg->used_textures[1];
}

void soft_clear_shaders(void) { shader_pool.clear(); cur_prg = nullptr; }

uint32_t soft_new_texture(void) {
    const uint32_t id = next_texture_id++;
    textures[id];
    return id;
}

void soft_delete_texture(uint32_t id) { textures.erase(id); }

void soft_select_texture(int tile, uint32_t texture_id, bool linear_filter) {
    if (tile < 0 || tile > 1) return;
    cur_tex[tile] = texture_id;
    active_tile = tile;
    (void)linear_filter;   /* the sampler parameters decide, as in the GL backend */
}

inline int pow2_mask(int n) { return (n > 0 && (n & (n - 1)) == 0) ? n - 1 : -1; }

inline void texture_periods(Texture &t) {
    t.inv_pw = 1.f / (float)(t.cms == (G_TX_MIRROR | G_TX_WRAP) ? 2 * t.w : t.w);
    t.inv_ph = 1.f / (float)(t.cmt == (G_TX_MIRROR | G_TX_WRAP) ? 2 * t.h : t.h);
}

void soft_upload_texture(const uint8_t *rgba32_buf, uint32_t width, uint32_t height, bool gen_mipmaps) {
    (void)gen_mipmaps;
    if (width == 0 || height == 0 || width > 1024 || height > 1024) {
        static int warned = 0;
        if (warned++ < 20) fprintf(stderr, "[soft] SKIP texture upload %ux%u\n", width, height);
        return;
    }
    Texture &t = textures[cur_tex[active_tile]];
    t.w = (int)width; t.h = (int)height;
    t.wmask = pow2_mask(t.w); t.hmask = pow2_mask(t.h);
    texture_periods(t);
    t.px.resize((size_t)width * height);
    memcpy(t.px.data(), rgba32_buf, (size_t)width * height * 4);
    stat_uploads++;
}

void soft_set_sampler_parameters(int tile, bool linear_filter, uint32_t cms, uint32_t cmt, bool mipmaps) {
    (void)mipmaps;
    if (tile < 0 || tile > 1) return;
    Texture &t = textures[cur_tex[tile]];
    t.linear = linear_filter;
    t.cms = cms & (G_TX_MIRROR | G_TX_CLAMP);
    t.cmt = cmt & (G_TX_MIRROR | G_TX_CLAMP);
    if (t.w > 0 && t.h > 0) texture_periods(t);
}

void soft_set_depth_mode(bool depth_test, bool depth_update, bool depth_compare, bool depth_source_prim, uint16_t zmode) {
    st_depth_test = depth_test;
    st_depth_update = depth_update;
    st_depth_decal = false;
    if (!depth_compare) { st_depth_func = 2; return; }
    switch (zmode) {
        case ZMODE_INTER: st_depth_func = 1; break;
        case ZMODE_OPA:
        case ZMODE_XLU:   st_depth_func = depth_source_prim ? 1 : 0; break;
        case ZMODE_DEC:   st_depth_func = 1; st_depth_decal = true; break;
        default:          st_depth_func = 0; break;
    }
}

void soft_set_depth_range(float znear, float zfar) { st_znear = znear; st_zfar = zfar; }
void soft_set_viewport(int x, int y, int width, int height) { vp_x = x; vp_y = y; vp_w = width; vp_h = height; }

void soft_set_scissor(int x, int y, int width, int height) {
    if (width <= 0 || height <= 0) return;   /* Turok's degenerate scissor, kept out as in gfx_opengl.cpp */
    sc_x = x; sc_y = y; sc_w = width; sc_h = height;
}

void soft_set_use_alpha(bool use_alpha, bool modulate) { st_blend = use_alpha; st_modulate = modulate; }

void soft_draw_triangles(float buf_vbo[], size_t buf_vbo_len, size_t buf_vbo_num_tris) {
    (void)buf_vbo_len;
    if (!cur_prg) return;
    const ShaderProgram &p = *cur_prg;
    const int stride = p.num_floats;
    const int nattr = stride - 4;
    if (nattr < 0 || nattr > MAX_ATTR) return;
    const float *v = buf_vbo;
    Vtx tri[3];
    for (size_t t = 0; t < buf_vbo_num_tris; t++) {
        for (int i = 0; i < 3; i++, v += stride) {
            tri[i].x = v[0]; tri[i].y = v[1]; tri[i].z = v[2]; tri[i].w = v[3];
            memcpy(tri[i].a, v + 4, sizeof(float) * nattr);
        }
        draw_one(p, tri);
    }
}

void resize_frame(int w, int h) {
    if (w <= 0 || h <= 0) return;
    if (w == fb_w && h == fb_h && !color_buf.empty()) return;
    fb_w = w; fb_h = h;
    color_buf.assign((size_t)w * h, pack_rgba(0, 0, 0, 255));
    depth_buf.assign((size_t)w * h, 1.f);
    vp_x = 0; vp_y = 0; vp_w = w; vp_h = h;
    sc_x = 0; sc_y = 0; sc_w = w; sc_h = h;
}

void soft_init(void) {
    { const char *e = getenv("TUROK_SOFT_DEBUGPIX"); debug_env = e ? atoi(e) : 0; }
    { const char *e = getenv("TUROK_SOFT_BLUR"); blur_enabled = e && atoi(e) != 0; }
    resize_frame(fb_w, fb_h);
    fprintf(stderr, "[soft] software rasterizer %dx%d (integer pixel path)\n", fb_w, fb_h);
}

void soft_on_resize(void) {}

void soft_start_frame(void) {
    frame_count++;
    last_tris = stat_tris; last_pixels = stat_pixels; last_uploads = stat_uploads; last_span = stat_span;
    stat_tris = stat_pixels = stat_uploads = stat_span = 0;
}

void soft_end_frame(void) {}
void soft_finish_render(void) {}

int soft_create_framebuffer(void) { return num_framebuffers++; }

void soft_update_framebuffer_parameters(int fb_id, uint32_t width, uint32_t height, uint32_t msaa_level,
                                        bool opengl_invert_y, bool render_target, bool has_depth_buffer,
                                        bool can_extract_depth) {
    (void)msaa_level; (void)opengl_invert_y; (void)render_target; (void)has_depth_buffer; (void)can_extract_depth;
    if (fb_id == 0) resize_frame((int)width, (int)height);
}

bool soft_start_draw_to_framebuffer(int fb_id, float noise) {
    (void)fb_id;   /* one frame: without gfx_framebuffers_enabled every target is the screen, as in GL */
    noise_scale = noise;
    return true;
}

void soft_copy_framebuffer(int fb_dst, int fb_src, int left, int top, bool flip_y, bool use_back) {
    (void)fb_dst; (void)fb_src; (void)left; (void)top; (void)flip_y; (void)use_back;
}

void soft_clear_framebuffer(bool clear_color, bool clear_depth) {
    if (clear_color) std::fill(color_buf.begin(), color_buf.end(), pack_rgba(0, 0, 0, 255));
    if (clear_depth) std::fill(depth_buf.begin(), depth_buf.end(), 1.f);
}

void soft_resolve_msaa_color_buffer(int fb_id_target, int fb_id_source) { (void)fb_id_target; (void)fb_id_source; }
void *soft_get_framebuffer_texture_id(int fb_id) { (void)fb_id; return nullptr; }
void soft_select_texture_fb(int fb_id) { (void)fb_id; cur_tex[0] = 0; }
void soft_set_texture_filter(enum FilteringMode mode) { filter_mode = mode; }
enum FilteringMode soft_get_texture_filter(void) { return filter_mode; }
void soft_set_mipmap_filter(enum MipmapFilteringMode mode) { mipmap_mode = mode; }
void soft_set_anisotropy_level(int level) { (void)level; }
int soft_get_max_anisotropy_level(void) { return 1; }

} // namespace

extern "C" struct GfxRenderingAPI gfx_soft_api = {
    soft_get_name,
    soft_get_max_texture_size,
    soft_get_clip_parameters,
    soft_unload_shader,
    soft_load_shader,
    soft_create_and_load_new_shader,
    soft_lookup_shader,
    soft_shader_get_info,
    soft_clear_shaders,
    soft_new_texture,
    soft_select_texture,
    soft_upload_texture,
    soft_set_sampler_parameters,
    soft_set_depth_mode,
    soft_set_depth_range,
    soft_set_viewport,
    soft_set_scissor,
    soft_set_use_alpha,
    soft_draw_triangles,
    soft_init,
    soft_on_resize,
    soft_start_frame,
    soft_end_frame,
    soft_finish_render,
    soft_create_framebuffer,
    soft_update_framebuffer_parameters,
    soft_start_draw_to_framebuffer,
    soft_copy_framebuffer,
    soft_clear_framebuffer,
    soft_resolve_msaa_color_buffer,
    soft_get_framebuffer_texture_id,
    soft_select_texture_fb,
    soft_delete_texture,
    soft_set_texture_filter,
    soft_get_texture_filter,
    soft_set_mipmap_filter,
    soft_set_anisotropy_level,
    soft_get_max_anisotropy_level,
    nullptr,   /* invalidate_texture_cache */
    nullptr,   /* set_fog: in the fragment path from the vertex fog floats, as GL */
    nullptr,   /* internal_res_bind */
    nullptr,   /* internal_res_present */
};

extern "C" const uint32_t *gfx_soft_color_buffer(int *width, int *height) {
    if (width) *width = fb_w;
    if (height) *height = fb_h;
    return color_buf.data();
}

extern "C" void gfx_soft_present_rgb565(uint16_t *dst, int pitch) {
    for (int y = 0; y < fb_h; y++) {
        const uint32_t *src = &color_buf[(size_t)y * fb_w];
        uint16_t *d = (uint16_t *)((uint8_t *)dst + (size_t)y * pitch);
        for (int x = 0; x < fb_w; x++) {
            const uint32_t p = src[x];
            d[x] = (uint16_t)(((p & 0xF8) << 8) | (((p >> 8) & 0xFC) << 3) | ((p >> 16) & 0xF8) >> 3);
        }
    }
}

extern "C" int gfx_soft_save_ppm(const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    fprintf(f, "P6\n%d %d\n255\n", fb_w, fb_h);
    for (int y = 0; y < fb_h; y++) {
        for (int x = 0; x < fb_w; x++) {
            const uint32_t p = color_buf[(size_t)y * fb_w + x];
            const uint8_t rgb[3] = { (uint8_t)(p & 255), (uint8_t)((p >> 8) & 255), (uint8_t)((p >> 16) & 255) };
            fwrite(rgb, 1, 3, f);
        }
    }
    fclose(f);
    fprintf(stderr, "[soft] wrote %s (%dx%d)\n", path, fb_w, fb_h);
    return 0;
}

extern "C" void gfx_soft_stats(unsigned *tris, unsigned *pixels, unsigned *tex_uploads) {
    if (tris) *tris = last_tris;
    if (pixels) *pixels = last_pixels;
    if (tex_uploads) *tex_uploads = last_uploads;
}

extern "C" unsigned gfx_soft_stat_span(void) { return last_span; }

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
};

namespace {

enum { MAX_ATTR = 32 };   /* floats per vertex after x,y,z,w: 2x(2 tc + 2 clamp) + 4 fog + 4 gray + 4x4 inputs */

struct Texture {
    int w = 0, h = 0;
    std::vector<uint32_t> px;   /* R | G<<8 | B<<16 | A<<24 */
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

/* statistics */
int debug_env = 0, debug_pixels = 0;   /* TUROK_SOFT_DEBUGPIX=n: the first n shaded pixels of every triangle logged */
unsigned stat_tris = 0, stat_pixels = 0, stat_uploads = 0;
unsigned last_tris = 0, last_pixels = 0, last_uploads = 0;

float byte_to_float[256];

inline uint32_t pack_rgba(int r, int g, int b, int a) {
    return (uint32_t)r | ((uint32_t)g << 8) | ((uint32_t)b << 16) | ((uint32_t)a << 24);
}

inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

/* GLSL mod(): a - b * floor(a / b) */
inline float wrapf(float x, float lo, float hi) {
    const float range = hi - lo;
    const float a = x - lo;
    return a - range * std::floor(a / range) + lo;
}

/* ------------------------------------------------------------------ textures */

inline int wrap_index(int i, int n, uint32_t cm) {
    switch (cm) {
        case G_TX_NOMIRROR | G_TX_WRAP: {           /* GL_REPEAT */
            int m = i % n; if (m < 0) m += n; return m;
        }
        case G_TX_MIRROR | G_TX_WRAP: {             /* GL_MIRRORED_REPEAT */
            const int period = 2 * n;
            int m = i % period; if (m < 0) m += period;
            return m >= n ? period - 1 - m : m;
        }
        case G_TX_MIRROR | G_TX_CLAMP: {            /* mirror once, then clamp */
            if (i < 0) i = -i - 1;
            return i >= n ? n - 1 : i;
        }
        default:                                    /* GL_CLAMP_TO_EDGE */
            return i < 0 ? 0 : (i >= n ? n - 1 : i);
    }
}

inline uint32_t fetch(const Texture &t, int ix, int iy) {
    ix = wrap_index(ix, t.w, t.cms);
    iy = wrap_index(iy, t.h, t.cmt);
    return t.px[(size_t)iy * t.w + ix];
}

inline void unpack(uint32_t p, float out[4]) {
    out[0] = byte_to_float[p & 255];
    out[1] = byte_to_float[(p >> 8) & 255];
    out[2] = byte_to_float[(p >> 16) & 255];
    out[3] = byte_to_float[p >> 24];
}

/* nearest */
inline void sample_nearest(const Texture &t, float u, float v, float out[4]) {
    const int ix = (int)std::floor(u * t.w);
    const int iy = (int)std::floor(v * t.h);
    unpack(fetch(t, ix, iy), out);
}

/* bilinear, texel centres at (i + 0.5) */
inline void sample_bilinear(const Texture &t, float u, float v, float out[4]) {
    const float fx = u * t.w - 0.5f, fy = v * t.h - 0.5f;
    const float flx = std::floor(fx), fly = std::floor(fy);
    const int ix = (int)flx, iy = (int)fly;
    const float ax = fx - flx, ay = fy - fly;
    float c00[4], c10[4], c01[4], c11[4];
    unpack(fetch(t, ix, iy), c00);
    unpack(fetch(t, ix + 1, iy), c10);
    unpack(fetch(t, ix, iy + 1), c01);
    unpack(fetch(t, ix + 1, iy + 1), c11);
    for (int k = 0; k < 4; k++) {
        const float top = c00[k] + (c10[k] - c00[k]) * ax;
        const float bot = c01[k] + (c11[k] - c01[k]) * ax;
        out[k] = top + (bot - top) * ay;
    }
}

/* the N64's three-point filter, as the GL shader's filter3point() with nearest samples */
inline void sample_threepoint(const Texture &t, float u, float v, float out[4]) {
    const float sx = u * t.w - 0.5f, sy = v * t.h - 0.5f;
    float ox = sx - std::floor(sx), oy = sy - std::floor(sy);
    if (ox + oy >= 1.f) { ox -= 1.f; oy -= 1.f; }
    const float inv_w = 1.f / t.w, inv_h = 1.f / t.h;
    const float sgnx = ox > 0 ? 1.f : (ox < 0 ? -1.f : 0.f);
    const float sgny = oy > 0 ? 1.f : (oy < 0 ? -1.f : 0.f);
    float c0[4], c1[4], c2[4];
    sample_nearest(t, u - ox * inv_w, v - oy * inv_h, c0);
    sample_nearest(t, u - (ox - sgnx) * inv_w, v - oy * inv_h, c1);
    sample_nearest(t, u - ox * inv_w, v - (oy - sgny) * inv_h, c2);
    const float ax = std::fabs(ox), ay = std::fabs(oy);
    for (int k = 0; k < 4; k++) out[k] = c0[k] + ax * (c1[k] - c0[k]) + ay * (c2[k] - c0[k]);
}

inline void sample(const Texture &t, float u, float v, float out[4]) {
    if (!t.linear) { sample_nearest(t, u, v, out); return; }
    switch (filter_mode) {
        case FILTER_LINEAR:      sample_bilinear(t, u, v, out); break;
        case FILTER_THREE_POINT: sample_threepoint(t, u, v, out); break;
        default:                 sample_nearest(t, u, v, out); break;
    }
}

/* the menu-background blur of the GL shader: 16 taps around the coordinate */
inline void sample_blur(const Texture &t, float u, float v, float out[4]) {
    float acc[3] = { 0, 0, 0 }, wsum = 0.f;
    for (int i = 0; i < 16; i++) {
        const float xo = (float)(i & 3), yo = (float)(i >> 2);
        const float w = 0.009947f - std::sqrt(xo * xo + yo * yo) * 0.001f;
        float c[4];
        sample(t, u + (-1.5f + xo) / t.w, v + (-1.5f + yo) / t.h, c);
        acc[0] += c[0] * w; acc[1] += c[1] * w; acc[2] += c[2] * w; wsum += w;
    }
    out[0] = acc[0] / wsum; out[1] = acc[1] / wsum; out[2] = acc[2] / wsum; out[3] = 1.f;
}

/* ------------------------------------------------------------------ the combiner */

struct Frag {
    float tex[2][4];
    float in[4][4];
    float fog[4];
    float gray[4];
    float noise;
};

inline float noise_rand(int x, int y, int frame) {
    uint32_t h = (uint32_t)x * 73856093u ^ (uint32_t)y * 19349663u ^ (uint32_t)frame * 83492791u;
    h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
    return (float)(h & 0xFFFFFFu) * (1.f / 16777216.f);
}

/* an item as the GL shader's vec4 (its own alpha in [3]); TEXELnA replicate the alpha */
inline void item4(int item, const Frag &f, const float texel[4], float out[4]) {
    switch (item) {
        case SHADER_0:       out[0] = out[1] = out[2] = out[3] = 0.f; break;
        case SHADER_1:       out[0] = out[1] = out[2] = out[3] = 1.f; break;
        case SHADER_INPUT_1: memcpy(out, f.in[0], sizeof(float) * 4); break;
        case SHADER_INPUT_2: memcpy(out, f.in[1], sizeof(float) * 4); break;
        case SHADER_INPUT_3: memcpy(out, f.in[2], sizeof(float) * 4); break;
        case SHADER_INPUT_4: memcpy(out, f.in[3], sizeof(float) * 4); break;
        case SHADER_TEXEL0:  memcpy(out, f.tex[0], sizeof(float) * 4); break;
        case SHADER_TEXEL1:  memcpy(out, f.tex[1], sizeof(float) * 4); break;
        case SHADER_TEXEL0A: out[0] = out[1] = out[2] = out[3] = f.tex[0][3]; break;
        case SHADER_TEXEL1A: out[0] = out[1] = out[2] = out[3] = f.tex[1][3]; break;
        case SHADER_COMBINED: memcpy(out, texel, sizeof(float) * 4); break;
        case SHADER_NOISE:   out[0] = out[1] = out[2] = out[3] = f.noise; break;
        default:             out[0] = out[1] = out[2] = out[3] = 0.f; break;
    }
}

/* an item's alpha, as the GL shader's only_alpha strings */
inline float itemA(int item, const Frag &f, const float texel[4]) {
    switch (item) {
        case SHADER_0:       return 0.f;
        case SHADER_1:       return 1.f;
        case SHADER_INPUT_1: return f.in[0][3];
        case SHADER_INPUT_2: return f.in[1][3];
        case SHADER_INPUT_3: return f.in[2][3];
        case SHADER_INPUT_4: return f.in[3][3];
        case SHADER_TEXEL0: case SHADER_TEXEL0A: return f.tex[0][3];
        case SHADER_TEXEL1: case SHADER_TEXEL1A: return f.tex[1][3];
        case SHADER_COMBINED: return texel[3];
        case SHADER_NOISE:   return f.noise;
        default:             return 0.f;
    }
}

inline void formula4(const uint8_t c[4], bool single, bool multiply, bool mix, const Frag &f, const float texel[4], float out[4]) {
    float a[4], b[4], cc[4], d[4];
    if (single) { item4(c[3], f, texel, out); return; }
    if (multiply) {
        item4(c[0], f, texel, a); item4(c[2], f, texel, cc);
        for (int k = 0; k < 4; k++) out[k] = a[k] * cc[k];
        return;
    }
    if (mix) {   /* mix(c1, c0, c2) */
        item4(c[1], f, texel, b); item4(c[0], f, texel, a); item4(c[2], f, texel, cc);
        for (int k = 0; k < 4; k++) out[k] = b[k] + (a[k] - b[k]) * cc[k];
        return;
    }
    item4(c[0], f, texel, a); item4(c[1], f, texel, b); item4(c[2], f, texel, cc); item4(c[3], f, texel, d);
    for (int k = 0; k < 4; k++) out[k] = (a[k] - b[k]) * cc[k] + d[k];
}

inline float formulaA(const uint8_t c[4], bool single, bool multiply, bool mix, const Frag &f, const float texel[4]) {
    if (single) return itemA(c[3], f, texel);
    if (multiply) return itemA(c[0], f, texel) * itemA(c[2], f, texel);
    if (mix) { const float b = itemA(c[1], f, texel); return b + (itemA(c[0], f, texel) - b) * itemA(c[2], f, texel); }
    return (itemA(c[0], f, texel) - itemA(c[1], f, texel)) * itemA(c[2], f, texel) + itemA(c[3], f, texel);
}

/* the fragment shader; false = discarded */
inline bool shade(const ShaderProgram &p, Frag &f, float out[4]) {
    const struct CCFeatures &cc = p.cc;
    float texel[4] = { 0.f, 0.f, 0.f, 1.f };
    const int cycles = cc.opt_2cyc ? 2 : 1;
    for (int c = 0; c < cycles; c++) {
        float res[4];
        if (!cc.color_alpha_same[c] && cc.opt_alpha) {
            formula4(cc.c[c][0], cc.do_single[c][0], cc.do_multiply[c][0], cc.do_mix[c][0], f, texel, res);
            res[3] = formulaA(cc.c[c][1], cc.do_single[c][1], cc.do_multiply[c][1], cc.do_mix[c][1], f, texel);
        } else {
            formula4(cc.c[c][0], cc.do_single[c][0], cc.do_multiply[c][0], cc.do_mix[c][0], f, texel, res);
        }
        memcpy(texel, res, sizeof(res));
        if (c == 0) for (int k = 0; k < 4; k++) texel[k] = wrapf(texel[k], -1.01f, 1.01f);
    }
    for (int k = 0; k < 4; k++) texel[k] = clampf(wrapf(texel[k], -0.51f, 1.51f), 0.f, 1.f);
    if (!cc.opt_alpha) texel[3] = 1.f;

    if (cc.opt_fog) {
        const float t = f.fog[3];
        for (int k = 0; k < 3; k++) texel[k] += (f.fog[k] - texel[k]) * t;
    }
    if (cc.opt_texture_edge && cc.opt_alpha) {
        if (texel[3] > 0.19f) texel[3] = 1.f; else return false;
    }
    if (cc.opt_alpha && cc.opt_noise) {
        texel[3] *= std::floor(clampf(f.noise + texel[3], 0.f, 1.f));
    }
    if (cc.opt_grayscale) {
        const float intensity = (texel[0] + texel[1] + texel[2]) * (1.f / 3.f);
        const float t = f.gray[3];
        for (int k = 0; k < 3; k++) texel[k] += (f.gray[k] * intensity - texel[k]) * t;
    }
    if (cc.opt_alpha) {
        if (cc.opt_alpha_threshold && texel[3] < 8.f / 256.f) return false;
        if (cc.opt_invisible) texel[3] = 0.f;
    }
    memcpy(out, texel, sizeof(float) * 4);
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

void raster_triangle(const ShaderProgram &p, const ScreenVtx &v0, const ScreenVtx &v1, const ScreenVtx &v2) {
    const int nattr = p.num_floats - 4;
    float area = (v1.sx - v0.sx) * (v2.sy - v0.sy) - (v2.sx - v0.sx) * (v1.sy - v0.sy);
    if (std::fabs(area) < 1e-6f) return;
    const float inv_area = 1.f / area;

    /* the bounding box within the viewport, the scissor and the frame (GL rectangles are y-up) */
    int minx = (int)std::floor(std::min(v0.sx, std::min(v1.sx, v2.sx)));
    int maxx = (int)std::ceil(std::max(v0.sx, std::max(v1.sx, v2.sx)));
    int miny = (int)std::floor(std::min(v0.sy, std::min(v1.sy, v2.sy)));
    int maxy = (int)std::ceil(std::max(v0.sy, std::max(v1.sy, v2.sy)));
    const int vp_top = fb_h - (vp_y + vp_h), vp_bot = fb_h - vp_y;       /* rows [vp_top, vp_bot) */
    const int sc_top = fb_h - (sc_y + sc_h), sc_bot = fb_h - sc_y;
    minx = std::max(minx, std::max(0, std::max(vp_x, sc_x)));
    maxx = std::min(maxx, std::min(fb_w, std::min(vp_x + vp_w, sc_x + sc_w)));
    miny = std::max(miny, std::max(0, std::max(vp_top, sc_top)));
    maxy = std::min(maxy, std::min(fb_h, std::min(vp_bot, sc_bot)));
    if (minx >= maxx || miny >= maxy) return;

    /* edge functions e_i(x, y) = A_i x + B_i y + C_i, normalised so that they sum to 1 inside */
    const float A0 = (v1.sy - v2.sy) * inv_area, B0 = (v2.sx - v1.sx) * inv_area;
    const float C0 = (v1.sx * v2.sy - v2.sx * v1.sy) * inv_area;
    const float A1 = (v2.sy - v0.sy) * inv_area, B1 = (v0.sx - v2.sx) * inv_area;
    const float C1 = (v2.sx * v0.sy - v0.sx * v2.sy) * inv_area;
    const float A2 = (v0.sy - v1.sy) * inv_area, B2 = (v1.sx - v0.sx) * inv_area;
    const float C2 = (v0.sx * v1.sy - v1.sx * v0.sy) * inv_area;

    /* polygon offset for decals: GL glPolygonOffset(-2, -2) */
    float zoff = 0.f;
    if (st_depth_decal) {
        const float dzdx = std::fabs(v0.d * A0 + v1.d * A1 + v2.d * A2);
        const float dzdy = std::fabs(v0.d * B0 + v1.d * B1 + v2.d * B2);
        zoff = -(2.f * std::max(dzdx, dzdy) + 2.f * (1.f / 16777216.f));
    }

    const bool use_tex[2] = { p.used_textures[0], p.used_textures[1] };
    const Texture *tex[2] = { nullptr, nullptr };
    for (int t = 0; t < 2; t++) {
        if (!use_tex[t]) continue;
        auto it = textures.find(cur_tex[t]);
        if (it != textures.end() && it->second.w > 0 && it->second.h > 0) tex[t] = &it->second;
    }

    Frag f;
    memset(&f, 0, sizeof(f));
    const bool blend = st_blend;
    stat_tris++;
    debug_pixels = debug_env;

    for (int py = miny; py < maxy; py++) {
        const float yc = (float)py + 0.5f;
        float e0 = A0 * ((float)minx + 0.5f) + B0 * yc + C0;
        float e1 = A1 * ((float)minx + 0.5f) + B1 * yc + C1;
        float e2 = A2 * ((float)minx + 0.5f) + B2 * yc + C2;
        uint32_t *crow = &color_buf[(size_t)py * fb_w];
        float *zrow = &depth_buf[(size_t)py * fb_w];
        for (int px = minx; px < maxx; px++, e0 += A0, e1 += A1, e2 += A2) {
            if (e0 < 0.f || e1 < 0.f || e2 < 0.f) continue;

            float d = e0 * v0.d + e1 * v1.d + e2 * v2.d + zoff;
            if (st_depth_test && !depth_pass(d, zrow[px])) continue;

            const float iw = e0 * v0.iw + e1 * v1.iw + e2 * v2.iw;
            const float w = 1.f / iw;
            #define ATTR(i) ((e0 * v0.a[i] + e1 * v1.a[i] + e2 * v2.a[i]) * w)

            for (int t = 0; t < 2; t++) {
                if (!use_tex[t]) continue;
                if (!tex[t]) { f.tex[t][0] = f.tex[t][1] = f.tex[t][2] = 0.f; f.tex[t][3] = 1.f; continue; }
                float u = ATTR(p.off_tc[t]), v = ATTR(p.off_tc[t] + 1);
                if (p.off_clamp[t][0] >= 0) u = clampf(u, 0.5f / tex[t]->w, ATTR(p.off_clamp[t][0]));
                if (p.off_clamp[t][1] >= 0) v = clampf(v, 0.5f / tex[t]->h, ATTR(p.off_clamp[t][1]));
                if (p.cc.opt_blur) sample_blur(*tex[t], u, v, f.tex[t]);
                else sample(*tex[t], u, v, f.tex[t]);
            }
            for (int i = 0; i < p.num_inputs; i++) {
                const int o = p.off_in[i];
                f.in[i][0] = ATTR(o); f.in[i][1] = ATTR(o + 1); f.in[i][2] = ATTR(o + 2);
                f.in[i][3] = p.in_size == 4 ? ATTR(o + 3) : 1.f;
            }
            if (p.off_fog >= 0) {
                f.fog[0] = ATTR(p.off_fog); f.fog[1] = ATTR(p.off_fog + 1);
                f.fog[2] = ATTR(p.off_fog + 2); f.fog[3] = ATTR(p.off_fog + 3);
            }
            if (p.off_gray >= 0) {
                f.gray[0] = ATTR(p.off_gray); f.gray[1] = ATTR(p.off_gray + 1);
                f.gray[2] = ATTR(p.off_gray + 2); f.gray[3] = ATTR(p.off_gray + 3);
            }
            if (p.cc.opt_noise || p.cc.opt_alpha) {
                f.noise = noise_rand((int)std::floor(px * noise_scale), (int)std::floor(py * noise_scale), frame_count);
            }
            #undef ATTR

            float out[4];
            if (!shade(p, f, out)) continue;
            if (debug_pixels > 0) {
                debug_pixels--;
                fprintf(stderr, "[soft] px %d,%d e=%.3f,%.3f,%.3f iw=%.3f in0=%.2f,%.2f,%.2f,%.2f tex0=%.2f,%.2f,%.2f,%.2f out=%.2f,%.2f,%.2f,%.2f\n",
                        px, py, e0, e1, e2, iw, f.in[0][0], f.in[0][1], f.in[0][2], f.in[0][3],
                        f.tex[0][0], f.tex[0][1], f.tex[0][2], f.tex[0][3], out[0], out[1], out[2], out[3]);
            }

            int r = (int)(out[0] * 255.f + 0.5f), g = (int)(out[1] * 255.f + 0.5f);
            int b = (int)(out[2] * 255.f + 0.5f), a = (int)(out[3] * 255.f + 0.5f);
            if (blend) {
                const uint32_t dst = crow[px];
                const int dr = dst & 255, dg = (dst >> 8) & 255, db = (dst >> 16) & 255;
                if (st_modulate) {
                    r = (r * dr + 127) / 255; g = (g * dg + 127) / 255; b = (b * db + 127) / 255;
                } else {
                    const int ia = 255 - a;
                    r = (r * a + dr * ia + 127) / 255;
                    g = (g * a + dg * ia + 127) / 255;
                    b = (b * a + db * ia + 127) / 255;
                }
            }
            crow[px] = pack_rgba(r, g, b, 255);
            if (st_depth_test && st_depth_update) zrow[px] = d;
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

void soft_upload_texture(const uint8_t *rgba32_buf, uint32_t width, uint32_t height, bool gen_mipmaps) {
    (void)gen_mipmaps;
    if (width == 0 || height == 0 || width > 1024 || height > 1024) {
        static int warned = 0;
        if (warned++ < 20) fprintf(stderr, "[soft] SKIP texture upload %ux%u\n", width, height);
        return;
    }
    Texture &t = textures[cur_tex[active_tile]];
    t.w = (int)width; t.h = (int)height;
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
    for (int i = 0; i < 256; i++) byte_to_float[i] = (float)i / 255.f;
    { const char *e = getenv("TUROK_SOFT_DEBUGPIX"); debug_env = e ? atoi(e) : 0; }
    resize_frame(fb_w, fb_h);
    fprintf(stderr, "[soft] software rasterizer %dx%d\n", fb_w, fb_h);
}

void soft_on_resize(void) {}

void soft_start_frame(void) {
    frame_count++;
    last_tris = stat_tris; last_pixels = stat_pixels; last_uploads = stat_uploads;
    stat_tris = stat_pixels = stat_uploads = 0;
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

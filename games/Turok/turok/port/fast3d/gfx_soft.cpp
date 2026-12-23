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
 * How it runs (2026-11-30): the draw calls of a frame are recorded with a snapshot of the state they
 * were made in (textures included: an upload makes a new texture, so a recorded call keeps its own),
 * and at the end of the frame two threads rasterize them, each the rows of its own stripes (8 rows
 * each, alternating), so no pixel is shared. The pixel work is integer: colours 0..255 per channel,
 * texture coordinates 16.16 in texels, no division (the Cortex-A9 has none in hardware) and no libm
 * call per pixel. The fast path (nearly every triangle) does the perspective divide every 8 pixels
 * and steps the coordinates, the inputs and the fog linearly in between, filters texels on packed
 * RGBA, and codes the game's few combiner shapes directly; the generic path replicates the shader
 * formula for formula and handles the rest (texture 1, noise, grayscale, blur).
 *
 * The second thread starts early (2026-12-22): in a level the main thread spent 18 ms of a frame's 84 handing
 * the game's draw calls in, with the other processor idle, and only then did both draw (62 ms; perf on the
 * MiSTer). Now the second thread draws its rows of each call as soon as the call is recorded, and has a larger
 * part of the stripes than the main thread, which draws its own rows at the frame's end as before; the part is
 * adjusted frame by frame until both finish together. The picture is the same whoever draws a row.
 * TUROK_SOFT_STREAM=0: the second thread starts at the frame's end, with half the stripes, as before.
 *
 * MiSTer port, 2026-11-29 (WindyCityJess, written with AI assistance). GPL-2.0-or-later like the rest of port/fast3d. */
#include <cstdint>
#include <climits>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <map>
#include <vector>
#include <memory>
#include <utility>
#include <algorithm>
#include <atomic>
#include <pthread.h>
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
#include <arm_neon.h>
#define SOFT_NEON 1
#endif
#include <sched.h>
#include <time.h>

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

/* a texture: the pixels are shared and never changed after the upload (an upload makes a new vector),
 * so a recorded draw call can keep its copy of this struct while later uploads go on */
struct Texture {
    int w = 0, h = 0;
    int wmask = -1, hmask = -1;   /* w - 1 / h - 1 when a power of two, else -1 */
    float inv_pw = 0.f, inv_ph = 0.f;   /* 1 / the wrap period (w or 2w) for the others */
    std::shared_ptr<const std::vector<uint32_t>> px;   /* R | G<<8 | B<<16 | A<<24 */
    const uint32_t *pix = nullptr;      /* px->data() */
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
std::vector<int32_t> depth_buf;   /* 2.30 fixed point: 1.0 = DEPTH_ONE (the depths are 0..1) */
/* the coarse depth (2026-12-05): per row and per aligned block of 16 pixels, a value no pixel of the block is
 * behind: a block of a triangle whose nearest depth is behind it is skipped without a read of its 16 depths;
 * exact again after a block written whole (span 2's plain loop), kept as it was after a partial write */
std::vector<int32_t> zmax_buf;
int zmax_w = 20;
enum { DEPTH_ONE = 1 << 30 };
inline int32_t depth_fixed(float d) { return (int32_t)(d * 1073741824.f); }

/* the drawing state. The API sets the main thread's copy; a recorded draw call carries a snapshot,
 * and the thread that rasterizes it loads the snapshot into its own copy first. */
thread_local bool st_depth_test = false, st_depth_update = false;
thread_local int st_depth_func = 0;              /* 0 LESS, 1 LEQUAL, 2 ALWAYS */
thread_local bool st_depth_decal = false;        /* ZMODE_DEC: polygon offset */
thread_local float st_znear = 0.f, st_zfar = 1.f;
thread_local int vp_x = 0, vp_y = 0, vp_w = 320, vp_h = 240;       /* GL window coordinates */
thread_local int sc_x = 0, sc_y = 0, sc_w = 320, sc_h = 240;
thread_local bool st_blend = false, st_modulate = false;
thread_local enum FilteringMode filter_mode = FILTER_LINEAR;
thread_local float noise_scale = 1.f;
thread_local int frame_count = 0;
thread_local const Texture *tex_cur[2] = { nullptr, nullptr };   /* the textures of the call being rasterized */
thread_local int tl_band = 0, tl_bands = 1;   /* the rows this thread owns: stripes of 8, alternating */
enum MipmapFilteringMode mipmap_mode = MIPMAP_DISABLED;
int num_framebuffers = 0;
int threads_wanted = 2;   /* TUROK_SOFT_THREADS: 1 = everything on the main thread */

/* statistics: the last frame's (per thread while counting, summed at the end of the frame) */
int debug_env = 0;
thread_local int debug_pixels = 0;   /* TUROK_SOFT_DEBUGPIX=n: the first n shaded pixels of every triangle logged */
/* the PC port's blurred menu background (SHADER_OPT_BLUR) is 16 bilinear samples a pixel: at 320x240 it
 * is invisible and it cost the title screen 4 frames a second. Off unless TUROK_SOFT_BLUR=1. */
bool blur_enabled = false;
bool fast_disabled = false;   /* TUROK_SOFT_FAST=0: the generic path for every triangle (to compare) */
bool neon_enabled = true;     /* TUROK_SOFT_NEON=0: the scalar fast path on ARM too (to compare) */
int span_version = 2;         /* TUROK_SOFT_SPAN=1: the first NEON span (patch_span2.py, 2026-12-04) */
int occlude = 1;               /* TUROK_SOFT_OCCLUDE: a triangle hidden behind the coarse depth skipped whole (2026-12-05) */
int small_max = 32;           /* TUROK_SOFT_SMALL: the largest bounding box (pixels) taking the small-triangle path, 0 = never */
int span_skip = 0;            /* TUROK_SOFT_SKIP, the benchmark's bisection of the plain pair loop: 1 no texel, 2 no fog, 3 no shade, 4 no store, 5 the walk alone */
thread_local unsigned stat_tris = 0, stat_pixels = 0, stat_span = 0, stat_fast_tris = 0;
/* per path (0 direct/NEON, 1 fast with shade(), 2 generic): pixels shaded and microseconds, this thread, this frame */
thread_local unsigned stat_px[3] = { 0, 0, 0 }, stat_us[3] = { 0, 0, 0 };
unsigned last_px[3] = { 0, 0, 0 }, last_us[3] = { 0, 0, 0 };
inline uint64_t now_us(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return (uint64_t)ts.tv_sec * 1000000u + (uint64_t)ts.tv_nsec / 1000u; }
/* the microseconds per path cost two clock_gettime calls per triangle and thread (24,000 a frame of 6,000
 * triangles): only with TUROK_SOFT_PATHS=1 (2026-12-04); the pixels per path are always counted */
bool path_timing = false;
struct PathTimer {
    int path; unsigned px0; uint64_t t0;
    PathTimer(int p) : path(p), px0(stat_pixels), t0(path_timing ? now_us() : 0) {}
    ~PathTimer() { stat_px[path] += stat_pixels - px0; if (path_timing) stat_us[path] += (unsigned)(now_us() - t0); }
};
unsigned stat_uploads = 0;
unsigned last_tris = 0, last_pixels = 0, last_uploads = 0, last_span = 0, last_fast_tris = 0;

/* the two threads' rows: stripes of 1 << stripe_shift rows, alternating. 3 (8 rows) was the first choice; a wider
 * stripe lets a small triangle be set up by one thread only (TUROK_SOFT_STRIPE, 2026-12-05) */
int stripe_shift = 3;
/* which thread a row is (2026-12-22): row_owner[py], 0 the main thread, 1 the second. The second thread has
 * band_share of 256 of the stripes, spread evenly (128: every other stripe, the odd ones, as it always was). The
 * table is written by the main thread only while the second is idle (start_session), so both read it freely. */
enum { MAX_ROWS = 1024 };
uint8_t row_owner[MAX_ROWS];
int band_share = 128;
inline bool row_mine(int py) { return tl_bands <= 1 || row_owner[py] == tl_band; }
static void make_row_owner(int rows) {
    for (int py = 0; py < MAX_ROWS; py++) {
        const int s = py >> stripe_shift;
        row_owner[py] = (py < rows && (((s + 1) * band_share) >> 8) != ((s * band_share) >> 8)) ? 1 : 0;
    }
}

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

/* floor / ceil to int for |x| < 2^22 or so: no libm call */
inline int ifloor(float x) {
    const int i = (int)x;
    return (float)i > x ? i - 1 : i;
}
inline int iceil(float x) {
    const int i = (int)x;
    return (float)i < x ? i + 1 : i;
}

/* i modulo period (period >= 1) without an integer division: a float reciprocal and a correction */
inline __attribute__((always_inline)) int fmod_period(int i, int period, float inv_period) {
    int m = i - (int)((float)i * inv_period) * period;
    if (m < 0) m += period; else if (m >= period) m -= period;
    return m;
}

/* ------------------------------------------------------------------ textures */

/* the texel index of coordinate i and of its neighbour i + 1 along one axis, in the wrap mode */
inline __attribute__((always_inline)) void axis_indices(int i, int n, int mask, uint32_t cm, float inv_period, int &i0, int &i1) {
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
    unpack(t.pix[(size_t)y0 * t.w + x0], out);
}

/* bilinear, texel centres at (i + 0.5): weights with 8 bits */
inline void sample_bilinear(const Texture &t, int fu, int fv, int out[4]) {
    fu -= 32768; fv -= 32768;
    int x0, x1, y0, y1;
    axis_indices(fu >> 16, t.w, t.wmask, t.cms, t.inv_pw, x0, x1);
    axis_indices(fv >> 16, t.h, t.hmask, t.cmt, t.inv_ph, y0, y1);
    const int ax = (fu >> 8) & 255, ay = (fv >> 8) & 255;
    const uint32_t *r0 = &t.pix[(size_t)y0 * t.w], *r1 = &t.pix[(size_t)y1 * t.w];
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
    const uint32_t *r0 = &t.pix[(size_t)y0 * t.w], *r1 = &t.pix[(size_t)y1 * t.w];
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

/* the shapes the fast path codes directly (cycle 0, with cycle 1 absent or the identity "COMBINED") */
enum ColourKind { CK_GENERIC = 0, CK_TEX, CK_SHADE, CK_TEX_SHADE, CK_MIX_TEX, CK_SHADE_IN2,
                  CK_MIX_IN_TEX1, CK_TEX_LERP_TEX1_X_IN2 };   /* the two-texture shapes: span 2 only (2026-12-04) */
enum AlphaKind { AK_GENERIC = 0, AK_ONE, AK_TEX, AK_SHADE, AK_TEX_SHADE, AK_TEX1_SHADE };

/* the combiner resolved for one triangle: the items as pointers into the Frag */
struct CombPlan {
    int cycles;
    const int *it[2][2][4];   /* [cycle][colour 0 / alpha 1][a b c d] */
    int mode[2][2];           /* 0 (a-b)*c+d, 1 single (d), 2 multiply (a*c), 3 mix (b + (a-b)*c) */
    bool alpha_sep[2];
    int ck, ak;               /* ColourKind, AlphaKind: CK_GENERIC / AK_GENERIC = shade() does it */
};

/* cycle 1 as "(0 - 0) * 0 + COMBINED": the cycle does nothing */
inline bool cycle1_identity(const struct CCFeatures &cc, int j) {
    return cc.c[1][j][0] == SHADER_0 && cc.c[1][j][1] == SHADER_0 && cc.c[1][j][2] == SHADER_0 && cc.c[1][j][3] == SHADER_COMBINED;
}

/* the colour formula of cycle 0 as a ColourKind */
inline int colour_kind(const struct CCFeatures &cc) {
    const uint8_t *c = cc.c[0][0];
    if (cc.do_single[0][0]) {
        if (c[3] == SHADER_TEXEL0) return CK_TEX;
        if (c[3] == SHADER_INPUT_1) return CK_SHADE;
        return CK_GENERIC;
    }
    if (cc.do_multiply[0][0]) {
        const int a = c[0], b = c[2];
        if ((a == SHADER_TEXEL0 && b == SHADER_INPUT_1) || (a == SHADER_INPUT_1 && b == SHADER_TEXEL0)) return CK_TEX_SHADE;
        if ((a == SHADER_INPUT_1 && b == SHADER_INPUT_2) || (a == SHADER_INPUT_2 && b == SHADER_INPUT_1)) return CK_SHADE_IN2;
        if ((a == SHADER_TEXEL0 && b == SHADER_1) || (a == SHADER_1 && b == SHADER_TEXEL0)) return CK_TEX;
        if ((a == SHADER_INPUT_1 && b == SHADER_1) || (a == SHADER_1 && b == SHADER_INPUT_1)) return CK_SHADE;
        return CK_GENERIC;
    }
    if (cc.do_mix[0][0]) {   /* b + (a - b) * c */
        if (c[0] == SHADER_INPUT_1 && c[1] == SHADER_INPUT_2 && c[2] == SHADER_TEXEL0) return CK_MIX_TEX;
        return CK_GENERIC;
    }
    return CK_GENERIC;
}

/* the alpha formula (j = 1, or the colour one's alpha channel when they are the same) as an AlphaKind */
inline int alpha_kind(const struct CCFeatures &cc) {
    if (!cc.opt_alpha) return AK_ONE;
    const int j = cc.color_alpha_same[0] ? 0 : 1;
    const uint8_t *c = cc.c[0][j];
    const bool single = cc.do_single[0][j], mul = cc.do_multiply[0][j];
    auto is_tex = [](int it) { return it == SHADER_TEXEL0 || it == SHADER_TEXEL0A; };
    if (single) {
        if (is_tex(c[3])) return AK_TEX;
        if (c[3] == SHADER_INPUT_1) return AK_SHADE;
        if (c[3] == SHADER_1) return AK_ONE;
        return AK_GENERIC;
    }
    if (mul) {
        const int a = c[0], b = c[2];
        if ((is_tex(a) && b == SHADER_INPUT_1) || (a == SHADER_INPUT_1 && is_tex(b))) return AK_TEX_SHADE;
        if ((is_tex(a) && b == SHADER_1) || (a == SHADER_1 && is_tex(b))) return AK_TEX;
        if ((a == SHADER_INPUT_1 && b == SHADER_1) || (a == SHADER_1 && b == SHADER_INPUT_1)) return AK_SHADE;
        if (a == SHADER_1 && b == SHADER_1) return AK_ONE;
        return AK_GENERIC;
    }
    return AK_GENERIC;
}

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
    /* a second cycle that only passes COMBINED through is no cycle (the wraps give the same result) */
    if (pl.cycles == 2 && cycle1_identity(cc, 0) && (cc.color_alpha_same[1] || !cc.opt_alpha || cycle1_identity(cc, 1)))
        pl.cycles = 1;
    pl.ck = CK_GENERIC; pl.ak = AK_GENERIC;
    if (pl.cycles == 1) {
        pl.ck = colour_kind(cc);
        pl.ak = alpha_kind(cc);
        if (pl.ck == CK_GENERIC || pl.ak == AK_GENERIC) { pl.ck = CK_GENERIC; pl.ak = AK_GENERIC; }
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

inline bool depth_pass(int32_t d, int32_t zb) {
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

/* ------------------------------------------------------------------ the fast path
 * Everything but the rare combiners (texture 1, noise, grayscale, blur, four inputs) goes through here:
 * along a row the perspective divide happens every 8 pixels and the texture coordinates, the inputs and
 * the fog step linearly in 16.16 between (the N64 did it per pixel; at 320x240 the difference is
 * invisible); the texels are filtered on packed RGBA, two channels per multiply; the combiner shapes
 * the game uses are coded directly, the others go through shade() with the items resolved to pointers. */

struct FastArgs {
    const float *A, *B, *C;       /* the edges */
    Plane pd, piw;                /* depth, 1/w */
    Plane pu, pv;                 /* u/w, v/w (texture 0) */
    Plane pin[3][4];              /* the inputs / w, r g b a */
    Plane pfog[4];                /* fog colour and factor / w */
    int ninputs;
    bool has_tex, has_fog, in_alpha, tex0a;
    const Texture *tex;
    float su, sv;                 /* u -> 16.16 texels */
    int umin, umax, vmin, vmax;   /* 16.16 clamp limits, umax < 0 = none */
    float zoff;
    bool depth_test, depth_update, blend, modulate;
    /* span 2 (2026-12-04): texture 1 and the per-triangle vectors */
    bool has_tex1;
    const Texture *tex1;
    Plane pu1, pv1;
    float su1, sv1;
    int u1min, u1max, v1min, v1max;
    const struct FastVec *fv;
};

inline bool classify_fast(const ShaderProgram &p) {
    const struct CCFeatures &cc = p.cc;
    if (cc.opt_grayscale || cc.opt_noise || cc.opt_blur || p.needs_noise) return false;
    if (cc.used_textures[1] || p.needs_tex1a) return false;
    if (p.num_inputs > 3) return false;
    return true;
}

/* packed RGBA lerp: a + (b - a) * t with t in 0..256, two channels per multiply, no borrow between lanes */
inline uint32_t lerp_packed(uint32_t a, uint32_t b, int t) {
    const int it = 256 - t;
    const uint32_t rb = (((a & 0x00FF00FFu) * it + (b & 0x00FF00FFu) * t) >> 8) & 0x00FF00FFu;
    const uint32_t ga = ((((a >> 8) & 0x00FF00FFu) * it + ((b >> 8) & 0x00FF00FFu) * t)) & 0xFF00FF00u;
    return rb | ga;
}

/* the texel at 16.16 texel coordinates, filtered as the sampler says, packed */
inline uint32_t sample_packed(const Texture &t, int fu, int fv) {
    if (!t.linear || filter_mode == FILTER_NONE) {
        int x0, x1, y0, y1;
        axis_indices(fu >> 16, t.w, t.wmask, t.cms, t.inv_pw, x0, x1);
        axis_indices(fv >> 16, t.h, t.hmask, t.cmt, t.inv_ph, y0, y1);
        return t.pix[(size_t)y0 * t.w + x0];
    }
    fu -= 32768; fv -= 32768;
    int x0, x1, y0, y1;
    axis_indices(fu >> 16, t.w, t.wmask, t.cms, t.inv_pw, x0, x1);
    axis_indices(fv >> 16, t.h, t.hmask, t.cmt, t.inv_ph, y0, y1);
    const uint32_t *r0 = &t.pix[(size_t)y0 * t.w], *r1 = &t.pix[(size_t)y1 * t.w];
    if (filter_mode == FILTER_THREE_POINT) {
        int ox = fu & 0xFFFF, oy = fv & 0xFFFF;
        uint32_t c0, c1, c2;
        if (ox + oy >= 65536) { ox = 65536 - ox; oy = 65536 - oy; c0 = r1[x1]; c1 = r1[x0]; c2 = r0[x1]; }
        else { c0 = r0[x0]; c1 = r0[x1]; c2 = r1[x0]; }
        /* (1 - ox - oy) c0 + ox c1 + oy c2 on packed lanes: the weights sum to 256, so no lane overflows */
        const int tx = ox >> 8, ty = oy >> 8, t0 = 256 - tx - ty;
        const uint32_t rb = (((c0 & 0x00FF00FFu) * t0 + (c1 & 0x00FF00FFu) * tx + (c2 & 0x00FF00FFu) * ty) >> 8) & 0x00FF00FFu;
        const uint32_t ga = ((((c0 >> 8) & 0x00FF00FFu) * t0 + ((c1 >> 8) & 0x00FF00FFu) * tx + ((c2 >> 8) & 0x00FF00FFu) * ty)) & 0xFF00FF00u;
        return rb | ga;
    }
    const int ax = (fu >> 8) & 255, ay = (fv >> 8) & 255;
    const uint32_t top = lerp_packed(r0[x0], r0[x1], ax);
    const uint32_t bot = lerp_packed(r1[x0], r1[x1], ax);
    return lerp_packed(top, bot, ay);
}

static const int RECIP8[9] = { 0, 65536, 32768, 21845, 16384, 13107, 10923, 9362, 8192 };   /* 65536 / n */

/* the interpolated quantities at one point of a row: everything in 16.16, the colours x255 */
struct FastPoint {
    int u, v;
    int in[3][4];
    int fog[4];
};

inline void fast_eval(const FastArgs &fa, float xe, float iw_y, float uw_y, float vw_y,
                      const float in_y[3][4], const float fog_y[4], FastPoint &q) {
    const float w = 1.f / (fa.piw.A * xe + iw_y);
    const float cw = w * (255.f * 65536.f);
    if (fa.has_tex) { q.u = ifloor((fa.pu.A * xe + uw_y) * w * fa.su); q.v = ifloor((fa.pv.A * xe + vw_y) * w * fa.sv); }
    const int nk = fa.in_alpha ? 4 : 3;
    for (int i = 0; i < fa.ninputs; i++)
        for (int k = 0; k < nk; k++) q.in[i][k] = (int)((fa.pin[i][k].A * xe + in_y[i][k]) * cw + 0.5f);
    if (fa.has_fog) for (int k = 0; k < 4; k++) q.fog[k] = (int)((fa.pfog[k].A * xe + fog_y[k]) * cw + 0.5f);
}

static void fast_span(const ShaderProgram &p, const CombPlan &pl, const FastArgs &fa, Frag &f,
                      int py, int x0, int x1, uint32_t *crow, int32_t *zrow) {
    const float yc = (float)py + 0.5f;
    const float A0 = fa.A[0], A1 = fa.A[1], A2 = fa.A[2];
    const float xc = (float)x0 + 0.5f;
    float e0 = A0 * xc + fa.B[0] * yc + fa.C[0];
    float e1 = A1 * xc + fa.B[1] * yc + fa.C[1];
    float e2 = A2 * xc + fa.B[2] * yc + fa.C[2];
    float d = fa.pd.A * xc + fa.pd.B * yc + fa.pd.C + fa.zoff;
    const float dd = fa.pd.A;
    /* the row's constant terms of the quantities / w */
    const float iw_y = fa.piw.B * yc + fa.piw.C, uw_y = fa.pu.B * yc + fa.pu.C, vw_y = fa.pv.B * yc + fa.pv.C;
    float in_y[3][4], fog_y[4];
    for (int i = 0; i < fa.ninputs; i++) for (int k = 0; k < 4; k++) in_y[i][k] = fa.pin[i][k].B * yc + fa.pin[i][k].C;
    if (fa.has_fog) for (int k = 0; k < 4; k++) fog_y[k] = fa.pfog[k].B * yc + fa.pfog[k].C;

    FastPoint q, qn, dq;
    memset(&q, 0, sizeof(q)); memset(&qn, 0, sizeof(qn)); memset(&dq, 0, sizeof(dq));
    float xe = xc;
    fast_eval(fa, xe, iw_y, uw_y, vw_y, in_y, fog_y, q);
    const int ninputs = fa.ninputs;
    const int nk = fa.in_alpha ? 4 : 3;
    const int func = st_depth_func;
    if (!fa.in_alpha) for (int m = 0; m < 3; m++) f.in[m][3] = 255;
    int px = x0;
    while (px < x1) {
        const int n = x1 - px < 8 ? x1 - px : 8;
        const float xn = xe + (float)n;
        fast_eval(fa, xn, iw_y, uw_y, vw_y, in_y, fog_y, qn);
        const int r8 = RECIP8[n];
        #define STEP(a, b) (int)(((int64_t)((b) - (a)) * r8) >> 16)
        if (fa.has_tex) { dq.u = STEP(q.u, qn.u); dq.v = STEP(q.v, qn.v); }
        for (int i = 0; i < ninputs; i++) for (int k = 0; k < nk; k++) dq.in[i][k] = STEP(q.in[i][k], qn.in[i][k]);
        if (fa.has_fog) for (int k = 0; k < 4; k++) dq.fog[k] = STEP(q.fog[k], qn.fog[k]);
        #undef STEP
        for (int i = 0; i < n; i++, px++, e0 += A0, e1 += A1, e2 += A2, d += dd) {
            /* step first so a skipped pixel steps too */
            if (i > 0) {
                q.u += dq.u; q.v += dq.v;
                for (int m = 0; m < ninputs; m++) for (int k = 0; k < nk; k++) q.in[m][k] += dq.in[m][k];
                if (fa.has_fog) { q.fog[0] += dq.fog[0]; q.fog[1] += dq.fog[1]; q.fog[2] += dq.fog[2]; q.fog[3] += dq.fog[3]; }
            }
            if (e0 < 0.f || e1 < 0.f || e2 < 0.f) continue;
            if (fa.depth_test) {
                const int32_t zb = zrow[px], di = depth_fixed(d);
                if (func == 0 ? !(di < zb) : (func == 1 ? !(di <= zb) : false)) continue;
            }
            if (fa.has_tex) {
                int fu = q.u, fv = q.v;
                if (fa.umax >= 0) { if (fu < fa.umin) fu = fa.umin; else if (fu > fa.umax) fu = fa.umax; }
                if (fa.vmax >= 0) { if (fv < fa.vmin) fv = fa.vmin; else if (fv > fa.vmax) fv = fa.vmax; }
                const uint32_t texel = sample_packed(*fa.tex, fu, fv);
                f.tex[0][0] = texel & 255; f.tex[0][1] = (texel >> 8) & 255; f.tex[0][2] = (texel >> 16) & 255; f.tex[0][3] = texel >> 24;
                if (fa.tex0a) f.tex0a[0] = f.tex0a[1] = f.tex0a[2] = f.tex0a[3] = f.tex[0][3];
            }
            for (int m = 0; m < ninputs; m++) for (int k = 0; k < nk; k++) f.in[m][k] = clampi(q.in[m][k] >> 16, 0, 255);
            if (fa.has_fog) for (int k = 0; k < 4; k++) f.fog[k] = clampi(q.fog[k] >> 16, 0, 255);
            int r, g, b, a;
            if (pl.ck == CK_GENERIC) {
                int out[4];
                if (!shade(p, pl, f, out)) continue;
                r = out[0]; g = out[1]; b = out[2]; a = out[3];
            } else {
                const int *t = f.tex[0], *s1 = f.in[0], *s2 = f.in[1];
                switch (pl.ck) {
                    case CK_TEX:       r = t[0]; g = t[1]; b = t[2]; break;
                    case CK_SHADE:     r = s1[0]; g = s1[1]; b = s1[2]; break;
                    case CK_TEX_SHADE: r = div255(t[0] * s1[0]); g = div255(t[1] * s1[1]); b = div255(t[2] * s1[2]); break;
                    case CK_SHADE_IN2: r = div255(s1[0] * s2[0]); g = div255(s1[1] * s2[1]); b = div255(s1[2] * s2[2]); break;
                    default:           /* CK_MIX_TEX: in2 + (in1 - in2) * tex */
                        r = s2[0] + div255((s1[0] - s2[0]) * t[0]); g = s2[1] + div255((s1[1] - s2[1]) * t[1]); b = s2[2] + div255((s1[2] - s2[2]) * t[2]); break;
                }
                switch (pl.ak) {
                    case AK_ONE:       a = 255; break;
                    case AK_TEX:       a = t[3]; break;
                    case AK_SHADE:     a = s1[3]; break;
                    default:           a = div255(t[3] * s1[3]); break;   /* AK_TEX_SHADE */
                }
                if (fa.has_fog) {
                    const int ft = f.fog[3];
                    r += div255((f.fog[0] - r) * ft); g += div255((f.fog[1] - g) * ft); b += div255((f.fog[2] - b) * ft);
                }
                if (p.cc.opt_alpha) {
                    if (p.cc.opt_texture_edge) { if (a > 48) a = 255; else continue; }
                    if (p.cc.opt_alpha_threshold && a < 8) continue;
                    if (p.cc.opt_invisible) a = 0;
                }
            }
            if (fa.blend) {
                const uint32_t dst = crow[px];
                const int dr = dst & 255, dg = (dst >> 8) & 255, db = (dst >> 16) & 255;
                if (fa.modulate) { r = div255(r * dr); g = div255(g * dg); b = div255(b * db); }
                else { const int ia = 255 - a; r = div255(r * a + dr * ia); g = div255(g * a + dg * ia); b = div255(b * a + db * ia); }
            }
            crow[px] = pack_rgba(r, g, b, 255);
            if (fa.depth_test && fa.depth_update) zrow[px] = depth_fixed(d);
            stat_pixels++;
        }
        xe = xn; q = qn;
    }
}

#ifdef SOFT_NEON
/* ---- the span with NEON: the direct combiner kinds, the colours as 8-bit lanes r g b a ----
 * Still one pixel at a time (the texture fetch is a gather, the tests are branches), but the colour
 * arithmetic is on vectors, the interpolants step as vectors, and in the common case nothing crosses from
 * a NEON register back to an ARM one: that crossing stalls a Cortex-A9 for some 20 cycles. */

inline __attribute__((always_inline)) uint8x8_t neon_div255(uint16x8_t x) {   /* round(x / 255) on 16-bit lanes, as div255() */
    x = vaddq_u16(x, vdupq_n_u16(128));
    x = vaddq_u16(x, vshrq_n_u16(x, 8));
    return vshrn_n_u16(x, 8);
}
inline __attribute__((always_inline)) uint8x8_t neon_mul255(uint8x8_t a, uint8x8_t b) { return neon_div255(vmull_u8(a, b)); }

/* a + (b - a) * t / 255 per lane (t per lane too, 0..255) */
inline __attribute__((always_inline)) uint8x8_t neon_lerp255(uint8x8_t a, uint8x8_t b, int16x4_t t) {
    const int16x4_t a16 = vreinterpret_s16_u16(vget_low_u16(vmovl_u8(a)));
    const int16x4_t b16 = vreinterpret_s16_u16(vget_low_u16(vmovl_u8(b)));
    int32x4_t p = vmull_s16(vsub_s16(b16, a16), t);
    p = vaddq_s32(p, vdupq_n_s32(128));
    p = vaddq_s32(p, vshrq_n_s32(p, 8));
    p = vshrq_n_s32(p, 8);
    const uint16x4_t r16 = vqmovun_s32(vaddw_s16(p, a16));
    return vqmovn_u16(vcombine_u16(r16, r16));
}

/* the low four lanes as 16-bit, for a lerp weight per lane */
inline __attribute__((always_inline)) int16x4_t neon_lanes16(uint8x8_t v) { return vreinterpret_s16_u16(vget_low_u16(vmovl_u8(v))); }

/* a 16.16 x255 interpolant vector to 8-bit lanes, clamped */
inline __attribute__((always_inline)) uint8x8_t neon_to_u8(int32x4_t v) {
    const uint16x4_t h = vqmovun_s32(vshrq_n_s32(v, 16));
    return vqmovn_u16(vcombine_u16(h, h));
}

/* the texel at 16.16 texel coordinates, filtered as the sampler says, in lanes 0..3 (sample_packed's twin:
 * the bilinear result is the same to the bit, the three-point one within 1) */
inline __attribute__((always_inline)) uint8x8_t neon_sample(const Texture &t, int fu, int fv, int filter) {
    if (!t.linear || filter == FILTER_NONE) {
        int x0, x1, y0, y1;
        axis_indices(fu >> 16, t.w, t.wmask, t.cms, t.inv_pw, x0, x1);
        axis_indices(fv >> 16, t.h, t.hmask, t.cmt, t.inv_ph, y0, y1);
        return vreinterpret_u8_u32(vld1_dup_u32(&t.pix[(size_t)y0 * t.w + x0]));
    }
    fu -= 32768; fv -= 32768;
    int x0, x1, y0, y1;
    axis_indices(fu >> 16, t.w, t.wmask, t.cms, t.inv_pw, x0, x1);
    axis_indices(fv >> 16, t.h, t.hmask, t.cmt, t.inv_ph, y0, y1);
    const uint32_t *r0 = &t.pix[(size_t)y0 * t.w], *r1 = &t.pix[(size_t)y1 * t.w];
    if (filter == FILTER_THREE_POINT) {
        int ox = fu & 0xFFFF, oy = fv & 0xFFFF;
        const uint32_t *c0, *c1, *c2;
        if (ox + oy >= 65536) { ox = 65536 - ox; oy = 65536 - oy; c0 = &r1[x1]; c1 = &r1[x0]; c2 = &r0[x1]; }
        else { c0 = &r0[x0]; c1 = &r0[x1]; c2 = &r1[x0]; }
        /* c0 + (c1 - c0) tx + (c2 - c0) ty, the weights with 8 bits: vqdmulh by w << 7 is (d * w) >> 8 */
        const uint32x2_t c12 = vld1_lane_u32(c2, vld1_dup_u32(c1), 1);
        const int16x8_t v12 = vreinterpretq_s16_u16(vmovl_u8(vreinterpret_u8_u32(c12)));
        const int16x8_t v0 = vreinterpretq_s16_u16(vmovl_u8(vreinterpret_u8_u32(vld1_dup_u32(c0))));
        const int16x8_t wt = vcombine_s16(vdup_n_s16((int16_t)((ox >> 8) << 7)), vdup_n_s16((int16_t)((oy >> 8) << 7)));
        const int16x8_t pr = vqdmulhq_s16(vsubq_s16(v12, v0), wt);
        const int16x4_t res = vadd_s16(vget_low_s16(v0), vadd_s16(vget_low_s16(pr), vget_high_s16(pr)));
        return vqmovun_s16(vcombine_s16(res, res));
    }
    /* bilinear: lanes 0..3 row y0, 4..7 row y1; across first, then down */
    const uint32x2_t a = vld1_lane_u32(&r1[x0], vld1_dup_u32(&r0[x0]), 1);
    const uint32x2_t b = vld1_lane_u32(&r1[x1], vld1_dup_u32(&r0[x1]), 1);
    const int16x8_t va = vreinterpretq_s16_u16(vmovl_u8(vreinterpret_u8_u32(a)));
    const int16x8_t vb = vreinterpretq_s16_u16(vmovl_u8(vreinterpret_u8_u32(b)));
    const int16x8_t h = vaddq_s16(va, vqdmulhq_s16(vsubq_s16(vb, va), vdupq_n_s16((int16_t)(((fu >> 8) & 255) << 7))));
    const int16x4_t top = vget_low_s16(h), bot = vget_high_s16(h);
    const int16x4_t res = vadd_s16(top, vqdmulh_s16(vsub_s16(bot, top), vdup_n_s16((int16_t)(((fv >> 8) & 255) << 7))));
    return vqmovun_s16(vcombine_s16(res, res));
}

static const float RECIPF[9] = { 0.f, 1.f, 0.5f, 1.f / 3.f, 0.25f, 0.2f, 1.f / 6.f, 1.f / 7.f, 0.125f };

/* The per-pixel work keeps to ARM integer registers and NEON vectors. A Cortex-A9 stalls for some 20 cycles
 * on a float compare (vmrs waits for the whole NEON/VFP queue) and on every value moved from a NEON or VFP
 * register to an ARM one; the first version of this span had four compares and two moves per pixel. Now the
 * edges are 9.23 integers, the depth 2.30 (the depth buffer too), and the interpolants are evaluated in NEON
 * lanes and converted there, every eight pixels.
 *   The function is one instance per combiner kind, texture and fog (template), and never inlined: inlined
 * into raster_triangle it shared that function's hundreds of live values, and every per-pixel decision was a
 * load from the stack (170 ns a pixel for the loop alone, measured with the shading cut out). */
typedef void (*SpanFn)(const ShaderProgram &, const CombPlan &, const FastArgs &, int, int, int, uint32_t *, int32_t *);

template <int CK, int AK, bool TEX, bool FOG>
__attribute__((noinline)) static void fast_span_neon_t(const ShaderProgram &p, const CombPlan &pl, const FastArgs &fa,
                                                       int py, int x0, int x1, uint32_t *crow, int32_t *zrow) {
    (void)pl;
    const float yc = (float)py + 0.5f;
    const float xc = (float)x0 + 0.5f;
    /* the edges as 9.23 (0..1 inside the triangle; a sliver can be some hundred at a pixel next to it) */
    const float ES = 8388608.f;
    int e0 = (int)(clampf(fa.A[0] * xc + fa.B[0] * yc + fa.C[0], -255.f, 255.f) * ES);
    int e1 = (int)(clampf(fa.A[1] * xc + fa.B[1] * yc + fa.C[1], -255.f, 255.f) * ES);
    int e2 = (int)(clampf(fa.A[2] * xc + fa.B[2] * yc + fa.C[2], -255.f, 255.f) * ES);
    const int dA0 = (int)(clampf(fa.A[0], -255.f, 255.f) * ES), dA1 = (int)(clampf(fa.A[1], -255.f, 255.f) * ES), dA2 = (int)(clampf(fa.A[2], -255.f, 255.f) * ES);
    int32_t d = depth_fixed(clampf(fa.pd.A * xc + fa.pd.B * yc + fa.pd.C + fa.zoff, -1.9f, 1.9f));
    const int32_t dd = depth_fixed(clampf(fa.pd.A, -1.9f, 1.9f));
    /* the row's constant terms of the quantities / w */
    const float iw_y = fa.piw.B * yc + fa.piw.C, uw_y = fa.pu.B * yc + fa.pu.C, vw_y = fa.pv.B * yc + fa.pv.C;
    /* the inputs and the fog as lanes r g b a: value = (A x + Y) * cw; an input without an alpha attribute
     * has a zero plane there and gets 1 from Y */
    float32x4_t inA[2], inY[2], fogA = vdupq_n_f32(0.f), fogY = vdupq_n_f32(0.f);
    for (int m = 0; m < 2; m++) {
        float a[4] = { 0, 0, 0, 0 }, y[4] = { 0, 0, 0, fa.in_alpha ? 0.f : 1.f };
        if (m < fa.ninputs)
            for (int k = 0; k < 4; k++) { a[k] = fa.pin[m][k].A; if (k < 3 || fa.in_alpha) y[k] = fa.pin[m][k].B * yc + fa.pin[m][k].C; }
        inA[m] = vld1q_f32(a); inY[m] = vld1q_f32(y);
    }
    if (FOG) {
        float a[4], y[4];
        for (int k = 0; k < 4; k++) { a[k] = fa.pfog[k].A; y[k] = fa.pfog[k].B * yc + fa.pfog[k].C; }
        fogA = vld1q_f32(a); fogY = vld1q_f32(y);
    }
    const int func = st_depth_func;
    const bool depth_test = fa.depth_test, depth_update = fa.depth_update, blend = fa.blend, modulate = fa.modulate;
    const bool edge = p.cc.opt_alpha && p.cc.opt_texture_edge, thr = p.cc.opt_alpha && p.cc.opt_alpha_threshold;
    const bool invisible = p.cc.opt_alpha && p.cc.opt_invisible;
    const int umin = fa.umax >= 0 ? fa.umin : INT32_MIN, umax = fa.umax >= 0 ? fa.umax : INT32_MAX;
    const int vmin = fa.vmax >= 0 ? fa.vmin : INT32_MIN, vmax = fa.vmax >= 0 ? fa.vmax : INT32_MAX;
    const bool alpha_test = edge || thr;
    const int filter = filter_mode;
    const Texture *tex = fa.tex;
    unsigned npx = 0;
    const float su = fa.su, sv = fa.sv, puA = fa.pu.A, pvA = fa.pv.A, piwA = fa.piw.A;
    const uint8x8_t v255 = vdup_n_u8(255);
    const uint8x8_t lane3 = vreinterpret_u8_u32(vdup_n_u32(0xFF000000u));   /* the alpha lane of a pixel */
    const float32x4_t half = vdupq_n_f32(0.5f);
    uint8x8_t t8 = v255;

    /* the quantities at the block's start, as floats x 255 x 65536 (the conversion is per block) */
    float xe = xc;
    float w = 1.f / (piwA * xe + iw_y);
    float cw = w * (255.f * 65536.f);
    float32x4_t f0 = vmulq_n_f32(vmlaq_n_f32(inY[0], inA[0], xe), cw);
    float32x4_t f1 = vmulq_n_f32(vmlaq_n_f32(inY[1], inA[1], xe), cw);
    float32x4_t ff = vmulq_n_f32(vmlaq_n_f32(fogY, fogA, xe), cw);
    int u = 0, v = 0;
    if (TEX) { u = ifloor((puA * xe + uw_y) * w * su); v = ifloor((pvA * xe + vw_y) * w * sv); }
    int px = x0;
    while (px < x1) {
        const int n = x1 - px < 8 ? x1 - px : 8;
        const float xn = xe + (float)n;
        w = 1.f / (piwA * xn + iw_y);
        cw = w * (255.f * 65536.f);
        const float32x4_t g0 = vmulq_n_f32(vmlaq_n_f32(inY[0], inA[0], xn), cw);
        const float32x4_t g1 = vmulq_n_f32(vmlaq_n_f32(inY[1], inA[1], xn), cw);
        const float32x4_t gf = vmulq_n_f32(vmlaq_n_f32(fogY, fogA, xn), cw);
        const float rn = RECIPF[n];
        const int32x4_t d0 = vcvtq_s32_f32(vmulq_n_f32(vsubq_f32(g0, f0), rn));
        const int32x4_t d1 = vcvtq_s32_f32(vmulq_n_f32(vsubq_f32(g1, f1), rn));
        const int32x4_t df = vcvtq_s32_f32(vmulq_n_f32(vsubq_f32(gf, ff), rn));
        int32x4_t q0 = vcvtq_s32_f32(vaddq_f32(f0, half)), q1 = vcvtq_s32_f32(vaddq_f32(f1, half)), qf = vcvtq_s32_f32(vaddq_f32(ff, half));
        int un = u, vn = v, du = 0, dv = 0;
        if (TEX) {
            un = ifloor((puA * xn + uw_y) * w * su); vn = ifloor((pvA * xn + vw_y) * w * sv);
            const int r8 = RECIP8[n];
            du = (int)(((int64_t)(un - u) * r8) >> 16); dv = (int)(((int64_t)(vn - v) * r8) >> 16);
        }
        for (int i = 0; i < n; i++, px++, e0 += dA0, e1 += dA1, e2 += dA2, d += dd) {
            /* step first so a skipped pixel steps too */
            if (i > 0) {
                u += du; v += dv;
                q0 = vaddq_s32(q0, d0); q1 = vaddq_s32(q1, d1); qf = vaddq_s32(qf, df);
            }
            if ((e0 | e1 | e2) < 0) continue;
            if (depth_test) {
                const int32_t zb = zrow[px];
                if (func == 0 ? !(d < zb) : (func == 1 ? !(d <= zb) : false)) continue;
            }
            if (TEX) t8 = neon_sample(*tex, clampi(u, umin, umax), clampi(v, vmin, vmax), filter);
            const uint8x8_t s1 = neon_to_u8(q0);
            uint8x8_t c;
            switch (CK) {
                case CK_TEX:       c = t8; break;
                case CK_SHADE:     c = s1; break;
                case CK_TEX_SHADE: c = neon_mul255(t8, s1); break;
                case CK_SHADE_IN2: c = neon_mul255(s1, neon_to_u8(q1)); break;
                default:           c = neon_lerp255(neon_to_u8(q1), s1, neon_lanes16(t8)); break;   /* CK_MIX_TEX: in2 + (in1 - in2) * tex */
            }
            uint8x8_t a8;   /* the alpha, in every lane */
            switch (AK) {
                case AK_ONE:   a8 = v255; break;
                case AK_TEX:   a8 = vdup_lane_u8(t8, 3); break;
                case AK_SHADE: a8 = vdup_lane_u8(s1, 3); break;
                default:       a8 = neon_mul255(vdup_lane_u8(t8, 3), vdup_lane_u8(s1, 3)); break;   /* AK_TEX_SHADE */
            }
            if (FOG) {
                const uint8x8_t fg = neon_to_u8(qf);
                c = neon_lerp255(c, fg, neon_lanes16(vdup_lane_u8(fg, 3)));
            }
            if (alpha_test) {
                const int a = vget_lane_u8(a8, 0);
                if (edge) { if (a > 48) a8 = v255; else continue; }
                if (thr && a < 8) continue;
            }
            if (invisible) a8 = vdup_n_u8(0);
            if (blend) {
                const uint8x8_t dst = vreinterpret_u8_u32(vld1_dup_u32(&crow[px]));
                if (modulate) c = neon_mul255(c, dst);
                else c = neon_div255(vmlal_u8(vmull_u8(c, a8), dst, vsub_u8(v255, a8)));
            }
            c = vorr_u8(c, lane3);
            vst1_lane_u32(&crow[px], vreinterpret_u32_u8(c), 0);
            if (depth_test && depth_update) zrow[px] = d;
            npx++;
        }
        xe = xn; f0 = g0; f1 = g1; ff = gf; u = un; v = vn;
    }
    stat_pixels += npx;
}


/* ---- the span, version 2 (WindyCityJess, written with AI assistance, 2026-12-04; the perf goal) ----
 * mister/softbench.cpp on the SS1 put the span above at 830 ns a shaded pixel and 165 ns a pixel merely walked
 * (its block loop compiled to 626 instructions with 72 spills and 16 float compares, every filter and wrap mode
 * inlined), and the two-texture shaders of play on the generic path at 2 us a pixel, 40 percent of a frame's
 * pixels. This span is one instance per combiner kind, fog, texture filter and sampler (MASK: both axes
 * power-of-two WRAP, the usual case), keeps the per-pixel state small (the texture coordinates and the edges in
 * ARM registers, the inputs and the fog as three NEON accumulators, nothing crossing between them but the
 * alpha test), and codes the two-texture shapes directly: CK_MIX_IN_TEX1 (in2 + (in1 - in2) * tex1),
 * CK_TEX_LERP_TEX1_X_IN2 ((tex0 + (tex1 - tex0) * in1) * in2) and AK_TEX1_SHADE (tex1.a * in1.a).
 * TUROK_SOFT_SPAN=1 selects the span above, to compare. */
struct FastVec {
    float32x4_t inA[2], inB[2], inC[2];   /* the inputs' planes as lanes r g b a; an absent alpha is 1 from C */
    float32x4_t fogA, fogB, fogC;
    float32x4_t tA, tB, tC, tS;           /* [u0 v0 u1 v1]: the planes and the scale to 16.16 texels */
    float32x4_t eA, eB, eC, eS, eHi, eLo; /* [e0 e1 e2 depth]: the planes (the depth with its offset), the fixed-point scales, the clamps */
    int dA[3], dd, zadj;
    bool dtest, dupdate;
};

inline bool sampler_masked(const Texture &t) {
    return t.wmask >= 0 && t.hmask >= 0 && t.cms == (G_TX_NOMIRROR | G_TX_WRAP) && t.cmt == (G_TX_NOMIRROR | G_TX_WRAP);
}

static void make_fastvec(const FastArgs &fa, FastVec &fv) {
    for (int m = 0; m < 2; m++) {
        float a[4] = { 0, 0, 0, 0 }, b[4] = { 0, 0, 0, 0 }, c[4] = { 0, 0, 0, fa.in_alpha ? 0.f : 1.f };
        if (m < fa.ninputs)
            for (int k = 0; k < 4; k++)
                if (k < 3 || fa.in_alpha) { a[k] = fa.pin[m][k].A; b[k] = fa.pin[m][k].B; c[k] = fa.pin[m][k].C; }
        fv.inA[m] = vld1q_f32(a); fv.inB[m] = vld1q_f32(b); fv.inC[m] = vld1q_f32(c);
    }
    {
        float a[4] = { 0, 0, 0, 0 }, b[4] = { 0, 0, 0, 0 }, c[4] = { 0, 0, 0, 0 };
        if (fa.has_fog) for (int k = 0; k < 4; k++) { a[k] = fa.pfog[k].A; b[k] = fa.pfog[k].B; c[k] = fa.pfog[k].C; }
        fv.fogA = vld1q_f32(a); fv.fogB = vld1q_f32(b); fv.fogC = vld1q_f32(c);
    }
    {
        const float a[4] = { fa.pu.A, fa.pv.A, fa.pu1.A, fa.pv1.A }, b[4] = { fa.pu.B, fa.pv.B, fa.pu1.B, fa.pv1.B };
        const float c[4] = { fa.pu.C, fa.pv.C, fa.pu1.C, fa.pv1.C }, sc[4] = { fa.su, fa.sv, fa.su1, fa.sv1 };
        fv.tA = vld1q_f32(a); fv.tB = vld1q_f32(b); fv.tC = vld1q_f32(c); fv.tS = vld1q_f32(sc);
    }
    const float ES = 8388608.f;
    for (int k = 0; k < 3; k++) fv.dA[k] = (int)(clampf(fa.A[k], -255.f, 255.f) * ES);
    fv.dd = depth_fixed(clampf(fa.pd.A, -1.9f, 1.9f));
    {
        const float a[4] = { fa.A[0], fa.A[1], fa.A[2], fa.pd.A }, b[4] = { fa.B[0], fa.B[1], fa.B[2], fa.pd.B };
        const float c[4] = { fa.C[0], fa.C[1], fa.C[2], fa.pd.C + fa.zoff }, sc[4] = { ES, ES, ES, 1073741824.f };
        const float hi[4] = { 255.f, 255.f, 255.f, 1.9f }, lo[4] = { -255.f, -255.f, -255.f, -1.9f };
        fv.eA = vld1q_f32(a); fv.eB = vld1q_f32(b); fv.eC = vld1q_f32(c); fv.eS = vld1q_f32(sc); fv.eHi = vld1q_f32(hi); fv.eLo = vld1q_f32(lo);
    }
    fv.zadj = st_depth_func == 1 ? 1 : 0;
    fv.dtest = fa.depth_test && st_depth_func != 2;
    fv.dupdate = fa.depth_test && fa.depth_update;
}

/* the two-texture shapes Turok draws in play (the one-texture ones are classify_fast's and colour_kind's) */
static bool classify_direct2(const ShaderProgram &p, int &ck, int &ak) {
    const struct CCFeatures &cc = p.cc;
    if (cc.opt_grayscale || cc.opt_noise || cc.opt_blur || p.needs_noise) return false;
    if (!cc.used_textures[1] || p.needs_tex1a) return false;
    if (p.num_inputs > 3) return false;
    const uint8_t *c0 = cc.c[0][0];
    auto eq4 = [](const uint8_t *c, int a, int b, int cc_, int d) { return c[0] == a && c[1] == b && c[2] == cc_ && c[3] == d; };
    const bool cyc1_id = !cc.opt_2cyc || (cycle1_identity(cc, 0) && (cc.color_alpha_same[1] || !cc.opt_alpha || cycle1_identity(cc, 1)));
    if (cyc1_id && eq4(c0, SHADER_INPUT_1, SHADER_INPUT_2, SHADER_TEXEL1, SHADER_INPUT_2)) ck = CK_MIX_IN_TEX1;
    else if (cyc1_id && (eq4(c0, SHADER_TEXEL0, SHADER_0, SHADER_INPUT_1, SHADER_0) || eq4(c0, SHADER_INPUT_1, SHADER_0, SHADER_TEXEL0, SHADER_0))) ck = CK_TEX_SHADE;
    else if (cc.opt_2cyc && !cc.opt_alpha && eq4(c0, SHADER_TEXEL1, SHADER_TEXEL0, SHADER_INPUT_1, SHADER_TEXEL0)
             && eq4(cc.c[1][0], SHADER_COMBINED, SHADER_0, SHADER_INPUT_2, SHADER_0)) ck = CK_TEX_LERP_TEX1_X_IN2;
    else return false;
    if (!cc.opt_alpha) { ak = AK_ONE; return true; }
    const uint8_t *a = cc.color_alpha_same[0] ? c0 : cc.c[0][1];
    if (eq4(a, SHADER_TEXEL0, SHADER_0, SHADER_INPUT_1, SHADER_0) || eq4(a, SHADER_INPUT_1, SHADER_0, SHADER_TEXEL0, SHADER_0)) ak = AK_TEX_SHADE;
    else if (eq4(a, SHADER_TEXEL1, SHADER_0, SHADER_INPUT_1, SHADER_0) || eq4(a, SHADER_INPUT_1, SHADER_0, SHADER_TEXEL1, SHADER_0)) ak = AK_TEX1_SHADE;
    else if (eq4(a, SHADER_0, SHADER_0, SHADER_0, SHADER_INPUT_1)) ak = AK_SHADE;
    else if (eq4(a, SHADER_0, SHADER_0, SHADER_0, SHADER_1)) ak = AK_ONE;
    else return false;
    return true;
}

/* the fields of a texture the sampler needs, by value: locals the compiler keeps in registers (through the Texture
 * pointer every field was reloaded after each store to the frame, a store that might alias it: 51 loads in the
 * two-pixel loop of 207 instructions, 2026-12-04) */
struct TexLocal { const uint32_t *pix; int w, h, wmask, hmask; uint32_t cms, cmt; float inv_pw, inv_ph; };
inline TexLocal texlocal(const Texture *t) {
    TexLocal l;
    if (t) { l.pix = t->pix; l.w = t->w; l.h = t->h; l.wmask = t->wmask; l.hmask = t->hmask; l.cms = t->cms; l.cmt = t->cmt; l.inv_pw = t->inv_pw; l.inv_ph = t->inv_ph; }
    else { l.pix = nullptr; l.w = l.h = 1; l.wmask = l.hmask = 0; l.cms = l.cmt = 0; l.inv_pw = l.inv_ph = 1.f; }
    return l;
}

/* the texel at 16.16 texel coordinates, in lanes 0..3; as neon_sample, specialised on the filter and the sampler */
template <int FILT, bool MASK>
inline __attribute__((always_inline)) uint8x8_t sample2(const TexLocal &t, int fu, int fv) {
    const uint32_t *pix = t.pix;
    const int w = t.w;
    if (FILT == FILTER_NONE) {
        int x0, y0;
        if (MASK) { x0 = (fu >> 16) & t.wmask; y0 = (fv >> 16) & t.hmask; }
        else { int x1, y1; axis_indices(fu >> 16, w, t.wmask, t.cms, t.inv_pw, x0, x1); axis_indices(fv >> 16, t.h, t.hmask, t.cmt, t.inv_ph, y0, y1); }
        return vreinterpret_u8_u32(vld1_dup_u32(&pix[(size_t)y0 * w + x0]));
    }
    fu -= 32768; fv -= 32768;
    int x0, x1, y0, y1;
    if (MASK) { x0 = (fu >> 16) & t.wmask; x1 = (x0 + 1) & t.wmask; y0 = (fv >> 16) & t.hmask; y1 = (y0 + 1) & t.hmask; }
    else { axis_indices(fu >> 16, w, t.wmask, t.cms, t.inv_pw, x0, x1); axis_indices(fv >> 16, t.h, t.hmask, t.cmt, t.inv_ph, y0, y1); }
    const uint32_t *r0 = &pix[(size_t)y0 * w], *r1 = &pix[(size_t)y1 * w];
    if (FILT == FILTER_THREE_POINT) {
        int ox = fu & 0xFFFF, oy = fv & 0xFFFF;
        const uint32_t *c0, *c1, *c2;
        if (ox + oy >= 65536) { ox = 65536 - ox; oy = 65536 - oy; c0 = &r1[x1]; c1 = &r1[x0]; c2 = &r0[x1]; }
        else { c0 = &r0[x0]; c1 = &r0[x1]; c2 = &r1[x0]; }
        const uint32x2_t c12 = vld1_lane_u32(c2, vld1_dup_u32(c1), 1);
        const int16x8_t v12 = vreinterpretq_s16_u16(vmovl_u8(vreinterpret_u8_u32(c12)));
        const int16x8_t v0 = vreinterpretq_s16_u16(vmovl_u8(vreinterpret_u8_u32(vld1_dup_u32(c0))));
        const int16x8_t wt = vcombine_s16(vdup_n_s16((int16_t)((ox >> 8) << 7)), vdup_n_s16((int16_t)((oy >> 8) << 7)));
        const int16x8_t pr = vqdmulhq_s16(vsubq_s16(v12, v0), wt);
        const int16x4_t res = vadd_s16(vget_low_s16(v0), vadd_s16(vget_low_s16(pr), vget_high_s16(pr)));
        return vqmovun_s16(vcombine_s16(res, res));
    }
    const uint32x2_t a = vld1_lane_u32(&r1[x0], vld1_dup_u32(&r0[x0]), 1);
    const uint32x2_t b = vld1_lane_u32(&r1[x1], vld1_dup_u32(&r0[x1]), 1);
    const int16x8_t va = vreinterpretq_s16_u16(vmovl_u8(vreinterpret_u8_u32(a)));
    const int16x8_t vb = vreinterpretq_s16_u16(vmovl_u8(vreinterpret_u8_u32(b)));
    const int16x8_t h = vaddq_s16(va, vqdmulhq_s16(vsubq_s16(vb, va), vdupq_n_s16((int16_t)(((fu >> 8) & 255) << 7))));
    const int16x4_t top = vget_low_s16(h), bot = vget_high_s16(h);
    const int16x4_t res = vadd_s16(top, vqdmulh_s16(vsub_s16(bot, top), vdup_n_s16((int16_t)(((fv >> 8) & 255) << 7))));
    return vqmovun_s16(vcombine_s16(res, res));
}

static const float RECIPF16[17] = { 0.f, 1.f, 1.f / 2, 1.f / 3, 1.f / 4, 1.f / 5, 1.f / 6, 1.f / 7, 1.f / 8, 1.f / 9, 1.f / 10, 1.f / 11, 1.f / 12, 1.f / 13, 1.f / 14, 1.f / 15, 1.f / 16 };
static const int RECIPI16[17] = { 0, 65536, 32768, 21845, 16384, 13107, 10923, 9362, 8192, 7282, 6554, 5958, 5461, 5041, 4681, 4369, 4096 };

/* 1 / x in NEON lanes: the estimate and two Newton steps (24 bits), instead of the VFP divide that blocks for 15 cycles */
inline __attribute__((always_inline)) float neon_recip(float x) {
    const float32x2_t v = vdup_n_f32(x);
    float32x2_t r = vrecpe_f32(v);
    r = vmul_f32(r, vrecps_f32(v, r));
    r = vmul_f32(r, vrecps_f32(v, r));
    return vget_lane_f32(r, 0);
}

/* PL: 0 the general pixel loop (its flags at run time); 1 plain: depth test and update, no blend, no alpha test, no
 * clamp; 2 as 1 with the alpha test (sprites). The two plain loops carry no flag at all: the general loop's seven
 * booleans were reloaded from the stack and branched on at every pixel (the disassembly of 2026-12-04). */

/* two texels at once: pixel A in lanes 0..3, pixel B in lanes 4..7 (the filter arithmetic on 16-bit lanes for both) */
template <int FILT, bool MASK>
inline __attribute__((always_inline)) uint8x8_t sample2x(const TexLocal &t, int fuA, int fvA, int fuB, int fvB) {
    const uint32_t *pix = t.pix;
    const int w = t.w;
    if (FILT == FILTER_NONE) {
        int xA, yA, xB, yB;
        if (MASK) { xA = (fuA >> 16) & t.wmask; yA = (fvA >> 16) & t.hmask; xB = (fuB >> 16) & t.wmask; yB = (fvB >> 16) & t.hmask; }
        else {
            int x1, y1;
            axis_indices(fuA >> 16, w, t.wmask, t.cms, t.inv_pw, xA, x1); axis_indices(fvA >> 16, t.h, t.hmask, t.cmt, t.inv_ph, yA, y1);
            axis_indices(fuB >> 16, w, t.wmask, t.cms, t.inv_pw, xB, x1); axis_indices(fvB >> 16, t.h, t.hmask, t.cmt, t.inv_ph, yB, y1);
        }
        return vreinterpret_u8_u32(vld1_lane_u32(&pix[(size_t)yB * w + xB], vld1_dup_u32(&pix[(size_t)yA * w + xA]), 1));
    }
    fuA -= 32768; fvA -= 32768; fuB -= 32768; fvB -= 32768;
    int xA0, xA1, yA0, yA1, xB0, xB1, yB0, yB1;
    if (MASK) {
        xA0 = (fuA >> 16) & t.wmask; xA1 = (xA0 + 1) & t.wmask; yA0 = (fvA >> 16) & t.hmask; yA1 = (yA0 + 1) & t.hmask;
        xB0 = (fuB >> 16) & t.wmask; xB1 = (xB0 + 1) & t.wmask; yB0 = (fvB >> 16) & t.hmask; yB1 = (yB0 + 1) & t.hmask;
    } else {
        axis_indices(fuA >> 16, w, t.wmask, t.cms, t.inv_pw, xA0, xA1); axis_indices(fvA >> 16, t.h, t.hmask, t.cmt, t.inv_ph, yA0, yA1);
        axis_indices(fuB >> 16, w, t.wmask, t.cms, t.inv_pw, xB0, xB1); axis_indices(fvB >> 16, t.h, t.hmask, t.cmt, t.inv_ph, yB0, yB1);
    }
    const uint32_t *rA0 = &pix[(size_t)yA0 * w], *rA1 = &pix[(size_t)yA1 * w], *rB0 = &pix[(size_t)yB0 * w], *rB1 = &pix[(size_t)yB1 * w];
    if (FILT == FILTER_THREE_POINT) {
        int oxA = fuA & 0xFFFF, oyA = fvA & 0xFFFF, oxB = fuB & 0xFFFF, oyB = fvB & 0xFFFF;
        const uint32_t *cA0, *cA1, *cA2, *cB0, *cB1, *cB2;
        if (oxA + oyA >= 65536) { oxA = 65536 - oxA; oyA = 65536 - oyA; cA0 = &rA1[xA1]; cA1 = &rA1[xA0]; cA2 = &rA0[xA1]; }
        else { cA0 = &rA0[xA0]; cA1 = &rA0[xA1]; cA2 = &rA1[xA0]; }
        if (oxB + oyB >= 65536) { oxB = 65536 - oxB; oyB = 65536 - oyB; cB0 = &rB1[xB1]; cB1 = &rB1[xB0]; cB2 = &rB0[xB1]; }
        else { cB0 = &rB0[xB0]; cB1 = &rB0[xB1]; cB2 = &rB1[xB0]; }
        const int16x8_t v0 = vreinterpretq_s16_u16(vmovl_u8(vreinterpret_u8_u32(vld1_lane_u32(cB0, vld1_dup_u32(cA0), 1))));
        const int16x8_t v1 = vreinterpretq_s16_u16(vmovl_u8(vreinterpret_u8_u32(vld1_lane_u32(cB1, vld1_dup_u32(cA1), 1))));
        const int16x8_t v2 = vreinterpretq_s16_u16(vmovl_u8(vreinterpret_u8_u32(vld1_lane_u32(cB2, vld1_dup_u32(cA2), 1))));
        const int16x8_t wx = vcombine_s16(vdup_n_s16((int16_t)((oxA >> 8) << 7)), vdup_n_s16((int16_t)((oxB >> 8) << 7)));
        const int16x8_t wy = vcombine_s16(vdup_n_s16((int16_t)((oyA >> 8) << 7)), vdup_n_s16((int16_t)((oyB >> 8) << 7)));
        const int16x8_t res = vaddq_s16(v0, vaddq_s16(vqdmulhq_s16(vsubq_s16(v1, v0), wx), vqdmulhq_s16(vsubq_s16(v2, v0), wy)));
        return vqmovun_s16(res);
    }
    const int16x8_t va = vreinterpretq_s16_u16(vmovl_u8(vreinterpret_u8_u32(vld1_lane_u32(&rB0[xB0], vld1_dup_u32(&rA0[xA0]), 1))));
    const int16x8_t vb = vreinterpretq_s16_u16(vmovl_u8(vreinterpret_u8_u32(vld1_lane_u32(&rB0[xB1], vld1_dup_u32(&rA0[xA1]), 1))));
    const int16x8_t vc = vreinterpretq_s16_u16(vmovl_u8(vreinterpret_u8_u32(vld1_lane_u32(&rB1[xB0], vld1_dup_u32(&rA1[xA0]), 1))));
    const int16x8_t vd = vreinterpretq_s16_u16(vmovl_u8(vreinterpret_u8_u32(vld1_lane_u32(&rB1[xB1], vld1_dup_u32(&rA1[xA1]), 1))));
    const int16x8_t wx = vcombine_s16(vdup_n_s16((int16_t)(((fuA >> 8) & 255) << 7)), vdup_n_s16((int16_t)(((fuB >> 8) & 255) << 7)));
    const int16x8_t wy = vcombine_s16(vdup_n_s16((int16_t)(((fvA >> 8) & 255) << 7)), vdup_n_s16((int16_t)(((fvB >> 8) & 255) << 7)));
    const int16x8_t h0 = vaddq_s16(va, vqdmulhq_s16(vsubq_s16(vb, va), wx));
    const int16x8_t h1 = vaddq_s16(vc, vqdmulhq_s16(vsubq_s16(vd, vc), wx));
    return vqmovun_s16(vaddq_s16(h0, vqdmulhq_s16(vsubq_s16(h1, h0), wy)));
}

/* a + (b - a) * w on 8 lanes, w per lane 0..255 (as 16-bit lanes << 7 for vqdmulh: (d * w) >> 8, within 1 of /255) */
inline __attribute__((always_inline)) uint8x8_t neon_lerp8(uint8x8_t a, uint8x8_t b, int16x8_t w7) {
    const int16x8_t a16 = vreinterpretq_s16_u16(vmovl_u8(a)), b16 = vreinterpretq_s16_u16(vmovl_u8(b));
    return vqmovun_s16(vaddq_s16(a16, vqdmulhq_s16(vsubq_s16(b16, a16), w7)));
}
inline __attribute__((always_inline)) int16x8_t neon_w7(uint8x8_t w) { return vshlq_n_s16(vreinterpretq_s16_u16(vmovl_u8(w)), 7); }
/* two pixels' shade from the accumulator q (pixel A) and q + dq (pixel B): lanes 0..3 and 4..7, 8-bit */
inline __attribute__((always_inline)) uint8x8_t neon_pair_u8(int32x4_t q, int32x4_t dq) {
    return vqmovun_s16(vcombine_s16(vshrn_n_s32(q, 16), vshrn_n_s32(vaddq_s32(q, dq), 16)));
}

template <int CK, int AK, bool FOG, int FILT, int FILT1, bool MASK, int PL>
__attribute__((noinline)) static void span2_t(const ShaderProgram &p, const CombPlan &pl, const FastArgs &fa,
                                              int py, int x0, int x1, uint32_t *crow, int32_t *zrow) {
    (void)pl;
    if (span_skip == 6) return;
    constexpr bool TEX0 = (CK != CK_SHADE && CK != CK_SHADE_IN2) || AK == AK_TEX || AK == AK_TEX_SHADE;
    constexpr bool TEX1 = CK == CK_MIX_IN_TEX1 || CK == CK_TEX_LERP_TEX1_X_IN2 || AK == AK_TEX1_SHADE;
    constexpr bool IN1 = CK != CK_TEX || AK == AK_SHADE || AK == AK_TEX_SHADE || AK == AK_TEX1_SHADE;
    constexpr bool IN2 = CK == CK_SHADE_IN2 || CK == CK_MIX_TEX || CK == CK_MIX_IN_TEX1 || CK == CK_TEX_LERP_TEX1_X_IN2;
    const FastVec &fv = *fa.fv;
    const float yc = (float)py + 0.5f, xc = (float)x0 + 0.5f;
    /* the edges (9.23) and the depth (2.30) at the row's first pixel: one vector, clamped and converted in lanes */
    int e0, e1, e2;
    int32_t d;
    {
        float32x4_t ev = vmlaq_n_f32(vmlaq_n_f32(fv.eC, fv.eB, yc), fv.eA, xc);
        ev = vmaxq_f32(vminq_f32(ev, fv.eHi), fv.eLo);
        const int32x4_t ei = vcvtq_s32_f32(vmulq_f32(ev, fv.eS));
        const uint64_t lo = vgetq_lane_u64(vreinterpretq_u64_s32(ei), 0), hi = vgetq_lane_u64(vreinterpretq_u64_s32(ei), 1);
        e0 = (int)(uint32_t)lo; e1 = (int)(uint32_t)(lo >> 32); e2 = (int)(uint32_t)hi; d = (int32_t)(uint32_t)(hi >> 32);
    }
    const int dA0 = fv.dA[0], dA1 = fv.dA[1], dA2 = fv.dA[2], dd = fv.dd, zadj = fv.zadj;
    const bool dtest = fv.dtest, dupdate = fv.dupdate, blend = fa.blend, modulate = fa.modulate;
    const bool edge = p.cc.opt_alpha && p.cc.opt_texture_edge, thr = p.cc.opt_alpha && p.cc.opt_alpha_threshold;
    const bool invisible = p.cc.opt_alpha && p.cc.opt_invisible, alpha_test = edge || thr;
    const int umin = fa.umax >= 0 ? fa.umin : INT32_MIN, umax = fa.umax >= 0 ? fa.umax : INT32_MAX;
    const int vmin = fa.vmax >= 0 ? fa.vmin : INT32_MIN, vmax = fa.vmax >= 0 ? fa.vmax : INT32_MAX;
    const int u1min = fa.u1max >= 0 ? fa.u1min : INT32_MIN, u1max = fa.u1max >= 0 ? fa.u1max : INT32_MAX;
    const int v1min = fa.v1max >= 0 ? fa.v1min : INT32_MIN, v1max = fa.v1max >= 0 ? fa.v1max : INT32_MAX;
    const TexLocal T0 = texlocal(TEX0 ? fa.tex : nullptr), T1 = texlocal(TEX1 ? fa.tex1 : nullptr);
    const float piwA = fa.piw.A, iw_y = fa.piw.B * yc + fa.piw.C;
    const float32x4_t tY = vmlaq_n_f32(fv.tC, fv.tB, yc);
    const float32x4_t inY0 = vmlaq_n_f32(fv.inC[0], fv.inB[0], yc), inY1 = vmlaq_n_f32(fv.inC[1], fv.inB[1], yc);
    const float32x4_t fogY = vmlaq_n_f32(fv.fogC, fv.fogB, yc);
    const float32x4_t half = vdupq_n_f32(0.5f);
    /* floor of the texture coordinates by truncation: + 2048 texels (16.16) before, - after */
    const float32x4_t tbias = vdupq_n_f32(134217728.f);
    const int32x4_t ibias = vdupq_n_s32(134217728);
    const uint8x8_t v255 = vdup_n_u8(255);
    const uint8x8_t lane3 = vreinterpret_u8_u32(vdup_n_u32(0xFF000000u));
    unsigned npx = 0;
    /* the block's depth test: the depths of four pixels in a row and the bits of the gathered results */
    const int32_t dkv[4] = { 0, dd, 2 * dd, 3 * dd };
    const int32x4_t dk = vld1q_s32(dkv), dd4 = vdupq_n_s32(4 * dd);
    const uint8x8_t bitsel = vcreate_u8(0x8040201008040201ULL);

    /* the block's start: the quantities as floats x 255 x 65536, the texture coordinates 16.16 */
    float xe = xc;
    float w = neon_recip(piwA * xe + iw_y), cw = w * (255.f * 65536.f);
    float32x4_t f0 = vmulq_n_f32(vmlaq_n_f32(inY0, fv.inA[0], xe), cw);
    float32x4_t f1 = vmulq_n_f32(vmlaq_n_f32(inY1, fv.inA[1], xe), cw);
    float32x4_t ff = vmulq_n_f32(vmlaq_n_f32(fogY, fv.fogA, xe), cw);
    int u = 0, v = 0, u1 = 0, v1 = 0;
    {
        const int32x4_t tq = vsubq_s32(vcvtq_s32_f32(vaddq_f32(vmulq_n_f32(vmulq_f32(vmlaq_n_f32(tY, fv.tA, xe), fv.tS), w), tbias)), ibias);
        const uint64_t uv = vgetq_lane_u64(vreinterpretq_u64_s32(tq), 0), uv1 = vgetq_lane_u64(vreinterpretq_u64_s32(tq), 1);
        u = (int)(uint32_t)uv; v = (int)(uint32_t)(uv >> 32); u1 = (int)(uint32_t)uv1; v1 = (int)(uint32_t)(uv1 >> 32);
    }
    uint32_t *cr = crow + x0;
    int32_t *zr = zrow + x0;
    int32_t *const zmrow = zmax_buf.data() + (size_t)py * zmax_w;
    int px = x0;
    while (px < x1) {
        /* a block of up to 16 pixels on the grid of 16: the perspective divide at its ends, everything linear between */
        const int n = std::min(x1 - px, 16 - (px & 15));
        const float xn = xe + (float)n;
        w = neon_recip(piwA * xn + iw_y);
        cw = w * (255.f * 65536.f);
        const float rn = RECIPF16[n];
        const float32x4_t g0 = vmulq_n_f32(vmlaq_n_f32(inY0, fv.inA[0], xn), cw);
        const float32x4_t g1 = vmulq_n_f32(vmlaq_n_f32(inY1, fv.inA[1], xn), cw);
        const float32x4_t gf = vmulq_n_f32(vmlaq_n_f32(fogY, fv.fogA, xn), cw);
        const int32x4_t d0 = vcvtq_s32_f32(vmulq_n_f32(vsubq_f32(g0, f0), rn));
        const int32x4_t d1 = vcvtq_s32_f32(vmulq_n_f32(vsubq_f32(g1, f1), rn));
        const int32x4_t df = vcvtq_s32_f32(vmulq_n_f32(vsubq_f32(gf, ff), rn));
        int32x4_t q0 = vcvtq_s32_f32(vaddq_f32(f0, half)), q1 = vcvtq_s32_f32(vaddq_f32(f1, half)), qf = vcvtq_s32_f32(vaddq_f32(ff, half));
        const int32x4_t tqn = vsubq_s32(vcvtq_s32_f32(vaddq_f32(vmulq_n_f32(vmulq_f32(vmlaq_n_f32(tY, fv.tA, xn), fv.tS), w), tbias)), ibias);
        const int r16 = RECIPI16[n];
        int un = u, vn = v, u1n = u1, v1n = v1, du = 0, dv = 0, du1 = 0, dv1 = 0;
        if (TEX0) {
            const uint64_t uv = vgetq_lane_u64(vreinterpretq_u64_s32(tqn), 0);
            un = (int)(uint32_t)uv; vn = (int)(uint32_t)(uv >> 32);
            du = (int)(((int64_t)(un - u) * r16) >> 16); dv = (int)(((int64_t)(vn - v) * r16) >> 16);
        }
        if (TEX1) {
            const uint64_t uv = vgetq_lane_u64(vreinterpretq_u64_s32(tqn), 1);
            u1n = (int)(uint32_t)uv; v1n = (int)(uint32_t)(uv >> 32);
            du1 = (int)(((int64_t)(u1n - u1) * r16) >> 16); dv1 = (int)(((int64_t)(v1n - v1) * r16) >> 16);
        }
        /* the edge test only near the span's ends: raster_triangle's spans come from the edges themselves, a
         * pixel wide each side, so the pixels further in are inside */
        const bool ends = px < x0 + 3 || px + n > x1 - 3;
        if (PL == 1) {
            /* two pixels at a time: A in lanes 0..3, B in lanes 4..7 (the fog alpha of each as its half's weight) */
            const int dA0x2 = dA0 * 2, dA1x2 = dA1 * 2, dA2x2 = dA2 * 2, ddx2 = dd * 2, dux2 = du * 2, dvx2 = dv * 2, du1x2 = du1 * 2, dv1x2 = dv1 * 2;
            const int32x4_t d0x2 = vaddq_s32(d0, d0), d1x2 = vaddq_s32(d1, d1), dfx2 = vaddq_s32(df, df);
            const uint32x2_t lane3x2 = vdup_n_u32(0xFF000000u);
            /* the block's pass mask first: the depth test of 16 pixels in NEON (four compares, the results gathered
             * into bits, one crossing), the edges only in a block at the span's ends. The bench of 2026-12-04 showed
             * the walk of the hidden pixels, not the shading, to be the cost: ~100 ns a pixel walked scalar. */
            const bool aligned = (px & 15) == 0 && n == 16;
            const int32_t dblock0 = d, dblock1 = d + 15 * dd;
            if (aligned && std::min(dblock0, dblock1) - zadj >= zmrow[px >> 4]) {   /* the whole block behind what is there */
                e0 += dA0 * n; e1 += dA1 * n; e2 += dA2 * n;
                d += dd * n; cr += n; zr += n;
                u += du * n; v += dv * n; u1 += du1 * n; v1 += dv1 * n;
                q0 = vmlaq_n_s32(q0, d0, n); q1 = vmlaq_n_s32(q1, d1, n); qf = vmlaq_n_s32(qf, df, n);
                px += n;
                xe = xn; f0 = g0; f1 = g1; ff = gf; u = un; v = vn; u1 = u1n; v1 = v1n;
                continue;
            }
            unsigned pass;
            {
                const int32x4_t dv0 = vaddq_s32(vdupq_n_s32(d - zadj), dk), dv1 = vaddq_s32(dv0, dd4), dv2 = vaddq_s32(dv1, dd4), dv3 = vaddq_s32(dv2, dd4);
                const uint16x4_t m0 = vmovn_u32(vcltq_s32(dv0, vld1q_s32(zr))), m1 = vmovn_u32(vcltq_s32(dv1, vld1q_s32(zr + 4)));
                const uint16x4_t m2 = vmovn_u32(vcltq_s32(dv2, vld1q_s32(zr + 8))), m3 = vmovn_u32(vcltq_s32(dv3, vld1q_s32(zr + 12)));
                const uint8x8_t b0 = vand_u8(vmovn_u16(vcombine_u16(m0, m1)), bitsel), b1 = vand_u8(vmovn_u16(vcombine_u16(m2, m3)), bitsel);
                const uint8x8_t t1 = vpadd_u8(b0, b1), t2 = vpadd_u8(t1, t1), t3 = vpadd_u8(t2, t2);
                pass = vget_lane_u16(vreinterpret_u16_u8(t3), 0) & ((1u << n) - 1u);
            }
            if (ends) {
                unsigned emask = 0;
                int ee0 = e0, ee1 = e1, ee2 = e2;
                for (int k = 0; k < n; k++, ee0 += dA0, ee1 += dA1, ee2 += dA2)
                    if ((ee0 | ee1 | ee2) >= 0) emask |= 1u << k;
                pass &= emask;
            }
            e0 += dA0 * n; e1 += dA1 * n; e2 += dA2 * n;
            if (!pass) {   /* the block hidden or outside: step over it */
                d += dd * n; cr += n; zr += n;
                u += du * n; v += dv * n; u1 += du1 * n; v1 += dv1 * n;
                q0 = vmlaq_n_s32(q0, d0, n); q1 = vmlaq_n_s32(q1, d1, n); qf = vmlaq_n_s32(qf, df, n);
                px += n;
                xe = xn; f0 = g0; f1 = g1; ff = gf; u = un; v = vn; u1 = u1n; v1 = v1n;
                continue;
            }
            /* the set pairs only: the interpolants advanced by the gap (2026-12-05) */
            {
                int at = 0;
                unsigned m = pass;
                while (m) {
                    const int i = __builtin_ctz(m) & ~1;
                    const unsigned pp = (m >> i) & 3u;
                    m &= ~(3u << i);
                    const int gap = i - at;
                    if (gap) {
                        d += dd * gap; cr += gap; zr += gap;
                        u += du * gap; v += dv * gap; u1 += du1 * gap; v1 += dv1 * gap;
                        q0 = vmlaq_n_s32(q0, d0, gap); q1 = vmlaq_n_s32(q1, d1, gap); qf = vmlaq_n_s32(qf, df, gap);
                        at = i;
                    }
                    uint8x8_t t8 = v255, t8b = v255, s1 = v255, c;
                    if (TEX0) t8 = sample2x<FILT, MASK>(T0, u, v, u + du, v + dv);
                    if (TEX1) t8b = sample2x<FILT1, MASK>(T1, u1, v1, u1 + du1, v1 + dv1);
                    if (IN1) s1 = neon_pair_u8(q0, d0);
                    switch (CK) {
                        case CK_TEX:       c = t8; break;
                        case CK_SHADE:     c = s1; break;
                        case CK_TEX_SHADE: c = neon_mul255(t8, s1); break;
                        case CK_SHADE_IN2: c = neon_mul255(s1, neon_pair_u8(q1, d1)); break;
                        case CK_MIX_TEX:   c = neon_lerp8(neon_pair_u8(q1, d1), s1, neon_w7(t8)); break;
                        case CK_MIX_IN_TEX1: c = neon_lerp8(neon_pair_u8(q1, d1), s1, neon_w7(t8b)); break;
                        default:           c = neon_mul255(neon_lerp8(t8, t8b, neon_w7(s1)), neon_pair_u8(q1, d1)); break;
                    }
                    if (FOG) {
                        const int16x4_t fA = vshrn_n_s32(qf, 16), fB = vshrn_n_s32(vaddq_s32(qf, df), 16);
                        const uint8x8_t fg = vqmovun_s16(vcombine_s16(fA, fB));
                        const int16x8_t w7 = vshlq_n_s16(vcombine_s16(vdup_lane_s16(fA, 3), vdup_lane_s16(fB, 3)), 7);
                        c = neon_lerp8(c, fg, w7);
                    }
                    const uint32x2_t c32 = vorr_u32(vreinterpret_u32_u8(c), lane3x2);
                    if (pp & 1u) { vst1_lane_u32(cr, c32, 0); zr[0] = d; }
                    if (pp & 2u) { vst1_lane_u32(cr + 1, c32, 1); zr[1] = d + dd; }
                    npx += (pp & 1u) + (pp >> 1);
                }
                /* to the block's end from the last pair visited */
                const int rest = n - at;
                d += dd * rest; cr += rest; zr += rest;
            }
            if (aligned && pass == 0xFFFFu) zmrow[px >> 4] = std::max(dblock0, dblock1);   /* written whole: the coarse depth exact again */
            px += n;
            xe = xn; f0 = g0; f1 = g1; ff = gf; u = un; v = vn; u1 = u1n; v1 = v1n;
            continue;
        }
        if (PL != 0) {
            for (int i = 0; i < n; i++, e0 += dA0, e1 += dA1, e2 += dA2, d += dd, cr++, zr++,
                     u += du, v += dv, u1 += du1, v1 += dv1, q0 = vaddq_s32(q0, d0), q1 = vaddq_s32(q1, d1), qf = vaddq_s32(qf, df)) {
                if (ends && (e0 | e1 | e2) < 0) continue;
                if (!(d - zadj < *zr)) continue;
                uint8x8_t t8 = v255, t8b = v255, s1 = v255, c;
                if (TEX0) t8 = sample2<FILT, MASK>(T0, u, v);
                if (TEX1) t8b = sample2<FILT1, MASK>(T1, u1, v1);
                if (IN1) s1 = neon_to_u8(q0);
                if (PL == 2) {   /* the alpha test first: a discarded pixel costs no colour */
                    uint8x8_t a8;
                    switch (AK) {
                        case AK_ONE:   a8 = v255; break;
                        case AK_TEX:   a8 = t8; break;
                        case AK_SHADE: a8 = s1; break;
                        case AK_TEX_SHADE: a8 = neon_mul255(t8, s1); break;
                        default:       a8 = neon_mul255(t8b, s1); break;   /* AK_TEX1_SHADE */
                    }
                    const int a = vget_lane_u8(a8, 3);
                    if (edge ? a <= 48 : a < 8) continue;
                }
                switch (CK) {
                    case CK_TEX:       c = t8; break;
                    case CK_SHADE:     c = s1; break;
                    case CK_TEX_SHADE: c = neon_mul255(t8, s1); break;
                    case CK_SHADE_IN2: c = neon_mul255(s1, neon_to_u8(q1)); break;
                    case CK_MIX_TEX:   c = neon_lerp255(neon_to_u8(q1), s1, neon_lanes16(t8)); break;
                    case CK_MIX_IN_TEX1: c = neon_lerp255(neon_to_u8(q1), s1, neon_lanes16(t8b)); break;
                    default:           c = neon_mul255(neon_lerp255(t8, t8b, neon_lanes16(s1)), neon_to_u8(q1)); break;
                }
                if (FOG) {
                    const uint8x8_t fg = neon_to_u8(qf);
                    c = neon_lerp255(c, fg, neon_lanes16(vdup_lane_u8(fg, 3)));
                }
                c = vorr_u8(c, lane3);
                vst1_lane_u32(cr, vreinterpret_u32_u8(c), 0);
                *zr = d;
                npx++;
            }
            px += n;
            xe = xn; f0 = g0; f1 = g1; ff = gf; u = un; v = vn; u1 = u1n; v1 = v1n;
            continue;
        }
        for (int i = 0; i < n; i++, e0 += dA0, e1 += dA1, e2 += dA2, d += dd, cr++, zr++,
                 u += du, v += dv, u1 += du1, v1 += dv1, q0 = vaddq_s32(q0, d0), q1 = vaddq_s32(q1, d1), qf = vaddq_s32(qf, df)) {
            if (ends && (e0 | e1 | e2) < 0) continue;
            if (dtest && !(d - zadj < *zr)) continue;
            uint8x8_t t8 = v255, t8b = v255, s1 = v255, c, a8;
            if (TEX0) t8 = sample2<FILT, MASK>(T0, clampi(u, umin, umax), clampi(v, vmin, vmax));
            if (TEX1) t8b = sample2<FILT1, MASK>(T1, clampi(u1, u1min, u1max), clampi(v1, v1min, v1max));
            if (IN1) s1 = neon_to_u8(q0);
            switch (CK) {
                case CK_TEX:       c = t8; break;
                case CK_SHADE:     c = s1; break;
                case CK_TEX_SHADE: c = neon_mul255(t8, s1); break;
                case CK_SHADE_IN2: c = neon_mul255(s1, neon_to_u8(q1)); break;
                case CK_MIX_TEX:   c = neon_lerp255(neon_to_u8(q1), s1, neon_lanes16(t8)); break;     /* in2 + (in1 - in2) * tex0 */
                case CK_MIX_IN_TEX1: c = neon_lerp255(neon_to_u8(q1), s1, neon_lanes16(t8b)); break;  /* in2 + (in1 - in2) * tex1 */
                default:           c = neon_mul255(neon_lerp255(t8, t8b, neon_lanes16(s1)), neon_to_u8(q1)); break;   /* (tex0 + (tex1 - tex0) * in1) * in2 */
            }
            switch (AK) {
                case AK_ONE:   a8 = v255; break;
                case AK_TEX:   a8 = vdup_lane_u8(t8, 3); break;
                case AK_SHADE: a8 = vdup_lane_u8(s1, 3); break;
                case AK_TEX_SHADE: a8 = neon_mul255(vdup_lane_u8(t8, 3), vdup_lane_u8(s1, 3)); break;
                default:       a8 = neon_mul255(vdup_lane_u8(t8b, 3), vdup_lane_u8(s1, 3)); break;   /* AK_TEX1_SHADE */
            }
            if (FOG) {
                const uint8x8_t fg = neon_to_u8(qf);
                c = neon_lerp255(c, fg, neon_lanes16(vdup_lane_u8(fg, 3)));
            }
            if (alpha_test) {
                const int a = vget_lane_u8(a8, 0);
                if (edge) { if (a > 48) a8 = v255; else continue; }
                if (thr && a < 8) continue;
            }
            if (invisible) a8 = vdup_n_u8(0);
            if (blend) {
                const uint8x8_t dst = vreinterpret_u8_u32(vld1_dup_u32(cr));
                if (modulate) c = neon_mul255(c, dst);
                else c = neon_div255(vmlal_u8(vmull_u8(c, a8), dst, vsub_u8(v255, a8)));
            }
            c = vorr_u8(c, lane3);
            vst1_lane_u32(cr, vreinterpret_u32_u8(c), 0);
            if (dupdate) *zr = d;
            npx++;
        }
        px += n;
        xe = xn; f0 = g0; f1 = g1; ff = gf; u = un; v = vn; u1 = u1n; v1 = v1n;
    }
    stat_pixels += npx;
}


/* ---- small triangles (2026-12-05): one setup, affine, rows stepped in integers, no span call per row ---- */
struct SmallTri {
    int32_t e[3], dex[3], dey[3];     /* the edges 9.23 at the box's top-left pixel centre, their steps */
    int32_t d, ddx, ddy;              /* the depth 2.30 */
    int u, v, dux, duy, dvx, dvy;     /* texture 0, 16.16 texels */
    int u1, v1, du1x, du1y, dv1x, dv1y;
    int32x4_t q0, q0x, q0y, q1, q1x, q1y, qf, qfx, qfy;   /* the inputs and the fog, x 255 x 65536 */
};
typedef void (*SmallFn)(const ShaderProgram &, const FastArgs &, const SmallTri &, int, int, int, int);

template <int CK, int AK, bool FOG, int FILT, int FILT1, bool MASK>
__attribute__((noinline)) static void span2_small_t(const ShaderProgram &p, const FastArgs &fa, const SmallTri &st,
                                                    int minx, int maxx, int miny, int maxy) {
    (void)p;
    constexpr bool TEX0 = (CK != CK_SHADE && CK != CK_SHADE_IN2) || AK == AK_TEX || AK == AK_TEX_SHADE;
    constexpr bool TEX1 = CK == CK_MIX_IN_TEX1 || CK == CK_TEX_LERP_TEX1_X_IN2 || AK == AK_TEX1_SHADE;
    constexpr bool IN1 = CK != CK_TEX || AK == AK_SHADE || AK == AK_TEX_SHADE || AK == AK_TEX1_SHADE;
    constexpr bool IN2 = CK == CK_SHADE_IN2 || CK == CK_MIX_TEX || CK == CK_MIX_IN_TEX1 || CK == CK_TEX_LERP_TEX1_X_IN2;
    const TexLocal T0 = texlocal(TEX0 ? fa.tex : nullptr), T1 = texlocal(TEX1 ? fa.tex1 : nullptr);
    const int zadj = fa.fv->zadj;
    const uint8x8_t v255 = vdup_n_u8(255);
    const uint8x8_t lane3 = vreinterpret_u8_u32(vdup_n_u32(0xFF000000u));
    const int w = maxx - minx;
    unsigned npx = 0;
    uint32_t *const cbuf = color_buf.data();
    int32_t *const zbuf = depth_buf.data();
    for (int py = miny; py < maxy; py++) {
        if (!row_mine(py)) continue;
        const int k = py - miny;
        int e0 = st.e[0] + k * st.dey[0], e1 = st.e[1] + k * st.dey[1], e2 = st.e[2] + k * st.dey[2];
        int32_t d = st.d + k * st.ddy;
        int u = st.u + k * st.duy, v = st.v + k * st.dvy, u1 = st.u1 + k * st.du1y, v1 = st.v1 + k * st.dv1y;
        int32x4_t q0 = vmlaq_n_s32(st.q0, st.q0y, k), q1 = vmlaq_n_s32(st.q1, st.q1y, k), qf = vmlaq_n_s32(st.qf, st.qfy, k);
        uint32_t *cr = cbuf + (size_t)py * fb_w + minx;
        int32_t *zr = zbuf + (size_t)py * fb_w + minx;
        /* the row's pass mask without a branch per pixel (the edge and depth tests mispredict on small triangles),
         * then only the set bits visited, the interpolants advanced by the gap (2026-12-05) */
        uint32_t mask = 0;
        {
            int f0 = e0, f1 = e1, f2 = e2;
            int32_t dz = d - zadj;
            for (int i = 0; i < w; i++, f0 += st.dex[0], f1 += st.dex[1], f2 += st.dex[2], dz += st.ddx)
                mask |= (uint32_t)((((f0 | f1 | f2) >= 0) & (dz < zr[i]))) << i;
        }
        int at = 0;
        while (mask) {
            const int i = __builtin_ctz(mask);
            mask &= mask - 1;
            const int gap = i - at;
            if (gap) {
                d += st.ddx * gap; u += st.dux * gap; v += st.dvx * gap; u1 += st.du1x * gap; v1 += st.dv1x * gap;
                q0 = vmlaq_n_s32(q0, st.q0x, gap); q1 = vmlaq_n_s32(q1, st.q1x, gap); qf = vmlaq_n_s32(qf, st.qfx, gap);
                at = i;
            }
            uint8x8_t t8 = v255, t8b = v255, s1 = v255, c;
            if (TEX0) t8 = sample2<FILT, MASK>(T0, u, v);
            if (TEX1) t8b = sample2<FILT1, MASK>(T1, u1, v1);
            if (IN1) s1 = neon_to_u8(q0);
            switch (CK) {
                case CK_TEX:       c = t8; break;
                case CK_SHADE:     c = s1; break;
                case CK_TEX_SHADE: c = neon_mul255(t8, s1); break;
                case CK_SHADE_IN2: c = neon_mul255(s1, neon_to_u8(q1)); break;
                case CK_MIX_TEX:   c = neon_lerp255(neon_to_u8(q1), s1, neon_lanes16(t8)); break;
                case CK_MIX_IN_TEX1: c = neon_lerp255(neon_to_u8(q1), s1, neon_lanes16(t8b)); break;
                default:           c = neon_mul255(neon_lerp255(t8, t8b, neon_lanes16(s1)), neon_to_u8(q1)); break;
            }
            if (FOG) {
                const uint8x8_t fg = neon_to_u8(qf);
                c = neon_lerp255(c, fg, neon_lanes16(vdup_lane_u8(fg, 3)));
            }
            c = vorr_u8(c, lane3);
            vst1_lane_u32(cr + i, vreinterpret_u32_u8(c), 0);
            zr[i] = d;
            npx++;
        }
    }
    stat_pixels += npx;
    stat_span += (unsigned)(w * (maxy - miny));
}
template <int CK, int AK, bool FOG, int FILT, int FILT1> static SmallFn ps_small_m(bool mask) { return mask ? span2_small_t<CK, AK, FOG, FILT, FILT1, true> : span2_small_t<CK, AK, FOG, FILT, FILT1, false>; }
template <int CK, int AK, bool FOG, int FILT> static SmallFn ps_small_f1(int filt1, bool mask) {
    constexpr bool TEX1 = CK == CK_MIX_IN_TEX1 || CK == CK_TEX_LERP_TEX1_X_IN2 || AK == AK_TEX1_SHADE;
    if (!TEX1 || filt1 == FILT) return ps_small_m<CK, AK, FOG, FILT, FILT>(mask);
    if (filt1 == FILTER_NONE) return ps_small_m<CK, AK, FOG, FILT, FILTER_NONE>(mask);
    return nullptr;
}
template <int CK, int AK, bool FOG> static SmallFn ps_small_f(int filt, int filt1, bool mask) {
    switch (filt) {
        case FILTER_NONE:        return ps_small_f1<CK, AK, FOG, FILTER_NONE>(filt1, mask);
        case FILTER_LINEAR:      return ps_small_f1<CK, AK, FOG, FILTER_LINEAR>(filt1, mask);
        case FILTER_THREE_POINT: return ps_small_f1<CK, AK, FOG, FILTER_THREE_POINT>(filt1, mask);
        default:                 return nullptr;
    }
}
template <int CK, int AK> static SmallFn ps_small_fog(bool fog, int filt, int filt1, bool mask) { return fog ? ps_small_f<CK, AK, true>(filt, filt1, mask) : ps_small_f<CK, AK, false>(filt, filt1, mask); }
static SmallFn pick_small(int ck, int ak, bool fog, int filt, int filt1, bool mask) {
#define S3(CK_, AK_) if (ck == CK_ && ak == AK_) return ps_small_fog<CK_, AK_>(fog, filt, filt1, mask)
    S3(CK_TEX, AK_ONE); S3(CK_TEX, AK_TEX); S3(CK_TEX, AK_TEX_SHADE);
    S3(CK_SHADE, AK_ONE); S3(CK_SHADE, AK_SHADE);
    S3(CK_TEX_SHADE, AK_ONE); S3(CK_TEX_SHADE, AK_TEX_SHADE); S3(CK_TEX_SHADE, AK_TEX1_SHADE);
    S3(CK_SHADE_IN2, AK_ONE); S3(CK_SHADE_IN2, AK_SHADE);
    S3(CK_MIX_TEX, AK_TEX_SHADE);
    S3(CK_MIX_IN_TEX1, AK_TEX_SHADE);
    S3(CK_TEX_LERP_TEX1_X_IN2, AK_ONE);
#undef S3
    return nullptr;
}
template <int CK, int AK, bool FOG, int FILT, int FILT1, bool MASK> static SpanFn ps2_p(int pl) {
    return pl == 1 ? span2_t<CK, AK, FOG, FILT, FILT1, MASK, 1> : (pl == 2 ? span2_t<CK, AK, FOG, FILT, FILT1, MASK, 2> : span2_t<CK, AK, FOG, FILT, FILT1, MASK, 0>);
}
template <int CK, int AK, bool FOG, int FILT, int FILT1> static SpanFn ps2_m(bool mask, int pl) { return mask ? ps2_p<CK, AK, FOG, FILT, FILT1, true>(pl) : ps2_p<CK, AK, FOG, FILT, FILT1, false>(pl); }
/* the second texture's filter: the first's, or nearest for an unfiltered texture (the one-texture kinds: one instance) */
template <int CK, int AK, bool FOG, int FILT> static SpanFn ps2_f1(int filt1, bool mask, int pl) {
    constexpr bool TEX1 = CK == CK_MIX_IN_TEX1 || CK == CK_TEX_LERP_TEX1_X_IN2 || AK == AK_TEX1_SHADE;
    if (!TEX1 || filt1 == FILT) return ps2_m<CK, AK, FOG, FILT, FILT>(mask, pl);
    if (filt1 == FILTER_NONE) return ps2_m<CK, AK, FOG, FILT, FILTER_NONE>(mask, pl);
    return nullptr;
}
/* the filters: nearest, bilinear (the port's default here) and the N64's three-point */
template <int CK, int AK, bool FOG> static SpanFn ps2_f(int filt, int filt1, bool mask, int pl) {
    switch (filt) {
        case FILTER_NONE:        return ps2_f1<CK, AK, FOG, FILTER_NONE>(filt1, mask, pl);
        case FILTER_LINEAR:      return ps2_f1<CK, AK, FOG, FILTER_LINEAR>(filt1, mask, pl);
        case FILTER_THREE_POINT: return ps2_f1<CK, AK, FOG, FILTER_THREE_POINT>(filt1, mask, pl);
        default:                 return nullptr;
    }
}
template <int CK, int AK> static SpanFn ps2_fog(bool fog, int filt, int filt1, bool mask, int pl) { return fog ? ps2_f<CK, AK, true>(filt, filt1, mask, pl) : ps2_f<CK, AK, false>(filt, filt1, mask, pl); }
/* the span of a combiner kind pair, or null when the pair is not one of the game's */
static SpanFn pick_span2(int ck, int ak, bool fog, int filt, int filt1, bool mask, int pl) {
#define S2(CK_, AK_) if (ck == CK_ && ak == AK_) return ps2_fog<CK_, AK_>(fog, filt, filt1, mask, pl)
    S2(CK_TEX, AK_ONE); S2(CK_TEX, AK_TEX); S2(CK_TEX, AK_TEX_SHADE);
    S2(CK_SHADE, AK_ONE); S2(CK_SHADE, AK_SHADE);
    S2(CK_TEX_SHADE, AK_ONE); S2(CK_TEX_SHADE, AK_TEX_SHADE); S2(CK_TEX_SHADE, AK_TEX1_SHADE);
    S2(CK_SHADE_IN2, AK_ONE); S2(CK_SHADE_IN2, AK_SHADE);
    S2(CK_MIX_TEX, AK_TEX_SHADE);
    S2(CK_MIX_IN_TEX1, AK_TEX_SHADE);
    S2(CK_TEX_LERP_TEX1_X_IN2, AK_ONE);
#undef S2
    return nullptr;
}

template <int CK, int AK> static SpanFn pick_span_tf(bool tex, bool fog) {
    if (tex) return fog ? fast_span_neon_t<CK, AK, true, true> : fast_span_neon_t<CK, AK, true, false>;
    return fog ? fast_span_neon_t<CK, AK, false, true> : fast_span_neon_t<CK, AK, false, false>;
}
template <int CK> static SpanFn pick_span_a(int ak, bool tex, bool fog) {
    switch (ak) {
        case AK_ONE:   return pick_span_tf<CK, AK_ONE>(tex, fog);
        case AK_TEX:   return pick_span_tf<CK, AK_TEX>(tex, fog);
        case AK_SHADE: return pick_span_tf<CK, AK_SHADE>(tex, fog);
        default:       return pick_span_tf<CK, AK_TEX_SHADE>(tex, fog);
    }
}
/* the span function of a direct combiner kind (CK_GENERIC has none) */
static SpanFn pick_span(int ck, int ak, bool tex, bool fog) {
    switch (ck) {
        case CK_TEX:       return pick_span_a<CK_TEX>(ak, tex, fog);
        case CK_SHADE:     return pick_span_a<CK_SHADE>(ak, tex, fog);
        case CK_TEX_SHADE: return pick_span_a<CK_TEX_SHADE>(ak, tex, fog);
        case CK_SHADE_IN2: return pick_span_a<CK_SHADE_IN2>(ak, tex, fog);
        case CK_MIX_TEX:   return pick_span_a<CK_MIX_TEX>(ak, tex, fog);
        default:           return nullptr;
    }
}

/* a small triangle, set up once and drawn: the edges and the depth as planes, the attributes affinely (their true
 * values at the vertices, linear in the screen) as fixed-point values at the box's top-left pixel centre with x and
 * y steps. Of fa the small spans read the textures and fv->zadj only. */
static inline __attribute__((always_inline)) void draw_small(const ShaderProgram &p, const FastArgs &fa, SmallFn sf,
        const ScreenVtx &v0, const ScreenVtx &v1, const ScreenVtx &v2, const float A[3], const float B[3], const float C[3],
        const Plane &pd, float zoff, int minx, int maxx, int miny, int maxy) {
    SmallTri st;
    const float xc0 = (float)minx + 0.5f, yc0 = (float)miny + 0.5f, ES = 8388608.f;
    for (int k = 0; k < 3; k++) {
        st.e[k] = (int32_t)(clampf(A[k] * xc0 + B[k] * yc0 + C[k], -255.f, 255.f) * ES);
        st.dex[k] = (int32_t)(clampf(A[k], -255.f, 255.f) * ES); st.dey[k] = (int32_t)(clampf(B[k], -255.f, 255.f) * ES);
    }
    st.d = depth_fixed(clampf(pd.A * xc0 + pd.B * yc0 + pd.C + zoff, -1.9f, 1.9f));
    st.ddx = depth_fixed(clampf(pd.A, -1.9f, 1.9f)); st.ddy = depth_fixed(clampf(pd.B, -1.9f, 1.9f));
    const float w0 = 1.f / v0.iw, w1 = 1.f / v1.iw, w2 = 1.f / v2.iw;
    auto affine = [&](int off, float scale, int &val, int &dx, int &dy) {
        const Plane pl2 = make_plane(v0.a[off] * w0, v1.a[off] * w1, v2.a[off] * w2, A, B, C);
        val = ifloor((pl2.A * xc0 + pl2.B * yc0 + pl2.C) * scale); dx = (int)(pl2.A * scale); dy = (int)(pl2.B * scale);
    };
    st.u = st.v = st.u1 = st.v1 = 0; st.dux = st.duy = st.dvx = st.dvy = st.du1x = st.du1y = st.dv1x = st.dv1y = 0;
    if (fa.has_tex) { affine(p.off_tc[0], fa.su, st.u, st.dux, st.duy); affine(p.off_tc[0] + 1, fa.sv, st.v, st.dvx, st.dvy); }
    if (fa.has_tex1) { affine(p.off_tc[1], fa.su1, st.u1, st.du1x, st.du1y); affine(p.off_tc[1] + 1, fa.sv1, st.v1, st.dv1x, st.dv1y); }
    const float CS = 255.f * 65536.f;
    auto affine4 = [&](int off, bool has, bool with_alpha, int32x4_t &val, int32x4_t &dx, int32x4_t &dy) {
        float vv[4] = { 0, 0, 0, with_alpha ? 0.f : CS }, dxx[4] = { 0, 0, 0, 0 }, dyy[4] = { 0, 0, 0, 0 };
        if (has)
            for (int c = 0; c < (with_alpha ? 4 : 3); c++) {
                const Plane pl2 = make_plane(v0.a[off + c] * w0, v1.a[off + c] * w1, v2.a[off + c] * w2, A, B, C);
                vv[c] = (pl2.A * xc0 + pl2.B * yc0 + pl2.C) * CS + 0.5f; dxx[c] = pl2.A * CS; dyy[c] = pl2.B * CS;
            }
        val = vcvtq_s32_f32(vld1q_f32(vv)); dx = vcvtq_s32_f32(vld1q_f32(dxx)); dy = vcvtq_s32_f32(vld1q_f32(dyy));
    };
    affine4(p.off_in[0], fa.ninputs > 0, fa.in_alpha, st.q0, st.q0x, st.q0y);
    affine4(p.off_in[1], fa.ninputs > 1, fa.in_alpha, st.q1, st.q1x, st.q1y);
    affine4(p.off_fog, fa.has_fog, true, st.qf, st.qfx, st.qfy);
    sf(p, fa, st, minx, maxx, miny, maxy);
}

/* What the first drawn triangle of a recorded call found out about the call (2026-12-23, the perf goal). A level-1
 * frame is some 3,200 triangles of about 52 pixels, nearly all of them on the small path, and each one went through
 * the whole setup first: the combiner plan, the classification, every attribute's plane, the fast-path arguments,
 * their vectors and the choice of the span, none of which the small path reads. Whether a triangle may take the
 * small path depends on the shader and the state, the same for the whole call (load_state() once per call and
 * thread), but for its size and its texture clamp limits, which are looked at per triangle. draw_cmd() forgets
 * this at each call. */
struct CallSetup { bool valid, small; SmallFn sf; FastArgs fa; FastVec fv; };
thread_local CallSetup tl_setup;
#endif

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
    if (span_skip == 7) return;
    /* both threads walk every triangle: one whose rows all lie in one stripe of 8 is the other thread's
     * half the time, and leaves before the setup below (2026-12-04, the perf goal) */
    if (tl_bands > 1 && (miny >> stripe_shift) == ((maxy - 1) >> stripe_shift) && row_owner[miny] != tl_band) return;

    /* the whole triangle behind what is there (2026-12-05, the perf goal): its nearest depth (a vertex's: the depth is
     * linear on the screen) at or behind the coarse depth (the farthest depth kept per row and 16-pixel block, an
     * upper bound) of every block of its box in this thread's rows. The same test span 2 makes per block, made once
     * before the setup. Not for decals (their offset comes from the plane) nor without a depth test. */
    if (occlude && st_depth_test && st_depth_func != 2 && !st_depth_decal) {
        const float dmin = std::min(v0.d, std::min(v1.d, v2.d));
        const int32_t dm = depth_fixed(clampf(dmin, 0.f, 1.9f)) - 64 - (st_depth_func == 1 ? 1 : 0);
        const int b0 = minx >> 4, b1 = (maxx - 1) >> 4;
        bool hidden = true;
        for (int py = miny; py < maxy && hidden; py++) {
            if (!row_mine(py)) continue;
            const int32_t *zm = zmax_buf.data() + (size_t)py * zmax_w;
            for (int b = b0; b <= b1; b++) if (zm[b] > dm) { hidden = false; break; }
        }
        if (hidden) return;
    }

    /* edge functions e_i(x, y) = A_i x + B_i y + C_i, normalised so that they sum to 1 inside */
    const float A[3] = { (v1.sy - v2.sy) * inv_area, (v2.sy - v0.sy) * inv_area, (v0.sy - v1.sy) * inv_area };
    const float B[3] = { (v2.sx - v1.sx) * inv_area, (v0.sx - v2.sx) * inv_area, (v1.sx - v0.sx) * inv_area };
    const float C[3] = { (v1.sx * v2.sy - v2.sx * v1.sy) * inv_area, (v2.sx * v0.sy - v0.sx * v2.sy) * inv_area,
                         (v0.sx * v1.sy - v1.sx * v0.sy) * inv_area };

    /* every interpolated quantity as a plane: depth, 1/w and the attributes (already / w) */
    const Plane pd = make_plane(v0.d, v1.d, v2.d, A, B, C);
#ifdef SOFT_NEON
    /* a call known to take the small path: this triangle too if it is small and no texture clamp limit applies
     * (the same conditions as below, where the first triangle of the call went) */
    if (tl_setup.valid && tl_setup.small && span_skip == 0 && maxx - minx <= small_max && maxy - miny <= small_max) {
        const FastArgs &cfa = tl_setup.fa;
        bool plain = true;
        const float cw0 = 1.f / v0.iw;   /* the clamp limits are the same at every vertex */
        if (cfa.has_tex) {
            if (p.off_clamp[0][0] >= 0 && ifloor(v0.a[p.off_clamp[0][0]] * cw0 * cfa.su) >= 0) plain = false;
            if (p.off_clamp[0][1] >= 0 && ifloor(v0.a[p.off_clamp[0][1]] * cw0 * cfa.sv) >= 0) plain = false;
        }
        if (cfa.has_tex1) {
            if (p.off_clamp[1][0] >= 0 && ifloor(v0.a[p.off_clamp[1][0]] * cw0 * cfa.su1) >= 0) plain = false;
            if (p.off_clamp[1][1] >= 0 && ifloor(v0.a[p.off_clamp[1][1]] * cw0 * cfa.sv1) >= 0) plain = false;
        }
        if (plain) {
            const float czoff = st_depth_decal ? -(2.f * std::max(std::fabs(pd.A), std::fabs(pd.B)) + 2.f * (1.f / 16777216.f)) : 0.f;
            stat_tris++; stat_fast_tris++;
            debug_pixels = 0;
            PathTimer path_timer(0);
            draw_small(p, cfa, tl_setup.sf, v0, v1, v2, A, B, C, pd, czoff, minx, maxx, miny, maxy);
            return;
        }
    }
#endif
    const Plane piw = make_plane(v0.iw, v1.iw, v2.iw, A, B, C);
    Plane pa[MAX_ATTR];
    for (int i = 0; i < nattr; i++) pa[i] = make_plane(v0.a[i], v1.a[i], v2.a[i], A, B, C);
    if (span_skip == 10) { asm volatile("" : : "r"(pa) : "memory"); return; }   /* the planes made */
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
        if (tex_cur[t] && tex_cur[t]->w > 0 && tex_cur[t]->h > 0 && tex_cur[t]->pix) {
            tex[t] = tex_cur[t];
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
    const bool debug = debug_env > 0 && tl_bands <= 1;
    stat_tris++;
    debug_pixels = debug ? debug_env : 0;

    /* the fast path for this triangle? */
    FastArgs fa;
    bool fast = false;
    if (!blur && !debug && !fast_disabled && classify_fast(p)) {
        fa.has_tex = use_tex[0];
        fa.has_tex1 = false; fa.tex1 = nullptr; fa.pu1 = fa.pv1 = Plane{ 0, 0, 0 }; fa.su1 = fa.sv1 = 0; fa.u1max = fa.v1max = -1; fa.u1min = fa.v1min = 0; fa.fv = nullptr;
        if (!fa.has_tex || tex[0]) {
            fa.A = A; fa.B = B; fa.C = C; fa.pd = pd; fa.piw = piw;
            fa.tex = tex[0];
            fa.umax = fa.vmax = -1; fa.umin = fa.vmin = 0;
            if (fa.has_tex) {
                fa.pu = pa[p.off_tc[0]]; fa.pv = pa[p.off_tc[0] + 1];
                fa.su = tex_scale[0][0]; fa.sv = tex_scale[0][1];
                const float w0 = 1.f / v0.iw;   /* the clamp limits are the same at every vertex */
                if (p.off_clamp[0][0] >= 0) { fa.umin = 32768; fa.umax = ifloor(v0.a[p.off_clamp[0][0]] * w0 * fa.su); }
                if (p.off_clamp[0][1] >= 0) { fa.vmin = 32768; fa.vmax = ifloor(v0.a[p.off_clamp[0][1]] * w0 * fa.sv); }
            } else { fa.pu = fa.pv = Plane{ 0, 0, 0 }; fa.su = fa.sv = 0; }
            fa.ninputs = p.num_inputs;
            fa.in_alpha = p.in_size == 4;
            for (int m = 0; m < fa.ninputs; m++)
                for (int k = 0; k < 4; k++)
                    fa.pin[m][k] = (k < 3 || fa.in_alpha) ? pa[p.off_in[m] + k] : Plane{ 0, 0, 0 };
            fa.has_fog = p.off_fog >= 0;
            if (fa.has_fog) for (int k = 0; k < 4; k++) fa.pfog[k] = pa[p.off_fog + k];
            fa.tex0a = needs_tex0a;
            fa.zoff = zoff;
            fa.depth_test = depth_test; fa.depth_update = depth_update;
            fa.blend = blend; fa.modulate = st_modulate;
            fast = true;
            stat_fast_tris++;
        }
    }

#ifdef SOFT_NEON
    /* span 2: the two-texture shapes of play take the fast path too (patch_span2.py, 2026-12-04) */
    bool fast2 = false;
    int ck2 = CK_GENERIC, ak2 = AK_GENERIC;
    if (!fast && !blur && !debug && !fast_disabled && neon_enabled && span_version >= 2 && tex[0] && (!use_tex[1] || tex[1])
        && classify_direct2(p, ck2, ak2)) {
        fa.has_tex = true;
        fa.A = A; fa.B = B; fa.C = C; fa.pd = pd; fa.piw = piw;
        fa.tex = tex[0];
        fa.umax = fa.vmax = -1; fa.umin = fa.vmin = 0;
        fa.pu = pa[p.off_tc[0]]; fa.pv = pa[p.off_tc[0] + 1];
        fa.su = tex_scale[0][0]; fa.sv = tex_scale[0][1];
        const float w0 = 1.f / v0.iw;
        if (p.off_clamp[0][0] >= 0) { fa.umin = 32768; fa.umax = ifloor(v0.a[p.off_clamp[0][0]] * w0 * fa.su); }
        if (p.off_clamp[0][1] >= 0) { fa.vmin = 32768; fa.vmax = ifloor(v0.a[p.off_clamp[0][1]] * w0 * fa.sv); }
        fa.has_tex1 = use_tex[1]; fa.tex1 = tex[1];
        fa.u1max = fa.v1max = -1; fa.u1min = fa.v1min = 0;
        if (fa.has_tex1) {
            fa.pu1 = pa[p.off_tc[1]]; fa.pv1 = pa[p.off_tc[1] + 1];
            fa.su1 = tex_scale[1][0]; fa.sv1 = tex_scale[1][1];
            if (p.off_clamp[1][0] >= 0) { fa.u1min = 32768; fa.u1max = ifloor(v0.a[p.off_clamp[1][0]] * w0 * fa.su1); }
            if (p.off_clamp[1][1] >= 0) { fa.v1min = 32768; fa.v1max = ifloor(v0.a[p.off_clamp[1][1]] * w0 * fa.sv1); }
        } else { fa.pu1 = fa.pv1 = Plane{ 0, 0, 0 }; fa.su1 = fa.sv1 = 0; }
        fa.ninputs = p.num_inputs;
        fa.in_alpha = p.in_size == 4;
        for (int m = 0; m < fa.ninputs; m++)
            for (int k = 0; k < 4; k++)
                fa.pin[m][k] = (k < 3 || fa.in_alpha) ? pa[p.off_in[m] + k] : Plane{ 0, 0, 0 };
        fa.has_fog = p.off_fog >= 0;
        if (fa.has_fog) for (int k = 0; k < 4; k++) fa.pfog[k] = pa[p.off_fog + k];
        fa.tex0a = needs_tex0a;
        fa.zoff = zoff;
        fa.depth_test = depth_test; fa.depth_update = depth_update;
        fa.blend = blend; fa.modulate = st_modulate;
        fa.fv = nullptr;
        fast = true; fast2 = true;
        stat_fast_tris++;
    }
    if (span_skip == 9) return;   /* the fast-path arguments filled */
    SpanFn span_fn = nullptr;
    FastVec fvec;
    int sel_ck = CK_GENERIC, sel_ak = AK_GENERIC, sel_filt = 0, sel_filt1 = 0, sel_pl = 0;
    bool sel_mask = false;
    bool call_plain = false, call_atest = false, call_span2 = false;   /* for tl_setup: the same for the whole call */
    if (fast && neon_enabled) {
        const int ck = fast2 ? ck2 : plan.ck, ak = fast2 ? ak2 : plan.ak;
        if (ck != CK_GENERIC) {
            if (span_version >= 2) {
                {
                    const bool lin0 = !fa.has_tex || fa.tex->linear, lin1 = !fa.has_tex1 || fa.tex1->linear;
                    const int filt = fa.has_tex ? (lin0 ? (int)filter_mode : (int)FILTER_NONE) : (int)FILTER_NONE;
                    const int filt1 = fa.has_tex1 ? (lin1 ? (int)filter_mode : (int)FILTER_NONE) : filt;
                    const bool mask = (!fa.has_tex || sampler_masked(*fa.tex)) && (!fa.has_tex1 || sampler_masked(*fa.tex1));
                    make_fastvec(fa, fvec);
                    const bool atest = p.cc.opt_alpha && (p.cc.opt_texture_edge || p.cc.opt_alpha_threshold);
                    const bool plain = fvec.dtest && fvec.dupdate && !fa.blend && !(p.cc.opt_alpha && p.cc.opt_invisible)
                                       && fa.umax < 0 && fa.vmax < 0 && fa.u1max < 0 && fa.v1max < 0;
                    span_fn = pick_span2(ck, ak, fa.has_fog, filt, filt1, mask, plain ? (atest ? 2 : 1) : 0);
                    call_plain = fvec.dtest && fvec.dupdate && !fa.blend && !(p.cc.opt_alpha && p.cc.opt_invisible);
                    call_atest = atest; call_span2 = span_fn != nullptr;
                    if (span_fn) { fa.fv = &fvec; sel_ck = ck; sel_ak = ak; sel_filt = filt; sel_filt1 = filt1; sel_mask = mask; sel_pl = plain ? (atest ? 2 : 1) : 0; }
                    else {   /* once per shader: why not (the log's "-> generic" is classify_fast's word, not this path's) */
                        static int noted = 0;
                        if (noted++ < 8) fprintf(stderr, "[soft] span 2 not taken for shader %016llx:%08x: kinds %d/%d fog %d filters %d/%d mask %d\n",
                                                 (unsigned long long)p.id0, p.id1, ck, ak, (int)fa.has_fog, filt, filt1, (int)mask);
                    }
                }
            }
            if (!span_fn && !fast2) span_fn = pick_span(ck, ak, fa.has_tex, fa.has_fog);
        }
    }
    if (fast2 && !span_fn) { fast = false; stat_fast_tris--; }   /* the generic path, as before */
    const bool direct = span_fn != nullptr;
    if (!tl_setup.valid && span_skip == 0) {   /* the call's first drawn triangle: what holds for the others too */
        tl_setup.valid = true; tl_setup.small = false;
        if (call_span2 && call_plain && !call_atest) {
            const SmallFn sf0 = pick_small(sel_ck, sel_ak, fa.has_fog, sel_filt, sel_filt1, sel_mask);
            if (sf0) {
                tl_setup.small = true; tl_setup.sf = sf0;
                tl_setup.fa = fa; tl_setup.fv = fvec;
                tl_setup.fa.fv = &tl_setup.fv;
                tl_setup.fa.A = tl_setup.fa.B = tl_setup.fa.C = nullptr;   /* this triangle's: not read by the small spans */
            }
        }
    }
#else
    const bool direct = false;
#endif
    PathTimer path_timer(direct ? 0 : (fast ? 1 : 2));

    if (span_skip == 8) return;   /* the setup alone, with the planes and the span choice */
    /* the span of each row: where all three edge functions are >= 0, from the edges themselves
     * (a triangle partly off screen has a bounding box as big as the screen: walking that box
     * was the title screen's whole frame time) */
#ifdef SOFT_NEON
    if (direct && sel_pl == 1 && maxx - minx <= small_max && maxy - miny <= small_max) {
        const SmallFn sf = pick_small(sel_ck, sel_ak, fa.has_fog, sel_filt, sel_filt1, sel_mask);
        if (sf) {
            draw_small(p, fa, sf, v0, v1, v2, A, B, C, pd, zoff, minx, maxx, miny, maxy);
            return;
        }
    }
#endif
    float invA[3];
    for (int k = 0; k < 3; k++) invA[k] = std::fabs(A[k]) > 1e-12f ? 1.f / A[k] : 0.f;
    float e[3], d, iw, av[MAX_ATTR];
    uint32_t *const cbuf = color_buf.data();
    int32_t *const zbuf = depth_buf.data();
    for (int py = miny; py < maxy; py++) {
        if (!row_mine(py)) continue;
        const float yc = (float)py + 0.5f;
        int lo = minx, hi = maxx;   /* pixels [lo, hi) */
        bool empty = false;
        for (int k = 0; k < 3; k++) {
            const float ek = B[k] * yc + C[k];       /* e_k(x) = A_k (px + 0.5) + ek */
            if (invA[k] > 0.f) lo = std::max(lo, iceil(-ek * invA[k] - 0.5f));
            else if (invA[k] < 0.f) hi = std::min(hi, ifloor(-ek * invA[k] - 0.5f) + 1);
            else if (ek < 0.f) { empty = true; break; }
        }
        if (empty) continue;
        /* a pixel wider each side: the exact edge test below decides, the span only skips the box */
        const int x0 = std::max(minx, lo - 1), x1 = std::min(maxx, hi + 1);
        if (x0 >= x1) continue;
        stat_span += (unsigned)(x1 - x0);
        if (fast) {
#ifdef SOFT_NEON
            if (direct)
                span_fn(p, plan, fa, py, x0, x1, cbuf + (size_t)py * fb_w, zbuf + (size_t)py * fb_w);
            else
#endif
            fast_span(p, plan, fa, f, py, x0, x1, cbuf + (size_t)py * fb_w, zbuf + (size_t)py * fb_w);
            continue;
        }
        const float xc = (float)x0 + 0.5f;
        for (int k = 0; k < 3; k++) e[k] = A[k] * xc + B[k] * yc + C[k];
        d = pd.A * xc + pd.B * yc + pd.C + zoff;
        iw = piw.A * xc + piw.B * yc + piw.C;
        for (int i = 0; i < nattr; i++) av[i] = pa[i].A * xc + pa[i].B * yc + pa[i].C;
        uint32_t *crow = cbuf + (size_t)py * fb_w;
        int32_t *zrow = zbuf + (size_t)py * fb_w;
        for (int px = x0; px < x1; px++,
             e[0] += A[0], e[1] += A[1], e[2] += A[2], d += pd.A, iw += piw.A) {
            /* the attributes step with the pixel whatever happens to it */
            if (px > x0) for (int i = 0; i < nattr; i++) av[i] += pa[i].A;
            if (e[0] < 0.f || e[1] < 0.f || e[2] < 0.f) continue;   /* the span's ends are rounded: the exact test decides */
            if (depth_test && !depth_pass(depth_fixed(d), zrow[px])) continue;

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
            if (depth_test && depth_update) zrow[px] = depth_fixed(d);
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

/* ------------------------------------------------------------------ the frame: recorded, then drawn by two threads */

/* the state a draw call was made in */
struct DrawState {
    bool depth_test, depth_update, depth_decal;
    int depth_func;
    float znear, zfar;
    int vp_x, vp_y, vp_w, vp_h, sc_x, sc_y, sc_w, sc_h;
    bool blend, modulate;
    enum FilteringMode filter;
    float noise_scale;
    int frame_count;
    Texture tex[2];          /* copies: the pixels are shared and immutable */
    bool has_tex[2];
};

struct DrawCmd {
    bool clear;              /* a clear_framebuffer instead of triangles */
    bool clear_color, clear_depth;
    DrawState st;
    const ShaderProgram *prg;
    std::vector<float> vbo;
    size_t ntris;
};

/* The recorded calls, in chunks that never move (2026-12-22): the second thread reads call i while the main thread
 * records call i + 1, so the storage must not be reallocated under it (a std::vector's would be). The table of
 * chunks is fixed; a chunk is made once and kept (its calls' vectors keep their capacity, as before). */
enum { CMD_CHUNK_SHIFT = 9, CMD_CHUNK = 1 << CMD_CHUNK_SHIFT, CMD_CHUNKS_MAX = 512 };   /* 262,144 calls */
DrawCmd *cmd_chunks[CMD_CHUNKS_MAX];
size_t cmd_chunks_n = 0;
inline DrawCmd &cmd_at(size_t i) { return cmd_chunks[i >> CMD_CHUNK_SHIFT][i & (CMD_CHUNK - 1)]; }
size_t frame_ncmds = 0;            /* calls recorded (the main thread's count) */
/* what the second thread may read: the calls below this count are complete */
std::atomic<size_t> cmd_published{0};
/* the order the calls are drawn in (2026-12-05): each run of consecutive plain opaque calls (depth test and
 * update, no blend, no decal) sorted near to far by the mean depth of its vertices, so the depth test and the
 * coarse depth reject the hidden before it is shaded; everything else, and the runs' places, stay in the game's
 * order. Tried at the level-1 start, 2026-12-05: no change (164,000 shaded pixels against 165,000: the runs are
 * short or already near to far), so it is off; TUROK_SOFT_SORT=1 turns it on. */
std::vector<uint32_t> frame_order;
int sort_opaque = 0;
static bool cmd_plain_opaque(const DrawCmd &c) {
    return !c.clear && c.st.depth_test && c.st.depth_update && !c.st.blend && !c.st.depth_decal && c.st.depth_func != 2 && c.prg && c.ntris > 0;
}
static float cmd_depth_key(const DrawCmd &c) {
    const int stride = c.prg->num_floats;
    const size_t nv = c.ntris * 3;
    const float *v = c.vbo.data();
    float sum = 0.f;
    for (size_t i = 0; i < nv; i++, v += stride) sum += v[3] > 1e-6f ? v[2] / v[3] : -1.f;
    return sum / (float)nv;
}
static void make_frame_order(void) {
    frame_order.resize(frame_ncmds);
    for (size_t i = 0; i < frame_ncmds; i++) frame_order[i] = (uint32_t)i;
    if (!sort_opaque) return;
    static std::vector<float> keys;
    keys.resize(frame_ncmds);
    size_t i = 0;
    while (i < frame_ncmds) {
        if (!cmd_plain_opaque(cmd_at(i))) { i++; continue; }
        size_t j = i;
        while (j < frame_ncmds && cmd_plain_opaque(cmd_at(j))) { keys[j] = cmd_depth_key(cmd_at(j)); j++; }
        if (j - i > 1) std::sort(frame_order.begin() + i, frame_order.begin() + j, [](uint32_t a, uint32_t b) { return keys[a] < keys[b]; });
        i = j;
    }
}

static void snapshot_state(DrawState &ds) {
    ds.depth_test = st_depth_test; ds.depth_update = st_depth_update; ds.depth_decal = st_depth_decal;
    ds.depth_func = st_depth_func; ds.znear = st_znear; ds.zfar = st_zfar;
    ds.vp_x = vp_x; ds.vp_y = vp_y; ds.vp_w = vp_w; ds.vp_h = vp_h;
    ds.sc_x = sc_x; ds.sc_y = sc_y; ds.sc_w = sc_w; ds.sc_h = sc_h;
    ds.blend = st_blend; ds.modulate = st_modulate; ds.filter = filter_mode;
    ds.noise_scale = noise_scale; ds.frame_count = frame_count;
    for (int t = 0; t < 2; t++) {
        auto it = textures.find(cur_tex[t]);
        ds.has_tex[t] = it != textures.end() && it->second.pix != nullptr;
        if (ds.has_tex[t]) ds.tex[t] = it->second; else ds.tex[t] = Texture();
    }
}

static void load_state(const DrawState &ds) {
    st_depth_test = ds.depth_test; st_depth_update = ds.depth_update; st_depth_decal = ds.depth_decal;
    st_depth_func = ds.depth_func; st_znear = ds.znear; st_zfar = ds.zfar;
    vp_x = ds.vp_x; vp_y = ds.vp_y; vp_w = ds.vp_w; vp_h = ds.vp_h;
    sc_x = ds.sc_x; sc_y = ds.sc_y; sc_w = ds.sc_w; sc_h = ds.sc_h;
    st_blend = ds.blend; st_modulate = ds.modulate; filter_mode = ds.filter;
    noise_scale = ds.noise_scale; frame_count = ds.frame_count;
    for (int t = 0; t < 2; t++) tex_cur[t] = ds.has_tex[t] ? &ds.tex[t] : nullptr;
}

static void draw_cmd(const DrawCmd &c) {
    const ShaderProgram &p = *c.prg;
    const int stride = p.num_floats;
    const int nattr = stride - 4;
    if (nattr < 0 || nattr > MAX_ATTR) return;
    const float *v = c.vbo.data();
    Vtx tri[3];
#ifdef SOFT_NEON
    tl_setup.valid = false;   /* another call: another shader and state */
#endif
    for (size_t t = 0; t < c.ntris; t++) {
        for (int i = 0; i < 3; i++, v += stride) {
            tri[i].x = v[0]; tri[i].y = v[1]; tri[i].z = v[2]; tri[i].w = v[3];
            memcpy(tri[i].a, v + 4, sizeof(float) * nattr);
        }
        draw_one(p, tri);
    }
}

static void clear_rows(bool clear_color, bool clear_depth) {
    for (int py = 0; py < fb_h; py++) {
        if (!row_mine(py)) continue;
        if (clear_color) std::fill(color_buf.begin() + (size_t)py * fb_w, color_buf.begin() + (size_t)(py + 1) * fb_w, pack_rgba(0, 0, 0, 255));
        if (clear_depth) {
            std::fill(depth_buf.begin() + (size_t)py * fb_w, depth_buf.begin() + (size_t)(py + 1) * fb_w, (int32_t)DEPTH_ONE);
            std::fill(zmax_buf.begin() + (size_t)py * zmax_w, zmax_buf.begin() + (size_t)(py + 1) * zmax_w, (int32_t)DEPTH_ONE);
        }
    }
}

struct BandStats { unsigned tris, pixels, span, fast_tris; unsigned px[3], us[3]; };

/* one recorded call, this thread's rows of it (the calls in the game's order, or sorted: frame_order) */
static bool session_sorted = false;   /* this session's calls are drawn in frame_order (TUROK_SOFT_SORT) */
static inline void run_cmd(size_t i) {
    const DrawCmd &c = cmd_at(session_sorted ? frame_order[i] : i);
    load_state(c.st);
    if (c.clear) clear_rows(c.clear_color, c.clear_depth);
    else draw_cmd(c);
}

/* draw the recorded frame's rows of one band */
static void run_band(int band, int bands, BandStats &out) {
    tl_band = band; tl_bands = bands;
    for (size_t i = 0; i < frame_ncmds; i++) run_cmd(i);
    out.tris = stat_tris; out.pixels = stat_pixels; out.span = stat_span; out.fast_tris = stat_fast_tris;
    for (int k = 0; k < 3; k++) { out.px[k] = stat_px[k]; out.us[k] = stat_us[k]; }
}

/* the worker: one thread for the frame's second band, kept for the program's life and placed on CPU 1
 * (the hybrid library pins the game to CPU 0, and a thread made later inherits that: the first version
 * of this had both threads on one CPU). On CPU 1 it outranks Main_MiSTer, which lives there at nice 0.
 *
 * A session (2026-12-22) is the calls from one execute_frame() to the next. The second thread is started for it
 * (worker_state 1) at its first call, or at its end when it is not streamed, and draws every published call's rows
 * of its band; when it has caught up it sleeps until another call is published or the session is closed. The
 * main thread closes the session in execute_frame(), draws its own band and waits for worker_state 2.
 * No wake-up is lost: the second thread says it is about to sleep (worker_waiting) before it looks at the count
 * and the closed flag once more, under the mutex; the main thread changes those first and looks at
 * worker_waiting after, and signals under the same mutex. */
static pthread_t worker_thread;
static pthread_mutex_t worker_mx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t worker_cv = PTHREAD_COND_INITIALIZER;
static int worker_state = 0;        /* 0 idle, 1 go, 2 done */
static bool worker_up = false;
static BandStats worker_stats;
static std::atomic<bool> session_closed{false};   /* no call will be added to this session */
static std::atomic<bool> worker_waiting{false};
static uint64_t worker_done_us = 0;               /* when the second thread finished the session */
static bool session_started = false;              /* the second thread has been started for this session */
static int stream_enabled = 1;                    /* TUROK_SOFT_STREAM */
static int share_fixed = 0;                       /* TUROK_SOFT_SHARE: the second thread's part of 256, not adjusted */

static void worker_wake(void) {
    if (!worker_waiting.load()) return;
    pthread_mutex_lock(&worker_mx);
    pthread_cond_broadcast(&worker_cv);
    pthread_mutex_unlock(&worker_mx);
}

static void *worker_main(void *) {
    {
        cpu_set_t set;
        CPU_ZERO(&set);
        CPU_SET(1, &set);
        sched_setaffinity(0, sizeof(set), &set);
    }
    for (;;) {
        pthread_mutex_lock(&worker_mx);
        while (worker_state != 1) pthread_cond_wait(&worker_cv, &worker_mx);
        pthread_mutex_unlock(&worker_mx);
        stat_tris = stat_pixels = stat_span = stat_fast_tris = 0;
        for (int k = 0; k < 3; k++) stat_px[k] = stat_us[k] = 0;
        tl_band = 1; tl_bands = 2;
        size_t i = 0;
        for (;;) {
            const size_t n = cmd_published.load();
            while (i < n) run_cmd(i++);
            if (session_closed.load()) {
                if (i == cmd_published.load()) break;
                continue;
            }
            worker_waiting.store(true);
            pthread_mutex_lock(&worker_mx);
            while (i == cmd_published.load() && !session_closed.load()) pthread_cond_wait(&worker_cv, &worker_mx);
            pthread_mutex_unlock(&worker_mx);
            worker_waiting.store(false);
        }
        worker_stats.tris = stat_tris; worker_stats.pixels = stat_pixels; worker_stats.span = stat_span; worker_stats.fast_tris = stat_fast_tris;
        for (int k = 0; k < 3; k++) { worker_stats.px[k] = stat_px[k]; worker_stats.us[k] = stat_us[k]; }
        worker_done_us = now_us();
        pthread_mutex_lock(&worker_mx);
        worker_state = 2;
        pthread_cond_broadcast(&worker_cv);
        pthread_mutex_unlock(&worker_mx);
    }
    return nullptr;
}

/* the second thread started for this session (the rows' owners settled first: it reads them from now on) */
static void start_session(void) {
    make_row_owner(fb_h);
    session_started = true;
    pthread_mutex_lock(&worker_mx);
    worker_state = 1;
    pthread_cond_broadcast(&worker_cv);
    pthread_mutex_unlock(&worker_mx);
}

static void worker_start_once(void) {
    if (worker_up || threads_wanted <= 1) return;
    worker_up = pthread_create(&worker_thread, nullptr, worker_main, nullptr) == 0;
    if (!worker_up) fprintf(stderr, "[soft] no worker thread: one thread\n");
}

static uint64_t raster_us_frame = 0, raster_us_last = 0;   /* the rasterization's wall time (both threads), per frame */
static void execute_frame(void) {
    if (frame_ncmds == 0) return;
    const uint64_t t_raster0 = now_us();
    DrawState saved;
    snapshot_state(saved);
    BandStats mine = {};
    if (worker_up && fb_h <= MAX_ROWS) {
        if (!session_started) {   /* not streamed: the second thread starts now, with every call there */
            session_sorted = sort_opaque != 0;
            if (session_sorted) make_frame_order();
            start_session();
        }
        session_closed.store(true);
        worker_wake();
        run_band(0, 2, mine);
        const uint64_t main_done_us = now_us();
        pthread_mutex_lock(&worker_mx);
        while (worker_state != 2) pthread_cond_wait(&worker_cv, &worker_mx);
        worker_state = 0;
        pthread_mutex_unlock(&worker_mx);
        stat_pixels += worker_stats.pixels; stat_span += worker_stats.span;   /* the triangles are counted by both: keep the main thread's */
        for (int k = 0; k < 3; k++) { stat_px[k] += worker_stats.px[k]; stat_us[k] += worker_stats.us[k]; }
        /* the second thread's part of the stripes, for the next session: a little more when it finished well
         * before the main thread, a little less when the main thread had to wait for it */
        if (stream_enabled && !share_fixed && frame_ncmds > 64) {
            const int64_t late = (int64_t)worker_done_us - (int64_t)main_done_us;
            if (late > 1500 && band_share > 96) band_share -= 2;
            else if (late < -1500 && band_share < 216) band_share += 2;
        }
    } else {
        session_sorted = sort_opaque != 0;
        if (session_sorted) make_frame_order();
        run_band(0, 1, mine);
    }
    tl_band = 0; tl_bands = 1;
    load_state(saved);
    for (int t = 0; t < 2; t++) tex_cur[t] = nullptr;
    /* the second thread is idle again: the next session starts empty */
    frame_ncmds = 0;
    cmd_published.store(0);
    session_closed.store(false);
    session_started = false;
    session_sorted = false;
    raster_us_frame += now_us() - t_raster0;
}

/* the next call's slot, to be filled and then published with commit_cmd() */
static DrawCmd &next_cmd(void) {
    if (frame_ncmds == cmd_chunks_n * CMD_CHUNK) {
        if (cmd_chunks_n == CMD_CHUNKS_MAX) execute_frame();   /* the table is full: what is recorded is drawn now */
        else cmd_chunks[cmd_chunks_n++] = new DrawCmd[CMD_CHUNK];
    }
    DrawCmd &c = cmd_at(frame_ncmds);
    c.clear = false; c.clear_color = c.clear_depth = false;
    c.prg = nullptr; c.ntris = 0;
    return c;
}

/* the slot is complete: the second thread may draw it (and is started for the session at its first call) */
static void commit_cmd(void) {
    cmd_published.store(++frame_ncmds);
    if (!worker_up || !stream_enabled || sort_opaque || fb_h > MAX_ROWS) return;
    if (!session_started) start_session();
    else worker_wake();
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
    {   /* once per shader: what it is and whether the fast path takes it (TUROK_SOFT_LOG=0 silences it) */
        const char *e = getenv("TUROK_SOFT_LOG");
        if (!(e && atoi(e) == 0)) {
            const bool fast = classify_fast(prg);
            Frag dummy; CombPlan dp; make_plan(prg, dummy, dp);
            fprintf(stderr, "[soft] shader %016llx:%08x c0=%d,%d,%d,%d a0=%d,%d,%d,%d c1=%d,%d,%d,%d a1=%d,%d,%d,%d single=%d%d mul=%d%d mix=%d%d same=%d%d"
                    " tex=%d%d inputs=%d alpha=%d fog=%d 2cyc=%d edge=%d thr=%d noise=%d gray=%d blur=%d clamp=%d%d -> %s\n",
                    (unsigned long long)shader_id0, shader_id1,
                    cc.c[0][0][0], cc.c[0][0][1], cc.c[0][0][2], cc.c[0][0][3], cc.c[0][1][0], cc.c[0][1][1], cc.c[0][1][2], cc.c[0][1][3],
                    cc.c[1][0][0], cc.c[1][0][1], cc.c[1][0][2], cc.c[1][0][3], cc.c[1][1][0], cc.c[1][1][1], cc.c[1][1][2], cc.c[1][1][3],
                    cc.do_single[0][0], cc.do_single[0][1], cc.do_multiply[0][0], cc.do_multiply[0][1], cc.do_mix[0][0], cc.do_mix[0][1],
                    cc.color_alpha_same[0], cc.color_alpha_same[1],
                    cc.used_textures[0], cc.used_textures[1], cc.num_inputs, cc.opt_alpha, cc.opt_fog, cc.opt_2cyc, cc.opt_texture_edge,
                    cc.opt_alpha_threshold, cc.opt_noise, cc.opt_grayscale, cc.opt_blur, cc.clamp[0][0] != 0, cc.clamp[0][1] != 0,
                    fast ? (dp.ck != CK_GENERIC ? "fast, direct" : "fast, shade()") : "generic");
        }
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

void soft_clear_shaders(void) { execute_frame(); shader_pool.clear(); cur_prg = nullptr; }

uint32_t soft_new_texture(void) {
    const uint32_t id = next_texture_id++;
    textures[id];
    return id;
}

void soft_delete_texture(uint32_t id) { textures.erase(id); }   /* a recorded call keeps its copy */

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
    /* a new pixel vector every time: the recorded draw calls of this frame keep the old one */
    auto px = std::make_shared<std::vector<uint32_t>>((size_t)width * height);
    memcpy(px->data(), rgba32_buf, (size_t)width * height * 4);
    t.px = px;
    t.pix = px->data();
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
    if (!cur_prg || buf_vbo_num_tris == 0) return;
    DrawCmd &c = next_cmd();
    snapshot_state(c.st);
    c.prg = cur_prg;
    c.ntris = buf_vbo_num_tris;
    c.vbo.assign(buf_vbo, buf_vbo + buf_vbo_len);
    commit_cmd();
}

void resize_frame(int w, int h) {
    if (w <= 0 || h <= 0) return;
    if (w == fb_w && h == fb_h && !color_buf.empty()) return;
    execute_frame();
    fb_w = w; fb_h = h;
    color_buf.assign((size_t)w * h, pack_rgba(0, 0, 0, 255));
    depth_buf.assign((size_t)w * h + 16, (int32_t)DEPTH_ONE);   /* 16 of slack: span 2 tests a block's depths at once */
    zmax_w = (w + 15) / 16;
    zmax_buf.assign((size_t)zmax_w * h, (int32_t)DEPTH_ONE);
    vp_x = 0; vp_y = 0; vp_w = w; vp_h = h;
    sc_x = 0; sc_y = 0; sc_w = w; sc_h = h;
}

void soft_init(void) {
    { const char *e = getenv("TUROK_SOFT_DEBUGPIX"); debug_env = e ? atoi(e) : 0; }
    { const char *e = getenv("TUROK_SOFT_BLUR"); blur_enabled = e && atoi(e) != 0; }
    { const char *e = getenv("TUROK_SOFT_FAST"); fast_disabled = e && atoi(e) == 0; }
    { const char *e = getenv("TUROK_SOFT_THREADS"); if (e && *e) threads_wanted = atoi(e); }
    { const char *e = getenv("TUROK_SOFT_NEON"); if (e && *e) neon_enabled = atoi(e) != 0; }
    { const char *e = getenv("TUROK_SOFT_SPAN"); if (e && *e) span_version = atoi(e); }
    { const char *e = getenv("TUROK_SOFT_PATHS"); path_timing = e && atoi(e) != 0; }
    { const char *e = getenv("TUROK_SOFT_SKIP"); if (e && *e) span_skip = atoi(e); }
    { const char *e = getenv("TUROK_SOFT_SMALL"); if (e && *e) small_max = atoi(e); }
    { const char *e = getenv("TUROK_SOFT_OCCLUDE"); if (e && *e) occlude = atoi(e); }
    { const char *e = getenv("TUROK_SOFT_SORT"); if (e && *e) sort_opaque = atoi(e); }
    { const char *e = getenv("TUROK_SOFT_STRIPE"); if (e && *e) stripe_shift = atoi(e); }
    { const char *e = getenv("TUROK_SOFT_STREAM"); if (e && *e) stream_enabled = atoi(e) != 0; }
    { const char *e = getenv("TUROK_SOFT_SHARE"); if (e && *e) { share_fixed = 1; band_share = std::min(240, std::max(16, atoi(e))); } }
    worker_start_once();
    resize_frame(fb_w, fb_h);
    fprintf(stderr, "[soft] software rasterizer %dx%d (integer pixel path%s, %d thread%s)\n", fb_w, fb_h,
#ifdef SOFT_NEON
            neon_enabled ? (span_version >= 2 ? ", NEON spans v2" : ", NEON spans") : ", no NEON",
#else
            "",
#endif
            worker_up ? 2 : 1, worker_up ? (stream_enabled ? "s, the second on CPU 1 from the frame's first call" : "s, the second on CPU 1") : "");
}

void soft_on_resize(void) {}

void soft_start_frame(void) {
    execute_frame();   /* in case a frame was recorded and never ended */
    frame_count++;
    last_tris = stat_tris; last_pixels = stat_pixels; last_uploads = stat_uploads; last_span = stat_span; last_fast_tris = stat_fast_tris;
    raster_us_last = raster_us_frame; raster_us_frame = 0;
    stat_tris = stat_pixels = stat_uploads = stat_span = stat_fast_tris = 0;
    for (int k = 0; k < 3; k++) { last_px[k] = stat_px[k]; last_us[k] = stat_us[k]; stat_px[k] = stat_us[k] = 0; }
}

void soft_end_frame(void) { execute_frame(); }
void soft_finish_render(void) { execute_frame(); }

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
    DrawCmd &c = next_cmd();
    c.clear = true; c.clear_color = clear_color; c.clear_depth = clear_depth;
    commit_cmd();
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
    execute_frame();   /* whatever is still recorded is drawn before the frame is read */
    if (width) *width = fb_w;
    if (height) *height = fb_h;
    return color_buf.data();
}

extern "C" void gfx_soft_present_rgb565(uint16_t *dst, int pitch) {
    execute_frame();
    const uint32_t *const cbuf = color_buf.data();
    for (int y = 0; y < fb_h; y++) {
        const uint32_t *src = cbuf + (size_t)y * fb_w;
        uint16_t *d = (uint16_t *)((uint8_t *)dst + (size_t)y * pitch);
        int x = 0;
#ifdef SOFT_NEON
        /* eight pixels a step (2026-12-05): the bytes deinterleaved, r and b to 5 bits, g to 6, packed */
        for (; x + 8 <= fb_w; x += 8) {
            const uint8x8x4_t px = vld4_u8((const uint8_t *)(src + x));
            const uint16x8_t r = vshlq_n_u16(vshrq_n_u16(vmovl_u8(px.val[0]), 3), 11);
            const uint16x8_t g = vshlq_n_u16(vshrq_n_u16(vmovl_u8(px.val[1]), 2), 5);
            const uint16x8_t b = vshrq_n_u16(vmovl_u8(px.val[2]), 3);
            vst1q_u16(d + x, vorrq_u16(vorrq_u16(r, g), b));
        }
#endif
        for (; x < fb_w; x++) {
            const uint32_t p = src[x];
            d[x] = (uint16_t)(((p & 0xF8) << 8) | (((p >> 8) & 0xFC) << 3) | ((p >> 16) & 0xF8) >> 3);
        }
    }
}

extern "C" int gfx_soft_save_ppm(const char *path) {
    execute_frame();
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
extern "C" void gfx_soft_stat_paths(unsigned px[3], unsigned us[3]) { for (int k = 0; k < 3; k++) { px[k] = last_px[k]; us[k] = last_us[k]; } }
extern "C" unsigned gfx_soft_stat_fast(void) { return last_fast_tris; }
extern "C" unsigned gfx_soft_stat_raster_us(void) { return (unsigned)raster_us_last; }   /* the last frame's rasterization, wall microseconds */

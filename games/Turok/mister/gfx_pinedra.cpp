/* gfx_pinedra.cpp — Fast3D rendering backend for the Pinedra GPU core on the MiSTer (Turok: Dinosaur Hunter).
 *
 * Pinedra is a fixed-function GPU core with an OpenGL 1.4 driver on the ARM: no shaders, two texture units
 * with GL_COMBINE (REPLACE, MODULATE, ADD, ADD_SIGNED, INTERPOLATE, SUBTRACT; sources TEXTURE (the unit's own),
 * CONSTANT (one color a stage), PRIMARY_COLOR, PREVIOUS), alpha test, blending, 24-bit depth, fog. A draw
 * call costs the driver about 10 us, so the backend batches: consecutive Fast3D batches with the same GL
 * state go out as one glDrawArrays from one interleaved vertex array (sdk/docs/02-the-gpu.md, 09-emulators.md).
 *
 * The N64 color combiner (two cycles of (a - b) * c + d, separately for RGB and alpha) is mapped onto the two
 * GL_COMBINE stages by a planner instead of a table of known shapes:
 *  1. Per vertex, the combiner is evaluated on the CPU with each texel replaced by 0 and 1 (the corners). A
 *     combiner is multilinear in the texels, so the corners give its exact polynomial
 *        result = c00 + cX * X + cY * Y + cXY * X * Y
 *     (X, Y: the texels of texture units 0 and 1), whose coefficients are the per-vertex values without a
 *     texel in them: shade, primitive and environment colors, LOD fraction, folded together on the CPU.
 *  2. Per batch, the coefficients are classified (zero, one, constant over the batch, gray, sign); the class
 *     picks a plan from the shader's cache, or the planner makes one: it tries the stage templates for that
 *     polynomial shape (REPLACE / MODULATE / ADD / INTERPOLATE, in stage 0 or 1, or both), and fits the values
 *     the template needs into the per-vertex primary color (one RGB, one alpha) and the two stage constants.
 *  3. Fog (the N64 blender's mix with the fog color by the per-vertex fog factor) is, best first: a last
 *     INTERPOLATE stage (stage 1, the factor in the primary alpha); folded into the coefficients (when nothing
 *     is textured, or the values still fit); GL fog by the fog coordinate (exact, but the driver's slower exact
 *     path, gl_fast.c fast_mode). The fog by eye z would not match: the N64's factor is linear in z/w.
 *  4. What does not fit two stages is approximated, and logged once per shader and plan (TUROK_PND_LOG):
 *     a second texture blended in by a factor is folded into the first (cX + cY: the mip-level blend of the
 *     level geometry), a value that varies but needs a constant takes the batch's average.
 * Texture formats: Fast3D hands RGBA32 (gfx_pc converts); uploaded as GL_RGBA with a non-mipmap filter set
 * first (the driver's one-pass upload). Not done: the N64's per-tile clamp smaller than the texture (the
 * texture edge is used), noise dithering (plain blending), grayscale, blur, three-point filtering (bilinear),
 * framebuffer effects (off in this port).
 * Speed (2026-12-08, after the SS1's first run: 78 ms a frame of repacking at level 1's start): the per-vertex
 * work (steps 1, 2 and the values) runs in four-lane vectors (NEON on the MiSTer) straight from Fast3D's floats,
 * the same numbers to the bit as the scalar code it replaced (draw_range; PINEDRA.md "Speed").
 *
 * MiSTer port, 2026-12-07 (WindyCityJess, written with AI assistance). GPL-2.0-or-later like the rest of
 * port/fast3d. */
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#define GL_GLEXT_PROTOTYPES 1
#endif
#include <GL/gl.h>
#include <GL/glext.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <ctime>
#include <vector>
#include <map>
#include <unordered_map>
#include <utility>

#include "gfx_rendering_api.h"
#include "gfx_cc.h"
#include "gfx_pinedra.h"

/* PR/gbi.h's values (the backend does not include the N64 headers, so the PC test builds it alone) */
#ifndef G_TX_MIRROR
#define G_TX_MIRROR 0x1
#define G_TX_CLAMP 0x2
#endif
#ifndef ZMODE_OPA
#define ZMODE_OPA 0
#define ZMODE_INTER 0x400
#define ZMODE_XLU 0x800
#define ZMODE_DEC 0xc00
#endif

namespace {

/* ------------------------------------------------------------------ GL entry points beyond 1.1 */

#ifdef _WIN32
PFNGLACTIVETEXTUREPROC p_glActiveTexture;
PFNGLCLIENTACTIVETEXTUREPROC p_glClientActiveTexture;
PFNGLFOGCOORDPOINTERPROC p_glFogCoordPointer;
void load_gl_procs(void) {
    p_glActiveTexture = (PFNGLACTIVETEXTUREPROC)wglGetProcAddress("glActiveTexture");
    if (!p_glActiveTexture) p_glActiveTexture = (PFNGLACTIVETEXTUREPROC)wglGetProcAddress("glActiveTextureARB");
    p_glClientActiveTexture = (PFNGLCLIENTACTIVETEXTUREPROC)wglGetProcAddress("glClientActiveTexture");
    if (!p_glClientActiveTexture) p_glClientActiveTexture = (PFNGLCLIENTACTIVETEXTUREPROC)wglGetProcAddress("glClientActiveTextureARB");
    p_glFogCoordPointer = (PFNGLFOGCOORDPOINTERPROC)wglGetProcAddress("glFogCoordPointer");
    if (!p_glFogCoordPointer) p_glFogCoordPointer = (PFNGLFOGCOORDPOINTERPROC)wglGetProcAddress("glFogCoordPointerEXT");
}
#else
/* the Pinedra driver (libGL.so.1) exports them by name (sdk/docs/gl-functions.md) */
#define p_glActiveTexture glActiveTexture
#define p_glClientActiveTexture glClientActiveTexture
#define p_glFogCoordPointer glFogCoordPointer
void load_gl_procs(void) {}
#endif

/* ------------------------------------------------------------------ settings and statistics */

int log_plans = 1;          /* TUROK_PND_LOG: one line per shader and plan (0: none) */
int allow_fogcoord = 1;     /* TUROK_PND_FOGCOORD: GL fog by fog coordinate for fog that fits no stage */
int allow_merge = 1;        /* TUROK_PND_MERGE: consecutive batches with the same state in one draw */
int stats_on = 0;           /* TUROK_PND_STATS: the repack timed (a clock read a batch) */
int prefer_exact = 0;       /* TUROK_PND_EXACT: fog by fog coordinate (exact, slower path) before per-vertex products */
enum FilteringMode filter_mode = FILTER_LINEAR;
int win_w = 640, win_h = 480;

GfxPinedraStats st_cur, st_last;
long long prep_ns_acc = 0, gl_ns_acc = 0;   /* the backend's own work; the GL calls (flush_pending) */

long long now_ns(void) {
#ifdef _WIN32
    static LARGE_INTEGER f; LARGE_INTEGER c;
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (long long)((double)c.QuadPart * 1e9 / (double)f.QuadPart);
#else
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000000000LL + ts.tv_nsec;
#endif
}

/* ------------------------------------------------------------------ textures */

struct Texture {
    int w = 0, h = 0;
    bool linear = false;            /* wanted (set_sampler_parameters) */
    uint32_t cms = 0, cmt = 0;
    GLint app_min = -1, app_ws = -1, app_wt = -1;   /* applied to the GL object */
};
std::unordered_map<GLuint, Texture> textures;
GLuint tile_tex[2] = { 0, 0 };     /* Fast3D's tiles 0 and 1: the textures selected */
int active_tile = 0;
GLuint white_tex = 0;

/* ------------------------------------------------------------------ the plan: GL state of the combiner */

enum { CH_RGB = 0, CH_A = 1 };
enum { C00 = 0, CX = 1, CY = 2, CXY = 3 };

/* the values a plan puts into the primary color and the stage constants, from the polynomial's coefficients */
enum Recipe : uint8_t {
    R_NONE, R_C00, R_CX, R_CY, R_CXY, R_C00_CX, R_C00_CY, R_NEG_C00, R_C00_HALF, R_W, R_M_X, R_M_XY,
    R_ONE, R_ZERO, R_FOGC, R_FOGF,
};
const char *const recipe_name[] = { "-", "c00", "cX", "cY", "cXY", "c00+cX", "c00+cY", "-c00", "c00+.5",
                                    "cX/(1-cY)", "c00/(1-cX)", "m", "1", "0", "fogcol", "fog" };

/* value slots: primary RGB, primary alpha, stage 0's constant RGB / alpha, stage 1's */
enum { S_PRGB = 0, S_PA, S_K0RGB, S_K0A, S_K1RGB, S_K1A, S_COUNT };

enum ArgKind : uint8_t { A_TEX, A_PREV, A_VAL };
struct Arg { uint8_t kind = A_TEX, val = 0; bool inv = false; };
struct Op {                       /* one channel of one stage; fn 0: pass (stage 0: the primary, stage 1: previous) */
    GLenum fn = 0;
    Arg a[3];
    int n = 0;
};
struct ValReq { uint8_t ch, recipe; };      /* a template's value: channel and recipe */
struct ChanProg {                 /* a template for one channel */
    const char *name;
    Op st[2];
    ValReq v[3];
    int nv;
};

struct StageEnv {                 /* the glTexEnv state of one stage */
    GLint fn_rgb = GL_REPLACE, fn_a = GL_REPLACE;
    GLint src_rgb[3] = { GL_PRIMARY_COLOR, GL_PRIMARY_COLOR, GL_PRIMARY_COLOR }, op_rgb[3] = { GL_SRC_COLOR, GL_SRC_COLOR, GL_SRC_COLOR };
    GLint src_a[3] = { GL_PRIMARY_COLOR, GL_PRIMARY_COLOR, GL_PRIMARY_COLOR }, op_a[3] = { GL_SRC_ALPHA, GL_SRC_ALPHA, GL_SRC_ALPHA };
};

struct SlotVal { uint8_t ch = 0, recipe = R_NONE; bool used = false, demoted = false; };

struct Plan {
    bool valid = false;
    int quality = 99;             /* 0 exact; 1 exact with the fog coordinate; 2-3 the second texture folded; 4+ approximated */
    uint8_t mapping = 0;          /* 0: texture 0 on unit 0; 1: texture 1 on unit 0 */
    uint8_t variant = 0;          /* 0 as is; 1 the second texture folded into the first */
    uint8_t fogmode = 0;          /* 0 none, 1 stage, 2 folded, 3 fog coordinate */
    bool notex = false;           /* no stage: the primary color is the fragment */
    bool unit_on[2] = { false, false };
    int8_t unit_tex[2] = { -1, -1 };          /* the Fast3D texture (0/1) on the unit, -1 white */
    StageEnv env[2];
    SlotVal slot[S_COUNT];
    const char *rgb_name = "", *a_name = "";
    int8_t slot_form[S_COUNT] = { -1, -1, -1, -1, -1, -1 };   /* a slot's value as a plain copy (FM_*), -1 computed */
    bool fast_emit = false;       /* every used slot a copy: no per-vertex combiner on the CPU */
};

/* the forms of a value that need no evaluation of the combiner: >= 0 a vertex input copied (0..6 its RGB,
 * 8..14 its alpha), or one of these */
enum : int8_t { FM_GENERIC = -1, FM_ZERO = -2, FM_ONE = -3, FM_FOGF = -4, FM_FOGC = -5 };

/* the combiner a vertex, four lanes at once (R, G, B and alpha; 2026-12-08): the table slots of its items */
enum { T_ZERO = 0, T_ONE = 1, T_NOISE = 2, T_LOD = 3, T_IN = 4, T_TX0 = 11, T_TX1 = 12, T_COMB = 13, T_COUNT = 14 };
struct CoefOp { uint8_t rgb, a; };  /* an operand: the RGB lanes' slot and the alpha lane's */

} // namespace

/* ------------------------------------------------------------------ four-lane vectors (2026-12-08)
 * NEON on the MiSTer, SSE on the PC, plain floats elsewhere. Only operations IEEE single precision rounds
 * exactly like the scalar code they replace (add, sub, mul, abs, min, max, select), so the values are the
 * scalar code's to the bit (no division, no reciprocal estimate; NEON flushes denormals, which the 8-bit
 * inputs and their products never make). */
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
#include <arm_neon.h>
typedef float32x4_t v4;
typedef uint32x4_t m4;
static inline v4 v_ld(const float *p) { return vld1q_f32(p); }
static inline void v_st(float *p, v4 a) { vst1q_f32(p, a); }
static inline v4 v_dup(float x) { return vdupq_n_f32(x); }
static inline v4 v_add(v4 a, v4 b) { return vaddq_f32(a, b); }
static inline v4 v_sub(v4 a, v4 b) { return vsubq_f32(a, b); }
static inline v4 v_mul(v4 a, v4 b) { return vmulq_f32(a, b); }
static inline v4 v_min(v4 a, v4 b) { return vminq_f32(a, b); }
static inline v4 v_max(v4 a, v4 b) { return vmaxq_f32(a, b); }
static inline v4 v_abd(v4 a, v4 b) { return vabdq_f32(a, b); }
static inline v4 v_sel(m4 m, v4 a, v4 b) { return vbslq_f32(m, a, b); }      /* m ? a : b */
static inline m4 m_lanes(bool l0, bool l1, bool l2, bool l3) {
    const uint32_t t[4] = { l0 ? ~0u : 0u, l1 ? ~0u : 0u, l2 ? ~0u : 0u, l3 ? ~0u : 0u }; return vld1q_u32(t);
}
static inline v4 v_rot1(v4 a) { return vextq_f32(a, a, 1); }                  /* lanes 1, 2, 3, 0 */
static inline void v_rgba8(uint8_t *dst, v4 a) {                               /* to_u8 of each lane */
    a = vminq_f32(vmaxq_f32(a, vdupq_n_f32(0.f)), vdupq_n_f32(1.f));
    a = vaddq_f32(vmulq_f32(a, vdupq_n_f32(255.f)), vdupq_n_f32(0.5f));
    const uint16x4_t h = vmovn_u32(vcvtq_u32_f32(a));
    const uint8x8_t b = vmovn_u16(vcombine_u16(h, h));
    vst1_lane_u32((uint32_t *)(void *)dst, vreinterpret_u32_u8(b), 0);
}
#elif defined(__SSE2__) || defined(_M_X64) || defined(_M_AMD64)
#include <emmintrin.h>
typedef __m128 v4;
typedef __m128 m4;
static inline v4 v_ld(const float *p) { return _mm_loadu_ps(p); }
static inline void v_st(float *p, v4 a) { _mm_storeu_ps(p, a); }
static inline v4 v_dup(float x) { return _mm_set1_ps(x); }
static inline v4 v_add(v4 a, v4 b) { return _mm_add_ps(a, b); }
static inline v4 v_sub(v4 a, v4 b) { return _mm_sub_ps(a, b); }
static inline v4 v_mul(v4 a, v4 b) { return _mm_mul_ps(a, b); }
static inline v4 v_min(v4 a, v4 b) { return _mm_min_ps(a, b); }               /* a < b ? a : b */
static inline v4 v_max(v4 a, v4 b) { return _mm_max_ps(a, b); }               /* a > b ? a : b */
static inline v4 v_abd(v4 a, v4 b) { return _mm_andnot_ps(_mm_set1_ps(-0.f), _mm_sub_ps(a, b)); }
static inline v4 v_sel(m4 m, v4 a, v4 b) { return _mm_or_ps(_mm_and_ps(m, a), _mm_andnot_ps(m, b)); }
static inline m4 m_lanes(bool l0, bool l1, bool l2, bool l3) {
    return _mm_castsi128_ps(_mm_set_epi32(l3 ? -1 : 0, l2 ? -1 : 0, l1 ? -1 : 0, l0 ? -1 : 0));
}
static inline v4 v_rot1(v4 a) { return _mm_shuffle_ps(a, a, _MM_SHUFFLE(0, 3, 2, 1)); }
static inline void v_rgba8(uint8_t *dst, v4 a) {
    a = _mm_min_ps(_mm_max_ps(a, _mm_setzero_ps()), _mm_set1_ps(1.f));
    a = _mm_add_ps(_mm_mul_ps(a, _mm_set1_ps(255.f)), _mm_set1_ps(0.5f));
    __m128i i = _mm_cvttps_epi32(a);
    i = _mm_packs_epi32(i, i); i = _mm_packus_epi16(i, i);
    const int w = _mm_cvtsi128_si32(i); memcpy(dst, &w, 4);
}
#else
struct v4 { float f[4]; };
struct m4 { bool b[4]; };
static inline v4 v_ld(const float *p) { v4 r; memcpy(r.f, p, 16); return r; }
static inline void v_st(float *p, v4 a) { memcpy(p, a.f, 16); }
static inline v4 v_dup(float x) { v4 r; for (int i = 0; i < 4; i++) r.f[i] = x; return r; }
#define V4_OP(name, expr) static inline v4 name(v4 a, v4 b) { v4 r; for (int i = 0; i < 4; i++) { const float x = a.f[i], y = b.f[i]; r.f[i] = (expr); } return r; }
V4_OP(v_add, x + y) V4_OP(v_sub, x - y) V4_OP(v_mul, x * y) V4_OP(v_min, x < y ? x : y) V4_OP(v_max, x > y ? x : y) V4_OP(v_abd, fabsf(x - y))
#undef V4_OP
static inline v4 v_sel(m4 m, v4 a, v4 b) { v4 r; for (int i = 0; i < 4; i++) r.f[i] = m.b[i] ? a.f[i] : b.f[i]; return r; }
static inline m4 m_lanes(bool l0, bool l1, bool l2, bool l3) { m4 m; m.b[0] = l0; m.b[1] = l1; m.b[2] = l2; m.b[3] = l3; return m; }
static inline v4 v_rot1(v4 a) { v4 r; for (int i = 0; i < 4; i++) r.f[i] = a.f[(i + 1) & 3]; return r; }
static inline void v_rgba8(uint8_t *dst, v4 a) {
    for (int i = 0; i < 4; i++) { const float v = a.f[i]; dst[i] = v <= 0.f ? 0 : (v >= 1.f ? 255 : (uint8_t)(v * 255.f + 0.5f)); }
}
#endif
struct alignas(16) V4F { float f[4]; };        /* a v4 in memory */
static inline v4 v_ldf(const V4F &a) { return v_ld(a.f); }
static inline void v_stf(V4F &a, v4 x) { v_st(a.f, x); }

/* the API's opaque ShaderProgram (gfx_rendering_api.h declares it at file scope) */

struct ShaderProgram {
    uint64_t id0;
    uint32_t id1;
    struct CCFeatures cc;
    int num_floats, num_inputs, in_size;
    int off_tc[2], off_fog, off_in[7];
    bool clamp[2][2];
    bool used_textures[2];
    int ncycles;
    uint8_t item[2][2][4];        /* [cycle][channel][a,b,c,d] */
    bool ch_uses[2][2];           /* [channel][texture] */
    bool rgb_tex_alpha[2];        /* the RGB formula reads texture t's alpha (TEXELnA) rather than its color */
    bool approx_struct;           /* not multilinear in the texels, or both forms of a texel in RGB */
    std::vector<std::pair<uint64_t, Plan>> plans;
    int8_t coef_form[2][4];       /* a texture-space coefficient that is 0, 1 or an input whatever the inputs (FM_*) */
    bool need_coefs;              /* some coefficient must be computed a vertex for the batch's class */
    /* the combiner as four-lane operations (coefs_vec): the operands' table slots, and per component whether its
     * channel reads both textures (else the corner (1,1) is f10 + f01 - f00, as in coefs_rgb / coefs_of) */
    CoefOp cop[2][4];
    bool both_lane[4];
};
namespace {

std::map<std::pair<uint64_t, uint32_t>, ShaderProgram> shader_pool;
ShaderProgram *cur_prg = nullptr;

/* ------------------------------------------------------------------ render state from Fast3D */

bool st_depth_test = false, st_depth_mask = false, st_depth_compare = false, st_depth_prim = false;
uint16_t st_zmode = ZMODE_OPA;
bool st_blend = false, st_modulate = false;
int vp[4] = { 0, 0, 640, 480 }, sc[4] = { 0, 0, 640, 480 };

/* ------------------------------------------------------------------ vertices */

struct PV {                       /* the interleaved array: clip x,y,z,w; color; texcoords of both units; fog */
    float x, y, z, w;
    uint8_t c[4];
    float s0, t0, s1, t1;
    float fog;
};
const int VB_CAP = 98304;
std::vector<PV> vbuf;
int vb_used = 0;
/* TUROK_PND_INDEXED=1 (2026-12-08, a test): glDrawElements with 16-bit indices, each distinct vertex of a batch
 * once; the vertex array then wraps at 65,536 */
int indexed = 0;
const int IB_CAP = 3 * 65536;
std::vector<uint16_t> ibuf;
int ib_used = 0;

/* the GL state of a draw: what must be equal for two batches to join */
struct PndDrawState {
    const Plan *plan;
    GLuint tex[2];
    GLint min_filt[2], wrap_s[2], wrap_t[2];
    float k[2][4];
    float fogc[4];
    uint8_t fog, depth_test, depth_mask, poly_off, blend, blend_mod, alpha_test, color_mask;
    GLenum depth_func, alpha_func;
    float alpha_ref;
    int vp[4], sc[4];
};
PndDrawState pend;
int pend_first = 0, pend_count = 0;

/* the GL state set (to skip redundant calls) */
struct Shadow {
    int active_unit = -1;
    GLuint bound[2] = { 0xffffffffu, 0xffffffffu };
    int tex_on[2] = { -1, -1 };
    StageEnv env[2];
    bool env_valid[2] = { false, false };
    float k[2][4];
    bool k_valid[2] = { false, false };
    int fog = -1, fogarr = -1;
    float fogc[4];
    bool fogc_valid = false;
    int depth_test = -1, depth_mask = -1, poly_off = -1, blend = -1, blend_mod = -1, alpha_test = -1, color_mask = -1;
    GLenum depth_func = 0, alpha_func = 0;
    float alpha_ref = -1.f;
    int vp[4] = { -1, -1, -1, -1 }, sc[4] = { -1, -1, -1, -1 };
} sh;

/* ------------------------------------------------------------------ the combiner on the CPU */

/* one component of a channel at texels (tx0, tx1); val: the items' values (inputs filled in by the caller) */
inline float eval_comp(const ShaderProgram &p, int ch, float *val, float tx0, float tx1) {
    val[SHADER_TEXEL0] = val[SHADER_TEXEL0A] = tx0;
    val[SHADER_TEXEL1] = val[SHADER_TEXEL1A] = tx1;
    float comb = 0.f;
    for (int c = 0; c < p.ncycles; c++) {
        const uint8_t *it = p.item[c][ch];
        val[SHADER_COMBINED] = comb;
        comb = (val[it[0]] - val[it[1]]) * val[it[2]] + val[it[3]];
    }
    return comb;
}

/* the polynomial's coefficients in texture space: [0] constant, [1] texture 0, [2] texture 1, [3] both */
inline void coefs_of(const ShaderProgram &p, int ch, int k, const float (*in)[4], float out[4]) {
    float val[16];
    val[SHADER_0] = 0.f; val[SHADER_1] = 1.f; val[SHADER_NOISE] = 0.5f; val[SHADER_LOD_FRAC] = 1.f;
    const int comp = ch == CH_RGB ? k : 3;
    for (int j = 0; j < 7; j++) val[SHADER_INPUT_1 + j] = j < p.num_inputs ? in[j][comp] : 0.f;
    const bool u0 = p.ch_uses[ch][0], u1 = p.ch_uses[ch][1];
    const float f00 = eval_comp(p, ch, val, 0.f, 0.f);
    const float f10 = u0 ? eval_comp(p, ch, val, 1.f, 0.f) : f00;
    const float f01 = u1 ? eval_comp(p, ch, val, 0.f, 1.f) : f00;
    const float f11 = (u0 && u1) ? eval_comp(p, ch, val, 1.f, 1.f) : f10 + f01 - f00;
    out[0] = f00; out[1] = f10 - f00; out[2] = f01 - f00; out[3] = f11 - f10 - f01 + f00;
}

/* the RGB channel's coefficients for the three components at once (the same items for each) */
inline void coefs_rgb(const ShaderProgram &p, const float (*in)[4], float out[4][3]) {
    float val[16][3];
    for (int k = 0; k < 3; k++) {
        val[SHADER_0][k] = 0.f; val[SHADER_1][k] = 1.f; val[SHADER_NOISE][k] = 0.5f; val[SHADER_LOD_FRAC][k] = 1.f;
        val[SHADER_COMBINED][k] = 0.f;
    }
    for (int j = 0; j < 7; j++) for (int k = 0; k < 3; k++) val[SHADER_INPUT_1 + j][k] = j < p.num_inputs ? in[j][k] : 0.f;
    const bool u0 = p.ch_uses[CH_RGB][0], u1 = p.ch_uses[CH_RGB][1];
    float f[4][3] = {};           /* the corners (0,0), (1,0), (0,1), (1,1) */
    const float cx[4] = { 0.f, 1.f, 0.f, 1.f }, cy[4] = { 0.f, 0.f, 1.f, 1.f };
    for (int q = 0; q < 4; q++) {
        if ((q == 1 && !u0) || (q == 2 && !u1) || (q == 3 && !(u0 && u1))) continue;
        for (int k = 0; k < 3; k++) {
            val[SHADER_TEXEL0][k] = val[SHADER_TEXEL0A][k] = cx[q];
            val[SHADER_TEXEL1][k] = val[SHADER_TEXEL1A][k] = cy[q];
        }
        float comb[3] = { 0.f, 0.f, 0.f };
        for (int c = 0; c < p.ncycles; c++) {
            const uint8_t *it = p.item[c][CH_RGB];
            for (int k = 0; k < 3; k++) val[SHADER_COMBINED][k] = comb[k];
            for (int k = 0; k < 3; k++) comb[k] = (val[it[0]][k] - val[it[1]][k]) * val[it[2]][k] + val[it[3]][k];
        }
        for (int k = 0; k < 3; k++) f[q][k] = comb[k];
    }
    for (int k = 0; k < 3; k++) {
        const float f00 = f[0][k], f10 = u0 ? f[1][k] : f00, f01 = u1 ? f[2][k] : f00;
        const float f11 = (u0 && u1) ? f[3][k] : f10 + f01 - f00;
        out[0][k] = f00; out[1][k] = f10 - f00; out[2][k] = f01 - f00; out[3][k] = f11 - f10 - f01 + f00;
    }
}

/* the exact value at texels (x, y), for the linearity probe */
inline float eval_at(const ShaderProgram &p, int ch, int k, const float (*in)[4], float x, float y) {
    float val[16];
    val[SHADER_0] = 0.f; val[SHADER_1] = 1.f; val[SHADER_NOISE] = 0.5f; val[SHADER_LOD_FRAC] = 1.f;
    const int comp = ch == CH_RGB ? k : 3;
    for (int j = 0; j < 7; j++) val[SHADER_INPUT_1 + j] = j < p.num_inputs ? in[j][comp] : 0.f;
    return eval_comp(p, ch, val, x, y);
}

/* ------------------------------------------------------------------ per-batch working arrays */

const float EPS = 1.f / 512.f;
struct VtxWork {
    float tc[2][2];
    float fogc[3], fogf;
    float in[7][4];
    float co[2][4][3];            /* texture-space coefficients [channel][coef][component] (alpha: component 0) */
};

struct CoefProps { bool zero, one, cnst, gray, nonneg, nonpos; };
struct BatchProps {
    CoefProps c[2][4];
    bool sumone[2];               /* texture 0's and 1's coefficients add up to 1 (a blend between the two) */
    bool fogc_const, fogc_gray, fogf_const;
    bool t1_dominant;             /* texture 1 weighs more than texture 0 in RGB (which one to keep when one must go) */
};

/* the batch's properties in one pass; coefficients the shader's structure makes 0 are not looked at */
void batch_props(const ShaderProgram &prg, const VtxWork *w, int n, BatchProps &bp) {
    bool live[2][4];
    for (int ch = 0; ch < 2; ch++) {
        const bool u0 = prg.ch_uses[ch][0], u1 = prg.ch_uses[ch][1];
        live[ch][0] = ch == CH_RGB || prg.cc.opt_alpha;
        live[ch][1] = live[ch][0] && u0; live[ch][2] = live[ch][0] && u1; live[ch][3] = live[ch][0] && u0 && u1;
    }
    float mn[2][4][3], mx[2][4][3], gdev[4], sdev[2] = { 0.f, 0.f };
    for (int ch = 0; ch < 2; ch++) for (int c = 0; c < 4; c++) for (int k = 0; k < 3; k++) { mn[ch][c][k] = 1e30f; mx[ch][c][k] = -1e30f; }
    for (int c = 0; c < 4; c++) gdev[c] = 0.f;
    float fmn[4] = { 1e30f, 1e30f, 1e30f, 1e30f }, fmx[4] = { -1e30f, -1e30f, -1e30f, -1e30f }, fgdev = 0.f, s0 = 0.f, s1 = 0.f;
    for (int i = 0; i < n; i++) {
        const VtxWork &v = w[i];
        for (int ch = 0; ch < 2; ch++) {
            const int nk = ch == CH_RGB ? 3 : 1;
            for (int c = 0; c < 4; c++) {
                if (!live[ch][c]) continue;
                const float *x = v.co[ch][c];
                for (int k = 0; k < nk; k++) { mn[ch][c][k] = x[k] < mn[ch][c][k] ? x[k] : mn[ch][c][k]; mx[ch][c][k] = x[k] > mx[ch][c][k] ? x[k] : mx[ch][c][k]; }
                if (nk == 3) { const float g = fabsf(x[0] - x[1]) + fabsf(x[0] - x[2]); gdev[c] = g > gdev[c] ? g : gdev[c]; }
            }
            if (live[ch][1] && live[ch][2])
                for (int k = 0; k < nk; k++) { const float d = fabsf(v.co[ch][1][k] + v.co[ch][2][k] - 1.f); sdev[ch] = d > sdev[ch] ? d : sdev[ch]; }
        }
        if (prg.off_fog >= 0) {
            const float f4[4] = { v.fogc[0], v.fogc[1], v.fogc[2], v.fogf };
            for (int k = 0; k < 4; k++) { fmn[k] = f4[k] < fmn[k] ? f4[k] : fmn[k]; fmx[k] = f4[k] > fmx[k] ? f4[k] : fmx[k]; }
            const float g = fabsf(v.fogc[0] - v.fogc[1]) + fabsf(v.fogc[0] - v.fogc[2]); fgdev = g > fgdev ? g : fgdev;
        }
        if (live[CH_RGB][1] && live[CH_RGB][2])
            for (int k = 0; k < 3; k++) { s0 += fabsf(v.co[CH_RGB][1][k]); s1 += fabsf(v.co[CH_RGB][2][k]); }
    }
    for (int ch = 0; ch < 2; ch++) {
        const int nk = ch == CH_RGB ? 3 : 1;
        for (int c = 0; c < 4; c++) {
            CoefProps &p = bp.c[ch][c];
            if (!live[ch][c]) {
                /* 0 by structure; the alpha of a shader without alpha is 1 */
                const bool one = ch == CH_A && c == 0 && !prg.cc.opt_alpha;
                p = CoefProps{ !one, one, true, true, true, !one };
                continue;
            }
            float lo = 1e30f, hi = -1e30f, spread = 0.f, one_dev = 0.f;
            for (int k = 0; k < nk; k++) {
                lo = mn[ch][c][k] < lo ? mn[ch][c][k] : lo; hi = mx[ch][c][k] > hi ? mx[ch][c][k] : hi;
                const float sp = mx[ch][c][k] - mn[ch][c][k]; spread = sp > spread ? sp : spread;
                const float o = fmaxf(fabsf(mx[ch][c][k] - 1.f), fabsf(mn[ch][c][k] - 1.f)); one_dev = o > one_dev ? o : one_dev;
            }
            p.zero = lo > -EPS && hi < EPS;
            p.one = one_dev < EPS;
            p.cnst = spread < EPS;
            p.gray = nk == 1 || gdev[c] < EPS;
            p.nonneg = lo > -EPS;
            p.nonpos = hi < EPS;
        }
        bp.sumone[ch] = live[ch][1] && live[ch][2] && sdev[ch] < EPS;
    }
    if (prg.off_fog >= 0) {
        float cs = 0.f;
        for (int k = 0; k < 3; k++) cs = fmaxf(cs, fmx[k] - fmn[k]);
        bp.fogc_const = cs < EPS; bp.fogc_gray = fgdev < EPS; bp.fogf_const = fmx[3] - fmn[3] < EPS;
    } else {
        bp.fogc_const = bp.fogc_gray = bp.fogf_const = true;
    }
    bp.t1_dominant = s1 > s0;
}

/* the batch's properties when every coefficient is 0, 1 or an input: from the inputs themselves */
void batch_props_forms(const ShaderProgram &prg, const VtxWork *w, int n, BatchProps &bp) {
    for (int ch = 0; ch < 2; ch++) {
        for (int c = 0; c < 4; c++) {
            CoefProps &p = bp.c[ch][c];
            const bool live = ch == CH_RGB || prg.cc.opt_alpha;
            const int8_t f = live ? prg.coef_form[ch][c] : (c == 0 ? FM_ONE : FM_ZERO);
            if (f == FM_ZERO) { p = CoefProps{ true, false, true, true, true, true }; continue; }
            if (f == FM_ONE) { p = CoefProps{ false, true, true, true, true, false }; continue; }
            const int j = f;
            const int k0 = ch == CH_RGB ? 0 : 3, k1 = ch == CH_RGB ? 3 : 4;
            float lo = 1e30f, hi = -1e30f, gdev = 0.f, spread = 0.f, one_dev = 0.f;
            for (int k = k0; k < k1; k++) {
                float mn = 1e30f, mx = -1e30f;
                for (int i = 0; i < n; i++) { const float v = w[i].in[j][k]; mn = v < mn ? v : mn; mx = v > mx ? v : mx; }
                lo = mn < lo ? mn : lo; hi = mx > hi ? mx : hi;
                spread = fmaxf(spread, mx - mn); one_dev = fmaxf(one_dev, fmaxf(fabsf(mx - 1.f), fabsf(mn - 1.f)));
            }
            if (ch == CH_RGB)
                for (int i = 0; i < n; i++) { const float *v = w[i].in[j]; gdev = fmaxf(gdev, fabsf(v[0] - v[1]) + fabsf(v[0] - v[2])); }
            p.zero = lo > -EPS && hi < EPS; p.one = one_dev < EPS; p.cnst = spread < EPS;
            p.gray = ch == CH_A || gdev < EPS; p.nonneg = lo > -EPS; p.nonpos = hi < EPS;
        }
        bp.sumone[ch] = false;
    }
    if (prg.off_fog >= 0) {
        float fmn[4] = { 1e30f, 1e30f, 1e30f, 1e30f }, fmx[4] = { -1e30f, -1e30f, -1e30f, -1e30f }, fgdev = 0.f;
        for (int i = 0; i < n; i++) {
            const float f4[4] = { w[i].fogc[0], w[i].fogc[1], w[i].fogc[2], w[i].fogf };
            for (int k = 0; k < 4; k++) { fmn[k] = f4[k] < fmn[k] ? f4[k] : fmn[k]; fmx[k] = f4[k] > fmx[k] ? f4[k] : fmx[k]; }
            fgdev = fmaxf(fgdev, fabsf(w[i].fogc[0] - w[i].fogc[1]) + fabsf(w[i].fogc[0] - w[i].fogc[2]));
        }
        float cs = 0.f;
        for (int k = 0; k < 3; k++) cs = fmaxf(cs, fmx[k] - fmn[k]);
        bp.fogc_const = cs < EPS; bp.fogc_gray = fgdev < EPS; bp.fogf_const = fmx[3] - fmn[3] < EPS;
    } else {
        bp.fogc_const = bp.fogc_gray = bp.fogf_const = true;
    }
    bp.t1_dominant = false;
}

uint64_t props_key(const BatchProps &bp) {
    uint64_t k = 0; int b = 0;
    for (int ch = 0; ch < 2; ch++) for (int c = 0; c < 4; c++) {
        const CoefProps &p = bp.c[ch][c];
        k |= (uint64_t)p.zero << b++; k |= (uint64_t)p.one << b++; k |= (uint64_t)p.cnst << b++;
        k |= (uint64_t)p.gray << b++; k |= (uint64_t)p.nonneg << b++; k |= (uint64_t)p.nonpos << b++;
    }
    k |= (uint64_t)bp.sumone[0] << b++; k |= (uint64_t)bp.sumone[1] << b++;
    k |= (uint64_t)bp.fogc_const << b++; k |= (uint64_t)bp.fogc_gray << b++; k |= (uint64_t)bp.fogf_const << b++;
    k |= (uint64_t)bp.t1_dominant << b++;
    return k;
}

/* ------------------------------------------------------------------ the planner */

/* the coefficients' properties in a plan's space (mapping: which texture is X; variant 1: both textures'
 * terms on X, the texture of mapping's unit 0 kept; fold: the fog mixed in, RGB only) */
void plan_props(const BatchProps &bp, int ch, int mapping, int variant, bool fold, CoefProps out[4]) {
    const CoefProps *t = bp.c[ch];
    CoefProps a = t[0], x = mapping ? t[2] : t[1], y = mapping ? t[1] : t[2], xy = t[3];
    if (variant) {
        const CoefProps &o = mapping ? t[2] : t[1], &q = mapping ? t[1] : t[2];
        x.zero = o.zero && q.zero && xy.zero;
        x.one = o.one && q.zero && xy.zero;
        x.cnst = o.cnst && q.cnst && xy.cnst;
        x.gray = o.gray && q.gray && xy.gray;
        x.nonneg = o.nonneg && q.nonneg && xy.nonneg;
        x.nonpos = o.nonpos && q.nonpos && xy.nonpos;
        y = CoefProps{ true, false, true, true, true, true };
        xy = y;
    }
    if (fold && ch == CH_RGB) {
        /* c00' = (1 - f) c00 + f F, the others * (1 - f) */
        const bool fc = bp.fogf_const && bp.fogc_const;
        a.zero = false; a.one = false; a.cnst = a.cnst && fc; a.gray = a.gray && bp.fogc_gray; a.nonpos = false;
        CoefProps *o[3] = { &x, &y, &xy };
        for (CoefProps *p : o) { p->one = false; p->cnst = p->cnst && bp.fogf_const; }
    }
    out[0] = a; out[1] = x; out[2] = y; out[3] = xy;
}

Op op1(GLenum fn, Arg a0) { Op o; o.fn = fn; o.a[0] = a0; o.n = 1; return o; }
Op op2(GLenum fn, Arg a0, Arg a1) { Op o; o.fn = fn; o.a[0] = a0; o.a[1] = a1; o.n = 2; return o; }
Op op3(GLenum fn, Arg a0, Arg a1, Arg a2) { Op o; o.fn = fn; o.a[0] = a0; o.a[1] = a1; o.a[2] = a2; o.n = 3; return o; }
Arg TEX(void) { Arg a; a.kind = A_TEX; return a; }
Arg PREV(void) { Arg a; a.kind = A_PREV; return a; }
Arg VAL(int i) { Arg a; a.kind = A_VAL; a.val = (uint8_t)i; return a; }

/* the templates for one channel whose coefficients are p, best first */
void gen_templates(int ch, const CoefProps p[4], bool sumone, std::vector<ChanProg> &out) {
    out.clear();
    const bool hasX = !p[CX].zero || !p[CXY].zero, hasY = !p[CY].zero || !p[CXY].zero;
    auto add = [&](const char *name, Op s0, Op s1, std::initializer_list<uint8_t> recipes) {
        ChanProg c; c.name = name; c.st[0] = s0; c.st[1] = s1; c.nv = 0;
        for (uint8_t r : recipes) c.v[c.nv++] = ValReq{ (uint8_t)ch, r };
        out.push_back(c);
    };
    const Op pass;
    if (!hasX && !hasY) {
        add("const", op1(GL_REPLACE, VAL(0)), pass, { R_C00 });
        return;
    }
    if (hasX && !hasY) {
        if (p[C00].zero && p[CX].one) add("tex", op1(GL_REPLACE, TEX()), pass, {});
        if (p[C00].zero) add("tex*v", op2(GL_MODULATE, TEX(), VAL(0)), pass, { R_CX });
        if (p[CX].one && p[C00].nonneg) add("tex+v", op2(GL_ADD, TEX(), VAL(0)), pass, { R_C00 });
        if (p[CX].one && p[C00].nonpos) add("tex-v", op2(GL_SUBTRACT, TEX(), VAL(0)), pass, { R_NEG_C00 });
        add("mix(v1,v0,tex)", op3(GL_INTERPOLATE, VAL(0), VAL(1), TEX()), pass, { R_C00_CX, R_C00 });
        if (p[C00].nonneg) add("tex*v0+v1", op2(GL_MODULATE, TEX(), VAL(0)), op2(GL_ADD, PREV(), VAL(1)), { R_CX, R_C00 });
        else if (p[C00].nonpos) add("tex*v0-v1", op2(GL_MODULATE, TEX(), VAL(0)), op2(GL_SUBTRACT, PREV(), VAL(1)), { R_CX, R_NEG_C00 });
        if (p[CX].one) add("tex+v-.5", op2(GL_ADD_SIGNED, TEX(), VAL(0)), pass, { R_C00_HALF });
        add("mix(v0,tex,v1)", op3(GL_INTERPOLATE, TEX(), VAL(0), VAL(1)), pass, { R_M_X, R_CX });
        return;
    }
    if (!hasX && hasY) {
        if (p[C00].zero && p[CY].one) add("tex1", pass, op1(GL_REPLACE, TEX()), {});
        if (p[C00].zero) add("tex1*v", pass, op2(GL_MODULATE, TEX(), VAL(0)), { R_CY });
        if (p[CY].one && p[C00].nonneg) add("tex1+v", pass, op2(GL_ADD, TEX(), VAL(0)), { R_C00 });
        if (p[CY].one && p[C00].nonpos) add("tex1-v", pass, op2(GL_SUBTRACT, TEX(), VAL(0)), { R_NEG_C00 });
        add("mix(v1,v0,tex1)", pass, op3(GL_INTERPOLATE, VAL(0), VAL(1), TEX()), { R_C00_CY, R_C00 });
        return;
    }
    /* both textures */
    if (p[C00].zero && p[CXY].zero && sumone) add("mix(tex0,tex1,v)", op1(GL_REPLACE, TEX()), op3(GL_INTERPOLATE, TEX(), PREV(), VAL(0)), { R_CY });
    if (p[C00].zero && p[CX].zero && p[CY].zero) {
        if (p[CXY].one) add("tex0*tex1", op1(GL_REPLACE, TEX()), op2(GL_MODULATE, TEX(), PREV()), {});
        add("tex0*v*tex1", op2(GL_MODULATE, TEX(), VAL(0)), op2(GL_MODULATE, TEX(), PREV()), { R_CXY });
    }
    if (p[C00].zero && p[CXY].zero) add("mix(tex0*v0,tex1,v1)", op2(GL_MODULATE, TEX(), VAL(0)), op3(GL_INTERPOLATE, TEX(), PREV(), VAL(1)), { R_W, R_CY });
    if (p[CXY].zero) add("mix(mix(v0,tex0,v1),tex1,v2)", op3(GL_INTERPOLATE, TEX(), VAL(0), VAL(1)), op3(GL_INTERPOLATE, TEX(), PREV(), VAL(2)), { R_M_XY, R_W, R_CY });
}

/* the recipes' coefficients, for their properties */
int recipe_coefs(uint8_t r, int out[3]) {
    switch (r) {
        case R_C00: case R_NEG_C00: case R_C00_HALF: out[0] = C00; return 1;
        case R_CX: out[0] = CX; return 1;
        case R_CY: out[0] = CY; return 1;
        case R_CXY: out[0] = CXY; return 1;
        case R_C00_CX: case R_M_X: out[0] = C00; out[1] = CX; return 2;
        case R_C00_CY: out[0] = C00; out[1] = CY; return 2;
        case R_W: out[0] = CX; out[1] = CY; return 2;
        case R_M_XY: out[0] = C00; out[1] = CX; out[2] = CY; return 3;
        default: return 0;
    }
}

struct Need {                     /* a value the combined plan needs */
    uint8_t ch, recipe;           /* ch 2: a scalar of no channel (1, 0, the fog factor) */
    uint8_t stages;               /* bit s: read in stage s */
    bool scalar, cnst;
    int slot;
};

bool assign(std::vector<Need> &need, size_t i, bool used[S_COUNT], bool demote) {
    if (i == need.size()) return true;
    Need &n = need[i];
    int cand[8], nc = 0;
    const bool rgbable = n.ch != CH_A;            /* an alpha-channel value reads alpha only */
    const bool k_ok = n.cnst || demote;
    const int ks = n.stages == 1 ? 0 : (n.stages == 2 ? 1 : -1);
    if (!n.cnst) {
        if (rgbable && n.ch == CH_RGB) cand[nc++] = S_PRGB;
        if (n.scalar) cand[nc++] = S_PA;
        if (rgbable && n.ch != CH_RGB) cand[nc++] = S_PRGB;
    }
    if (k_ok && ks >= 0) {
        const int krgb = ks ? S_K1RGB : S_K0RGB, ka = ks ? S_K1A : S_K0A;
        if (n.ch == CH_RGB) { cand[nc++] = krgb; if (n.scalar) cand[nc++] = ka; }
        else { if (n.scalar) cand[nc++] = ka; if (rgbable) cand[nc++] = krgb; }
    }
    if (n.cnst) {
        if (rgbable && n.ch == CH_RGB) cand[nc++] = S_PRGB;
        if (n.scalar) cand[nc++] = S_PA;
        if (rgbable && n.ch != CH_RGB) cand[nc++] = S_PRGB;
    }
    for (int c = 0; c < nc; c++) {
        const int s = cand[c];
        if (used[s]) continue;
        used[s] = true; n.slot = s;
        if (assign(need, i + 1, used, demote)) return true;
        used[s] = false;
    }
    return false;
}

GLint src_of_slot(int s) { return (s == S_PRGB || s == S_PA) ? GL_PRIMARY_COLOR : GL_CONSTANT; }
bool slot_is_alpha(int s) { return s == S_PA || s == S_K0A || s == S_K1A; }

/* fills a stage's env for one channel from an op; vals: the op's value indices into need */
void build_env(StageEnv &e, int stage, int ch, const Op &op, const int *val_need, const std::vector<Need> &need,
               bool tex_alpha_in_rgb) {
    GLint *fn = ch == CH_RGB ? &e.fn_rgb : &e.fn_a;
    GLint *src = ch == CH_RGB ? e.src_rgb : e.src_a;
    GLint *opd = ch == CH_RGB ? e.op_rgb : e.op_a;
    const GLint color = ch == CH_RGB ? GL_SRC_COLOR : GL_SRC_ALPHA;
    if (!op.fn) {
        *fn = GL_REPLACE;
        src[0] = stage == 0 ? GL_PRIMARY_COLOR : GL_PREVIOUS; opd[0] = color;
        src[1] = src[2] = GL_PRIMARY_COLOR; opd[1] = opd[2] = color;
        return;
    }
    *fn = (GLint)op.fn;
    for (int i = 0; i < 3; i++) {
        src[i] = GL_PRIMARY_COLOR; opd[i] = color;
        if (i >= op.n) continue;
        const Arg &a = op.a[i];
        bool alpha_op = ch == CH_A;
        if (a.kind == A_TEX) { src[i] = GL_TEXTURE; if (ch == CH_RGB && tex_alpha_in_rgb) alpha_op = true; }
        else if (a.kind == A_PREV) src[i] = GL_PREVIOUS;
        else {
            const int s = need[val_need[a.val]].slot;
            src[i] = src_of_slot(s);
            if (slot_is_alpha(s)) alpha_op = true;
        }
        opd[i] = alpha_op ? (a.inv ? GL_ONE_MINUS_SRC_ALPHA : GL_SRC_ALPHA) : (a.inv ? GL_ONE_MINUS_SRC_COLOR : GL_SRC_COLOR);
    }
}

bool recipe_scalar(uint8_t r, int ch, const CoefProps p[4], const BatchProps &bp) {
    if (ch == CH_A || r == R_ONE || r == R_ZERO || r == R_FOGF) return true;
    if (r == R_FOGC) return bp.fogc_gray;
    int cs[3]; const int n = recipe_coefs(r, cs);
    for (int i = 0; i < n; i++) if (!p[cs[i]].gray) return false;
    return true;
}
bool recipe_const(uint8_t r, const CoefProps p[4], const BatchProps &bp) {
    if (r == R_ONE || r == R_ZERO) return true;
    if (r == R_FOGC) return bp.fogc_const;
    if (r == R_FOGF) return bp.fogf_const;
    int cs[3]; const int n = recipe_coefs(r, cs);
    for (int i = 0; i < n; i++) if (!p[cs[i]].cnst) return false;
    return true;
}

/* tries one combination; on success fills plan */
bool try_combo(const ShaderProgram &prg, const BatchProps &bp, int mapping, int variant, int fogmode,
               const ChanProg &r, const ChanProg *a, const CoefProps pr[4], const CoefProps pa[4],
               bool demote, Plan &plan) {
    std::vector<Need> need;
    int idx[2][3];                /* [channel][template value] -> need index */
    auto add_need = [&](uint8_t ch, uint8_t recipe, int stage_mask, const CoefProps *p) -> int {
        const uint8_t key_ch = (recipe == R_ONE || recipe == R_ZERO || recipe == R_FOGF) ? 2 : ch;
        for (size_t i = 0; i < need.size(); i++)
            if (need[i].ch == key_ch && need[i].recipe == recipe) { need[i].stages |= (uint8_t)stage_mask; return (int)i; }
        Need n; n.ch = key_ch; n.recipe = recipe; n.stages = (uint8_t)stage_mask;
        n.scalar = recipe_scalar(recipe, ch, p, bp); n.cnst = recipe_const(recipe, p, bp); n.slot = -1;
        need.push_back(n);
        return (int)need.size() - 1;
    };
    auto stages_of = [](const ChanProg &c, int v) {
        int m = 0;
        for (int s = 0; s < 2; s++) for (int i = 0; i < c.st[s].n; i++) if (c.st[s].a[i].kind == A_VAL && c.st[s].a[i].val == v) m |= 1 << s;
        return m;
    };
    for (int v = 0; v < r.nv; v++) idx[0][v] = add_need(CH_RGB, r.v[v].recipe, stages_of(r, v), pr);
    if (a) for (int v = 0; v < a->nv; v++) idx[1][v] = add_need(CH_A, a->v[v].recipe, stages_of(*a, v), pa);
    Op fog_op; int fog_idx[2] = { -1, -1 };
    if (fogmode == 1) {
        if (r.st[1].fn) return false;            /* the fog stage must come last */
        fog_idx[0] = add_need(CH_RGB, R_FOGC, 2, pr);
        fog_idx[1] = add_need(CH_RGB, R_FOGF, 2, pr);
        fog_op = op3(GL_INTERPOLATE, VAL(0), PREV(), VAL(1));
    }
    bool used[S_COUNT] = {};
    /* the most constrained first: varying values */
    std::vector<int> order(need.size());
    for (size_t i = 0; i < need.size(); i++) order[i] = (int)i;
    std::vector<Need> sorted;
    for (int pass = 0; pass < 2; pass++) for (int i : order) if ((pass == 0) != need[i].cnst) sorted.push_back(need[i]);
    if (!assign(sorted, 0, used, demote)) return false;
    /* back into need's order */
    for (int pass = 0, j = 0; pass < 2; pass++) for (int i : order) if ((pass == 0) != need[i].cnst) need[i].slot = sorted[j++].slot;

    Plan p;
    p.valid = true; p.mapping = (uint8_t)mapping; p.variant = (uint8_t)variant; p.fogmode = (uint8_t)fogmode;
    p.rgb_name = r.name; p.a_name = a ? a->name : "any";
    bool demoted_any = false, gouraud = false;
    for (const Need &n : need) {
        SlotVal &s = p.slot[n.slot];
        s.used = true; s.recipe = n.recipe; s.ch = n.ch == 2 ? CH_A : n.ch;
        if (n.ch == CH_RGB && slot_is_alpha(n.slot)) s.ch = CH_RGB;   /* a gray RGB value: its first component */
        s.demoted = !n.cnst && n.slot >= S_K0RGB;
        demoted_any |= s.demoted;
        /* a varying value that is a product or a quotient of varying values: interpolated across the triangle as
         * a whole (Gouraud) where the N64 interpolates its factors; exact at the vertices */
        if (!n.cnst && (n.recipe == R_W || n.recipe == R_M_X || n.recipe == R_M_XY)) gouraud = true;
        if (!n.cnst && fogmode == 2 && n.ch == CH_RGB && !bp.fogf_const) gouraud = true;
    }
    /* the texture of each unit: unit 0 is X (mapping 0: texture 0), unit 1 is Y */
    const int tex_of_unit[2] = { mapping ? 1 : 0, mapping ? 0 : 1 };
    const Op pass;
    for (int s = 0; s < 2; s++) {
        const Op &ro = (fogmode == 1 && s == 1) ? fog_op : r.st[s];
        const Op &ao = a ? a->st[s] : pass;
        const int *rv = (fogmode == 1 && s == 1) ? fog_idx : idx[0];
        const int t = tex_of_unit[s];
        build_env(p.env[s], s, CH_RGB, ro, rv, need, prg.rgb_tex_alpha[t]);
        build_env(p.env[s], s, CH_A, ao, idx[1], need, false);
        p.unit_on[s] = ro.fn || ao.fn;
        bool reads_tex = false;
        for (int i = 0; i < ro.n; i++) reads_tex |= ro.a[i].kind == A_TEX;
        for (int i = 0; i < ao.n; i++) reads_tex |= ao.a[i].kind == A_TEX;
        p.unit_tex[s] = reads_tex ? (int8_t)t : -1;
    }
    p.quality = (gouraud ? 1 : 0) + (fogmode == 3 ? 2 : 0) + (variant ? 4 : 0) + (demoted_any ? 8 : 0) + (prg.approx_struct ? 16 : 0);
    plan = p;
    return true;
}

/* nothing textured: the primary color is the fragment. Fog: a stage of its own when the primary alpha is free
 * (stage 0 off, stage 1 with the white texture: exact), else folded into the color on the CPU */
Plan notex_plan(const ShaderProgram &prg, const BatchProps &bp) {
    const struct CCFeatures &cc = prg.cc;
    Plan p; p.valid = true; p.notex = true; p.rgb_name = "shade"; p.a_name = cc.opt_alpha ? "shade" : "any";
    p.slot[S_PRGB] = SlotVal{ CH_RGB, R_C00, true, false };
    p.slot[S_PA] = cc.opt_alpha ? SlotVal{ CH_A, R_C00, true, false } : SlotVal{ CH_A, R_ONE, true, false };
    p.quality = prg.approx_struct ? 16 : 0;
    if (!cc.opt_fog) return p;
    if (!cc.opt_alpha && bp.fogc_const) {
        p.notex = false; p.fogmode = 1; p.rgb_name = "shade, fog stage";
        p.slot[S_PA] = SlotVal{ CH_A, R_FOGF, true, false };
        p.slot[S_K1RGB] = SlotVal{ CH_RGB, R_FOGC, true, false };
        StageEnv &e = p.env[1];
        e.fn_rgb = GL_INTERPOLATE;
        e.src_rgb[0] = GL_CONSTANT; e.src_rgb[1] = GL_PREVIOUS; e.src_rgb[2] = GL_PRIMARY_COLOR;
        e.op_rgb[0] = GL_SRC_COLOR; e.op_rgb[1] = GL_SRC_COLOR; e.op_rgb[2] = GL_SRC_ALPHA;
        e.fn_a = GL_REPLACE; e.src_a[0] = e.src_a[1] = e.src_a[2] = GL_PREVIOUS;
        e.op_a[0] = e.op_a[1] = e.op_a[2] = GL_SRC_ALPHA;
        p.unit_on[1] = true; p.unit_tex[1] = -1;
        return p;
    }
    p.fogmode = 2;
    if (!bp.fogf_const && !(bp.c[CH_RGB][C00].cnst)) {
        p.quality |= 1;
        if (prefer_exact && allow_fogcoord) { p.fogmode = 3; p.quality = (p.quality & ~1) | 2; }
    }
    return p;
}

/* lower is better: exact first, then the fewest texture stages (two stages halve the fill rate); quality bits:
 * 1 values interpolated as products (exact at the vertices), 2 fog by fog coordinate (the driver's exact path),
 * 4 one texture drawn for two, 8 a varying value as a constant (its average), 16 not multilinear, 99 fallback */
int plan_score(const Plan &p) {
    int q = p.quality;
    if (q & 1) q += prefer_exact ? 2 : 0;
    return q * 4 + p.unit_on[0] + p.unit_on[1];
}

Plan make_plan(ShaderProgram &prg, const BatchProps &bp) {
    const struct CCFeatures &cc = prg.cc;
    Plan best;
    const bool any_tex = prg.ch_uses[0][0] || prg.ch_uses[0][1] || (cc.opt_alpha && (prg.ch_uses[1][0] || prg.ch_uses[1][1]));
    if (!any_tex) return notex_plan(prg, bp);
    const bool two = prg.used_textures[0] && prg.used_textures[1];
    std::vector<ChanProg> tr, ta;
    for (int demote = 0; demote < 2 && !best.valid; demote++) {
        /* variant 1 and 2: one texture drawn for both (the one that weighs more first: the N64's blend between two
         * mip levels by the LOD fraction, which leans to texture 1 in Turok's level geometry) */
        for (int variant = 0; variant < (two ? 3 : 1); variant++) {
            for (int mapping = 0; mapping < 2; mapping++) {
                if (!two && mapping != (prg.used_textures[1] ? 1 : 0)) continue;
                if (variant && mapping != ((variant == 1) == bp.t1_dominant ? 1 : 0)) continue;
                const int fogmodes[3] = { 1, 2, 3 };
                const int nfog = cc.opt_fog ? (allow_fogcoord ? 3 : 2) : 1;
                for (int fi = 0; fi < nfog; fi++) {
                    const int fogmode = cc.opt_fog ? fogmodes[fi] : 0;
                    CoefProps pr[4], pa[4];
                    plan_props(bp, CH_RGB, mapping, variant, fogmode == 2, pr);
                    plan_props(bp, CH_A, mapping, variant, false, pa);
                    const bool sumone_r = variant ? false : bp.sumone[0], sumone_a = variant ? false : bp.sumone[1];
                    gen_templates(CH_RGB, pr, sumone_r, tr);
                    if (cc.opt_alpha) gen_templates(CH_A, pa, sumone_a, ta); else ta.clear();
                    for (const ChanProg &r : tr) {
                        const size_t na = cc.opt_alpha ? ta.size() : 1;
                        for (size_t ai = 0; ai < na; ai++) {
                            Plan p;
                            if (!try_combo(prg, bp, mapping, variant, fogmode, r, cc.opt_alpha ? &ta[ai] : nullptr, pr, pa, demote != 0, p)) continue;
                            /* the best: exact first, then the fewest texture stages (two stages halve the fill rate) */
                            const int units = p.unit_on[0] + p.unit_on[1];
                            if (!best.valid || plan_score(p) < plan_score(best)) best = p;
                            if (best.quality == 0 && units <= 1) return best;
                        }
                    }
                }
            }
        }
    }
    if (best.valid) return best;
    /* the last resort, always possible: texture * primary (the value at texel 1) */
    Plan p; p.valid = true; p.quality = 99; p.rgb_name = "fallback tex*v"; p.a_name = cc.opt_alpha ? "fallback tex*v" : "any";
    p.mapping = prg.used_textures[0] ? 0 : 1; p.fogmode = cc.opt_fog ? 2 : 0;
    p.slot[S_PRGB] = SlotVal{ CH_RGB, R_C00_CX, true, false };
    p.slot[S_PA] = cc.opt_alpha ? SlotVal{ CH_A, R_C00_CX, true, false } : SlotVal{ CH_A, R_ONE, true, false };
    StageEnv &e = p.env[0];
    e.fn_rgb = GL_MODULATE; e.src_rgb[0] = GL_TEXTURE; e.src_rgb[1] = GL_PRIMARY_COLOR; e.src_rgb[2] = GL_PRIMARY_COLOR;
    e.op_rgb[0] = prg.rgb_tex_alpha[p.mapping] ? GL_SRC_ALPHA : GL_SRC_COLOR; e.op_rgb[1] = e.op_rgb[2] = GL_SRC_COLOR;
    e.fn_a = GL_MODULATE; e.src_a[0] = GL_TEXTURE; e.src_a[1] = e.src_a[2] = GL_PRIMARY_COLOR;
    e.op_a[0] = e.op_a[1] = e.op_a[2] = GL_SRC_ALPHA;
    p.unit_on[0] = true; p.unit_tex[0] = (int8_t)p.mapping;
    return p;
}

void log_plan(const ShaderProgram &prg, const Plan &p, uint64_t key) {
    if (!log_plans) return;
    static const char *const fogs[] = { "none", "stage", "folded", "fog coordinate" };
    static const char *const slots[] = { "P.rgb", "P.a", "K0.rgb", "K0.a", "K1.rgb", "K1.a" };
    const struct CCFeatures &cc = prg.cc;
    char vals[256]; int o = 0; vals[0] = 0;
    for (int s = 0; s < S_COUNT; s++)
        if (p.slot[s].used)
            o += snprintf(vals + o, sizeof vals - o, " %s=%s%s%s", slots[s], p.slot[s].ch == CH_A ? "a:" : "", recipe_name[p.slot[s].recipe],
                          p.slot[s].demoted ? "(avg)" : "");
    fprintf(stderr, "[pnd] shader %016llx:%08x c0=%d,%d,%d,%d a0=%d,%d,%d,%d c1=%d,%d,%d,%d a1=%d,%d,%d,%d tex=%d%d alpha=%d fog=%d 2cyc=%d"
            " edge=%d thr=%d -> %s rgb=%s a=%s fog=%s units=%c%c%s%s%s%s key=%llx\n",
            (unsigned long long)prg.id0, prg.id1,
            cc.c[0][0][0], cc.c[0][0][1], cc.c[0][0][2], cc.c[0][0][3], cc.c[0][1][0], cc.c[0][1][1], cc.c[0][1][2], cc.c[0][1][3],
            cc.c[1][0][0], cc.c[1][0][1], cc.c[1][0][2], cc.c[1][0][3], cc.c[1][1][0], cc.c[1][1][1], cc.c[1][1][2], cc.c[1][1][3],
            cc.used_textures[0], cc.used_textures[1], cc.opt_alpha, cc.opt_fog, cc.opt_2cyc, cc.opt_texture_edge, cc.opt_alpha_threshold,
            p.quality == 0 ? "exact" : (p.quality >= 99 ? "FALLBACK" : (p.quality >= 4 ? "APPROX" : ((p.quality & 2) ? "exact, fog on the exact path" : "exact at the vertices"))),
            p.rgb_name, p.a_name, fogs[p.fogmode],
            p.notex ? '-' : (p.unit_on[0] ? (p.unit_tex[0] < 0 ? 'w' : '0' + p.unit_tex[0]) : '-'),
            p.notex ? '-' : (p.unit_on[1] ? (p.unit_tex[1] < 0 ? 'w' : '0' + p.unit_tex[1]) : '-'),
            p.variant ? " (one texture drawn for both)" : "", prg.approx_struct ? " (not multilinear)" : "", vals,
            p.fast_emit ? " [copies]" : (prg.need_coefs ? " [combiner on the CPU]" : " [values on the CPU]"),
            (unsigned long long)key);
}

/* ------------------------------------------------------------------ values from the coefficients */

/* the coefficients of a vertex in the plan's space (c[coef][component]) */
inline void plan_coefs(const Plan &p, const VtxWork &w, int ch, float c[4][3]) {
    const int nk = ch == CH_RGB ? 3 : 1;
    for (int k = 0; k < nk; k++) {
        const float a = w.co[ch][0][k], t0 = w.co[ch][1][k], t1 = w.co[ch][2][k], t01 = w.co[ch][3][k];
        float x = p.mapping ? t1 : t0, y = p.mapping ? t0 : t1, xy = t01;
        if (p.variant) { x = t0 + t1 + t01; y = 0.f; xy = 0.f; }
        float c00 = a;
        if (p.fogmode == 2 && ch == CH_RGB) {
            const float f = w.fogf, g = 1.f - f;
            c00 = g * a + f * w.fogc[k]; x *= g; y *= g; xy *= g;
        }
        c[C00][k] = c00; c[CX][k] = x; c[CY][k] = y; c[CXY][k] = xy;
    }
}

/* a quotient whose denominator is 0 at this vertex (0 / 0: the value does not matter here, the stage's other
 * factor is 0) is marked; draw_range takes such a vertex's value from the others of its triangle, so the
 * interpolation across the triangle is not pulled to 0 */
bool div_degenerate = false;
inline float safe_div(float n, float d) {
    if (fabsf(d) < 1e-4f) { div_degenerate = true; return 0.f; }
    return n / d;
}

inline float recipe_value(uint8_t r, const float c[4][3], int k, const VtxWork &w) {
    switch (r) {
        case R_C00: return c[C00][k];
        case R_CX: return c[CX][k];
        case R_CY: return c[CY][k];
        case R_CXY: return c[CXY][k];
        case R_C00_CX: return c[C00][k] + c[CX][k];
        case R_C00_CY: return c[C00][k] + c[CY][k];
        case R_NEG_C00: return -c[C00][k];
        case R_C00_HALF: return c[C00][k] + 0.5f;
        case R_W: return safe_div(c[CX][k], 1.f - c[CY][k]);
        case R_M_X: return safe_div(c[C00][k], 1.f - c[CX][k]);
        case R_M_XY: {
            const float wv = safe_div(c[CX][k], 1.f - c[CY][k]);
            return safe_div(c[C00][k], (1.f - wv) * (1.f - c[CY][k]));
        }
        case R_ONE: return 1.f;
        case R_ZERO: return 0.f;
        case R_FOGC: return w.fogc[k < 3 ? k : 0];
        case R_FOGF: return w.fogf;
        default: return 0.f;
    }
}

/* a slot's value at a vertex (3 components; an alpha slot's value in all three), from the vertex's coefficients
 * in the plan's space (cc[channel]) */
inline void slot_value_c(const Plan &p, int s, const float (*cc)[4][3], const VtxWork &w, float out[3]) {
    const SlotVal &sv = p.slot[s];
    if (sv.recipe == R_FOGC) { for (int k = 0; k < 3; k++) out[k] = w.fogc[k]; return; }
    if (sv.ch == CH_A || slot_is_alpha(s)) {
        const float v = recipe_value(sv.recipe, cc[sv.ch], 0, w); out[0] = out[1] = out[2] = v; return;
    }
    for (int k = 0; k < 3; k++) out[k] = recipe_value(sv.recipe, cc[sv.ch], k, w);
}

inline void slot_value(const Plan &p, int s, const VtxWork &w, float out[3]) {
    float cc[2][4][3];
    plan_coefs(p, w, CH_RGB, cc[CH_RGB]);
    plan_coefs(p, w, CH_A, cc[CH_A]);
    slot_value_c(p, s, cc, w, out);
}

inline uint8_t to_u8(float v) { return v <= 0.f ? 0 : (v >= 1.f ? 255 : (uint8_t)(v * 255.f + 0.5f)); }
inline float clamp01(float v) { return v < 0.f ? 0.f : (v > 1.f ? 1.f : v); }

/* ------------------------------------------------------------------ GL state */

/* TUROK_PND_GLSHADOW (2026-12-08, round 4): 1 the active texture unit switched only for a call that needs it and an
 * unchanged texture environment skipped (round 2), 0 round 1's calls (the unit made active for every enabled unit
 * every draw). The same picture either way; the SS1 decides which its driver prefers. */
int gl_lazy = 1;

void set_unit(int u) { if (sh.active_unit != u) { p_glActiveTexture(GL_TEXTURE0 + u); sh.active_unit = u; } }

void bind_tex(int u, GLuint t) {
    if (sh.bound[u] != t) { set_unit(u); glBindTexture(GL_TEXTURE_2D, t); sh.bound[u] = t; }
}

/* the texture's sampler state (u: the unit it is bound to, made active only when a call is needed) */
void apply_tex_params(GLuint t, GLint minf, GLint ws, GLint wt, int u = 0) {
    auto it = textures.find(t);
    if (it == textures.end()) return;
    Texture &x = it->second;
    if (x.app_min != minf || x.app_ws != ws || x.app_wt != wt) set_unit(u);
    if (x.app_min != minf) { glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, minf); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, minf); x.app_min = minf; }
    if (x.app_ws != ws) { glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, ws); x.app_ws = ws; }
    if (x.app_wt != wt) { glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wt); x.app_wt = wt; }
}

void set_env(int u, const StageEnv &e) {
    StageEnv &o = sh.env[u];
    const bool all = !sh.env_valid[u];
    if (gl_lazy && !all && !memcmp(&o, &e, sizeof e)) return;   /* nothing to change: the unit not made active */
    set_unit(u);
    if (all) glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
    if (all || o.fn_rgb != e.fn_rgb) glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_RGB, e.fn_rgb);
    if (all || o.fn_a != e.fn_a) glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_ALPHA, e.fn_a);
    static const GLenum srgb[3] = { GL_SOURCE0_RGB, GL_SOURCE1_RGB, GL_SOURCE2_RGB };
    static const GLenum orgb[3] = { GL_OPERAND0_RGB, GL_OPERAND1_RGB, GL_OPERAND2_RGB };
    static const GLenum sa[3] = { GL_SOURCE0_ALPHA, GL_SOURCE1_ALPHA, GL_SOURCE2_ALPHA };
    static const GLenum oa[3] = { GL_OPERAND0_ALPHA, GL_OPERAND1_ALPHA, GL_OPERAND2_ALPHA };
    for (int i = 0; i < 3; i++) {
        if (all || o.src_rgb[i] != e.src_rgb[i]) glTexEnvi(GL_TEXTURE_ENV, srgb[i], e.src_rgb[i]);
        if (all || o.op_rgb[i] != e.op_rgb[i]) glTexEnvi(GL_TEXTURE_ENV, orgb[i], e.op_rgb[i]);
        if (all || o.src_a[i] != e.src_a[i]) glTexEnvi(GL_TEXTURE_ENV, sa[i], e.src_a[i]);
        if (all || o.op_a[i] != e.op_a[i]) glTexEnvi(GL_TEXTURE_ENV, oa[i], e.op_a[i]);
    }
    o = e; sh.env_valid[u] = true;
}

void set_cap(GLenum cap, int on, int &shadow) {
    if (shadow != on) { if (on) glEnable(cap); else glDisable(cap); shadow = on; }
}

void apply_state(const PndDrawState &d) {
    const Plan &p = *d.plan;
    for (int u = 0; u < 2; u++) {
        const int on = !p.notex && p.unit_on[u];
        if (on) {
            /* the active unit switched only for a call that needs it (it was switched every draw) */
            bind_tex(u, d.tex[u]);
            if (!gl_lazy) set_unit(u);
            apply_tex_params(d.tex[u], d.min_filt[u], d.wrap_s[u], d.wrap_t[u], u);
            set_env(u, p.env[u]);
            if (!sh.k_valid[u] || memcmp(sh.k[u], d.k[u], sizeof d.k[u])) {
                set_unit(u);
                glTexEnvfv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_COLOR, d.k[u]);
                memcpy(sh.k[u], d.k[u], sizeof d.k[u]); sh.k_valid[u] = true;
            }
        }
        if (sh.tex_on[u] != on) { set_unit(u); if (on) glEnable(GL_TEXTURE_2D); else glDisable(GL_TEXTURE_2D); sh.tex_on[u] = on; }
    }
    set_cap(GL_FOG, d.fog, sh.fog);
    if (sh.fogarr != d.fog) { if (d.fog) glEnableClientState(GL_FOG_COORDINATE_ARRAY); else glDisableClientState(GL_FOG_COORDINATE_ARRAY); sh.fogarr = d.fog; }
    if (d.fog && (!sh.fogc_valid || memcmp(sh.fogc, d.fogc, sizeof d.fogc))) {
        glFogfv(GL_FOG_COLOR, d.fogc); memcpy(sh.fogc, d.fogc, sizeof d.fogc); sh.fogc_valid = true;
    }
    set_cap(GL_DEPTH_TEST, d.depth_test, sh.depth_test);
    if (sh.depth_mask != d.depth_mask) { glDepthMask(d.depth_mask ? GL_TRUE : GL_FALSE); sh.depth_mask = d.depth_mask; }
    if (d.depth_test && sh.depth_func != d.depth_func) { glDepthFunc(d.depth_func); sh.depth_func = d.depth_func; }
    set_cap(GL_POLYGON_OFFSET_FILL, d.poly_off, sh.poly_off);
    set_cap(GL_BLEND, d.blend, sh.blend);
    if (d.blend && sh.blend_mod != d.blend_mod) {
        if (d.blend_mod) glBlendFunc(GL_DST_COLOR, GL_ZERO); else glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        sh.blend_mod = d.blend_mod;
    }
    set_cap(GL_ALPHA_TEST, d.alpha_test, sh.alpha_test);
    if (d.alpha_test && (sh.alpha_func != d.alpha_func || sh.alpha_ref != d.alpha_ref)) {
        glAlphaFunc(d.alpha_func, d.alpha_ref); sh.alpha_func = d.alpha_func; sh.alpha_ref = d.alpha_ref;
    }
    if (sh.color_mask != d.color_mask) { const GLboolean m = d.color_mask ? GL_TRUE : GL_FALSE; glColorMask(m, m, m, m); sh.color_mask = d.color_mask; }
    if (memcmp(sh.vp, d.vp, sizeof d.vp)) { glViewport(d.vp[0], d.vp[1], d.vp[2], d.vp[3]); memcpy(sh.vp, d.vp, sizeof d.vp); }
    if (memcmp(sh.sc, d.sc, sizeof d.sc)) { glScissor(d.sc[0], d.sc[1], d.sc[2], d.sc[3]); memcpy(sh.sc, d.sc, sizeof d.sc); }
}

void flush_pending(void) {
    if (!pend_count) return;
    const long long t0 = stats_on ? now_ns() : 0;
    apply_state(pend);
    if (indexed) glDrawElements(GL_TRIANGLES, pend_count, GL_UNSIGNED_SHORT, &ibuf[pend_first]);
    else glDrawArrays(GL_TRIANGLES, pend_first, pend_count);
    st_cur.draws++;
    if (pend.fog) st_cur.fogcoord++;
    pend_count = 0;
    if (stats_on) gl_ns_acc += now_ns() - t0;
}

void set_arrays(void) {
    const PV *b = vbuf.data();
    glEnableClientState(GL_VERTEX_ARRAY);
    glVertexPointer(4, GL_FLOAT, sizeof(PV), &b->x);
    glEnableClientState(GL_COLOR_ARRAY);
    glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(PV), b->c);
    for (int u = 0; u < 2; u++) {
        p_glClientActiveTexture(GL_TEXTURE0 + u);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        glTexCoordPointer(2, GL_FLOAT, sizeof(PV), u ? &b->s1 : &b->s0);
    }
    p_glClientActiveTexture(GL_TEXTURE0);
    if (p_glFogCoordPointer) p_glFogCoordPointer(GL_FLOAT, sizeof(PV), &b->fog);
}

/* room for n vertices in the frame's array */
PV *reserve(int n) {
    if (vb_used + n > (indexed ? 65536 : VB_CAP)) { flush_pending(); vb_used = 0; }
    PV *v = &vbuf[vb_used];
    return v;
}

/* room for n indices (indexed mode); a wrap flushes what waits. vfirst: the batch's vertices (already reserved) */
uint16_t *reserve_idx(int n, int vfirst) {
    (void)vfirst;
    if (ib_used + n > IB_CAP) { flush_pending(); ib_used = 0; }
    return &ibuf[ib_used];
}

void submit(const PndDrawState &d, int first, int count) {
    if (allow_merge && pend_count && pend_first + pend_count == first && !memcmp(&pend, &d, sizeof d)) {
        pend_count += count; st_cur.merged++;
        return;
    }
    flush_pending();
    pend = d; pend_first = first; pend_count = count;
}

/* the draw's depth, blending, alpha test etc. (everything but the combiner) */
void fill_fixed_state(PndDrawState &d, const ShaderProgram &prg) {
    const struct CCFeatures &cc = prg.cc;
    d.depth_test = st_depth_test;
    d.depth_mask = st_depth_test && st_depth_mask;
    d.depth_func = GL_ALWAYS; d.poly_off = 0;
    if (st_depth_test && st_depth_compare) {
        switch (st_zmode) {
            case ZMODE_INTER: d.depth_func = GL_LEQUAL; break;
            case ZMODE_DEC: d.depth_func = GL_LEQUAL; d.poly_off = 1; break;
            default: d.depth_func = st_depth_prim ? GL_LEQUAL : GL_LESS; break;
        }
    }
    d.blend = st_blend; d.blend_mod = st_blend && st_modulate;
    d.alpha_test = 0; d.alpha_func = GL_ALWAYS; d.alpha_ref = 0.f;
    if (cc.opt_alpha && cc.opt_texture_edge) {
        /* the N64's coverage cut-out: alpha above 0.19 is drawn whole, the rest not (gfx_soft shade()) */
        d.alpha_test = 1; d.alpha_func = GL_GREATER; d.alpha_ref = 48.f / 255.f;
        if (!st_modulate) d.blend = 0;
    } else if (cc.opt_alpha && cc.opt_alpha_threshold) {
        d.alpha_test = 1; d.alpha_func = GL_GEQUAL; d.alpha_ref = 8.f / 255.f;
    }
    d.color_mask = !(cc.opt_alpha && cc.opt_invisible);
    memcpy(d.vp, vp, sizeof vp); memcpy(d.sc, sc, sizeof sc);
}

/* the sampler state of a unit's texture */
void fill_tex_state(PndDrawState &d, const ShaderProgram &prg, const Plan &p) {
    for (int u = 0; u < 2; u++) {
        d.tex[u] = 0; d.min_filt[u] = 0; d.wrap_s[u] = d.wrap_t[u] = 0;
        if (p.notex || !p.unit_on[u]) continue;
        const int t = p.unit_tex[u];
        if (t < 0) { d.tex[u] = white_tex; d.min_filt[u] = GL_NEAREST; d.wrap_s[u] = d.wrap_t[u] = GL_REPEAT; continue; }
        const GLuint id = tile_tex[t];
        d.tex[u] = id;
        auto it = textures.find(id);
        const Texture *x = it == textures.end() ? nullptr : &it->second;
        const bool lin = x && x->linear && filter_mode != FILTER_NONE;
        d.min_filt[u] = lin ? GL_LINEAR : GL_NEAREST;
        const uint32_t cm[2] = { x ? x->cms : 0u, x ? x->cmt : 0u };
        GLint wr[2];
        for (int a = 0; a < 2; a++) {
            const bool mirror = (cm[a] & G_TX_MIRROR) != 0;
            /* the per-vertex clamp (a tile smaller than the texture): the texture's own edge instead */
            const bool clamp = (cm[a] & G_TX_CLAMP) != 0 || prg.clamp[t][a];
            wr[a] = (clamp && !mirror) ? GL_CLAMP_TO_EDGE : (mirror ? GL_MIRRORED_REPEAT : GL_REPEAT);
        }
        d.wrap_s[u] = wr[0]; d.wrap_t[u] = wr[1];
    }
}

/* ------------------------------------------------------------------ a batch */

void draw_range(ShaderProgram &prg, const float *buf, int stride, int tri0, int ntri, bool may_split);

void compute_vertex_coefs(const ShaderProgram &prg, VtxWork &w) {
    coefs_rgb(prg, w.in, w.co[CH_RGB]);
    if (prg.cc.opt_alpha) { float co[4]; coefs_of(prg, CH_A, 0, w.in, co); for (int c = 0; c < 4; c++) w.co[CH_A][c][0] = co[c]; }
    else { w.co[CH_A][0][0] = 1.f; w.co[CH_A][1][0] = w.co[CH_A][2][0] = w.co[CH_A][3][0] = 0.f; }
}

/* a value by its form (3 components; an alpha slot's in all three) */
inline void form_value(int8_t f, const VtxWork &w, bool alpha_slot, float out[3]) {
    switch (f) {
        case FM_ZERO: out[0] = out[1] = out[2] = 0.f; return;
        case FM_ONE: out[0] = out[1] = out[2] = 1.f; return;
        case FM_FOGF: out[0] = out[1] = out[2] = w.fogf; return;
        case FM_FOGC: out[0] = w.fogc[0]; out[1] = w.fogc[1]; out[2] = w.fogc[2]; return;
        default:
            if (f >= 8) { out[0] = out[1] = out[2] = w.in[f - 8][3]; return; }
            if (alpha_slot) { out[0] = out[1] = out[2] = w.in[f][0]; return; }
            out[0] = w.in[f][0]; out[1] = w.in[f][1]; out[2] = w.in[f][2];
    }
}

/* each used slot's value as a form, probed with random vertices: when every one is a copy, the batch needs no
 * combiner on the CPU at all (the common shaders: texture * shade, the fog stage's factor, a constant color) */
void plan_forms(const ShaderProgram &prg, Plan &p) {
    unsigned seed = 4242u;
    auto rnd = [&]() { seed = seed * 1103515245u + 12345u; return (float)((seed >> 8) & 0xffff) / 65535.f; };
    uint32_t cand[S_COUNT];       /* bit 0 zero, 1 one, 2 fog factor, 3 fog color, 4 + j input j's RGB, 12 + j its alpha */
    for (int s = 0; s < S_COUNT; s++) cand[s] = 0xffffffffu;
    for (int trial = 0; trial < 4; trial++) {
        VtxWork w;
        memset(&w, 0, sizeof w);
        for (int j = 0; j < 7; j++) for (int k = 0; k < 4; k++) w.in[j][k] = 0.05f + 0.9f * rnd();
        for (int k = 0; k < 3; k++) w.fogc[k] = 0.05f + 0.9f * rnd();
        w.fogf = 0.05f + 0.9f * rnd();
        compute_vertex_coefs(prg, w);
        for (int s = 0; s < S_COUNT; s++) {
            if (!p.slot[s].used) continue;
            float v[3];
            div_degenerate = false;
            slot_value(p, s, w, v);
            const bool as = slot_is_alpha(s);
            for (int k = 0; k < 3; k++) {
                if (fabsf(v[k]) > 1e-5f) cand[s] &= ~1u;
                if (fabsf(v[k] - 1.f) > 1e-5f) cand[s] &= ~2u;
                if (fabsf(v[k] - w.fogf) > 1e-5f) cand[s] &= ~4u;
                if (fabsf(v[k] - w.fogc[k]) > 1e-5f || as) cand[s] &= ~8u;
                for (int j = 0; j < 7; j++) {
                    const float rgbv = as ? w.in[j][0] : w.in[j][k];
                    if (j >= prg.num_inputs || fabsf(v[k] - rgbv) > 1e-5f) cand[s] &= ~(16u << j);
                    if (j >= prg.num_inputs || prg.in_size != 4 || fabsf(v[k] - w.in[j][3]) > 1e-5f) cand[s] &= ~(16u << (8 + j));
                }
            }
        }
    }
    p.fast_emit = true;
    for (int s = 0; s < S_COUNT; s++) {
        p.slot_form[s] = FM_GENERIC;
        if (!p.slot[s].used) continue;
        const uint32_t m = cand[s];
        int8_t f = FM_GENERIC;
        if (m & 1u) f = FM_ZERO; else if (m & 2u) f = FM_ONE; else if (m & 4u) f = FM_FOGF; else if (m & 8u) f = FM_FOGC;
        else for (int j = 0; j < 7 && f == FM_GENERIC; j++) {
            if (m & (16u << j)) f = (int8_t)j;
            else if (m & (16u << (8 + j))) f = (int8_t)(8 + j);
        }
        p.slot_form[s] = f;
        if (f == FM_GENERIC || p.slot[s].demoted) p.fast_emit = false;
    }
}

/* splits a batch where a value uniform within each triangle changes (Fast3D does not flush when the
 * primitive or environment color changes: one batch can hold several "constants") */
bool split_by_uniform_inputs(ShaderProgram &prg, const float *buf, int stride, int tri0, int ntri) {
    const int nin = prg.num_inputs * prg.in_size;
    if (nin == 0 || ntri < 2) return false;
    std::vector<int> cols;
    for (int j = 0; j < nin; j++) {
        const int o = prg.off_in[j / prg.in_size] + (j % prg.in_size);
        bool uniform = true, varies = false;
        const float first = buf[(size_t)tri0 * 3 * stride + o];
        for (int t = tri0; t < tri0 + ntri && uniform; t++) {
            const float *v = buf + (size_t)t * 3 * stride;
            if (v[o] != v[stride + o] || v[o] != v[2 * stride + o]) uniform = false;
            if (v[o] != first) varies = true;
        }
        if (uniform && varies) cols.push_back(o);
    }
    if (cols.empty()) return false;
    /* only a few runs: a value that changes with every triangle would make a draw of each */
    int runs = 1;
    for (int t = tri0 + 1; t < tri0 + ntri; t++) {
        const float *a = buf + (size_t)(t - 1) * 3 * stride, *b = buf + (size_t)t * 3 * stride;
        for (int o : cols) if (a[o] != b[o]) { runs++; break; }
    }
    if (runs > 4 && runs * 4 > ntri) return false;
    int start = tri0;
    for (int t = tri0 + 1; t <= tri0 + ntri; t++) {
        bool same = t < tri0 + ntri;
        if (same) {
            const float *a = buf + (size_t)start * 3 * stride, *b = buf + (size_t)t * 3 * stride;
            for (int o : cols) if (a[o] != b[o]) { same = false; break; }
        }
        if (!same) { draw_range(prg, buf, stride, start, t - start, false); start = t; }
    }
    return true;
}

/* ------------------------------------------------------------------ the batch's vertices, four lanes at once
 * (2026-12-08). The SS1's first run (level 1) repacked 16,400 vertices a frame in 78 ms, ~4.8 us a vertex: the
 * combiner evaluated item by item through tables (coefs_rgb, ~650 instructions a vertex), the batch's properties
 * and the slot values component by component with a branch each. The same numbers now come from four-lane
 * operations (R, G, B, alpha) reading Fast3D's floats where they lie. Every value is the old code's to the bit:
 * the same operations in the same order (tools/pndbench.sh prints one fingerprint of the GL stream for both, and
 * TUROK_PND_CHECK=1 compares the coefficients and the batch's properties with the scalar code as the game runs). */

std::vector<V4F> vco;             /* the batch's coefficients, 4 a vertex (c00, cX, cY, cXY), lanes R, G, B, alpha */
int check_mode = 0;               /* TUROK_PND_CHECK: the scalar code run beside, differences logged */
unsigned long check_diffs = 0;

inline v4 v_dup0(v4 a) {          /* lane 0 in all four */
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
    return vdupq_lane_f32(vget_low_f32(a), 0);
#elif defined(__SSE2__) || defined(_M_X64) || defined(_M_AMD64)
    return _mm_shuffle_ps(a, a, 0);
#else
    return v_dup(a.f[0]);
#endif
}
inline v4 v_lane3(v4 a, float x) {   /* lane 3 replaced by x */
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
    return vsetq_lane_f32(x, a, 3);
#else
    V4F t; v_stf(t, a); t.f[3] = x; return v_ldf(t);
#endif
}
inline v4 v_neg(v4 a) {
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
    return vnegq_f32(a);
#elif defined(__SSE2__) || defined(_M_X64) || defined(_M_AMD64)
    return _mm_xor_ps(a, _mm_set1_ps(-0.f));
#else
    v4 r; for (int i = 0; i < 4; i++) r.f[i] = -a.f[i]; return r;
#endif
}

/* a 4 x 4 transpose: lane j of vector i to lane i of vector j */
inline void v_transpose4(v4 &a, v4 &b, v4 &c, v4 &d) {
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
    const float32x4x2_t ab = vtrnq_f32(a, b), cd = vtrnq_f32(c, d);
    a = vcombine_f32(vget_low_f32(ab.val[0]), vget_low_f32(cd.val[0]));
    b = vcombine_f32(vget_low_f32(ab.val[1]), vget_low_f32(cd.val[1]));
    c = vcombine_f32(vget_high_f32(ab.val[0]), vget_high_f32(cd.val[0]));
    d = vcombine_f32(vget_high_f32(ab.val[1]), vget_high_f32(cd.val[1]));
#elif defined(__SSE2__) || defined(_M_X64) || defined(_M_AMD64)
    _MM_TRANSPOSE4_PS(a, b, c, d);
#else
    v4 m[4] = { a, b, c, d }, t[4];
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) t[j].f[i] = m[i].f[j];
    a = t[0]; b = t[1]; c = t[2]; d = t[3];
#endif
}

/* the R, G and B lanes of four vectors as three vectors (lane c: vector c's) */
inline void v_rgb_of4(v4 a, v4 b, v4 c, v4 d, v4 &r, v4 &g, v4 &bl) {
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
    const float32x4x2_t ab = vtrnq_f32(a, b), cd = vtrnq_f32(c, d);
    r = vcombine_f32(vget_low_f32(ab.val[0]), vget_low_f32(cd.val[0]));
    g = vcombine_f32(vget_low_f32(ab.val[1]), vget_low_f32(cd.val[1]));
    bl = vcombine_f32(vget_high_f32(ab.val[0]), vget_high_f32(cd.val[0]));
#elif defined(__SSE2__) || defined(_M_X64) || defined(_M_AMD64)
    _MM_TRANSPOSE4_PS(a, b, c, d);
    r = a; g = b; bl = c;
#else
    for (int i = 0; i < 4; i++) { const v4 &x = i == 0 ? a : (i == 1 ? b : (i == 2 ? c : d)); r.f[i] = x.f[0]; g.f[i] = x.f[1]; bl.f[i] = x.f[2]; }
#endif
}

/* input j of a vertex as four lanes (an input of three floats: alpha 1, as the scalar code's gather) */
inline v4 load_input(const ShaderProgram &prg, const float *v, int j) {
    const float *s = v + prg.off_in[j];
    if (prg.in_size == 4) return v_ld(s);
    V4F t; t.f[0] = s[0]; t.f[1] = s[1]; t.f[2] = s[2]; t.f[3] = 1.f;
    return v_ldf(t);
}

/* the polynomial's coefficients of nv vertices: coefs_rgb and coefs_of, the same operations in the same order.
 * For each component (R, G, B and, with alpha, alpha) the cycles run once with the four texel corners in the
 * lanes ((0,0), (1,0), (0,1), (1,1)); the coefficients follow from the corners in scalar code, as before. A corner
 * the channel does not read a texture at is the same number as (0,0) to the bit (the same operations on the same
 * operands), which is what the scalar code copies there. */
template <int NC>
void coefs_vec_t(const ShaderProgram &prg, const float *base, int stride, const int *vx, int nv, V4F *out) {
    v4 T[T_COUNT];
    T[T_ZERO] = v_dup(0.f); T[T_ONE] = v_dup(1.f); T[T_NOISE] = v_dup(0.5f); T[T_LOD] = v_dup(1.f);
    for (int j = 0; j < 7; j++) T[T_IN + j] = v_dup(0.f);
    { V4F a = { { 0.f, 1.f, 0.f, 1.f } }, b = { { 0.f, 0.f, 1.f, 1.f } }; T[T_TX0] = v_ldf(a); T[T_TX1] = v_ldf(b); }
    T[T_COMB] = v_dup(0.f);
    const int ncomp = prg.cc.opt_alpha ? 4 : 3;
    const int ni = prg.num_inputs < 7 ? prg.num_inputs : 7;
    const v4 *opp[2][NC][4];      /* [channel][cycle][operand]: the operands' table entries */
    for (int ch = 0; ch < 2; ch++) for (int c = 0; c < NC; c++) for (int q = 0; q < 4; q++)
        opp[ch][c][q] = &T[ch == CH_RGB ? prg.cop[c][q].rgb : prg.cop[c][q].a];
    /* [component][input]: the float's offset in the vertex (alpha is evaluated only with alpha, when the inputs
     * have four floats) */
    int off[4][7];
    for (int k = 0; k < 4; k++) for (int j = 0; j < ni; j++) off[k][j] = prg.off_in[j] + k;
    const m4 both = m_lanes(prg.both_lane[0], prg.both_lane[1], prg.both_lane[2], prg.both_lane[3]);
    const m4 lane3 = m_lanes(false, false, false, true);
    const v4 zero = v_dup(0.f), one = v_dup(1.f);
    for (int i = 0; i < nv; i++) {
        const float *v = base + (size_t)vx[i] * stride;
        v4 f[4];                  /* the corners of each component (lanes (0,0), (1,0), (0,1), (1,1)) */
        f[3] = zero;
        for (int k = 0; k < ncomp; k++) {
            const int ch = k < 3 ? CH_RGB : CH_A;
            for (int j = 0; j < ni; j++) T[T_IN + j] = v_dup(v[off[k][j]]);
            v4 comb = zero;
            for (int c = 0; c < NC; c++) {
                T[T_COMB] = comb;
                const v4 *const *q = opp[ch][c];
                comb = v_add(v_mul(v_sub(*q[0], *q[1]), *q[2]), *q[3]);
            }
            f[k] = comb;
        }
        /* each corner with the components in the lanes; then the coefficients of all four at once, the scalar
         * code's operations lane by lane: c00 = f00, cX = f10 - f00, cY = f01 - f00, cXY = f11 - f10 - f01 + f00,
         * f11 = f10 + f01 - f00 for a channel that does not read both textures */
        v_transpose4(f[0], f[1], f[2], f[3]);
        const v4 f00 = f[0], f10 = f[1], f01 = f[2];
        const v4 f11 = v_sel(both, f[3], v_sub(v_add(f10, f01), f00));
        v4 c0 = f00, c1 = v_sub(f10, f00), c2 = v_sub(f01, f00), c3 = v_add(v_sub(v_sub(f11, f10), f01), f00);
        if (ncomp == 3) { c0 = v_sel(lane3, one, c0); c1 = v_sel(lane3, zero, c1); c2 = v_sel(lane3, zero, c2); c3 = v_sel(lane3, zero, c3); }
        V4F *o = out + (size_t)i * 4;
        v_stf(o[0], c0); v_stf(o[1], c1); v_stf(o[2], c2); v_stf(o[3], c3);
    }
}

void coefs_vec(const ShaderProgram &prg, const float *base, int stride, const int *vx, int nv, V4F *out) {
    if (prg.ncycles == 2) coefs_vec_t<2>(prg, base, stride, vx, nv, out);
    else coefs_vec_t<1>(prg, base, stride, vx, nv, out);
}

/* the fog's range over the batch (lanes: fog color R, G, B, the factor) and its gray deviation (lane 1) */
struct FogRange { V4F mn, mx, gdev; };
inline void fog_range(const ShaderProgram &prg, const float *base, int stride, const int *vx, int nv, FogRange &fr) {
    v4 mn = v_dup(1e30f), mx = v_dup(-1e30f), gd = v_dup(0.f);
    for (int i = 0; i < nv; i++) {
        const v4 f = v_ld(base + (size_t)vx[i] * stride + prg.off_fog);
        mn = v_min(f, mn); mx = v_max(f, mx);
        const v4 d = v_abd(f, v_dup0(f));                              /* lane 1 |r - g|, lane 2 |r - b| */
        gd = v_max(v_add(d, v_rot1(d)), gd);
    }
    v_stf(fr.mn, mn); v_stf(fr.mx, mx); v_stf(fr.gdev, gd);
}
inline void fog_props(const FogRange &fr, BatchProps &bp) {
    float cs = 0.f;
    for (int k = 0; k < 3; k++) { const float s = fr.mx.f[k] - fr.mn.f[k]; cs = s > cs ? s : cs; }
    bp.fogc_const = cs < EPS; bp.fogc_gray = fr.gdev.f[1] < EPS; bp.fogf_const = fr.mx.f[3] - fr.mn.f[3] < EPS;
}

/* batch_props from the four-lane coefficients: the same minimums, maximums and sums, so the same class */
/* co: the nu distinct vertices' coefficients; uidx: each of the nv vertices' row (the minimums, maximums and largest
 * deviations are the same over the distinct ones; the sums go over all, in their order, as before) */
void batch_props_vec(const ShaderProgram &prg, const V4F *co, int nu, const int *uidx, int nv, const float *base, int stride,
                     const int *urep, BatchProps &bp) {
    bool live[2][4];
    for (int ch = 0; ch < 2; ch++) {
        const bool u0 = prg.ch_uses[ch][0], u1 = prg.ch_uses[ch][1];
        live[ch][0] = ch == CH_RGB || prg.cc.opt_alpha;
        live[ch][1] = live[ch][0] && u0; live[ch][2] = live[ch][0] && u1; live[ch][3] = live[ch][0] && u0 && u1;
    }
    const bool sd = (live[CH_RGB][1] && live[CH_RGB][2]) || (live[CH_A][1] && live[CH_A][2]);
    const bool lsum = live[CH_RGB][1] && live[CH_RGB][2];
    v4 mn[4], mx[4], gd = v_dup(0.f), sdev = v_dup(0.f);
    for (int c = 0; c < 4; c++) { mn[c] = v_dup(1e30f); mx[c] = v_dup(-1e30f); }
    const v4 one = v_dup(1.f);
    float s0 = 0.f, s1 = 0.f;
    for (int i = 0; i < nu; i++) {
        const V4F *o = co + (size_t)i * 4;
        const v4 x0 = v_ldf(o[0]), x1 = v_ldf(o[1]), x2 = v_ldf(o[2]), x3 = v_ldf(o[3]);
        mn[0] = v_min(x0, mn[0]); mx[0] = v_max(x0, mx[0]);
        mn[1] = v_min(x1, mn[1]); mx[1] = v_max(x1, mx[1]);
        mn[2] = v_min(x2, mn[2]); mx[2] = v_max(x2, mx[2]);
        mn[3] = v_min(x3, mn[3]); mx[3] = v_max(x3, mx[3]);
        /* the gray deviation |R - G| + |R - B| of the four coefficients at once (lane c: coefficient c) */
        v4 r, g, b;
        v_rgb_of4(x0, x1, x2, x3, r, g, b);
        gd = v_max(v_add(v_abd(r, g), v_abd(r, b)), gd);
        if (sd) sdev = v_max(v_abd(v_add(x1, x2), one), sdev);
    }
    if (lsum) for (int i = 0; i < nv; i++) {
        const V4F *o = co + (size_t)uidx[i] * 4;
        for (int k = 0; k < 3; k++) { s0 += fabsf(o[1].f[k]); s1 += fabsf(o[2].f[k]); }
    }
    V4F MN[4], MX[4], GD, SD;
    for (int c = 0; c < 4; c++) { v_stf(MN[c], mn[c]); v_stf(MX[c], mx[c]); }
    v_stf(GD, gd);
    v_stf(SD, sdev);
    for (int ch = 0; ch < 2; ch++) {
        const int k0 = ch == CH_RGB ? 0 : 3, k1 = ch == CH_RGB ? 3 : 4;
        for (int c = 0; c < 4; c++) {
            CoefProps &p = bp.c[ch][c];
            if (!live[ch][c]) {
                const bool one_ = ch == CH_A && c == 0 && !prg.cc.opt_alpha;
                p = CoefProps{ !one_, one_, true, true, true, !one_ };
                continue;
            }
            float lo = 1e30f, hi = -1e30f, spread = 0.f, one_dev = 0.f;
            for (int k = k0; k < k1; k++) {
                const float a = MN[c].f[k], b = MX[c].f[k];
                lo = a < lo ? a : lo; hi = b > hi ? b : hi;
                const float sp = b - a; spread = sp > spread ? sp : spread;
                const float d1 = fabsf(b - 1.f), d2 = fabsf(a - 1.f);
                const float o = d1 > d2 ? d1 : d2; one_dev = o > one_dev ? o : one_dev;
            }
            p.zero = lo > -EPS && hi < EPS;
            p.one = one_dev < EPS;
            p.cnst = spread < EPS;
            p.gray = ch == CH_A || GD.f[c] < EPS;
            p.nonneg = lo > -EPS;
            p.nonpos = hi < EPS;
        }
        float sdv = 0.f;
        for (int k = k0; k < k1; k++) sdv = SD.f[k] > sdv ? SD.f[k] : sdv;
        bp.sumone[ch] = live[ch][1] && live[ch][2] && sdv < EPS;
    }
    if (prg.off_fog >= 0) { FogRange fr; fog_range(prg, base, stride, urep, nu, fr); fog_props(fr, bp); }
    else bp.fogc_const = bp.fogc_gray = bp.fogf_const = true;
    bp.t1_dominant = s1 > s0;
}

/* batch_props_forms from the inputs where they lie: each input a coefficient copies, once */
void batch_props_forms_vec(const ShaderProgram &prg, const float *base, int stride, const int *vx, int nv, BatchProps &bp) {
    V4F MN[7], MX[7], GD[7];
    bool need[7] = {}, need_g[7] = {};
    for (int ch = 0; ch < 2; ch++) for (int c = 0; c < 4; c++) {
        const bool live = ch == CH_RGB || prg.cc.opt_alpha;
        const int8_t f = prg.coef_form[ch][c];
        if (live && f >= 0) { need[f] = true; if (ch == CH_RGB) need_g[f] = true; }
    }
    for (int j = 0; j < prg.num_inputs && j < 7; j++) {
        if (!need[j]) continue;
        v4 mn = v_dup(1e30f), mx = v_dup(-1e30f), gd = v_dup(0.f);
        for (int i = 0; i < nv; i++) {
            const v4 x = load_input(prg, base + (size_t)vx[i] * stride, j);
            mn = v_min(x, mn); mx = v_max(x, mx);
            if (need_g[j]) { const v4 d = v_abd(x, v_dup0(x)); gd = v_max(v_add(d, v_rot1(d)), gd); }
        }
        v_stf(MN[j], mn); v_stf(MX[j], mx); v_stf(GD[j], gd);
    }
    for (int ch = 0; ch < 2; ch++) {
        for (int c = 0; c < 4; c++) {
            CoefProps &p = bp.c[ch][c];
            const bool live = ch == CH_RGB || prg.cc.opt_alpha;
            const int8_t f = live ? prg.coef_form[ch][c] : (c == 0 ? FM_ONE : FM_ZERO);
            if (f == FM_ZERO) { p = CoefProps{ true, false, true, true, true, true }; continue; }
            if (f == FM_ONE) { p = CoefProps{ false, true, true, true, true, false }; continue; }
            const int j = f;
            const int k0 = ch == CH_RGB ? 0 : 3, k1 = ch == CH_RGB ? 3 : 4;
            float lo = 1e30f, hi = -1e30f, spread = 0.f, one_dev = 0.f;
            for (int k = k0; k < k1; k++) {
                const float mn = MN[j].f[k], mx = MX[j].f[k];
                lo = mn < lo ? mn : lo; hi = mx > hi ? mx : hi;
                const float sp = mx - mn; spread = sp > spread ? sp : spread;
                const float d1 = fabsf(mx - 1.f), d2 = fabsf(mn - 1.f);
                const float o = d1 > d2 ? d1 : d2; one_dev = o > one_dev ? o : one_dev;
            }
            p.zero = lo > -EPS && hi < EPS; p.one = one_dev < EPS; p.cnst = spread < EPS;
            p.gray = ch == CH_A || GD[j].f[1] < EPS; p.nonneg = lo > -EPS; p.nonpos = hi < EPS;
        }
        bp.sumone[ch] = false;
    }
    if (prg.off_fog >= 0) { FogRange fr; fog_range(prg, base, stride, vx, nv, fr); fog_props(fr, bp); }
    else bp.fogc_const = bp.fogc_gray = bp.fogf_const = true;
    bp.t1_dominant = false;
}

/* a vertex as the scalar code's VtxWork (the inputs, the fog, the texture coordinates; the coefficients from co) */
void load_work(const ShaderProgram &prg, const float *v, const V4F *co, VtxWork &w) {
    for (int t = 0; t < 2; t++) {
        if (prg.off_tc[t] >= 0) { w.tc[t][0] = v[prg.off_tc[t]]; w.tc[t][1] = v[prg.off_tc[t] + 1]; }
        else { w.tc[t][0] = w.tc[t][1] = 0.f; }
    }
    if (prg.off_fog >= 0) { const float *f = v + prg.off_fog; w.fogc[0] = f[0]; w.fogc[1] = f[1]; w.fogc[2] = f[2]; w.fogf = f[3]; }
    else { w.fogc[0] = w.fogc[1] = w.fogc[2] = 0.f; w.fogf = 0.f; }
    for (int j = 0; j < prg.num_inputs; j++) {
        const float *s = v + prg.off_in[j];
        w.in[j][0] = s[0]; w.in[j][1] = s[1]; w.in[j][2] = s[2]; w.in[j][3] = prg.in_size == 4 ? s[3] : 1.f;
    }
    if (co) for (int c = 0; c < 4; c++) {
        for (int k = 0; k < 3; k++) w.co[CH_RGB][c][k] = co[c].f[k];
        w.co[CH_A][c][0] = co[c].f[3];
    }
}

/* TUROK_PND_CHECK: the scalar code's coefficients and properties against the four-lane ones */
void check_batch(const ShaderProgram &prg, const float *base, int stride, int nv, const int *uidx, bool have_coefs, const BatchProps &bp) {
    static std::vector<VtxWork> w;
    if ((int)w.size() < nv) w.resize(nv);
    for (int i = 0; i < nv; i++) {
        load_work(prg, base + (size_t)i * stride, nullptr, w[i]);
        if (prg.need_coefs || have_coefs) compute_vertex_coefs(prg, w[i]);
        if (have_coefs) {
            const V4F *o = &vco[(size_t)uidx[i] * 4];
            for (int c = 0; c < 4; c++) {
                bool same = memcmp(&w[i].co[CH_A][c][0], &o[c].f[3], 4) == 0;
                for (int k = 0; k < 3; k++) same = same && memcmp(&w[i].co[CH_RGB][c][k], &o[c].f[k], 4) == 0;
                if (!same && check_diffs++ < 16)
                    fprintf(stderr, "[pnd] CHECK shader %016llx:%08x vertex %d coefficient %d: scalar %g %g %g %g, vector %g %g %g %g\n",
                            (unsigned long long)prg.id0, prg.id1, i, c, w[i].co[CH_RGB][c][0], w[i].co[CH_RGB][c][1], w[i].co[CH_RGB][c][2],
                            w[i].co[CH_A][c][0], o[c].f[0], o[c].f[1], o[c].f[2], o[c].f[3]);
            }
        }
    }
    BatchProps ref;
    if (prg.need_coefs) batch_props(prg, w.data(), nv, ref); else batch_props_forms(prg, w.data(), nv, ref);
    if (props_key(ref) != props_key(bp) && check_diffs++ < 16)
        fprintf(stderr, "[pnd] CHECK shader %016llx:%08x: batch class scalar %llx, vector %llx\n",
                (unsigned long long)prg.id0, prg.id1, (unsigned long long)props_key(ref), (unsigned long long)props_key(bp));
}

/* the batch's distinct vertices (2026-12-08): Fast3D writes a vertex once for each triangle that uses it, so a
 * batch repeats most of them. Each distinct float record is computed once (uidx: each vertex's row, urep: each row's
 * first vertex); two records equal to the bit give the same output, so the vertices handed to GL are the same. */
/* TUROK_PND_DEDUP (2026-12-08, round 3): 0 every vertex computed (round 1's path, the default), 1 the distinct ones
 * found by memcmp (round 2), 2 the same with an inline word compare. The SS1 measured round 2 slower in the game
 * (2.7 vertices a distinct one, memcmp ~4.5 percent of the game's thread); pndbench on the captured frames decides. */
int dedup_mode = 1;
std::vector<int> uidx_buf, urep_buf;
std::vector<PV> upv;
std::vector<V4F> ucol;
std::vector<uint8_t> ubad;
int dedup_vertices(const float *base, int stride, int nv, int *uidx, int *urep) {
    const int TAB = 4096;
    static uint32_t tab[TAB];     /* generation << 12 | row */
    static uint32_t gen = 0;
    if (dedup_mode == 0 || nv > 2048) { for (int i = 0; i < nv; i++) uidx[i] = urep[i] = i; return nv; }
    if (++gen >= (1u << 20)) { memset(tab, 0, sizeof tab); gen = 1; }
    const size_t bytes = (size_t)stride * sizeof(float);
    int nu = 0;
    for (int i = 0; i < nv; i++) {
        const float *v = base + (size_t)i * stride;
        uint32_t a, b, c, d;
        memcpy(&a, v, 4); memcpy(&b, v + 1, 4); memcpy(&c, v + 2, 4); memcpy(&d, v + 3, 4);
        uint32_t h = ((a * 0x9E3779B1u) ^ (b * 0x85EBCA77u) ^ (c * 0xC2B2AE3Du) ^ (d * 0x27D4EB2Fu)) >> 20;
        for (;;) {
            const uint32_t e = tab[h];
            if ((e >> 12) != gen) { tab[h] = gen << 12 | (uint32_t)nu; urep[nu] = i; uidx[i] = nu++; break; }
            const int r = (int)(e & 0xfff);
            const float *w = base + (size_t)urep[r] * stride;
            bool same;
            if (dedup_mode == 1) same = !memcmp(v, w, bytes);
            else {
                same = true;
                for (int k = 0; k < stride; k++) {
                    uint32_t x, y; memcpy(&x, v + k, 4); memcpy(&y, w + k, 4);
                    if (x != y) { same = false; break; }
                }
            }
            if (same) { uidx[i] = r; break; }
            h = (h + 1) & (TAB - 1);
        }
    }
    return nu;
}

/* the primary color's sources for a plan whose slots are all copies (fast_emit): per lane a float of the vertex
 * (its offset) or a constant */
struct CopySrc { int off[4]; float cst[4]; bool direct; };
void copy_src(const ShaderProgram &prg, const Plan &p, CopySrc &s) {
    for (int l = 0; l < 4; l++) { s.off[l] = -1; s.cst[l] = 1.f; }
    auto set = [&](int l, int8_t f, bool alpha_slot, int k) {
        switch (f) {
            case FM_ZERO: s.cst[l] = 0.f; return;
            case FM_ONE: s.cst[l] = 1.f; return;
            case FM_FOGF: if (prg.off_fog >= 0) s.off[l] = prg.off_fog + 3; else s.cst[l] = 0.f; return;
            case FM_FOGC: if (prg.off_fog >= 0) s.off[l] = prg.off_fog + (alpha_slot ? 0 : k); else s.cst[l] = 0.f; return;
            default:
                if (f >= 8) { if (prg.in_size == 4) s.off[l] = prg.off_in[f - 8] + 3; else s.cst[l] = 1.f; return; }
                s.off[l] = prg.off_in[f] + (alpha_slot ? 0 : k);
        }
    };
    if (p.slot[S_PRGB].used) for (int k = 0; k < 3; k++) set(k, p.slot_form[S_PRGB], false, k);
    if (p.slot[S_PA].used) set(3, p.slot_form[S_PA], true, 0);
    s.direct = s.off[0] >= 0 && s.off[1] == s.off[0] + 1 && s.off[2] == s.off[0] + 2 && s.off[3] == s.off[0] + 3;
}

/* lane masks: their or, and, whether any lane is set; |a| < b (b > 0) per lane; lane 0 or 3 in all four */
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
inline m4 m_or(m4 a, m4 b) { return vorrq_u32(a, b); }
inline m4 m_and(m4 a, m4 b) { return vandq_u32(a, b); }
inline bool m_any(m4 a) { const uint32x2_t h = vorr_u32(vget_low_u32(a), vget_high_u32(a)); return (vget_lane_u32(h, 0) | vget_lane_u32(h, 1)) != 0; }
inline m4 v_abs_lt(v4 a, float b) { return vcaltq_f32(a, vdupq_n_f32(b)); }
inline v4 v_dup3(v4 a) { return vdupq_lane_f32(vget_high_f32(a), 1); }
#elif defined(__SSE2__) || defined(_M_X64) || defined(_M_AMD64)
inline m4 m_or(m4 a, m4 b) { return _mm_or_ps(a, b); }
inline m4 m_and(m4 a, m4 b) { return _mm_and_ps(a, b); }
inline bool m_any(m4 a) { return _mm_movemask_ps(a) != 0; }
inline m4 v_abs_lt(v4 a, float b) { return _mm_cmplt_ps(_mm_andnot_ps(_mm_set1_ps(-0.f), a), _mm_set1_ps(b)); }
inline v4 v_dup3(v4 a) { return _mm_shuffle_ps(a, a, _MM_SHUFFLE(3, 3, 3, 3)); }
#else
inline m4 m_or(m4 a, m4 b) { m4 r; for (int i = 0; i < 4; i++) r.b[i] = a.b[i] || b.b[i]; return r; }
inline m4 m_and(m4 a, m4 b) { m4 r; for (int i = 0; i < 4; i++) r.b[i] = a.b[i] && b.b[i]; return r; }
inline bool m_any(m4 a) { return a.b[0] || a.b[1] || a.b[2] || a.b[3]; }
inline m4 v_abs_lt(v4 a, float b) { m4 r; for (int i = 0; i < 4; i++) r.b[i] = fabsf(a.f[i]) < b; return r; }
inline v4 v_dup3(v4 a) { return v_dup(a.f[3]); }
#endif

/* n / d on the lanes asked for (bits 0-3: 7 = R, G, B; 8 = alpha; 1 = red) as safe_div makes them: IEEE
 * divisions (VFP, one a lane), the lanes where |d| < 1e-4 set to 0 and marked in deg (div_degenerate) */
inline v4 safe_div_lanes(v4 n, v4 d, int lanes, m4 lane_mask, m4 &deg) {
    V4F N, D, Q;
    v_stf(N, n); v_stf(D, d);
    Q.f[0] = Q.f[1] = Q.f[2] = Q.f[3] = 0.f;
    if (lanes & 1) Q.f[0] = N.f[0] / D.f[0];
    if (lanes & 2) Q.f[1] = N.f[1] / D.f[1];
    if (lanes & 4) Q.f[2] = N.f[2] / D.f[2];
    if (lanes & 8) Q.f[3] = N.f[3] / D.f[3];
    const m4 z = m_and(v_abs_lt(d, 1e-4f), lane_mask);
    deg = m_or(deg, z);
    return v_sel(z, v_dup(0.f), v_ldf(Q));
}

/* a slot's recipe on all four lanes (recipe_value), the quotients on the lanes asked for */
inline v4 recipe_vec(uint8_t r, v4 c00, v4 x, v4 y, v4 xy, v4 fogv, int lanes, m4 lane_mask, m4 &deg) {
    switch (r) {
        case R_C00: return c00;
        case R_CX: return x;
        case R_CY: return y;
        case R_CXY: return xy;
        case R_C00_CX: return v_add(c00, x);
        case R_C00_CY: return v_add(c00, y);
        case R_NEG_C00: return v_neg(c00);
        case R_C00_HALF: return v_add(c00, v_dup(0.5f));
        case R_ONE: return v_dup(1.f);
        case R_ZERO: return v_dup(0.f);
        case R_FOGC: return v_sel(m_lanes(false, false, false, true), v_dup0(fogv), fogv);   /* fogc[k < 3 ? k : 0] */
        case R_FOGF: return v_dup3(fogv);
        case R_W: return safe_div_lanes(x, v_sub(v_dup(1.f), y), lanes, lane_mask, deg);
        case R_M_X: return safe_div_lanes(c00, v_sub(v_dup(1.f), x), lanes, lane_mask, deg);
        case R_M_XY: {
            const v4 one = v_dup(1.f), omy = v_sub(one, y);
            const v4 wv = safe_div_lanes(x, omy, lanes, lane_mask, deg);
            return safe_div_lanes(c00, v_mul(v_sub(one, wv), omy), lanes, lane_mask, deg);
        }
        default: return v_dup(0.f);
    }
}

/* a stage constant's value at a vertex (slot_value, the same numbers to the bit) from the vertex's coefficients
 * (co, the plan not a copy) or its floats (fast_emit: form_value); bad: a quotient was 0 / 0. For the average of a
 * demoted constant over the batch, which the real level-1 frames take a few times a frame (2026-12-09). */
inline void kslot_value(const ShaderProgram &prg, const Plan &p, int sl, const float *v, const V4F *co, float out[3], bool &bad) {
    const SlotVal &sv = p.slot[sl];
    const bool alpha_slot = slot_is_alpha(sl);
    const int ofog = prg.off_fog;
    const v4 zero = v_dup(0.f);
    const v4 fogv = ofog >= 0 ? v_ld(v + ofog) : zero;
    if (sv.recipe == R_FOGC) { V4F F; v_stf(F, fogv); out[0] = F.f[0]; out[1] = F.f[1]; out[2] = F.f[2]; return; }
    const v4 C1 = v_ldf(co[1]), C2 = v_ldf(co[2]), C3 = v_ldf(co[3]);
    v4 c00 = v_ldf(co[0]), x = p.mapping ? C2 : C1, y = p.mapping ? C1 : C2, xy = C3;
    if (p.variant) { x = v_add(v_add(C1, C2), C3); y = zero; xy = zero; }
    if (p.fogmode == 2) {
        const float f = v[ofog + 3], g = 1.f - f;
        const v4 gv = v_lane3(v_dup(g), 1.f);
        c00 = v_add(v_mul(gv, c00), v_mul(v_lane3(v_dup(f), 0.f), v_lane3(fogv, 0.f)));
        x = v_mul(x, gv); y = v_mul(y, gv); xy = v_mul(xy, gv);
    }
    /* one value (the alpha lane, or red for a gray RGB value in an alpha slot) or the three RGB lanes */
    const bool one = sv.ch == CH_A || alpha_slot;
    const int lane = sv.ch == CH_A ? 3 : 0;
    const int lanes = one ? (1 << lane) : 7;
    const m4 mask = m_lanes((lanes & 1) != 0, (lanes & 2) != 0, (lanes & 4) != 0, (lanes & 8) != 0);
    m4 deg = m_lanes(false, false, false, false);
    V4F R;
    v_stf(R, recipe_vec(sv.recipe, c00, x, y, xy, fogv, lanes, mask, deg));
    bad = m_any(deg);
    if (one) out[0] = out[1] = out[2] = R.f[lane];
    else { out[0] = R.f[0]; out[1] = R.f[1]; out[2] = R.f[2]; }
}

void draw_range(ShaderProgram &prg, const float *buf, int stride, int tri0, int ntri, bool may_split) {
    const int nv = ntri * 3;
    const float *base = buf + (size_t)tri0 * 3 * stride;
    /* 1. the polynomial's coefficients (when the batch's class needs them) and the class -> the plan */
    if ((int)uidx_buf.size() < nv) { uidx_buf.resize(nv); urep_buf.resize(nv); }
    int *uidx = uidx_buf.data(), *urep = urep_buf.data();
    const int nu = dedup_vertices(base, stride, nv, uidx, urep);
    bool have_coefs = false;
    auto compute_coefs = [&]() {
        if (vco.size() < (size_t)nu * 4) vco.resize((size_t)nu * 4);
        coefs_vec(prg, base, stride, urep, nu, vco.data());
        have_coefs = true;
    };
    BatchProps bp;
    if (prg.need_coefs) { compute_coefs(); batch_props_vec(prg, vco.data(), nu, uidx, nv, base, stride, urep, bp); }
    else batch_props_forms_vec(prg, base, stride, urep, nu, bp);
    if (check_mode) check_batch(prg, base, stride, nv, uidx, have_coefs, bp);
    const uint64_t key = props_key(bp);
    const Plan *plan = nullptr;
    for (auto &e : prg.plans) if (e.first == key) { plan = &e.second; break; }
    if (!plan) {
        Plan np = make_plan(prg, bp);
        flush_pending();   /* a pending draw points into prg.plans, which may move as it grows */
        plan_forms(prg, np);
        prg.plans.emplace_back(key, np);
        plan = &prg.plans.back().second;
        log_plan(prg, *plan, key);
    }
    if (!plan->fast_emit && !have_coefs) compute_coefs();
    /* an approximated plan may be exact for the batch's parts where the primitive / environment color holds */
    if (plan->quality >= 4 && may_split && split_by_uniform_inputs(prg, buf, stride, tri0, ntri)) return;
    if (plan->quality >= 4) st_cur.approx++;

    /* 2. the draw's state; the stage constants: the first vertex's value (one where it is defined), or the batch's
     * average for a demoted one (the scalar code, a vertex or a few) */
    const Plan &p = *plan;
    PndDrawState d;
    memset(&d, 0, sizeof d);
    d.plan = plan;
    fill_fixed_state(d, prg);
    fill_tex_state(d, prg, p);
    d.fog = p.fogmode == 3;
    if (d.fog) { const float *f = base + prg.off_fog; d.fogc[0] = f[0]; d.fogc[1] = f[1]; d.fogc[2] = f[2]; d.fogc[3] = 1.f; }
    for (int s = 0; s < 2; s++) {
        const int slots[2] = { s ? S_K1RGB : S_K0RGB, s ? S_K1A : S_K0A };
        for (int q = 0; q < 2; q++) {
            const int sl = slots[q];
            if (!p.slot[sl].used) continue;
            float v[3], acc[3] = { 0, 0, 0 };
            int n = 0;
            VtxWork w;
            for (int i = 0; i < nv; i++) {
                bool bad = false;
                if (p.fast_emit) {
                    load_work(prg, base + (size_t)i * stride, nullptr, w);
                    form_value(p.slot_form[sl], w, slot_is_alpha(sl), v);
                } else kslot_value(prg, p, sl, base + (size_t)i * stride, &vco[(size_t)uidx[i] * 4], v, bad);
                if (bad) continue;
                for (int c = 0; c < 3; c++) acc[c] += v[c];
                n++;
                if (!p.slot[sl].demoted) break;
            }
            if (!n) n = 1;
            if (q == 0) for (int c = 0; c < 3; c++) d.k[s][c] = clamp01(acc[c] / n);
            else d.k[s][3] = clamp01(acc[0] / n);
        }
    }

    /* 3. the vertices for GL: each distinct one computed once (upv, its color unrounded in ucol), then handed over
     * in the batch's order (or, TUROK_PND_INDEXED, once each with indices) */
    if ((int)upv.size() < nu) { upv.resize(nu); ucol.resize(nu); ubad.resize(nu); }
    PV *pv = upv.data();
    /* without distinct vertices (nu == nv, uidx the identity) and array draws: computed straight into the frame's
     * array, as in round 1 */
    const bool direct = nu == nv && !indexed && (dedup_mode == 0 || nv > 2048);
    int dfirst = 0;
    if (direct) { pv = reserve(nv); dfirst = vb_used; }
    V4F *ucl = ucol.data();
    uint8_t *ub = ubad.data();     /* bit 0: P.rgb's quotient 0 / 0, bit 1: P.a's */
    bool any_bad = false;
    const int u0 = p.unit_tex[0] >= 0 ? p.unit_tex[0] : 0, u1 = p.unit_tex[1] >= 0 ? p.unit_tex[1] : 0;
    const int otc0 = prg.off_tc[u0], otc1 = prg.off_tc[u1], ofog = prg.off_fog;
    auto emit = [&](int u, const float *v, v4 col) {
        PV &o = pv[u];
        v_st(&o.x, v_ld(v));
        v_rgba8(o.c, col);
        if (otc0 >= 0) { o.s0 = v[otc0]; o.t0 = v[otc0 + 1]; } else { o.s0 = o.t0 = 0.f; }
        if (otc1 >= 0) { o.s1 = v[otc1]; o.t1 = v[otc1 + 1]; } else { o.s1 = o.t1 = 0.f; }
        o.fog = ofog >= 0 ? v[ofog + 3] : 0.f;
    };
    if (p.fast_emit) {
        CopySrc cs;
        copy_src(prg, p, cs);
        const int o0 = cs.off[0], o3 = cs.off[3];
        const bool rgb_run = o0 >= 0 && cs.off[1] == o0 + 1 && cs.off[2] == o0 + 2 && o0 + 4 <= stride;   /* R, G, B in a row */
        const bool rgb_one = o0 >= 0 && cs.off[1] == o0 && cs.off[2] == o0;                                 /* one float in all three */
        const bool rgb_cst = cs.off[0] < 0 && cs.off[1] < 0 && cs.off[2] < 0;
        if (cs.direct) {
            for (int u = 0; u < nu; u++) { const float *v = base + (size_t)urep[u] * stride; emit(u, v, v_ld(v + o0)); }
        } else if (rgb_run || rgb_one || rgb_cst) {
            const v4 kc = v_ld(cs.cst);
            for (int u = 0; u < nu; u++) {
                const float *v = base + (size_t)urep[u] * stride;
                const v4 c = rgb_run ? v_ld(v + o0) : (rgb_one ? v_dup(v[o0]) : kc);
                emit(u, v, v_lane3(c, o3 >= 0 ? v[o3] : cs.cst[3]));
            }
        } else {
            for (int u = 0; u < nu; u++) {
                const float *v = base + (size_t)urep[u] * stride;
                V4F c;
                for (int l = 0; l < 4; l++) c.f[l] = cs.off[l] >= 0 ? v[cs.off[l]] : cs.cst[l];
                emit(u, v, v_ldf(c));
            }
        }
    } else {
        const SlotVal &sr = p.slot[S_PRGB], &sa = p.slot[S_PA];
        const bool prgb = sr.used, pa = sa.used;
        const bool fold = p.fogmode == 2;
        /* the lanes each slot's quotients need: P.rgb its RGB lanes or alpha's; P.a alpha's or red's */
        const int lanes_r = sr.ch == CH_A ? 8 : 7, lanes_a = sa.ch == CH_A ? 8 : 1;
        const m4 mask_r = m_lanes((lanes_r & 1) != 0, (lanes_r & 2) != 0, (lanes_r & 4) != 0, (lanes_r & 8) != 0);
        const m4 mask_a = m_lanes((lanes_a & 1) != 0, (lanes_a & 2) != 0, (lanes_a & 4) != 0, (lanes_a & 8) != 0);
        const m4 lane3 = m_lanes(false, false, false, true), none = m_lanes(false, false, false, false);
        const v4 one = v_dup(1.f), zero = v_dup(0.f);
        m4 anym = none;
        for (int u = 0; u < nu; u++) {
            const float *v = base + (size_t)urep[u] * stride;
            const V4F *o = &vco[(size_t)u * 4];
            const v4 C1 = v_ldf(o[1]), C2 = v_ldf(o[2]), C3 = v_ldf(o[3]);
            v4 c00 = v_ldf(o[0]), x = p.mapping ? C2 : C1, y = p.mapping ? C1 : C2, xy = C3;
            if (p.variant) { x = v_add(v_add(C1, C2), C3); y = zero; xy = zero; }
            const v4 fogv = ofog >= 0 ? v_ld(v + ofog) : zero;
            if (fold) {
                /* RGB: c00 = (1 - f) c00 + f F, the others * (1 - f); alpha as it is (* 1, + 0 * 0) */
                const float f = v[ofog + 3], g = 1.f - f;
                const v4 gv = v_lane3(v_dup(g), 1.f);
                c00 = v_add(v_mul(gv, c00), v_mul(v_lane3(v_dup(f), 0.f), v_lane3(fogv, 0.f)));
                x = v_mul(x, gv); y = v_mul(y, gv); xy = v_mul(xy, gv);
            }
            m4 dr = none, da = none;
            v4 c = one;
            if (prgb) {
                if (sr.recipe == R_FOGC) c = fogv;
                else {
                    c = recipe_vec(sr.recipe, c00, x, y, xy, fogv, lanes_r, mask_r, dr);
                    if (sr.ch == CH_A) c = v_dup3(c);
                }
            }
            v4 av = one;           /* P.a, in lane 3 */
            if (pa) {
                if (sa.recipe == R_FOGC) av = v_dup0(fogv);
                else {
                    const v4 r = recipe_vec(sa.recipe, c00, x, y, xy, fogv, lanes_a, mask_a, da);
                    av = sa.ch == CH_A ? r : v_dup0(r);
                }
            }
            const v4 col = v_sel(lane3, av, c);
            v_stf(ucl[u], col);
            emit(u, v, col);
            anym = m_or(anym, m_or(dr, da));
            ub[u] = 0;
            if (m_any(m_or(dr, da))) ub[u] = (uint8_t)((m_any(dr) ? 1 : 0) | (m_any(da) ? 2 : 0));
        }
        any_bad = m_any(anym);
    }
    st_cur.unique += nu;
    st_cur.vertices += nv;
    if (!any_bad && indexed) {
        /* each distinct vertex once, and the batch's triangles as indices into them */
        PV *out = reserve(nu);
        const int vfirst = vb_used;
        memcpy(out, pv, (size_t)nu * sizeof(PV));
        vb_used += nu;
        uint16_t *ix = reserve_idx(nv, vfirst);
        const int ifirst = ib_used;
        for (int i = 0; i < nv; i++) ix[i] = (uint16_t)(vfirst + uidx[i]);
        ib_used += nv;
        submit(d, ifirst, nv);
        return;
    }
    PV *out = direct ? pv : reserve(nv);
    const int first = direct ? dfirst : vb_used;
    if (!any_bad) {
        if (!direct) for (int i = 0; i < nv; i++) out[i] = pv[uidx[i]];
    } else {
        /* a vertex where a quotient is 0 / 0 takes its triangle's other vertices' value (per triangle, so a vertex
         * shared by two triangles may get two values: these batches are handed over vertex by vertex) */
        for (int t = 0; t < nv; t += 3) {
            V4F col[3];
            bool bad_c[3], bad_a[3];
            for (int i = 0; i < 3; i++) {
                const int u = uidx[t + i];
                col[i] = ucl[u]; bad_c[i] = (ub[u] & 1) != 0; bad_a[i] = (ub[u] & 2) != 0;
            }
            for (int i = 0; i < 3; i++) {
                if (bad_c[i]) {
                    float acc[3] = { 0, 0, 0 }; int n = 0;
                    for (int j = 0; j < 3; j++) if (!bad_c[j]) { for (int c = 0; c < 3; c++) acc[c] += col[j].f[c]; n++; }
                    if (n) for (int c = 0; c < 3; c++) col[i].f[c] = acc[c] / n;
                }
                if (bad_a[i]) {
                    float acc = 0; int n = 0;
                    for (int j = 0; j < 3; j++) if (!bad_a[j]) { acc += col[j].f[3]; n++; }
                    if (n) col[i].f[3] = acc / n;
                }
            }
            for (int i = 0; i < 3; i++) {
                if (!direct) out[t + i] = pv[uidx[t + i]];
                if (bad_c[0] || bad_c[1] || bad_c[2] || bad_a[0] || bad_a[1] || bad_a[2]) v_rgba8(out[t + i].c, v_ldf(col[i]));
            }
        }
    }
    vb_used += nv;
    if (indexed) {
        uint16_t *ix = reserve_idx(nv, first);
        const int ifirst = ib_used;
        for (int i = 0; i < nv; i++) ix[i] = (uint16_t)(first + i);
        ib_used += nv;
        submit(d, ifirst, nv);
        return;
    }
    submit(d, first, nv);
}

/* ------------------------------------------------------------------ frames captured (TUROK_PND_DUMP)
 * TUROK_PND_DUMP=<file> captures frame 600 into <file>; <file>:<n> frame n; <base>:<n1>,<n2>,... each of those frames
 * into <base>_<n>.bin. Everything the backend is handed in the frame, for mister/pndbench.cpp to replay on the PC or
 * the ARM: each batch's floats, its shader, depth / blend modes, viewport, scissor, the two tiles' textures and
 * sampler settings; the clears. Not the texture images (the replay draws with its own). */
FILE *dump_f = nullptr;
long frame_no = 0;
long dump_frames[16]; int dump_nframes = 0;
bool dump_multi = false;
const char *dump_path = nullptr;
char dump_cur[600];
struct DumpTex { uint8_t linear; uint32_t cms, cmt; };

void dump_put(const void *p, size_t n) { if (dump_f && fwrite(p, 1, n, dump_f) != n) { fclose(dump_f); dump_f = nullptr; } }
void dump_u32(uint32_t v) { dump_put(&v, 4); }

void dump_draw(const float *buf, size_t len, size_t ntri) {
    const ShaderProgram &prg = *cur_prg;
    dump_u32(1);
    dump_put(&prg.id0, 8); dump_u32(prg.id1);
    const uint8_t dm[6] = { st_depth_test, st_depth_mask, st_depth_compare, st_depth_prim, st_blend, st_modulate };
    dump_put(dm, 6); dump_u32(st_zmode);
    for (int i = 0; i < 4; i++) dump_u32((uint32_t)vp[i]);
    for (int i = 0; i < 4; i++) dump_u32((uint32_t)sc[i]);
    for (int t = 0; t < 2; t++) {
        const GLuint id = tile_tex[t];
        auto it = textures.find(id);
        DumpTex d = { 0, 0, 0 };
        if (it != textures.end()) { d.linear = it->second.linear; d.cms = it->second.cms; d.cmt = it->second.cmt; }
        dump_u32(id); dump_put(&d.linear, 1); dump_u32(d.cms); dump_u32(d.cmt);
    }
    dump_u32((uint32_t)ntri); dump_u32((uint32_t)len);
    dump_put(buf, len * sizeof(float));
}

/* ------------------------------------------------------------------ the API */

const char *pnd_get_name(void) { return "Pinedra GPU (OpenGL 1.4 fixed function)"; }
int pnd_get_max_texture_size(void) { return 1024; }
struct GfxClipParameters pnd_get_clip_parameters(void) { return { false, false }; }

void pnd_unload_shader(struct ShaderProgram *old_prg) { (void)old_prg; }
void pnd_load_shader(struct ShaderProgram *new_prg) { cur_prg = new_prg; }

struct ShaderProgram *pnd_create_and_load_new_shader(uint64_t shader_id0, uint32_t shader_id1) {
    flush_pending();   /* the pool may move plans a pending draw points at: issue it first */
    ShaderProgram &prg = shader_pool[std::make_pair(shader_id0, shader_id1)];
    prg.id0 = shader_id0; prg.id1 = shader_id1; prg.plans.clear();
    gfx_cc_get_features(shader_id0, shader_id1, &prg.cc);
    const struct CCFeatures &cc = prg.cc;
    int off = 4;
    for (int t = 0; t < 2; t++) {
        prg.off_tc[t] = -1; prg.clamp[t][0] = cc.clamp[t][0]; prg.clamp[t][1] = cc.clamp[t][1];
        if (!cc.used_textures[t]) continue;
        prg.off_tc[t] = off; off += 2;
        for (int j = 0; j < 2; j++) if (cc.clamp[t][j]) off += 1;
    }
    prg.off_fog = -1;
    if (cc.opt_fog) { prg.off_fog = off; off += 4; }
    if (cc.opt_grayscale) off += 4;
    prg.in_size = cc.opt_alpha ? 4 : 3;
    prg.num_inputs = cc.num_inputs;
    for (int j = 0; j < 7; j++) prg.off_in[j] = -1;
    for (int j = 0; j < cc.num_inputs && j < 7; j++) { prg.off_in[j] = off; off += prg.in_size; }
    prg.num_floats = off;
    prg.used_textures[0] = cc.used_textures[0]; prg.used_textures[1] = cc.used_textures[1];
    prg.ncycles = cc.opt_2cyc ? 2 : 1;
    memcpy(prg.item, cc.c, sizeof prg.item);
    if (prg.ncycles == 2) {       /* a second cycle that passes the first through is no cycle (gfx_soft make_plan) */
        const uint8_t *r1 = cc.c[1][0], *a1 = cc.c[1][1];
        const bool rid = r1[0] == SHADER_0 && r1[1] == SHADER_0 && r1[2] == SHADER_0 && r1[3] == SHADER_COMBINED;
        const bool aid = !cc.opt_alpha || (a1[0] == SHADER_0 && a1[1] == SHADER_0 && a1[2] == SHADER_0 && a1[3] == SHADER_COMBINED);
        if (rid && aid) prg.ncycles = 1;
    }
    /* which textures each channel reads, and in which form */
    bool rgb_col[2] = { false, false }, rgb_alp[2] = { false, false };
    for (int ch = 0; ch < 2; ch++) for (int t = 0; t < 2; t++) prg.ch_uses[ch][t] = false;
    for (int c = 0; c < prg.ncycles; c++) for (int ch = 0; ch < 2; ch++) for (int k = 0; k < 4; k++) {
        const uint8_t it = cc.c[c][ch][k];
        const int t = (it == SHADER_TEXEL0 || it == SHADER_TEXEL0A) ? 0 : ((it == SHADER_TEXEL1 || it == SHADER_TEXEL1A) ? 1 : -1);
        if (t < 0) continue;
        prg.ch_uses[ch][t] = true;
        if (ch == CH_RGB) { if (it == SHADER_TEXEL0A || it == SHADER_TEXEL1A) rgb_alp[t] = true; else rgb_col[t] = true; }
    }
    prg.approx_struct = false;
    for (int t = 0; t < 2; t++) {
        prg.rgb_tex_alpha[t] = rgb_alp[t] && !rgb_col[t];
        if (rgb_alp[t] && rgb_col[t]) prg.approx_struct = true;
    }
    /* the four-lane program (coefs_vec) */
    {
        auto slot_of = [&](uint8_t it) -> uint8_t {
            switch (it) {
                case SHADER_0: return T_ZERO;
                case SHADER_1: return T_ONE;
                case SHADER_NOISE: return T_NOISE;
                case SHADER_LOD_FRAC: return T_LOD;
                case SHADER_TEXEL0: case SHADER_TEXEL0A: return T_TX0;
                case SHADER_TEXEL1: case SHADER_TEXEL1A: return T_TX1;
                case SHADER_COMBINED: return T_COMB;
                default:
                    if (it >= SHADER_INPUT_1 && it <= SHADER_INPUT_7)
                        return (it - SHADER_INPUT_1) < prg.num_inputs ? (uint8_t)(T_IN + it - SHADER_INPUT_1) : (uint8_t)T_ZERO;
                    return T_ZERO;
            }
        };
        for (int c = 0; c < 2; c++) for (int k = 0; k < 4; k++) {
            prg.cop[c][k].rgb = slot_of(prg.item[c][CH_RGB][k]);
            prg.cop[c][k].a = slot_of(prg.item[c][CH_A][k]);
        }
        const bool r0 = prg.ch_uses[CH_RGB][0], r1 = prg.ch_uses[CH_RGB][1];
        const bool a0 = prg.ch_uses[CH_A][0], a1 = prg.ch_uses[CH_A][1];
        prg.both_lane[0] = prg.both_lane[1] = prg.both_lane[2] = r0 && r1; prg.both_lane[3] = a0 && a1;
    }
    /* multilinear in the texels? (a texel times itself, COMBINED times COMBINED): probe at the centre */
    {
        unsigned seed = 12345u;
        auto rnd = [&]() { seed = seed * 1103515245u + 12345u; return (float)((seed >> 8) & 0xffff) / 65535.f; };
        float in[7][4];
        for (int trial = 0; trial < 3 && !prg.approx_struct; trial++) {
            for (int j = 0; j < 7; j++) for (int k = 0; k < 4; k++) in[j][k] = rnd();
            for (int ch = 0; ch < 2; ch++) for (int k = 0; k < (ch ? 1 : 3); k++) {
                float co[4];
                coefs_of(prg, ch, k, in, co);
                const float x = 0.3f, y = 0.7f;
                const float lin = co[0] + co[1] * x + co[2] * y + co[3] * x * y;
                const float real = eval_at(prg, ch, k, in, prg.ch_uses[ch][0] ? x : 0.f, prg.ch_uses[ch][1] ? y : 0.f);
                if (fabsf(lin - real) > 1e-3f) prg.approx_struct = true;
            }
        }
    }
    /* which coefficients are 0, 1 or an input copied whatever the inputs: those need no evaluation a vertex */
    {
        unsigned seed = 777u;
        auto rnd = [&]() { seed = seed * 1103515245u + 12345u; return (float)((seed >> 8) & 0xffff) / 65535.f; };
        uint32_t cand[2][4];      /* bit 0 zero, 1 one, 2 + j input j */
        for (int ch = 0; ch < 2; ch++) for (int c = 0; c < 4; c++) cand[ch][c] = 0xffffffffu;
        for (int trial = 0; trial < 4; trial++) {
            float in[7][4], rgb[4][3], al[4];
            for (int j = 0; j < 7; j++) for (int k = 0; k < 4; k++) in[j][k] = 0.05f + 0.9f * rnd();
            coefs_rgb(prg, in, rgb);
            coefs_of(prg, CH_A, 0, in, al);
            for (int ch = 0; ch < 2; ch++) for (int c = 0; c < 4; c++) {
                const int nk = ch == CH_RGB ? 3 : 1;
                for (int k = 0; k < nk; k++) {
                    const float v = ch == CH_RGB ? rgb[c][k] : al[c];
                    const int comp = ch == CH_RGB ? k : 3;
                    if (fabsf(v) > 1e-5f) cand[ch][c] &= ~1u;
                    if (fabsf(v - 1.f) > 1e-5f) cand[ch][c] &= ~2u;
                    for (int j = 0; j < 7; j++) if (j >= prg.num_inputs || fabsf(v - in[j][comp]) > 1e-5f) cand[ch][c] &= ~(4u << j);
                }
            }
        }
        prg.need_coefs = prg.used_textures[0] && prg.used_textures[1];   /* the blend's properties need the values */
        for (int ch = 0; ch < 2; ch++) for (int c = 0; c < 4; c++) {
            const uint32_t m = cand[ch][c];
            int8_t f = FM_GENERIC;
            if (m & 1u) f = FM_ZERO; else if (m & 2u) f = FM_ONE;
            else for (int j = 0; j < 7; j++) if (m & (4u << j)) { f = (int8_t)j; break; }
            prg.coef_form[ch][c] = f;
            const bool live = ch == CH_RGB || cc.opt_alpha;
            if (live && f == FM_GENERIC) prg.need_coefs = true;
        }
    }
    if (cc.opt_grayscale || cc.opt_blur) {
        static int warned = 0;
        if (warned++ < 4) fprintf(stderr, "[pnd] shader %016llx:%08x: grayscale / blur not drawn\n", (unsigned long long)shader_id0, shader_id1);
    }
    cur_prg = &prg;
    return &prg;
}

struct ShaderProgram *pnd_lookup_shader(uint64_t shader_id0, uint32_t shader_id1) {
    auto it = shader_pool.find(std::make_pair(shader_id0, shader_id1));
    return it == shader_pool.end() ? nullptr : &it->second;
}

void pnd_shader_get_info(struct ShaderProgram *prg, uint8_t *num_inputs, bool used_textures[2]) {
    *num_inputs = (uint8_t)prg->num_inputs;
    used_textures[0] = prg->used_textures[0];
    used_textures[1] = prg->used_textures[1];
}

void pnd_clear_shaders(void) { flush_pending(); shader_pool.clear(); cur_prg = nullptr; }

uint32_t pnd_new_texture(void) {
    GLuint id = 0;
    glGenTextures(1, &id);
    textures[id] = Texture();
    return id;
}

void pnd_delete_texture(uint32_t id) {
    flush_pending();
    GLuint t = id;
    glDeleteTextures(1, &t);
    textures.erase(id);
    for (int u = 0; u < 2; u++) if (sh.bound[u] == id) sh.bound[u] = 0xffffffffu;
}

void pnd_select_texture(int tile, uint32_t texture_id, bool linear_filter) {
    (void)linear_filter;   /* the sampler parameters decide, as in the GL backend */
    if (tile < 0 || tile > 1) return;
    tile_tex[tile] = texture_id;
    active_tile = tile;
}

void pnd_upload_texture(const uint8_t *rgba32_buf, uint32_t width, uint32_t height, bool gen_mipmaps) {
    (void)gen_mipmaps;
    if (width == 0 || height == 0 || width > 2048 || height > 2048) return;
    flush_pending();   /* a pending draw may still use the old image of this texture name */
    const GLuint id = tile_tex[active_tile];
    Texture &x = textures[id];
    x.w = (int)width; x.h = (int)height;
    bind_tex(0, id);
    set_unit(0);
    /* the filter before the image: the driver's one-pass upload (sdk/docs/09-emulators.md) */
    const GLint minf = x.linear && filter_mode != FILTER_NONE ? GL_LINEAR : GL_NEAREST;
    x.app_min = x.app_ws = x.app_wt = -1;
    apply_tex_params(id, minf, GL_REPEAT, GL_REPEAT);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, (GLsizei)width, (GLsizei)height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba32_buf);
    st_cur.uploads++;
}

void pnd_set_sampler_parameters(int tile, bool linear_filter, uint32_t cms, uint32_t cmt, bool mipmaps) {
    (void)mipmaps;
    if (tile < 0 || tile > 1) return;
    Texture &x = textures[tile_tex[tile]];
    x.linear = linear_filter;
    x.cms = cms & (G_TX_MIRROR | G_TX_CLAMP);
    x.cmt = cmt & (G_TX_MIRROR | G_TX_CLAMP);
}

void pnd_set_depth_mode(bool depth_test, bool depth_update, bool depth_compare, bool depth_source_prim, uint16_t zmode) {
    st_depth_test = depth_test; st_depth_mask = depth_update; st_depth_compare = depth_compare;
    st_depth_prim = depth_source_prim; st_zmode = zmode;
}

void pnd_set_depth_range(float znear, float zfar) { flush_pending(); glDepthRange(znear, zfar); }
void pnd_set_viewport(int x, int y, int width, int height) { vp[0] = x; vp[1] = y; vp[2] = width; vp[3] = height; }

void pnd_set_scissor(int x, int y, int width, int height) {
    if (width <= 0 || height <= 0) return;   /* Turok's degenerate scissor, kept out as in gfx_opengl.cpp */
    sc[0] = x; sc[1] = y; sc[2] = width; sc[3] = height;
}

void pnd_set_use_alpha(bool use_alpha, bool modulate) { st_blend = use_alpha; st_modulate = modulate; }

void pnd_draw_triangles(float buf_vbo[], size_t buf_vbo_len, size_t buf_vbo_num_tris) {
    if (!cur_prg || buf_vbo_num_tris == 0) return;
    const long long t0 = stats_on ? now_ns() : 0;
    const int stride = (int)(buf_vbo_len / (buf_vbo_num_tris * 3));
    if (stride != cur_prg->num_floats) {
        static int warned = 0;
        if (warned++ < 8) fprintf(stderr, "[pnd] batch of %d floats a vertex, the shader has %d: skipped\n", stride, cur_prg->num_floats);
        return;
    }
    st_cur.batches++;
    if (dump_f) dump_draw(buf_vbo, buf_vbo_len, buf_vbo_num_tris);
    const long long gl0 = gl_ns_acc;
    draw_range(*cur_prg, buf_vbo, stride, 0, (int)buf_vbo_num_tris, true);
    if (stats_on) prep_ns_acc += now_ns() - t0 - (gl_ns_acc - gl0);   /* the repack alone: the GL calls of the draw before are not in it */
}

void pnd_init(void) {
    load_gl_procs();
    { const char *e = getenv("TUROK_PND_LOG"); if (e && *e) log_plans = atoi(e); }
    { const char *e = getenv("TUROK_PND_FOGCOORD"); if (e && *e) allow_fogcoord = atoi(e); }
    { const char *e = getenv("TUROK_PND_MERGE"); if (e && *e) allow_merge = atoi(e); }
    { const char *e = getenv("TUROK_PND_EXACT"); if (e && *e) prefer_exact = atoi(e); }
    { const char *e = getenv("TUROK_PND_STATS"); if (e && *e) stats_on = atoi(e) != 0; }
    { const char *e = getenv("TUROK_PND_CHECK"); if (e && *e) check_mode = atoi(e); }
    { const char *e = getenv("TUROK_PND_INDEXED"); if (e && *e) indexed = atoi(e) != 0; }
    { const char *e = getenv("TUROK_PND_DEDUP"); if (e && *e) dedup_mode = atoi(e); }
    { const char *e = getenv("TUROK_PND_GLSHADOW"); if (e && *e) gl_lazy = atoi(e) != 0; }
    ibuf.resize(IB_CAP);
    if (const char *e = getenv("TUROK_PND_DUMP")) if (*e) {
        static char path[512];
        snprintf(path, sizeof path, "%s", e);
        dump_frames[0] = 600; dump_nframes = 1;
        if (char *c = strrchr(path, ':')) if (c[1] >= '0' && c[1] <= '9') {
            dump_multi = strchr(c, ',') != nullptr;
            dump_nframes = 0;
            for (char *q = c + 1; *q && dump_nframes < 16; ) {
                dump_frames[dump_nframes++] = strtol(q, &q, 10);
                if (*q == ',') q++; else break;
            }
            *c = 0;
        }
        dump_path = path;
    }
    if (!p_glFogCoordPointer) allow_fogcoord = 0;
    vbuf.resize(VB_CAP);
    sh = Shadow();
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    for (int u = 0; u < 2; u++) { set_unit(u); glMatrixMode(GL_TEXTURE); glLoadIdentity(); }
    glMatrixMode(GL_MODELVIEW);
    glDisable(GL_LIGHTING);
    glDisable(GL_CULL_FACE);
    glShadeModel(GL_SMOOTH);
    glEnable(GL_SCISSOR_TEST);
    glPolygonOffset(-2.f, -2.f);
    glFogi(GL_FOG_MODE, GL_LINEAR);
    glFogf(GL_FOG_START, 0.f);
    glFogf(GL_FOG_END, 1.f);
    glFogi(GL_FOG_COORDINATE_SOURCE, GL_FOG_COORDINATE);
    glClearColor(0.f, 0.f, 0.f, 1.f);
    glClearDepth(1.0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    /* the white texture for a stage without a texture of its own */
    glGenTextures(1, &white_tex);
    textures[white_tex] = Texture();
    bind_tex(0, white_tex);
    const uint8_t white[4 * 4] = { 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255 };
    apply_tex_params(white_tex, GL_NEAREST, GL_REPEAT, GL_REPEAT);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 2, 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
    set_arrays();
    fprintf(stderr, "[pnd] %s: %s, %s (fog coordinate %s, merging %s, %s)\n", pnd_get_name(), (const char *)glGetString(GL_RENDERER),
            (const char *)glGetString(GL_VERSION), allow_fogcoord ? "on" : "off", allow_merge ? "on" : "off",
            indexed ? "indexed draws" : "array draws");
    fprintf(stderr, "[pnd] GL shadow: %s\n", gl_lazy ? "units switched when needed" : "round 1 (units switched every draw)");
    fprintf(stderr, "[pnd] distinct vertices: %s\n", dedup_mode == 0 ? "off (every vertex computed)" : (dedup_mode == 1 ? "memcmp" : "word compare"));
}

void pnd_on_resize(void) {}

void pnd_start_frame(void) {
    flush_pending();   /* the array is refilled from its start */
    frame_no++;
    if (dump_f) {
        dump_u32(3); fclose(dump_f); dump_f = nullptr;
        fprintf(stderr, "[pnd] frame %ld captured in %s\n", frame_no - 1, dump_cur);
    }
    for (int i = 0; dump_path && i < dump_nframes; i++) if (dump_frames[i] == frame_no) {
        if (dump_multi) snprintf(dump_cur, sizeof dump_cur, "%s_%ld.bin", dump_path, frame_no);
        else snprintf(dump_cur, sizeof dump_cur, "%s", dump_path);
        dump_f = fopen(dump_cur, "wb");
        if (dump_f) dump_put("PNDDUMP1", 8);
        else fprintf(stderr, "[pnd] cannot write %s\n", dump_cur);
    }
    st_last = st_cur;
    st_last.prep_us = (unsigned)(prep_ns_acc / 1000);
    st_last.gl_us = (unsigned)(gl_ns_acc / 1000);
    memset(&st_cur, 0, sizeof st_cur);
    prep_ns_acc = 0; gl_ns_acc = 0;
    vb_used = 0; ib_used = 0;
}

void pnd_end_frame(void) { flush_pending(); }
void pnd_finish_render(void) { flush_pending(); }

int pnd_create_framebuffer(void) { return 0; }

void pnd_update_framebuffer_parameters(int fb_id, uint32_t width, uint32_t height, uint32_t msaa_level, bool opengl_invert_y,
                                       bool render_target, bool has_depth_buffer, bool can_extract_depth) {
    (void)msaa_level; (void)opengl_invert_y; (void)render_target; (void)has_depth_buffer; (void)can_extract_depth;
    if (fb_id == 0 && width && height) { win_w = (int)width; win_h = (int)height; }
}

bool pnd_start_draw_to_framebuffer(int fb_id, float noise_scale) { (void)fb_id; (void)noise_scale; return true; }
void pnd_copy_framebuffer(int fb_dst, int fb_src, int left, int top, bool flip_y, bool use_back) {
    (void)fb_dst; (void)fb_src; (void)left; (void)top; (void)flip_y; (void)use_back;
}

void pnd_clear_framebuffer(bool clear_color, bool clear_depth) {
    flush_pending();
    if (dump_f) { const uint8_t c[2] = { clear_color, clear_depth }; dump_u32(2); dump_put(c, 2); }
    if (!clear_color && !clear_depth) return;
    /* the whole window: the scissor off, the masks on (and their shadows told) */
    glDisable(GL_SCISSOR_TEST);
    if (clear_color && sh.color_mask != 1) { glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE); sh.color_mask = 1; }
    if (clear_depth && sh.depth_mask != 1) { glDepthMask(GL_TRUE); sh.depth_mask = 1; }
    glClear((clear_color ? GL_COLOR_BUFFER_BIT : 0) | (clear_depth ? GL_DEPTH_BUFFER_BIT : 0));
    glEnable(GL_SCISSOR_TEST);
}

void pnd_resolve_msaa_color_buffer(int fb_id_target, int fb_id_source) { (void)fb_id_target; (void)fb_id_source; }
void *pnd_get_framebuffer_texture_id(int fb_id) { (void)fb_id; return nullptr; }
void pnd_select_texture_fb(int fb_id) { (void)fb_id; }
void pnd_set_texture_filter(enum FilteringMode mode) { filter_mode = mode; }
enum FilteringMode pnd_get_texture_filter(void) { return filter_mode; }
void pnd_set_mipmap_filter(enum MipmapFilteringMode mode) { (void)mode; }
void pnd_set_anisotropy_level(int level) { (void)level; }
int pnd_get_max_anisotropy_level(void) { return 1; }

} // namespace

struct GfxRenderingAPI gfx_pinedra_api = {   /* C linkage from gfx_pinedra.h */
    pnd_get_name,
    pnd_get_max_texture_size,
    pnd_get_clip_parameters,
    pnd_unload_shader,
    pnd_load_shader,
    pnd_create_and_load_new_shader,
    pnd_lookup_shader,
    pnd_shader_get_info,
    pnd_clear_shaders,
    pnd_new_texture,
    pnd_select_texture,
    pnd_upload_texture,
    pnd_set_sampler_parameters,
    pnd_set_depth_mode,
    pnd_set_depth_range,
    pnd_set_viewport,
    pnd_set_scissor,
    pnd_set_use_alpha,
    pnd_draw_triangles,
    pnd_init,
    pnd_on_resize,
    pnd_start_frame,
    pnd_end_frame,
    pnd_finish_render,
    pnd_create_framebuffer,
    pnd_update_framebuffer_parameters,
    pnd_start_draw_to_framebuffer,
    pnd_copy_framebuffer,
    pnd_clear_framebuffer,
    pnd_resolve_msaa_color_buffer,
    pnd_get_framebuffer_texture_id,
    pnd_select_texture_fb,
    pnd_delete_texture,
    pnd_set_texture_filter,
    pnd_get_texture_filter,
    pnd_set_mipmap_filter,
    pnd_set_anisotropy_level,
    pnd_get_max_anisotropy_level,
    nullptr,   /* invalidate_texture_cache */
    nullptr,   /* set_fog: from the vertices' fog floats (see the top of the file) */
    nullptr,   /* internal_res_bind */
    nullptr,   /* internal_res_present */
};

extern "C" void gfx_pinedra_set_window_size(int width, int height) {
    if (width > 0 && height > 0) { win_w = width; win_h = height; }
}

extern "C" void gfx_pinedra_draw_crosshair(void) {
    flush_pending();
    /* a plan with no stage: the primary color (white) */
    static Plan cross;
    if (!cross.valid) { cross.valid = true; cross.notex = true; cross.quality = 0; }
    PndDrawState d;
    memset(&d, 0, sizeof d);
    d.plan = &cross;
    d.color_mask = 1;
    d.vp[0] = 0; d.vp[1] = 0; d.vp[2] = win_w; d.vp[3] = win_h;
    d.sc[0] = 0; d.sc[1] = 0; d.sc[2] = win_w; d.sc[3] = win_h;
    const float sx = 2.f / (float)win_w, sy = 2.f / (float)win_h;
    const float r = win_h >= 400 ? 1.f : 0.5f;        /* half the line width, in pixels */
    const float in = win_h >= 400 ? 8.f : 4.f, outr = win_h >= 400 ? 20.f : 10.f;
    const float rects[4][4] = {                         /* x0, y0, x1, y1 in pixels from the centre */
        { -outr, -r, -in, r }, { in, -r, outr, r }, { -r, -outr, r, -in }, { -r, in, r, outr } };
    PV *o = reserve(24);
    const int first = vb_used;
    for (int q = 0; q < 4; q++) {
        const float x0 = rects[q][0] * sx, y0 = rects[q][1] * sy, x1 = rects[q][2] * sx, y1 = rects[q][3] * sy;
        const float pts[6][2] = { { x0, y0 }, { x1, y0 }, { x1, y1 }, { x0, y0 }, { x1, y1 }, { x0, y1 } };
        for (int i = 0; i < 6; i++) {
            PV &v = o[q * 6 + i];
            memset(&v, 0, sizeof v);
            v.x = pts[i][0]; v.y = pts[i][1]; v.z = 0.f; v.w = 1.f;
            v.c[0] = v.c[1] = v.c[2] = v.c[3] = 255;
        }
    }
    vb_used += 24;
    if (indexed) {
        uint16_t *ix = reserve_idx(24, first);
        const int ifirst = ib_used;
        for (int i = 0; i < 24; i++) ix[i] = (uint16_t)(first + i);
        ib_used += 24;
        submit(d, ifirst, 24);
    } else submit(d, first, 24);
    flush_pending();
}

extern "C" void gfx_pinedra_reset_state(void) {
    flush_pending();
    sh = Shadow();
    set_arrays();
    glEnable(GL_SCISSOR_TEST);
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
}

extern "C" void gfx_pinedra_stats(struct GfxPinedraStats *out) { if (out) *out = st_last; }

extern "C" int gfx_pinedra_save_ppm(const char *path) {
    flush_pending();
    std::vector<uint8_t> px((size_t)win_w * win_h * 4);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, win_w, win_h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    fprintf(f, "P6\n%d %d\n255\n", win_w, win_h);
    for (int y = win_h - 1; y >= 0; y--)
        for (int x = 0; x < win_w; x++) fwrite(&px[((size_t)y * win_w + x) * 4], 1, 3, f);
    fclose(f);
    return 0;
}

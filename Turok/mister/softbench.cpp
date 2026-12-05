/* softbench.cpp — the software rasterizer (gfx_soft.cpp) timed on a frame like Turok's own, without the game
 * (WindyCityJess, written with AI assistance, 2026-12-04; the perf goal: Turok ran at 6-10 fps in play).
 * Runs on the PC or, cross-built, on the MiSTer itself (tools/build_softbench.sh), so a change to the
 * rasterizer is measured on the real ARM in seconds, with no game and nobody at the console.
 *
 * The frame: the shaders Turok's in-game logs show (their exact ids, so the paths taken are the game's:
 * the direct NEON path, the fast path with shade(), and the generic path the two-texture shaders fall to),
 * two 64x64 textures, two screen-filling quads (sky and ground) and ~1200 small triangles of 6-40 pixels at
 * random depths, in draw calls of ten. The same frame every time (a fixed seed).
 *   softbench [frames (20)] [out.ppm]        env: TUROK_SOFT_THREADS, TUROK_SOFT_NEON, TUROK_SOFT_FAST as the game
 * Prints the average frame time and, per path, the pixels and microseconds (both threads together). */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <ctime>
#include <vector>
#include <PR/gbi.h>
#include "gfx_rendering_api.h"
#include "gfx_cc.h"
#include "gfx_soft.h"

static uint32_t rng = 0x2545F491u;
static inline uint32_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
static inline float frnd(void) { return (rnd() & 0xFFFFFF) / 16777216.f; }

static double now_ms(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6; }

/* a shader of the game's, with its vertex layout as gfx_soft lays it out: tc0 (+clamp), tc1 (+clamp), fog, gray, inputs */
struct Shader {
    const char *what;
    uint64_t id0; uint32_t id1;
    bool blend, edge;            /* drawn with alpha blending (ZMODE_XLU, no depth write) / alpha-tested */
    int weight;                  /* share of the small triangles */
    struct ShaderProgram *prg = nullptr;
    int nfloats = 0, off_tc0 = -1, off_tc1 = -1, off_fog = -1, off_in = -1, nin = 0, insz = 3;
    bool tex[2] = { false, false };
};

static Shader shaders[] = {
    /* from /media/fat/logs/dnk/Turok/turok.log, 2026-12-04 */
    { "TEX*SHADE fog (direct)",              0xd000d00001080108ULL, 0x12,  false, false, 30 },
    { "TEX*SHADE fog alpha (direct)",        0xd000d00001080108ULL, 0x13,  false, false, 10 },
    { "TEX*SHADE fog edge+thr (direct)",     0xd000d00001080108ULL, 0x37,  false, true,   8 },
    { "SHADE fog (direct, no texture)",      0xd000d00010000201ULL, 0x12,  false, false,  5 },
    { "mix(IN1,IN2,TEX1) a=TEX0*IN1 (generic)", 0xd000d00001082a21ULL, 0x811, true, false, 17 },
    { "TEX0+(TEX1-TEX0)*IN1, *IN2 fog (generic)", 0x1000020d0000818aULL, 0x12, false, false, 15 },
    { "TEX0*IN1 a=TEX1*IN1 (generic)",       0xd000d000010a0108ULL, 0x11,  true,  false, 10 },
    { "3 inputs 2-cycle fog (fast, shade())", 0xd000030d01082821ULL, 0x13, false, false,  5 },
};
enum { NSHADERS = sizeof(shaders) / sizeof(shaders[0]) };

static void layout(struct GfxRenderingAPI *r, Shader &s) {
    uint8_t nin = 0; bool tex[2];
    r->shader_get_info(s.prg, &nin, tex);
    s.tex[0] = tex[0]; s.tex[1] = tex[1]; s.nin = nin;
    const bool alpha = s.id1 & SHADER_OPT_ALPHA, fog = s.id1 & SHADER_OPT_FOG, gray = s.id1 & SHADER_OPT_GRAYSCALE;
    int off = 0;
    if (tex[0]) { s.off_tc0 = off; off += 2; if (s.id1 & SHADER_OPT_TEXEL0_CLAMP_S) off++; if (s.id1 & SHADER_OPT_TEXEL0_CLAMP_T) off++; }
    if (tex[1]) { s.off_tc1 = off; off += 2; if (s.id1 & SHADER_OPT_TEXEL1_CLAMP_S) off++; if (s.id1 & SHADER_OPT_TEXEL1_CLAMP_T) off++; }
    if (fog) { s.off_fog = off; off += 4; }
    if (gray) off += 4;
    s.insz = alpha ? 4 : 3;
    s.off_in = off; off += nin * s.insz;
    s.nfloats = off + 4;
}

/* one vertex: screen position in pixels, depth 0..1, w (perspective), into v */
static void vertex(std::vector<float> &v, const Shader &s, float sx, float sy, float depth, float w, float u, float tv, float shade) {
    const size_t base = v.size();
    v.resize(base + s.nfloats, 0.f);
    float *p = &v[base];
    p[0] = (sx / 320.f * 2.f - 1.f) * w;
    p[1] = (1.f - sy / 240.f * 2.f) * w;
    p[2] = (depth * 2.f - 1.f) * w;
    p[3] = w;
    float *a = p + 4;
    if (s.off_tc0 >= 0) { a[s.off_tc0] = u; a[s.off_tc0 + 1] = tv; for (int k = 2; k < 4 && s.off_tc0 + k < (s.off_tc1 >= 0 ? s.off_tc1 : s.nfloats - 4); k++) a[s.off_tc0 + k] = 0.98f; }
    if (s.off_tc1 >= 0) { a[s.off_tc1] = u * 0.5f; a[s.off_tc1 + 1] = tv * 0.5f; if (s.id1 & (SHADER_OPT_TEXEL1_CLAMP_S | SHADER_OPT_TEXEL1_CLAMP_T)) a[s.off_tc1 + 2] = 0.98f; }
    if (s.off_fog >= 0) { a[s.off_fog] = 0.5f; a[s.off_fog + 1] = 0.55f; a[s.off_fog + 2] = 0.7f; a[s.off_fog + 3] = depth * 0.6f; }
    for (int i = 0; i < s.nin; i++) {
        float *in = a + s.off_in + i * s.insz;
        in[0] = shade; in[1] = shade * 0.9f; in[2] = shade * 0.8f;
        if (s.insz == 4) in[3] = s.blend ? 0.6f : 1.f;
    }
}

int main(int argc, char **argv) {
    const int frames = argc > 1 ? atoi(argv[1]) : 20;
    const char *out = argc > 2 ? argv[2] : nullptr;
    struct GfxRenderingAPI *r = &gfx_soft_api;
    setenv("TUROK_SOFT_PATHS", "1", 0);   /* the microseconds per path (off in the game unless asked) */
    r->init();
    r->update_framebuffer_parameters(0, 320, 240, 1, false, true, true, true);
    /* SOFTBENCH_FILTER=0 nearest, 1 bilinear, 2 three-point (the N64's, Turok's default); SOFTBENCH_SIZE scales the small triangles */
    const char *ef = getenv("SOFTBENCH_FILTER");
    r->set_texture_filter(ef ? (enum FilteringMode)atoi(ef) : FILTER_THREE_POINT);
    const char *es = getenv("SOFTBENCH_SIZE");
    const float size_scale = es ? (float)atof(es) : 1.f;

    /* two textures (SOFTBENCH_TEXSIZE, 64 by default): noise with a pattern, opaque; the second with soft alpha */
    const char *ets = getenv("SOFTBENCH_TEXSIZE");
    const int TS = ets ? atoi(ets) : 64;
    uint32_t tid[2];
    for (int t = 0; t < 2; t++) {
        static uint8_t px[256 * 256 * 4];
        for (int i = 0; i < TS * TS; i++) {
            const int x = i % TS, y = i / TS;
            px[i * 4 + 0] = (uint8_t)(rnd() & 255); px[i * 4 + 1] = (uint8_t)(((x ^ y) & 8) ? 200 : 60); px[i * 4 + 2] = (uint8_t)(y * 4);
            px[i * 4 + 3] = t == 0 ? 255 : (uint8_t)((x * 4) & 255);
        }
        tid[t] = r->new_texture();
        r->select_texture(t, tid[t], true);
        r->upload_texture(px, TS, TS, false);
        r->set_sampler_parameters(t, true, G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMIRROR | G_TX_WRAP, false);
    }
    for (int i = 0; i < NSHADERS; i++) {
        Shader &s = shaders[i];
        s.prg = r->create_and_load_new_shader(s.id0, s.id1);
        layout(r, s);
    }

    /* the frame's triangles, made once: the shader of each run of ten, then ten triangles */
    struct Call { int shader; std::vector<float> v; int ntris; };
    std::vector<Call> calls;
    int total_w = 0;
    for (int i = 0; i < NSHADERS; i++) total_w += shaders[i].weight;
    rng = 0x2545F491u;
    /* sky and ground: two quads over the whole screen, far (the sky with the plain textured shader, the ground two-texture) */
    for (int q = 0; q < 2; q++) {
        Call c; c.shader = q == 0 ? 0 : 5; c.ntris = 2;
        const Shader &s = shaders[c.shader];
        const float y0 = q == 0 ? 0.f : 120.f, y1 = q == 0 ? 120.f : 240.f, d = q == 0 ? 0.999f : 0.95f;
        const float w0 = q == 0 ? 1.f : 8.f, w1 = q == 0 ? 1.f : 1.5f;   /* the ground recedes: w varies down the quad */
        vertex(c.v, s, 0.f, y0, d, w0, 0.f, 0.f, 0.9f); vertex(c.v, s, 320.f, y0, d, w0, 8.f, 0.f, 0.9f); vertex(c.v, s, 320.f, y1, d, w1, 8.f, 6.f, 0.9f);
        vertex(c.v, s, 0.f, y0, d, w0, 0.f, 0.f, 0.9f); vertex(c.v, s, 320.f, y1, d, w1, 8.f, 6.f, 0.9f); vertex(c.v, s, 0.f, y1, d, w1, 0.f, 6.f, 0.9f);
        calls.push_back(c);
    }
    for (int g = 0; g < 120; g++) {
        int pick = (int)(rnd() % (uint32_t)total_w), si = 0;
        while (pick >= shaders[si].weight) { pick -= shaders[si].weight; si++; }
        Call c; c.shader = si; c.ntris = 10;
        const Shader &s = shaders[si];
        for (int t = 0; t < 10; t++) {
            const float cx = frnd() * 320.f, cy = frnd() * 240.f, size = (6.f + frnd() * 34.f) * size_scale, depth = 0.2f + frnd() * 0.7f, w = 1.f + depth * 4.f;
            const float shade = 0.4f + frnd() * 0.6f;
            for (int k = 0; k < 3; k++) {
                const float ang = 6.2832f * (k / 3.f + frnd() * 0.2f);
                vertex(c.v, s, cx + size * __builtin_cosf(ang), cy + size * __builtin_sinf(ang), depth + frnd() * 0.02f, w, frnd() * 3.f, frnd() * 3.f, shade);
            }
        }
        calls.push_back(c);
    }
    size_t ntris = 0;
    for (const Call &c : calls) ntris += c.ntris;

    double total = 0, best = 1e9;
    unsigned long long px_sum[3] = { 0, 0, 0 }, us_sum[3] = { 0, 0, 0 };
    unsigned tris = 0, pixels = 0, uploads = 0, span = 0;
    for (int f = 0; f < frames; f++) {
        const double t0 = now_ms();
        r->start_frame();
        r->start_draw_to_framebuffer(0, 1.f);
        r->clear_framebuffer(true, true);
        r->set_viewport(0, 0, 320, 240);
        r->set_scissor(0, 0, 320, 240);
        r->set_depth_range(0.f, 1.f);
        for (const Call &c : calls) {
            const Shader &s = shaders[c.shader];
            r->select_texture(0, tid[0], true);
            r->select_texture(1, tid[1], true);
            r->load_shader(s.prg);
            r->set_use_alpha(s.blend, false);
            r->set_depth_mode(true, !s.blend, true, false, s.blend ? ZMODE_XLU : ZMODE_OPA);
            r->draw_triangles(const_cast<float *>(c.v.data()), c.v.size(), c.ntris);
        }
        r->end_frame();
        const double ms = now_ms() - t0;
        total += ms; if (ms < best) best = ms;
        /* the statistics are the previous frame's after start_frame: read them through a bare start */
        r->start_frame();
        unsigned px[3], us[3];
        gfx_soft_stat_paths(px, us);
        for (int k = 0; k < 3; k++) { px_sum[k] += px[k]; us_sum[k] += us[k]; }
        gfx_soft_stats(&tris, &pixels, &uploads); span = gfx_soft_stat_span();
    }
    printf("softbench: %d frames, %zu triangles a frame (%u counted, %u fast), %u pixels walked, %u shaded, %u uploads\n",
           frames, ntris, tris, gfx_soft_stat_fast(), span, pixels, uploads);
    printf("  frame: %.1f ms average, %.1f ms best\n", total / frames, best);
    const char *names[3] = { "direct (NEON)", "fast, shade()", "generic" };
    for (int k = 0; k < 3; k++)
        printf("  %-14s %7.0f px a frame, %7.0f us a frame, %5.0f ns a pixel\n", names[k], (double)px_sum[k] / frames, (double)us_sum[k] / frames,
               px_sum[k] ? 1000.0 * (double)us_sum[k] / (double)px_sum[k] : 0.0);
    for (int i = 0; i < NSHADERS; i++) printf("  shader %d: %s\n", i, shaders[i].what);
    if (out) gfx_soft_save_ppm(out);
    return 0;
}

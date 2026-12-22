/*
 * gpu_fast.c: a faster software rasterizer for the MiSTer's ARM (WindyCityJess, 2026-12-12, developed with the
 * assistance of AI), with the same results as the port's reference rasterizer (src/hw/gpu_sw.c, AlienReRecomp,
 * MIT): the same pixels (integer edge functions, top-left rule), the same 16.16 attribute planes, the same texel
 * fetch, modulation, dithering, semi-transparency and mask rules.
 *
 * What is faster: a triangle's covered span on each row comes from the edge functions by division (three per row)
 * instead of testing every pixel of the bounding box with three 64-bit edge functions; colours and texture
 * coordinates step by addition along the span in 32 bits instead of a 64-bit multiply per pixel and attribute;
 * the inner loop is specialised for textured / shaded / semi-transparent; rectangles are clipped once.
 *
 * ALIENRES_GPUCHECK=1: every primitive is drawn by both rasterizers and the pixels compared (slow; for tests).
 */
#include <stdlib.h>
#include <string.h>

#include "gpu.h"
#include "psx.h"

static const int8_t k_dither[4][4] = {
    {-4, 0, -3, 1},
    {2, -2, 3, -1},
    {-3, 1, -4, 0},
    {3, -1, 2, -2},
};

typedef struct {
    const GpuState *s;
    uint32_t flags;
    int tx, ty, depth, semi_mode, cx, cy;
    bool dither;
    uint8_t umask, vmask, uoff, voff;
} Ctx;

static void ctx_init(Ctx *d, const GpuState *s, uint32_t flags, uint16_t clut, uint16_t tpage, bool allow_dither) {
    d->s = s;
    d->flags = flags;
    d->tx = (tpage & 0xF) * 64;
    d->ty = ((tpage >> 4) & 1) * 256;
    d->semi_mode = (tpage >> 5) & 3;
    d->depth = (tpage >> 7) & 3;
    if (d->depth == 3)
        d->depth = 2;
    d->cx = (clut & 0x3F) * 16;
    d->cy = (clut >> 6) & 0x1FF;
    d->umask = (uint8_t)(~(s->tw_mask_x * 8));
    d->vmask = (uint8_t)(~(s->tw_mask_y * 8));
    d->uoff = (uint8_t)((s->tw_off_x & s->tw_mask_x) * 8);
    d->voff = (uint8_t)((s->tw_off_y & s->tw_mask_y) * 8);
    bool modulated = (flags & PRIM_TEXTURED) && !(flags & PRIM_RAW);
    d->dither = allow_dither && s->dither && ((flags & PRIM_SHADED) || modulated);
}

static inline uint16_t tex_fetch(const Ctx *d, uint8_t u, uint8_t v) {
    u = (uint8_t)((u & d->umask) | d->uoff);
    v = (uint8_t)((v & d->vmask) | d->voff);
    const uint16_t *row = &g_vram[((d->ty + v) & 511) * VRAM_W];
    const uint16_t *clut = &g_vram[d->cy * VRAM_W];
    switch (d->depth) {
    case 0: {
        uint16_t w = row[(d->tx + (u >> 2)) & 1023];
        return clut[(d->cx + ((w >> ((u & 3) * 4)) & 0xF)) & 1023];
    }
    case 1: {
        uint16_t w = row[(d->tx + (u >> 1)) & 1023];
        return clut[(d->cx + ((w >> ((u & 1) * 8)) & 0xFF)) & 1023];
    }
    default:
        return row[(d->tx + u) & 1023];
    }
}

static inline int clamp255(int v) { return v < 0 ? 0 : (v > 255 ? 255 : v); }
static inline int clamp31(int v) { return v < 0 ? 0 : (v > 31 ? 31 : v); }

/* one pixel, as gpu_sw.c's plot(); TEX / SEMI are constants in each specialised loop */
static inline __attribute__((always_inline)) void plot(const Ctx *d, uint16_t *dst, int x, int y, int r, int g,
                                                       int b, uint16_t texel, const bool TEX, const bool SEMI) {
    const GpuState *s = d->s;
    if (s->check_mask && (*dst & 0x8000))
        return;
    bool semi = SEMI;
    int cr, cg, cb;
    uint16_t stp = 0;
    if (TEX) {
        if (texel == 0)
            return;
        stp = texel & 0x8000;
        semi = semi && stp;
        int tr = (texel & 0x1F) << 3, tg = ((texel >> 5) & 0x1F) << 3, tb = ((texel >> 10) & 0x1F) << 3;
        if (d->flags & PRIM_RAW) {
            cr = tr, cg = tg, cb = tb;
        } else {
            cr = (tr * r) >> 7;
            cg = (tg * g) >> 7;
            cb = (tb * b) >> 7;
        }
    } else {
        cr = r, cg = g, cb = b;
    }
    if (d->dither) {
        int dv = k_dither[y & 3][x & 3];
        cr += dv, cg += dv, cb += dv;
    }
    cr = clamp255(cr) >> 3;
    cg = clamp255(cg) >> 3;
    cb = clamp255(cb) >> 3;
    if (SEMI && semi) {
        int br = *dst & 0x1F, bg = (*dst >> 5) & 0x1F, bb = (*dst >> 10) & 0x1F;
        switch (d->semi_mode) {
        case 0: cr = (br + cr) >> 1; cg = (bg + cg) >> 1; cb = (bb + cb) >> 1; break;
        case 1: cr += br; cg += bg; cb += bb; break;
        case 2: cr = br - cr; cg = bg - cg; cb = bb - cb; break;
        case 3: cr = br + (cr >> 2); cg = bg + (cg >> 2); cb = bb + (cb >> 2); break;
        }
        cr = clamp31(cr), cg = clamp31(cg), cb = clamp31(cb);
    }
    uint16_t out = (uint16_t)(cr | (cg << 5) | (cb << 10)) | stp;
    if (s->set_mask)
        out |= 0x8000;
    *dst = out;
}

/* ------------------------------------------------------------------ */
/* triangles                                                           */

typedef struct {
    int64_t dx, dy, base;
} Plane;

static Plane make_plane(const GVtx v[3], const int a[3], int64_t denom) {
    Plane p;
    int64_t a0 = a[0], a1 = a[1], a2 = a[2];
    int64_t x10 = v[1].x - v[0].x, y10 = v[1].y - v[0].y;
    int64_t x20 = v[2].x - v[0].x, y20 = v[2].y - v[0].y;
    int64_t nx = (a1 - a0) * y20 - (a2 - a0) * y10;
    int64_t ny = (a2 - a0) * x10 - (a1 - a0) * x20;
    /* the reference's (n << 16) / denom, truncated toward zero, by the FPU: the Cortex-A9 has no integer divider
       and a 64-bit division is a slow library call. Exact here: |n << 16| < 2^36 and denom < 2^21, so the
       correctly rounded double quotient never reaches the next integer (its distance to one is at least 1/denom,
       far more than the rounding error) */
    p.dx = (int64_t)((double)(nx << 16) / (double)denom);
    p.dy = (int64_t)((double)(ny << 16) / (double)denom);
    p.base = (a0 << 16) + 0x8000;
    return p;
}

/* floor division for a positive divisor, 32 bits */
static inline int32_t fdiv32(int32_t a, int32_t b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

/* One edge's bound on x, stepped down the rows without a division per row (the reference's test
   ex*x + ey*y + ec >= t solved for x; t = 0 on an included edge, else 1):
     ex > 0: x >= ceil(N / ex),  N = t - ec - ey*y   (N falls by ey a row)
     ex < 0: x <= floor(M / m),  M = ec - t + ey*y, m = -ex   (M rises by ey a row)
   kept as quotient q and remainder r, with ey = dq*div + dr. */
typedef struct {
    int kind;          /* 1: lower bound, -1: upper bound, 0: horizontal edge (all or nothing per row) */
    int32_t q, r, div, dq, dr;
    int32_t c, ey, t;  /* kind 0: c = ey*y + ec, tested against t */
} EdgeStep;

static void edge_init(EdgeStep *e, int32_t ex, int32_t ey, int32_t ec, int32_t t, int32_t y0) {
    e->ey = ey, e->t = t;
    if (ex == 0) {
        e->kind = 0;
        e->c = ey * y0 + ec;
        return;
    }
    if (ex > 0) {
        e->kind = 1;
        e->div = ex;
        int32_t N = t - ec - ey * y0;
        int32_t q = -fdiv32(-N, ex); /* ceil */
        e->q = q, e->r = q * ex - N;
    } else {
        e->kind = -1;
        e->div = -ex;
        int32_t M = ec - t + ey * y0;
        int32_t q = fdiv32(M, -ex);
        e->q = q, e->r = M - q * -ex;
    }
    e->dq = fdiv32(ey, e->div);
    e->dr = ey - e->dq * e->div;
}

static inline void edge_next(EdgeStep *e) {
    if (e->kind == 0) {
        e->c += e->ey;
    } else if (e->kind > 0) {
        /* N - ey = (q - dq)*div - (r + dr) */
        e->q -= e->dq;
        e->r += e->dr;
        if (e->r >= e->div) { e->q--; e->r -= e->div; }
    } else {
        /* M + ey = (q + dq)*div + (r + dr) */
        e->q += e->dq;
        e->r += e->dr;
        if (e->r >= e->div) { e->q++; e->r -= e->div; }
    }
}

/* value of the plane at (ox, oy) relative to vertex 0, 16.16, as 32 bits (the attributes stay small) */
static inline int32_t plane_start(const Plane *p, int64_t ox, int64_t oy) {
    return (int32_t)(p->base + p->dx * ox + p->dy * oy);
}


#define SPAN_LOOP(TEX, SHADED, SEMI)                                                                      \
    for (int x = xl; x <= xr; x++, dst++) {                                                               \
        int r = SHADED ? (rr >> 16) : r0, g = SHADED ? (gg >> 16) : g0, b = SHADED ? (bb >> 16) : b0;     \
        uint16_t texel = 0;                                                                               \
        if (TEX)                                                                                          \
            texel = tex_fetch(&d, (uint8_t)(uu >> 16), (uint8_t)(vv >> 16));                              \
        plot(&d, dst, x, y, r, g, b, texel, TEX, SEMI);                                                   \
        if (SHADED) { rr += sdr; gg += sdg; bb += sdb; }                                                  \
        if (TEX) { uu += sdu; vv += sdv; }                                                                \
    }

static void fast_triangle(const GpuState *s, const GVtx vin[3], uint32_t flags, uint16_t clut, uint16_t tpage) {
    GVtx v[3] = {vin[0], vin[1], vin[2]};
    for (int i = 0; i < 3; i++) {
        int j = (i + 1) % 3;
        if (abs(v[i].x - v[j].x) >= 1024 || abs(v[i].y - v[j].y) >= 512)
            return;
    }
    int64_t area = (int64_t)(v[1].x - v[0].x) * (v[2].y - v[0].y) - (int64_t)(v[2].x - v[0].x) * (v[1].y - v[0].y);
    if (area == 0)
        return;
    if (area < 0) {
        GVtx t = v[1];
        v[1] = v[2];
        v[2] = t;
        area = -area;
    }
    Ctx d;
    ctx_init(&d, s, flags, clut, tpage, true);
    const bool shaded = flags & PRIM_SHADED;
    const bool textured = flags & PRIM_TEXTURED;
    const bool semi = flags & PRIM_SEMI;

    int minx = v[0].x, maxx = v[0].x, miny = v[0].y, maxy = v[0].y;
    for (int i = 1; i < 3; i++) {
        if (v[i].x < minx) minx = v[i].x;
        if (v[i].x > maxx) maxx = v[i].x;
        if (v[i].y < miny) miny = v[i].y;
        if (v[i].y > maxy) maxy = v[i].y;
    }
    if (minx < s->area_x1) minx = s->area_x1;
    if (miny < s->area_y1) miny = s->area_y1;
    if (maxx > s->area_x2) maxx = s->area_x2;
    if (maxy > s->area_y2) maxy = s->area_y2;
    if (minx > maxx || miny > maxy)
        return;

    Plane pr = {0, 0, 0}, pg = pr, pb = pr, pu = pr, pv = pr;
    if (shaded) {
        int r3[3] = {v[0].r, v[1].r, v[2].r}, g3[3] = {v[0].g, v[1].g, v[2].g}, b3[3] = {v[0].b, v[1].b, v[2].b};
        pr = make_plane(v, r3, area);
        pg = make_plane(v, g3, area);
        pb = make_plane(v, b3, area);
    }
    if (textured) {
        int u3[3] = {v[0].u, v[1].u, v[2].u}, v3[3] = {v[0].v, v[1].v, v[2].v};
        pu = make_plane(v, u3, area);
        pv = make_plane(v, v3, area);
    }
    /* a sliver can have steps too big for 32 bits: the reference draws those (they are a pixel or two) */
    {
        const int64_t lim = (int64_t)1 << 28;
        const Plane *ps[5] = {&pr, &pg, &pb, &pu, &pv};
        for (int i = 0; i < 5; i++)
            if (ps[i]->dx > lim || ps[i]->dx < -lim || ps[i]->dy > lim || ps[i]->dy < -lim) {
                g_gpu_sw.triangle(s, vin, flags, clut, tpage);
                return;
            }
    }
    int64_t ex[3], ey[3], ec[3];
    bool incl[3];
    for (int i = 0; i < 3; i++) {
        const GVtx *a = &v[i], *b = &v[(i + 1) % 3];
        ex[i] = -(int64_t)(b->y - a->y);
        ey[i] = (int64_t)(b->x - a->x);
        ec[i] = -(ex[i] * a->x + ey[i] * a->y);
        int dyv = b->y - a->y, dxv = b->x - a->x;
        incl[i] = (dyv == 0 && dxv > 0) || (dyv < 0);
    }
    {
        int64_t w = ex[0] * v[2].x + ey[0] * v[2].y + ec[0];
        if (w < 0)
            for (int i = 0; i < 3; i++) {
                ex[i] = -ex[i], ey[i] = -ey[i], ec[i] = -ec[i];
                incl[i] = !incl[i];
            }
    }
    const int r0 = v[0].r, g0 = v[0].g, b0 = v[0].b;
    const int32_t sdr = (int32_t)pr.dx, sdg = (int32_t)pg.dx, sdb = (int32_t)pb.dx;
    const int32_t sdu = (int32_t)pu.dx, sdv = (int32_t)pv.dx;
    EdgeStep es[3];
    for (int i = 0; i < 3; i++)
        edge_init(&es[i], (int32_t)ex[i], (int32_t)ey[i], (int32_t)ec[i], incl[i] ? 0 : 1, miny);
    for (int y = miny; y <= maxy; y++) {
        /* the reference's test, w = ex*x + ey*y + ec >= t, solved for x (edge_init / edge_next) */
        int32_t lo = minx, hi = maxx;
        bool empty = false;
        for (int i = 0; i < 3; i++) {
            const EdgeStep *e = &es[i];
            if (e->kind > 0) {
                if (e->q > lo) lo = e->q;
            } else if (e->kind < 0) {
                if (e->q < hi) hi = e->q;
            } else if (e->c < e->t) {
                empty = true;
            }
            edge_next(&es[i]);
        }
        if (empty || lo > hi)
            continue;
        const int xl = (int)lo, xr = (int)hi;
        int64_t ox = xl - v[0].x, oy = y - v[0].y;
        int32_t rr = 0, gg = 0, bb = 0, uu = 0, vv = 0;
        if (shaded) {
            rr = plane_start(&pr, ox, oy);
            gg = plane_start(&pg, ox, oy);
            bb = plane_start(&pb, ox, oy);
        }
        if (textured) {
            uu = plane_start(&pu, ox, oy);
            vv = plane_start(&pv, ox, oy);
        }
        uint16_t *dst = &g_vram[y * VRAM_W + xl];
        if (textured) {
            if (shaded) { if (semi) { SPAN_LOOP(1, 1, 1) } else { SPAN_LOOP(1, 1, 0) } }
            else { if (semi) { SPAN_LOOP(1, 0, 1) } else { SPAN_LOOP(1, 0, 0) } }
        } else {
            if (shaded) { if (semi) { SPAN_LOOP(0, 1, 1) } else { SPAN_LOOP(0, 1, 0) } }
            else { if (semi) { SPAN_LOOP(0, 0, 1) } else { SPAN_LOOP(0, 0, 0) } }
        }
    }
}

/* ------------------------------------------------------------------ */
/* rectangles: clipped once; the texture coordinate steps by one       */

#define RECT_LOOP(TEX, SEMI)                                                                               \
    for (int i = i0; i <= i1; i++, dst++) {                                                                \
        uint16_t texel = 0;                                                                                \
        if (TEX)                                                                                           \
            texel = tex_fetch(&d, (uint8_t)(s->rect_flip_x ? v->u - i : v->u + i), tv);                    \
        plot(&d, dst, (v->x + i) & 1023, y & 511, v->r, v->g, v->b, texel, TEX, SEMI);                     \
    }

static void fast_rect(const GpuState *s, const GVtx *v, int w, int h, uint32_t flags, uint16_t clut) {
    Ctx d;
    ctx_init(&d, s, flags, clut, s->tpage, false);
    const bool textured = flags & PRIM_TEXTURED;
    const bool semi = flags & PRIM_SEMI;
    int i0 = s->area_x1 - v->x, i1 = s->area_x2 - v->x;
    if (i0 < 0) i0 = 0;
    if (i1 > w - 1) i1 = w - 1;
    if (i0 > i1)
        return;
    for (int j = 0; j < h; j++) {
        int y = v->y + j;
        if (y < s->area_y1 || y > s->area_y2)
            continue;
        uint8_t tv = (uint8_t)(s->rect_flip_y ? v->v - j : v->v + j);
        /* rows stay inside VRAM: the drawing area is (x & 1023) per pixel in the reference; split if it wraps */
        if (((v->x + i0) & ~1023) != ((v->x + i1) & ~1023)) {
            for (int i = i0; i <= i1; i++) {
                uint16_t texel = textured ? tex_fetch(&d, (uint8_t)(s->rect_flip_x ? v->u - i : v->u + i), tv) : 0;
                uint16_t *p = &g_vram[(y & 511) * VRAM_W + ((v->x + i) & 1023)];
                if (textured) {
                    if (semi) plot(&d, p, (v->x + i) & 1023, y & 511, v->r, v->g, v->b, texel, 1, 1);
                    else plot(&d, p, (v->x + i) & 1023, y & 511, v->r, v->g, v->b, texel, 1, 0);
                } else {
                    if (semi) plot(&d, p, (v->x + i) & 1023, y & 511, v->r, v->g, v->b, 0, 0, 1);
                    else plot(&d, p, (v->x + i) & 1023, y & 511, v->r, v->g, v->b, 0, 0, 0);
                }
            }
            continue;
        }
        uint16_t *dst = &g_vram[(y & 511) * VRAM_W + ((v->x + i0) & 1023)];
        if (textured) { if (semi) { RECT_LOOP(1, 1) } else { RECT_LOOP(1, 0) } }
        else { if (semi) { RECT_LOOP(0, 1) } else { RECT_LOOP(0, 0) } }
    }
}

/* ------------------------------------------------------------------ */
/* the checker: both rasterizers, the same input, compared             */

static int g_check = -1;
static uint16_t *g_check_ref;
static unsigned long g_check_prims, g_check_bad_prims, g_check_bad_px;

/* ALIENRES_GPUCHECK=N: every Nth triangle and rectangle is compared (1: all of them) */
static bool check_on(void) {
    static unsigned long n;
    if (g_check < 0) {
        const char *e = getenv("ALIENRES_GPUCHECK");
        g_check = e ? atoi(e) : 0;
        if (g_check < 0)
            g_check = 0;
        if (g_check)
            g_check_ref = malloc(sizeof g_vram);
    }
    return g_check && (n++ % (unsigned long)g_check) == 0;
}

static void check_compare(const char *what) {
    unsigned long bad = 0;
    for (size_t i = 0; i < VRAM_W * VRAM_H; i++)
        bad += g_vram[i] != g_check_ref[i];
    g_check_prims++;
    if (bad) {
        g_check_bad_prims++;
        g_check_bad_px += bad;
        if (g_check_bad_prims <= 20)
            LOGW("gpucheck", "%s differs from the reference in %lu pixels", what, bad);
    }
    if (g_check_prims % 20000 == 0)
        LOGI("gpucheck", "%lu primitives compared, %lu differ (%lu pixels)", g_check_prims, g_check_bad_prims,
             g_check_bad_px);
}

static void tri_entry(const GpuState *s, const GVtx v[3], uint32_t flags, uint16_t clut, uint16_t tpage) {
    if (!check_on()) {
        fast_triangle(s, v, flags, clut, tpage);
        return;
    }
    static uint16_t *before;
    if (!before)
        before = malloc(sizeof g_vram);
    memcpy(before, g_vram, sizeof g_vram);
    g_gpu_sw.triangle(s, v, flags, clut, tpage);
    memcpy(g_check_ref, g_vram, sizeof g_vram);
    memcpy(g_vram, before, sizeof g_vram);
    fast_triangle(s, v, flags, clut, tpage);
    check_compare("triangle");
}

static void rect_entry(const GpuState *s, const GVtx *v, int w, int h, uint32_t flags, uint16_t clut) {
    if (!check_on()) {
        fast_rect(s, v, w, h, flags, clut);
        return;
    }
    static uint16_t *before;
    if (!before)
        before = malloc(sizeof g_vram);
    memcpy(before, g_vram, sizeof g_vram);
    g_gpu_sw.rect(s, v, w, h, flags, clut);
    memcpy(g_check_ref, g_vram, sizeof g_vram);
    memcpy(g_vram, before, sizeof g_vram);
    fast_rect(s, v, w, h, flags, clut);
    check_compare("rectangle");
}

GpuBackend g_gpu_fast;

/* the reference backend's other operations (lines, fills, VRAM transfers) as they are; triangles and
   rectangles from here */
void gpu_fast_install(void) {
    g_gpu_fast = g_gpu_sw;
    g_gpu_fast.name = "software (fast)";
    g_gpu_fast.triangle = tri_entry;
    g_gpu_fast.rect = rect_entry;
    g_gpu_backend = &g_gpu_fast;
}

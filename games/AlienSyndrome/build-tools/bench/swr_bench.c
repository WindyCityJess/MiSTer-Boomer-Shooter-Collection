/* Software rendering speed test for the Alien Syndrome port.
 *
 * Draws a stage (scene file made by build-tools/rw2bench.py) from a game-like overhead camera that
 * circles the map, into a 16-bit buffer in memory, and reports frames per second. It answers one
 * question: can the MiSTer's ARM draw this game's stages in software fast enough?
 *
 * Rendering: perspective-correct texture mapping (corrected every 16 pixels), per-vertex color
 * modulation (PS2 convention, 128 = full), 32-bit depth buffer, near-plane clipping, sector
 * bounding-box culling. No back-face culling, so the result is on the pessimistic side.
 *
 *   swr_bench scene.bin [width height frames [ppm-prefix]]
 */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct { float x, y, z, u, v; uint8_t r, g, b, pad; } Vert;
typedef struct { uint16_t a, b, c; int16_t tex; } Tri;
typedef struct { uint32_t w, h; uint16_t *px; uint32_t umask, vmask; uint32_t wshift; } Tex;
typedef struct { Tex lv[12]; int n; } TexSet;      /* a texture and its mip levels */
typedef struct { uint32_t nv, nt; float bb[6]; Vert *v; Tri *t; } Mesh;

/* a vertex in camera space, then on screen */
typedef struct { float x, y, z, u, v, r, g, b; } CV;
typedef struct { float sx, sy, iw, uw, vw, r, g, b; } SV;

static TexSet *texs;
static int use_mips = 1;
static Mesh *meshes;
static uint32_t ntex, nmesh;
static int W, H;
static uint16_t *color;
static uint32_t *depth;
static float focal, cx, cy;
static const float znear = 20.0f;
static unsigned long long pixels_drawn, tris_drawn;

static void die(const char *m) { fprintf(stderr, "%s\n", m); exit(1); }

static void load(const char *path)
{
    FILE *f = fopen(path, "rb");
    char magic[4];
    uint32_t i;
    if (!f) die("cannot open scene file");
    if (fread(magic, 1, 4, f) != 4 || memcmp(magic, "ASB1", 4)) die("not a scene file");
    if (fread(&ntex, 4, 1, f) != 1 || fread(&nmesh, 4, 1, f) != 1) die("short file");
    texs = calloc(ntex ? ntex : 1, sizeof(TexSet));
    meshes = calloc(nmesh, sizeof(Mesh));
    for (i = 0; i < ntex; i++) {
        Tex *t = &texs[i].lv[0];
        if (fread(&t->w, 4, 1, f) != 1 || fread(&t->h, 4, 1, f) != 1) die("short file");
        t->px = malloc(t->w * t->h * 2);
        if (fread(t->px, 2, t->w * t->h, f) != t->w * t->h) die("short file");
        texs[i].n = 1;
        /* mip levels by 2x2 averaging; the disc's textures have none */
        while (texs[i].n < 12 && t->w > 1 && t->h > 1) {
            Tex *s = t;
            uint32_t x, y;
            t = &texs[i].lv[texs[i].n++];
            t->w = s->w / 2; t->h = s->h / 2;
            t->px = malloc(t->w * t->h * 2);
            for (y = 0; y < t->h; y++)
                for (x = 0; x < t->w; x++) {
                    const uint16_t *p = &s->px[(y * 2) * s->w + x * 2];
                    uint16_t a = p[0], b = p[1], c = p[s->w], d = p[s->w + 1];
                    uint32_t r = ((a >> 11) + (b >> 11) + (c >> 11) + (d >> 11) + 2) >> 2;
                    uint32_t g = (((a >> 5) & 63) + ((b >> 5) & 63) + ((c >> 5) & 63) + ((d >> 5) & 63) + 2) >> 2;
                    uint32_t bl = ((a & 31) + (b & 31) + (c & 31) + (d & 31) + 2) >> 2;
                    t->px[y * t->w + x] = (uint16_t)((r << 11) | (g << 5) | bl);
                }
        }
        {
            int k;
            for (k = 0; k < texs[i].n; k++) {
                Tex *l = &texs[i].lv[k];
                l->umask = l->w - 1;
                l->vmask = l->h - 1;
                l->wshift = 0;
                while ((1u << l->wshift) < l->w) l->wshift++;
            }
        }
    }
    for (i = 0; i < nmesh; i++) {
        Mesh *m = &meshes[i];
        if (fread(&m->nv, 4, 1, f) != 1 || fread(&m->nt, 4, 1, f) != 1 || fread(m->bb, 4, 6, f) != 6) die("short file");
        m->v = malloc(m->nv * sizeof(Vert));
        m->t = malloc(m->nt * sizeof(Tri));
        if (fread(m->v, sizeof(Vert), m->nv, f) != m->nv || fread(m->t, sizeof(Tri), m->nt, f) != m->nt) die("short file");
    }
    fclose(f);
}

/* ---- camera ---- */
static float eye[3], rgt[3], up[3], fwd[3];

static void norm(float *v)
{
    float l = 1.0f / sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    v[0] *= l; v[1] *= l; v[2] *= l;
}

static void cross(float *o, const float *a, const float *b)
{
    o[0] = a[1] * b[2] - a[2] * b[1];
    o[1] = a[2] * b[0] - a[0] * b[2];
    o[2] = a[0] * b[1] - a[1] * b[0];
}

static void look(const float *e, const float *target)
{
    float wup[3] = { 0, 1, 0 };
    eye[0] = e[0]; eye[1] = e[1]; eye[2] = e[2];
    fwd[0] = target[0] - e[0]; fwd[1] = target[1] - e[1]; fwd[2] = target[2] - e[2];
    norm(fwd);
    cross(rgt, wup, fwd);
    norm(rgt);
    cross(up, fwd, rgt);
}

static inline void to_cam(float *o, float x, float y, float z)
{
    x -= eye[0]; y -= eye[1]; z -= eye[2];
    o[0] = x * rgt[0] + y * rgt[1] + z * rgt[2];
    o[1] = x * up[0] + y * up[1] + z * up[2];
    o[2] = x * fwd[0] + y * fwd[1] + z * fwd[2];
}

/* 1 if the box is entirely outside one frustum plane */
static int box_outside(const float *bb)
{
    int i, out_n = 0, out_l = 0, out_r = 0, out_t = 0, out_b = 0;
    float kx = cx / focal, ky = cy / focal;
    for (i = 0; i < 8; i++) {
        float c[3];
        to_cam(c, bb[(i & 1) ? 3 : 0], bb[(i & 2) ? 4 : 1], bb[(i & 4) ? 5 : 2]);
        out_n += c[2] < znear;
        out_l += c[0] < -c[2] * kx;
        out_r += c[0] > c[2] * kx;
        out_b += c[1] < -c[2] * ky;
        out_t += c[1] > c[2] * ky;
    }
    return out_n == 8 || out_l == 8 || out_r == 8 || out_t == 8 || out_b == 8;
}

/* ---- rasterizer ---- */
#define ZSCALE (znear * 1073741824.0f)      /* 1/z of the near plane maps to 2^30 */
#define SUB 16

static inline uint16_t shade(uint16_t t, int r, int g, int b)
{
    int tr = ((t >> 11) * r) >> 7, tg = (((t >> 5) & 63) * g) >> 7, tb = ((t & 31) * b) >> 7;
    if (tr > 31) tr = 31;
    if (tg > 63) tg = 63;
    if (tb > 31) tb = 31;
    return (uint16_t)((tr << 11) | (tg << 5) | tb);
}

static void raster(const SV *p0, const SV *p1, const SV *p2, const Tex *tex)
{
    const SV *t;
    float area, inv, dx1, dx2, dy1, dy2;
    float g[6][2];      /* d/dx, d/dy of iw, uw, vw, r, g, b */
    float a0[6];
    int i, y, y0, y1, y2;

    if (p1->sy < p0->sy) { t = p0; p0 = p1; p1 = t; }
    if (p2->sy < p0->sy) { t = p0; p0 = p2; p2 = t; }
    if (p2->sy < p1->sy) { t = p1; p1 = p2; p2 = t; }
    y0 = (int)ceilf(p0->sy); y1 = (int)ceilf(p1->sy); y2 = (int)ceilf(p2->sy);
    if (y0 < 0) y0 = 0;
    if (y2 > H) y2 = H;
    if (y0 >= y2) return;

    dx1 = p1->sx - p0->sx; dy1 = p1->sy - p0->sy;
    dx2 = p2->sx - p0->sx; dy2 = p2->sy - p0->sy;
    area = dx1 * dy2 - dx2 * dy1;
    if (fabsf(area) < 0.5f) return;
    inv = 1.0f / area;
    {
        const float *f0 = &p0->iw, *f1 = &p1->iw, *f2 = &p2->iw;
        for (i = 0; i < 6; i++) {
            float d1 = f1[i] - f0[i], d2 = f2[i] - f0[i];
            g[i][0] = (d1 * dy2 - d2 * dy1) * inv;
            g[i][1] = (d2 * dx1 - d1 * dx2) * inv;
            a0[i] = f0[i];
        }
    }
    tris_drawn++;

    for (y = y0; y < y2; y++) {
        float fy = (float)y, xa, xb, xl, xr;
        int x, xs, xe;
        float px, py, iw, uw, vw, cr, cg, cb;
        uint16_t *dst;
        uint32_t *zb;
        int zi, dzi, ri, gi, bi, dri, dgi, dbi;

        xa = p0->sx + (fy - p0->sy) * (dx2 / dy2);
        if (y < y1) xb = p0->sx + (fy - p0->sy) * (dx1 / dy1);
        else xb = p1->sx + (fy - p1->sy) * ((p2->sx - p1->sx) / (p2->sy - p1->sy));
        xl = xa < xb ? xa : xb;
        xr = xa < xb ? xb : xa;
        xs = (int)ceilf(xl); xe = (int)ceilf(xr);
        if (xs < 0) xs = 0;
        if (xe > W) xe = W;
        if (xs >= xe) continue;

        px = (float)xs - p0->sx; py = fy - p0->sy;
        iw = a0[0] + px * g[0][0] + py * g[0][1];
        uw = a0[1] + px * g[1][0] + py * g[1][1];
        vw = a0[2] + px * g[2][0] + py * g[2][1];
        cr = a0[3] + px * g[3][0] + py * g[3][1];
        cg = a0[4] + px * g[4][0] + py * g[4][1];
        cb = a0[5] + px * g[5][0] + py * g[5][1];
        zi = (int)(iw * ZSCALE); dzi = (int)(g[0][0] * ZSCALE);
        ri = (int)(cr * 65536.0f); dri = (int)(g[3][0] * 65536.0f);
        gi = (int)(cg * 65536.0f); dgi = (int)(g[4][0] * 65536.0f);
        bi = (int)(cb * 65536.0f); dbi = (int)(g[5][0] * 65536.0f);
        dst = color + y * W;
        zb = depth + y * W;
        pixels_drawn += (unsigned)(xe - xs);

        x = xs;
        {
            float z = 1.0f / iw;
            int u = (int)(uw * z * 65536.0f), v = (int)(vw * z * 65536.0f);
            while (x < xe) {
                int n = xe - x, du, dv, u1, v1, k;
                if (n > SUB) n = SUB;
                iw += g[0][0] * n; uw += g[1][0] * n; vw += g[2][0] * n;
                z = 1.0f / iw;
                u1 = (int)(uw * z * 65536.0f); v1 = (int)(vw * z * 65536.0f);
                du = (u1 - u) / n; dv = (v1 - v) / n;
                if (tex) {
                    const uint16_t *tp = tex->px;
                    uint32_t um = tex->umask, vm = tex->vmask, ws = tex->wshift;
                    for (k = 0; k < n; k++, x++) {
                        if ((uint32_t)zi > zb[x]) {
                            uint16_t t16 = tp[((((uint32_t)v >> 16) & vm) << ws) | (((uint32_t)u >> 16) & um)];
                            zb[x] = (uint32_t)zi;
                            dst[x] = shade(t16, ri >> 16, gi >> 16, bi >> 16);
                        }
                        u += du; v += dv; zi += dzi; ri += dri; gi += dgi; bi += dbi;
                    }
                } else {
                    for (k = 0; k < n; k++, x++) {
                        if ((uint32_t)zi > zb[x]) {
                            zb[x] = (uint32_t)zi;
                            dst[x] = shade(0xFFFF, ri >> 16, gi >> 16, bi >> 16);
                        }
                        zi += dzi; ri += dri; gi += dgi; bi += dbi;
                    }
                }
                u = u1; v = v1;
            }
        }
    }
}

static void project(SV *o, const CV *c, float ubase, float vbase, float tw, float th)
{
    float iw = 1.0f / c->z;
    o->sx = cx + c->x * iw * focal;
    o->sy = cy - c->y * iw * focal;
    o->iw = iw;
    o->uw = (c->u - ubase) * tw * iw;
    o->vw = (c->v - vbase) * th * iw;
    o->r = c->r; o->g = c->g; o->b = c->b;
}

static void lerp(CV *o, const CV *a, const CV *b, float t)
{
    const float *fa = &a->x, *fb = &b->x;
    float *fo = &o->x;
    int i;
    for (i = 0; i < 8; i++) fo[i] = fa[i] + (fb[i] - fa[i]) * t;
}

static CV *cam_verts;
static uint32_t cam_cap;

static void draw_mesh(const Mesh *m)
{
    uint32_t i;
    if (box_outside(m->bb)) return;
    if (m->nv > cam_cap) { cam_cap = m->nv; cam_verts = realloc(cam_verts, cam_cap * sizeof(CV)); }
    for (i = 0; i < m->nv; i++) {
        const Vert *v = &m->v[i];
        CV *c = &cam_verts[i];
        float o[3];
        to_cam(o, v->x, v->y, v->z);
        c->x = o[0]; c->y = o[1]; c->z = o[2];
        c->u = v->u; c->v = v->v;
        c->r = v->r; c->g = v->g; c->b = v->b;
    }
    for (i = 0; i < m->nt; i++) {
        const Tri *t = &m->t[i];
        const CV *in[3] = { &cam_verts[t->a], &cam_verts[t->b], &cam_verts[t->c] };
        CV poly[4];
        SV sv[4];
        const TexSet *ts = (t->tex >= 0 && (uint32_t)t->tex < ntex) ? &texs[t->tex] : NULL;
        const Tex *tex = ts ? &ts->lv[0] : NULL;
        float ubase, vbase, tw = tex ? (float)tex->w : 1.0f, th = tex ? (float)tex->h : 1.0f;
        int n = 0, k, behind = (in[0]->z < znear) + (in[1]->z < znear) + (in[2]->z < znear);
        if (behind == 3) continue;
        if (behind == 0) {
            poly[0] = *in[0]; poly[1] = *in[1]; poly[2] = *in[2];
            n = 3;
        } else {
            for (k = 0; k < 3; k++) {
                const CV *a = in[k], *b = in[(k + 1) % 3];
                if (a->z >= znear) poly[n++] = *a;
                if ((a->z >= znear) != (b->z >= znear)) lerp(&poly[n++], a, b, (znear - a->z) / (b->z - a->z));
            }
        }
        /* keep texture coordinates small: wrapping makes whole-number offsets invisible */
        ubase = floorf(poly[0].u); vbase = floorf(poly[0].v);
        for (k = 0; k < n; k++) project(&sv[k], &poly[k], ubase, vbase, tw, th);
        /* trivial reject off screen */
        {
            int l = 0, r = 0, a = 0, b = 0;
            for (k = 0; k < n; k++) {
                l += sv[k].sx < 0; r += sv[k].sx >= W; a += sv[k].sy < 0; b += sv[k].sy >= H;
            }
            if (l == n || r == n || a == n || b == n) continue;
        }
        /* mip level from the ratio of texel area to screen area of the triangle */
        if (ts && use_mips && ts->n > 1) {
            float sa = fabsf((sv[1].sx - sv[0].sx) * (sv[2].sy - sv[0].sy) - (sv[2].sx - sv[0].sx) * (sv[1].sy - sv[0].sy));
            float ta = fabsf((poly[1].u - poly[0].u) * (poly[2].v - poly[0].v) - (poly[2].u - poly[0].u) * (poly[1].v - poly[0].v)) * tw * th;
            int lvl = 0;
            float s = 1.0f;
            if (sa > 0.01f) {
                float ratio = ta / sa;
                while (ratio > 2.5f && lvl < ts->n - 1) { ratio *= 0.25f; lvl++; s *= 0.5f; }
            }
            if (lvl) {
                tex = &ts->lv[lvl];
                for (k = 0; k < n; k++) { sv[k].uw *= s; sv[k].vw *= s; }
            }
        }
        raster(&sv[0], &sv[1], &sv[2], tex);
        if (n == 4) raster(&sv[0], &sv[2], &sv[3], tex);
    }
}

static void write_ppm(const char *prefix, int frame)
{
    char name[512];
    FILE *f;
    int i;
    snprintf(name, sizeof name, "%s%04d.ppm", prefix, frame);
    f = fopen(name, "wb");
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", W, H);
    for (i = 0; i < W * H; i++) {
        uint16_t c = color[i];
        unsigned char rgb[3] = { (unsigned char)((c >> 11) << 3), (unsigned char)(((c >> 5) & 63) << 2), (unsigned char)((c & 31) << 3) };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

int main(int argc, char **argv)
{
    int frames, fr;
    uint32_t i;
    struct timespec t0, t1;
    double secs;
    const char *ppm = argc > 5 ? argv[5] : NULL;

    if (argc < 2) die("usage: swr_bench scene.bin [width height frames [ppm-prefix]]   (NOMIPS=1 in the environment turns mip levels off)");
    use_mips = getenv("NOMIPS") == NULL;
    load(argv[1]);
    W = argc > 3 ? atoi(argv[2]) : 320;
    H = argc > 3 ? atoi(argv[3]) : 240;
    frames = argc > 4 ? atoi(argv[4]) : 600;
    color = malloc(W * H * 2);
    depth = malloc(W * H * 4);
    cx = W * 0.5f; cy = H * 0.5f;
    focal = cy / tanf(20.0f * 3.14159265f / 180.0f);   /* 40 degree vertical field of view */

    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (fr = 0; fr < frames; fr++) {
        float ang = (float)fr * (6.2831853f / 600.0f);
        /* a loop around stage 0's outer corridors, seen from above and slightly behind */
        float target[3] = { 2800.0f * cosf(ang), 0.0f, 2200.0f * sinf(ang) - 1000.0f };
        float e[3] = { target[0], target[1] + 2400.0f, target[2] + 1000.0f };
        look(e, target);
        memset(color, 0, W * H * 2);
        memset(depth, 0, W * H * 4);
        for (i = 0; i < nmesh; i++) draw_mesh(&meshes[i]);
        if (ppm && (fr == 0 || fr == frames / 4 || fr == frames / 2)) write_ppm(ppm, fr);
    }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    secs = (t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) * 1e-9;
    printf("%dx%d  %d frames in %.2f s  = %.1f fps  (%.2f ms/frame)  avg %.0f triangles, %.0f pixels drawn per frame (%.2fx the screen)\n",
           W, H, frames, secs, frames / secs, secs * 1000.0 / frames,
           (double)tris_drawn / frames, (double)pixels_drawn / frames, (double)pixels_drawn / frames / (W * H));
    return 0;
}

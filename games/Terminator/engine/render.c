/* xnengine renderer: 320 x 200, 8-bit, the game's palette. Terrain, meshes and sprites go through one polygon path:
 * camera space, a near-plane clip, a perspective projection and a scanline rasteriser with a 16-bit 1/z buffer,
 * textures mapped perspective-correct every 16 pixels, and the DOS depth cue: from the cue start to the far clip the
 * shade falls through the 64 rows of HAZE.000 (docs/game-logic/sky-fog-detail.md). Nothing is drawn past the far
 * clip. */
#include "xn.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

uint8_t g_fb[SCR_W * SCR_H];
static uint16_t s_zb[SCR_W * SCR_H];
float g_far = 3992.f, g_cue = 1744.f;   /* RENDER DETAIL HIGH (v1.01 table 0x61a00) */
int r_stat_tris, r_stat_px;
int r_nocull;   /* the cockpits: both sides */

#define NEAR 8.f
#define ZSCALE (65535.f * NEAR)
/* the vertical field of view 70 degrees (skynet-sdl AppHost.FieldOfView); 320 x 200 fills a 4:3 screen, so a
 * pixel is 1.2 times as tall as it is wide */
static float FX, FY;
static const float CX = 160.f, CY = 80.f;   /* DOS draws a 320 x 160 view above its 40-line panel */

static camera_t s_cam;
static float s_r[3], s_u[3], s_f[3];     /* camera right, up, forward in world axes */

/* QOL.txt "FOV slider" (xn_fov.py, 2026-12-16): the vertical field of view in degrees, the game's 70 by default;
 * the Options page sets 60 to 100 */
int g_fov = 70;
/* QOL.txt "True widescreen" (xn_wide.py, 2026-12-16): 1 = the view is drawn for a 16:9 screen that stretches the
 * 4:3 picture across itself: a column covers 4/3 of the angle, so nothing looks wide and the sides show more */
int g_wide = 0;
void r_set_fov(int degrees) {
    if (degrees < 60) degrees = 60;
    if (degrees > 100) degrees = 100;
    g_fov = degrees;
    FY = 100.f / tanf((float)degrees * 0.5f * (float)M_PI / 180.f);
    FX = FY * 1.2f;
    if (g_wide) FX *= 0.75f;
}
void r_set_wide(int on) { g_wide = on != 0; r_set_fov(g_fov); }
void r_init(void) { r_set_fov(g_fov); }

static inline void to_cam(float x, float y, float z, float out[3]) {
    float dx = x - s_cam.x, dy = y - s_cam.y, dz = z - s_cam.z;
    out[0] = dx * s_r[0] + dy * s_r[1] + dz * s_r[2];
    out[1] = dx * s_u[0] + dy * s_u[1] + dz * s_u[2];
    out[2] = dx * s_f[0] + dy * s_f[1] + dz * s_f[2];
}

void r_begin(const camera_t *c, int sky_index) {
    float sy = sinf(c->yaw), cy = cosf(c->yaw), sp = sinf(c->pitch), cp = cosf(c->pitch);
    float f0[3] = { -sy, 0, -cy };
    s_cam = *c;
    s_r[0] = cy; s_r[1] = 0; s_r[2] = -sy;
    s_f[0] = f0[0] * cp; s_f[1] = sp; s_f[2] = f0[2] * cp;
    s_u[0] = -f0[0] * sp; s_u[1] = cp; s_u[2] = -f0[2] * sp;
    memset(g_fb, sky_index, sizeof g_fb);
    memset(s_zb, 0, sizeof s_zb);
    r_stat_tris = r_stat_px = 0;
}

/* ------------------------------------------------------------------ the rasteriser */
typedef struct { float x, y, z, u, v, s; } cv_t;          /* camera space, texels, shade row */
typedef struct { float sx, sy, iz, uz, vz, s; } sv_t;     /* screen */

static inline float shade_at(float z) {
    if (z <= g_cue) return 63.f;
    if (z >= g_far) return 0.f;
    return 63.f * (g_far - z) / (g_far - g_cue);
}

typedef struct {
    const uint8_t *px;
    int w, h, pow2, wmask, hmask, trans;
    int flat;       /* >= 0: a flat colour */
} paint_t;

static void raster_tri(const sv_t *a, const sv_t *b, const sv_t *c, const paint_t *pt) {
    const sv_t *v[3] = { a, b, c }, *t;
    float area, ia, dizdx, dizdy, dudx, dudy, dvdx, dvdy, dsdx, dsdy;
    int y0, y1, y;
    /* sort by y */
    if (v[0]->sy > v[1]->sy) { t = v[0]; v[0] = v[1]; v[1] = t; }
    if (v[1]->sy > v[2]->sy) { t = v[1]; v[1] = v[2]; v[2] = t; }
    if (v[0]->sy > v[1]->sy) { t = v[0]; v[0] = v[1]; v[1] = t; }
    area = (v[1]->sx - v[0]->sx) * (v[2]->sy - v[0]->sy) - (v[2]->sx - v[0]->sx) * (v[1]->sy - v[0]->sy);
    if (fabsf(area) < 1e-4f) return;
    ia = 1.f / area;
#define GRAD(f, dx, dy) { float d1 = v[1]->f - v[0]->f, d2 = v[2]->f - v[0]->f; \
        dx = (d1 * (v[2]->sy - v[0]->sy) - d2 * (v[1]->sy - v[0]->sy)) * ia; \
        dy = (d2 * (v[1]->sx - v[0]->sx) - d1 * (v[2]->sx - v[0]->sx)) * ia; }
    GRAD(iz, dizdx, dizdy) GRAD(uz, dudx, dudy) GRAD(vz, dvdx, dvdy) GRAD(s, dsdx, dsdy)
#undef GRAD
    y0 = (int)ceilf(v[0]->sy - 0.5f); y1 = (int)ceilf(v[2]->sy - 0.5f);
    if (y0 < 0) y0 = 0;
    if (y1 > SCR_H) y1 = SCR_H;
    r_stat_tris++;
    for (y = y0; y < y1; y++) {
        float fy = y + 0.5f, xa, xb, x0f;
        int x0, x1, x;
        /* the long edge v0-v2 and the short edges */
        xa = v[0]->sx + (fy - v[0]->sy) * (v[2]->sx - v[0]->sx) / (v[2]->sy - v[0]->sy);
        if (fy < v[1]->sy) xb = v[0]->sx + (fy - v[0]->sy) * (v[1]->sx - v[0]->sx) / (v[1]->sy - v[0]->sy);
        else xb = v[1]->sx + (fy - v[1]->sy) * (v[2]->sx - v[1]->sx) / (v[2]->sy - v[1]->sy);
        if (xa > xb) { float q = xa; xa = xb; xb = q; }
        x0 = (int)ceilf(xa - 0.5f); x1 = (int)ceilf(xb - 0.5f);
        if (x0 < 0) x0 = 0;
        if (x1 > SCR_W) x1 = SCR_W;
        if (x0 >= x1) continue;
        x0f = x0 + 0.5f - v[0]->sx;
        {
            float dyv = fy - v[0]->sy;
            float iz = v[0]->iz + dizdx * x0f + dizdy * dyv;
            float uz = v[0]->uz + dudx * x0f + dudy * dyv;
            float vz = v[0]->vz + dvdx * x0f + dvdy * dyv;
            float sh = v[0]->s + dsdx * x0f + dsdy * dyv;
            uint8_t *fb = g_fb + y * SCR_W;
            uint16_t *zb = s_zb + y * SCR_W;
            /* 1/z in 16.16 needs more than 32 bits: at NEAR it is 65535.0, and in 32 bits anything nearer than
               2 x NEAR wrapped negative and failed the depth test, so the side of a model next to the eye went
               missing (2026-12-09) */
            int64_t zf = (int64_t)(iz * ZSCALE * 65536.f), dzf = (int64_t)(dizdx * ZSCALE * 65536.f);
            int32_t sf = (int32_t)(sh * 65536.f), dsf = (int32_t)(dsdx * 65536.f);
            r_stat_px += x1 - x0;
            if (pt->flat >= 0) {
                for (x = x0; x < x1; x++) {
                    int zz = (int)(zf >> 16); if (zz > 65535) zz = 65535;
                    if (zz > zb[x]) {
                        int s = sf >> 16; if (s < 0) s = 0; if (s > 63) s = 63;
                        fb[x] = g_haze[s][pt->flat]; zb[x] = (uint16_t)zz;
                    }
                    zf += dzf; sf += dsf;
                }
                continue;
            }
            x = x0;
            while (x < x1) {
                int n = x1 - x, k;
                float z0, z1, u0, v0, u1, v1;
                int32_t uf, vf, duf, dvf;
                if (n > 16) n = 16;
                z0 = 1.f / iz; u0 = uz * z0; v0 = vz * z0;
                iz += dizdx * n; uz += dudx * n; vz += dvdx * n;
                z1 = 1.f / iz; u1 = uz * z1; v1 = vz * z1;
                uf = (int32_t)(u0 * 65536.f); vf = (int32_t)(v0 * 65536.f);
                duf = (int32_t)((u1 - u0) * 65536.f / n); dvf = (int32_t)((v1 - v0) * 65536.f / n);
                for (k = 0; k < n; k++, x++) {
                    int zz = (int)(zf >> 16); if (zz > 65535) zz = 65535;
                    if (zz > zb[x]) {
                        int tu, tv, c, s;
                        if (pt->pow2) { tu = (uf >> 16) & pt->wmask; tv = (vf >> 16) & pt->hmask; }
                        else {
                            tu = (uf >> 16) % pt->w; tv = (vf >> 16) % pt->h;
                            if (tu < 0) tu += pt->w;
                            if (tv < 0) tv += pt->h;
                        }
                        c = pt->px[tv * pt->w + tu];
                        if (!(pt->trans && c == 0)) {
                            s = sf >> 16; if (s < 0) s = 0; if (s > 63) s = 63;
                            fb[x] = g_haze[s][c]; zb[x] = (uint16_t)zz;
                        }
                    }
                    zf += dzf; sf += dsf; uf += duf; vf += dvf;
                }
            }
        }
    }
}

/* a convex polygon in camera space: drop it past the far clip, clip it at the near plane, fan it out */
static void draw_poly(cv_t *in, int n, const paint_t *pt) {
    static cv_t clip[300];
    sv_t sv[300];
    int i, m = 0, allfar = 1, anynear = 0;
    for (i = 0; i < n; i++) { if (in[i].z < g_far) allfar = 0; if (in[i].z < NEAR) anynear = 1; }
    if (allfar) return;
    if (anynear) {
        for (i = 0; i < n && m < 298; i++) {
            const cv_t *p = &in[i], *q = &in[(i + 1) % n];
            int pin = p->z >= NEAR, qin = q->z >= NEAR;
            if (pin) clip[m++] = *p;
            if (pin != qin) {
                float t = (NEAR - p->z) / (q->z - p->z);
                cv_t r;
                r.x = p->x + (q->x - p->x) * t; r.y = p->y + (q->y - p->y) * t; r.z = NEAR;
                r.u = p->u + (q->u - p->u) * t; r.v = p->v + (q->v - p->v) * t; r.s = p->s + (q->s - p->s) * t;
                clip[m++] = r;
            }
        }
        if (m < 3) return;
        in = clip; n = m;
    }
    {
        int left = 1, right = 1, top = 1, bottom = 1;
        for (i = 0; i < n; i++) {
            float iz = 1.f / in[i].z;
            sv[i].sx = CX + in[i].x * FX * iz;
            sv[i].sy = CY - in[i].y * FY * iz;
            sv[i].iz = iz; sv[i].uz = in[i].u * iz; sv[i].vz = in[i].v * iz; sv[i].s = in[i].s;
            if (sv[i].sx >= 0) left = 0;
            if (sv[i].sx <= SCR_W) right = 0;
            if (sv[i].sy >= 0) top = 0;
            if (sv[i].sy <= SCR_H) bottom = 0;
        }
        if (left || right || top || bottom) return;
    }
    for (i = 1; i + 1 < n; i++) raster_tri(&sv[0], &sv[i], &sv[i + 1], pt);
}

static void paint_for(paint_t *pt, int type, int trans) {
    memset(pt, 0, sizeof *pt);
    pt->flat = -1;
    if (type <= 0xFF) { pt->flat = type & 0xFF; return; }
    {
        tex_t *t = tex_get(type >> 7, type & 0x7F);
        if (!t || !t->px[0]) { pt->flat = 0x1F; return; }
        if (t->w == 1 && t->h == 1) { pt->flat = t->px[0][0]; return; }
        pt->px = t->px[0]; pt->w = t->w; pt->h = t->h; pt->pow2 = t->pow2; pt->wmask = t->wmask; pt->hmask = t->hmask;
        pt->trans = trans || t->sprite;
    }
}

/* ------------------------------------------------------------------ terrain */
#define TR 17   /* cells around the camera: the far clip (3992) is 15.6 cells */
static float s_gv[(2 * TR + 2) * (2 * TR + 2)][4];   /* camera x, y, z, shade */

void r_terrain(const wld_t *w) {
    int c0 = (int)floorf(s_cam.x / 256.f) - TR, r0 = (int)floorf((65536.f + s_cam.z) / 256.f) - TR, i, j;
    int gw = 2 * TR + 2;
    tex_t *tiles[64];
    for (i = 0; i < 64; i++) tiles[i] = tex_get(302, i);
    for (j = 0; j < gw; j++) for (i = 0; i < gw; i++) {
        int col = c0 + i, row = r0 + j;
        float h = 0, *o = s_gv[j * gw + i];
        if (col >= 0 && col <= 255 && row >= 0 && row <= 255) h = (float)HEIGHT_CURVE[w->l[0][row * 256 + col] & 0x7F];
        else {
            int cc = col < 0 ? 0 : col > 255 ? 255 : col, rr = row < 0 ? 0 : row > 255 ? 255 : row;
            h = (float)HEIGHT_CURVE[w->l[0][rr * 256 + cc] & 0x7F];
        }
        to_cam(col * 256.f, h, row * 256.f - 65536.f, o);
        o[3] = shade_at(o[2]);
    }
    for (j = 0; j < gw - 1; j++) for (i = 0; i < gw - 1; i++) {
        int col = c0 + i, row = r0 + j, b2, mat, orient, k;
        const float *nw = s_gv[j * gw + i], *ne = s_gv[j * gw + i + 1], *sw = s_gv[(j + 1) * gw + i], *se = s_gv[(j + 1) * gw + i + 1];
        float uvc[4][2] = { { 0, 0 }, { 64, 0 }, { 64, 64 }, { 0, 64 } };   /* NW, NE, SE, SW */
        cv_t p[3];
        paint_t pt;
        if (col < 0 || col > 254 || row < 0 || row > 254) continue;
        if (nw[2] < -400 && ne[2] < -400 && sw[2] < -400 && se[2] < -400) continue;
        if (nw[2] > g_far && ne[2] > g_far && sw[2] > g_far && se[2] > g_far) continue;
        b2 = w->l[2][row * 256 + col];
        mat = b2 & 0x3F;
        orient = ((b2 & 0x40) >> 6) | ((b2 & 0x80) >> 6);
        for (k = 0; k < orient; k++) {
            int q; for (q = 0; q < 4; q++) { float u = uvc[q][0]; uvc[q][0] = 64.f - uvc[q][1]; uvc[q][1] = u; }
        }
        memset(&pt, 0, sizeof pt); pt.flat = -1;
        if (tiles[mat] && tiles[mat]->px[0] && tiles[mat]->w > 1) {
            pt.px = tiles[mat]->px[0]; pt.w = tiles[mat]->w; pt.h = tiles[mat]->h; pt.pow2 = tiles[mat]->pow2;
            pt.wmask = tiles[mat]->wmask; pt.hmask = tiles[mat]->hmask;
            if (pt.w != 64) { int q; for (q = 0; q < 4; q++) { uvc[q][0] *= pt.w / 64.f; uvc[q][1] *= pt.h / 64.f; } }
        } else pt.flat = tiles[mat] ? tiles[mat]->colour : 0x60;
        /* NW-SE split: {NW, NE, SE} and {NW, SE, SW} */
#define SETV(P, G, UV) { P.x = G[0]; P.y = G[1]; P.z = G[2]; P.s = G[3]; P.u = UV[0]; P.v = UV[1]; }
        SETV(p[0], nw, uvc[0]) SETV(p[1], ne, uvc[1]) SETV(p[2], se, uvc[2]) draw_poly(p, 3, &pt);
        SETV(p[0], nw, uvc[0]) SETV(p[1], se, uvc[2]) SETV(p[2], sw, uvc[3]) draw_poly(p, 3, &pt);
#undef SETV
    }
}

/* ------------------------------------------------------------------ meshes */
static float s_mv[65536][4];

void r_mesh_frame(const mesh_t *m, int frame, const float R[9], float px, float py, float pz) {
    float c[3]; int i, fi;
    const float *verts;
    if (!m) return;
    to_cam(px, py, pz, c);
    if (c[2] + m->rad < NEAR || c[2] - m->rad > g_far) return;
    if (c[2] > 0 && fabsf(c[0]) - m->rad > c[2] * (CX / FX) * 1.05f + 1) return;
    if (c[2] > 0 && fabsf(c[1]) - m->rad > c[2] * (CY / FY) * 1.6f + 1) return;
    if (frame < 0 || frame >= m->nframes) frame = 0;
    verts = m->fv ? m->fv + (size_t)frame * m->nv * 3 : m->v;
    for (i = 0; i < m->nv && i < 65536; i++) {
        const float *v = verts + i * 3;
        float wx = px + R[0] * v[0] + R[1] * v[1] + R[2] * v[2];
        float wy = py + R[3] * v[0] + R[4] * v[1] + R[5] * v[2];
        float wz = pz + R[6] * v[0] + R[7] * v[1] + R[8] * v[2];
        to_cam(wx, wy, wz, s_mv[i]);
        s_mv[i][3] = shade_at(s_mv[i][2]);
    }
    for (fi = 0; fi < m->nf; fi++) {
        const face_t *f = &m->f[fi];
        static cv_t poly[256];
        paint_t pt;
        int k;
        /* the back face test in camera space: the face's normal against the eye's direction. The normal is Newell's,
           from every corner: the first three alone are often in a line (big floors and walls carry corners along
           their edges), and their cross product, zero or of either sign by rounding, dropped those faces: the floor
           under the player and the near walls went missing (2026-12-09) */
        if (!r_nocull) {
            float n[3] = { 0, 0, 0 }, cx = 0, cy = 0, cz = 0;
            int nn = f->n < 256 ? f->n : 256;
            for (k = 0; k < nn; k++) {
                const float *p = s_mv[m->idx[f->first + k]], *q = s_mv[m->idx[f->first + (k + 1) % nn]];
                n[0] += (p[1] - q[1]) * (p[2] + q[2]);
                n[1] += (p[2] - q[2]) * (p[0] + q[0]);
                n[2] += (p[0] - q[0]) * (p[1] + q[1]);
                cx += p[0]; cy += p[1]; cz += p[2];
            }
            /* Newell's sum points as (b - a) x (c - a) does for the same winding; the eye's direction is taken to
               the face's centre (the corners' sum: only the sign counts). The models' faces wind outward in the
               world, but camera space (right, up, forward) is a mirror of it (right x up = -forward), so here a
               face toward the eye has its normal pointing AWAY from the eye: draw those. The test had the other sign
               and drew every closed model inside out: the near side of cars and buses missing, the far side's
               inside showing through, and holes in room floors and walls (WindyCityJess, 2026-12-09) */
            if (nn >= 3 && n[0] * -cx + n[1] * -cy + n[2] * -cz >= 0) continue;
        }
        for (k = 0; k < f->n && k < 256; k++) {
            const float *q = s_mv[m->idx[f->first + k]];
            poly[k].x = q[0]; poly[k].y = q[1]; poly[k].z = q[2]; poly[k].s = q[3];
            poly[k].u = m->uv[(f->first + k) * 2]; poly[k].v = m->uv[(f->first + k) * 2 + 1];
        }
        paint_for(&pt, f->type, 0);
        draw_poly(poly, k, &pt);
    }
}

void r_mesh(const mesh_t *m, const float R[9], float px, float py, float pz) { r_mesh_frame(m, 0, R, px, py, pz); }

/* ------------------------------------------------------------------ sprites: a quad facing the camera */
void r_sprite(const tex_t *t, int frame, float x, float y, float z, float scale) {
    float c[3], hw, hh;
    cv_t q[4];
    paint_t pt;
    if (!t || frame >= t->frames || !t->px[frame]) return;
    to_cam(x, y, z, c);
    hw = (t->sprite ? t->fw[frame] : t->w) * scale * 0.5f;
    hh = (t->sprite ? t->fh[frame] : t->h) * scale * 0.5f;
    if (c[2] < NEAR || c[2] > g_far) return;
    memset(&pt, 0, sizeof pt); pt.flat = -1;
    pt.px = t->px[frame]; pt.w = t->sprite ? t->fw[frame] : t->w; pt.h = t->sprite ? t->fh[frame] : t->h;
    pt.pow2 = 0; pt.trans = 1;
    q[0].x = c[0] - hw; q[0].y = c[1] + hh; q[0].u = 0.01f;          q[0].v = 0.01f;
    q[1].x = c[0] + hw; q[1].y = c[1] + hh; q[1].u = pt.w - 0.01f;   q[1].v = 0.01f;
    q[2].x = c[0] + hw; q[2].y = c[1] - hh; q[2].u = pt.w - 0.01f;   q[2].v = pt.h - 0.01f;
    q[3].x = c[0] - hw; q[3].y = c[1] - hh; q[3].u = 0.01f;          q[3].v = pt.h - 0.01f;
    {
        int k; float s = shade_at(c[2]);
        for (k = 0; k < 4; k++) { q[k].z = c[2]; q[k].s = s; }
    }
    draw_poly(q, 4, &pt);
}

/* ------------------------------------------------------------------ stars (FUN_0013a000) */
static float s_star[256][3];
static uint8_t s_starc[256];
static int s_stars_made;

static void make_stars(void) {
    unsigned x = 1; int i;
#define RNG() (x = ((x & 0xffff) * 0x31d) % 0x1003)
    for (i = 0; i < 256; i++) {
        unsigned r = RNG(), a, b; int c = (int)(r & 0xf) + 0x55;
        if (c < 0x50) c = 0x50;
        if (c > 0x5f) c = 0x5f;
        s_starc[i] = (uint8_t)c;
        do { a = RNG() & 0x7ff; b = RNG() & 0x7ff; } while (!(a < 0x400 && b >= 0x400));
        {
            float fa = a * 2.f * (float)M_PI / 2048.f, fb = b * 2.f * (float)M_PI / 2048.f;
            /* DOS (sin a cos b, sin a sin b, cos a), Y down: the upper half of the sky */
            float dx = sinf(fa) * cosf(fb), dy = sinf(fa) * sinf(fb), dz = cosf(fa);
            s_star[i][0] = dx; s_star[i][1] = -dy; s_star[i][2] = -dz;
        }
    }
#undef RNG
    s_stars_made = 1;
}

void r_stars(void) {
    int i;
    if (!s_stars_made) make_stars();
    for (i = 0; i < 256; i++) {
        float c[3];
        c[0] = s_star[i][0] * s_r[0] + s_star[i][1] * s_r[1] + s_star[i][2] * s_r[2];
        c[1] = s_star[i][0] * s_u[0] + s_star[i][1] * s_u[1] + s_star[i][2] * s_u[2];
        c[2] = s_star[i][0] * s_f[0] + s_star[i][1] * s_f[1] + s_star[i][2] * s_f[2];
        if (c[2] > 0.05f) {
            int sx = (int)(CX + c[0] * FX / c[2]), sy = (int)(CY - c[1] * FY / c[2]);
            if (sx >= 0 && sx < SCR_W && sy >= 0 && sy < SCR_H && s_zb[sy * SCR_W + sx] == 0) g_fb[sy * SCR_W + sx] = s_starc[i];
        }
    }
}

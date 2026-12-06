/* xnengine world: the placed meshes in world space, a grid of them for collision, the floor probe and the body's
 * push-out from walls (docs/game-logic/player-movement.md: DOS collides the soldier as spheres of radius 15 against
 * the polygons of the meshes, ignores ceilings, and re-finds the floor within 80 units of the feet; a floor up to
 * 25 above is stepped onto only when walkable, normal Y >= 196/256). */
#include "xn.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

inst_t *g_inst;
int g_ninst;
wld_t *g_wld;

#define GCELL 512.f
#define GN 128               /* 65536 / 512 */
static int *s_cell[GN * GN]; /* instance lists */
static int s_ncell[GN * GN], s_capcell[GN * GN];

static void cell_add(int c, int id) {
    if (s_ncell[c] == s_capcell[c]) { s_capcell[c] = s_capcell[c] ? s_capcell[c] * 2 : 4; s_cell[c] = realloc(s_cell[c], sizeof(int) * s_capcell[c]); }
    s_cell[c][s_ncell[c]++] = id;
}

static void grid_clear(void) {
    int i;
    for (i = 0; i < GN * GN; i++) { free(s_cell[i]); s_cell[i] = NULL; s_ncell[i] = s_capcell[i] = 0; }
}

static void grid_range(float x0, float z0, float x1, float z1, int *c0, int *r0, int *c1, int *r1) {
    /* world z runs -65536..0 for the map; the grid row = (z + 65536) / 512 */
    *c0 = (int)floorf(x0 / GCELL); *c1 = (int)floorf(x1 / GCELL);
    *r0 = (int)floorf((z0 + 65536.f) / GCELL); *r1 = (int)floorf((z1 + 65536.f) / GCELL);
    if (*c0 < 0) *c0 = 0;
    if (*r0 < 0) *r0 = 0;
    if (*c1 > GN - 1) *c1 = GN - 1;
    if (*r1 > GN - 1) *r1 = GN - 1;
}

/* the instance's world vertices, face normals and boxes from its pose */
void inst_pose(inst_t *in) {
    const mesh_t *m = in->m; int k, fi;
    if (!in->wv) in->wv = malloc(sizeof(float) * 3 * m->nv);
    if (!in->fn) in->fn = malloc(sizeof(float) * 4 * m->nf);
    if (!in->fb) in->fb = malloc(sizeof(float) * 4 * m->nf);
    for (k = 0; k < m->nv; k++) {
        const float *v = m->v + k * 3;
        in->wv[k * 3] = in->x + in->R[0] * v[0] + in->R[1] * v[1] + in->R[2] * v[2];
        in->wv[k * 3 + 1] = in->y + in->R[3] * v[0] + in->R[4] * v[1] + in->R[5] * v[2];
        in->wv[k * 3 + 2] = in->z + in->R[6] * v[0] + in->R[7] * v[1] + in->R[8] * v[2];
    }
    for (fi = 0; fi < m->nf; fi++) {
        const face_t *f = &m->f[fi];
        float *n = in->fn + fi * 4, *b = in->fb + fi * 4;
        const float *a = in->wv + m->idx[f->first] * 3;
        n[0] = in->R[0] * f->nx + in->R[1] * f->ny + in->R[2] * f->nz;
        n[1] = in->R[3] * f->nx + in->R[4] * f->ny + in->R[5] * f->nz;
        n[2] = in->R[6] * f->nx + in->R[7] * f->ny + in->R[8] * f->nz;
        n[3] = n[0] * a[0] + n[1] * a[1] + n[2] * a[2];
        b[0] = b[2] = a[0]; b[1] = b[3] = a[2];
        for (k = 1; k < f->n; k++) {
            const float *p = in->wv + m->idx[f->first + k] * 3;
            if (p[0] < b[0]) b[0] = p[0];
            if (p[0] > b[2]) b[2] = p[0];
            if (p[2] < b[1]) b[1] = p[2];
            if (p[2] > b[3]) b[3] = p[2];
        }
    }
    in->cx = in->x; in->cy = in->y; in->cz = in->z; in->rad = m->rad + 2;
}

void world_build(void) {
    int i, c, r, c0, r0, c1, r1;
    grid_clear();
    for (i = 0; i < g_ninst; i++) {
        inst_t *in = &g_inst[i];
        if (!in->m) continue;
        inst_pose(in);
        if (in->movable) continue;          /* movers are tested on their own: they leave their cells */
        grid_range(in->cx - in->rad, in->cz - in->rad, in->cx + in->rad, in->cz + in->rad, &c0, &r0, &c1, &r1);
        for (r = r0; r <= r1; r++) for (c = c0; c <= c1; c++) cell_add(r * GN + c, i);
    }
}

void world_free(void) {
    int i;
    for (i = 0; i < g_ninst; i++) { free(g_inst[i].wv); free(g_inst[i].fn); free(g_inst[i].fb); }
    free(g_inst); g_inst = NULL; g_ninst = 0;
    free(g_wld); g_wld = NULL;
    grid_clear();
}

/* every instance near (x, z) within rad, each once: the grid's, then the movers */
static int s_stamp[8192], s_stampv = 1;
static int near_list(float x, float z, float rad, int *out, int max) {
    int c, r, c0, r0, c1, r1, n = 0, k, i;
    if (++s_stampv == 0x7fffffff) { memset(s_stamp, 0, sizeof s_stamp); s_stampv = 1; }
    grid_range(x - rad, z - rad, x + rad, z + rad, &c0, &r0, &c1, &r1);
    for (r = r0; r <= r1; r++) for (c = c0; c <= c1; c++)
        for (k = 0; k < s_ncell[r * GN + c]; k++) {
            int id = s_cell[r * GN + c][k];
            if (id < 8192) { if (s_stamp[id] == s_stampv) continue; s_stamp[id] = s_stampv; }
            if (n < max) out[n++] = id;
        }
    for (i = 0; i < g_ninst; i++) if (g_inst[i].movable && !g_inst[i].hidden && n < max) out[n++] = i;
    return n;
}

static int in_poly_xz(const inst_t *in, const face_t *f, float x, float z) {
    int k, inside = 0, n = f->n;
    for (k = 0; k < n; k++) {
        const float *p = in->wv + in->m->idx[f->first + k] * 3, *q = in->wv + in->m->idx[f->first + (k + 1) % n] * 3;
        if ((p[2] > z) != (q[2] > z) && x < p[0] + (z - p[2]) * (q[0] - p[0]) / (q[2] - p[2])) inside = !inside;
    }
    return inside;
}

/* the terrain's triangle normal Y at (x, z) */
static float terrain_ny(float wx, float wz) {
    float fx = wx / 256.f, fz = (65536.f + wz) / 256.f, u, v;
    int c = (int)floorf(fx), r = (int)floorf(fz);
    float hnw, hne, hsw, hse, dx, dz;
    u = fx - c; v = fz - r;
    c &= 255; r &= 255;
#define H(cc, rr) ((float)HEIGHT_CURVE[g_wld->l[0][((rr) > 255 ? 255 : (rr)) * 256 + ((cc) > 255 ? 255 : (cc))] & 0x7F])
    hnw = H(c, r); hne = H(c + 1, r); hsw = H(c, r + 1); hse = H(c + 1, r + 1);
#undef H
    if (u >= v) { dx = (hne - hnw) / 256.f; dz = (hse - hne) / 256.f; }
    else { dx = (hse - hsw) / 256.f; dz = (hsw - hnw) / 256.f; }
    return 1.f / sqrtf(1.f + dx * dx + dz * dz);
}

/* the highest floor under (x, z) between lo and hi; *walk: its slope is walkable; *owner: the instance (-1 terrain) */
float world_floor(float x, float z, float lo, float hi, int *found, int *walk, int *owner) {
    static int ids[1024];
    float best = -1e30f; int n, i, fi;
    *found = 0; if (walk) *walk = 1; if (owner) *owner = -1;
    if (g_wld) {
        float h = wld_height(g_wld, x, z);
        if (h <= hi && h >= lo) { best = h; *found = 1; if (walk) *walk = terrain_ny(x, z) >= 196.f / 256.f; }
    }
    n = near_list(x, z, 32.f, ids, 1024);
    for (i = 0; i < n; i++) {
        const inst_t *in = &g_inst[ids[i]];
        const mesh_t *m = in->m;
        float dx = x - in->cx, dz = z - in->cz;
        if (in->hidden || dx * dx + dz * dz > in->rad * in->rad) continue;
        for (fi = 0; fi < m->nf; fi++) {
            const float *nn = in->fn + fi * 4, *b = in->fb + fi * 4;
            float h;
            if (nn[1] < 0.2f) continue;
            if (x < b[0] || x > b[2] || z < b[1] || z > b[3]) continue;
            if (!in_poly_xz(in, &m->f[fi], x, z)) continue;
            h = (nn[3] - nn[0] * x - nn[2] * z) / nn[1];
            if (h >= lo && h <= hi && h > best) {
                best = h; *found = 1;
                if (walk) *walk = nn[1] >= 196.f / 256.f;
                if (owner) *owner = ids[i];
            }
        }
    }
    return best;
}

/* the closest point of a face (convex polygon) to p */
static void closest_on_face(const inst_t *in, int fi, const float p[3], float out[3]) {
    const mesh_t *m = in->m; const face_t *f = &m->f[fi]; const float *nn = in->fn + fi * 4;
    float d = nn[0] * p[0] + nn[1] * p[1] + nn[2] * p[2] - nn[3], q[3], best = 1e30f;
    int k, inside = 1, n = f->n;
    q[0] = p[0] - nn[0] * d; q[1] = p[1] - nn[1] * d; q[2] = p[2] - nn[2] * d;
    for (k = 0; k < n; k++) {
        const float *a = in->wv + m->idx[f->first + k] * 3, *b = in->wv + m->idx[f->first + (k + 1) % n] * 3;
        float e[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, w[3] = { q[0] - a[0], q[1] - a[1], q[2] - a[2] };
        float c[3] = { e[1] * w[2] - e[2] * w[1], e[2] * w[0] - e[0] * w[2], e[0] * w[1] - e[1] * w[0] };
        if (c[0] * nn[0] + c[1] * nn[1] + c[2] * nn[2] < 0) { inside = 0; break; }
    }
    if (inside) { out[0] = q[0]; out[1] = q[1]; out[2] = q[2]; return; }
    for (k = 0; k < n; k++) {
        const float *a = in->wv + m->idx[f->first + k] * 3, *b = in->wv + m->idx[f->first + (k + 1) % n] * 3;
        float e[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, l2 = e[0] * e[0] + e[1] * e[1] + e[2] * e[2], t = 0, c[3], dd;
        if (l2 > 1e-6f) { t = ((p[0] - a[0]) * e[0] + (p[1] - a[1]) * e[1] + (p[2] - a[2]) * e[2]) / l2; if (t < 0) t = 0; if (t > 1) t = 1; }
        c[0] = a[0] + e[0] * t; c[1] = a[1] + e[1] * t; c[2] = a[2] + e[2] * t;
        dd = (c[0] - p[0]) * (c[0] - p[0]) + (c[1] - p[1]) * (c[1] - p[1]) + (c[2] - p[2]) * (c[2] - p[2]);
        if (dd < best) { best = dd; out[0] = c[0]; out[1] = c[1]; out[2] = c[2]; }
    }
}

/* push a body of spheres (radius r, centres at feet + h[i]) out of the walls; returns 1 if it touched one.
 * Faces that are floors (normal Y >= 0.766) or ceilings (<= -0.766) are not walls. */
int world_push(float *x, float feet, float *z, float r, const float *h, int nh, int *hit_owner) {
    static int ids[1024];
    int n, i, fi, it, touched = 0, s;
    if (hit_owner) *hit_owner = -1;
    for (it = 0; it < 4; it++) {
        int moved = 0;
        n = near_list(*x, *z, r + 4.f, ids, 1024);
        for (i = 0; i < n; i++) {
            const inst_t *in = &g_inst[ids[i]];
            const mesh_t *m = in->m;
            float dx = *x - in->cx, dz = *z - in->cz, rr = in->rad + r;
            if (in->hidden || in->nocollide || dx * dx + dz * dz > rr * rr) continue;
            for (fi = 0; fi < m->nf; fi++) {
                const float *nn = in->fn + fi * 4, *b = in->fb + fi * 4;
                if (nn[1] >= 0.766f || nn[1] <= -0.766f) continue;
                if (*x < b[0] - r || *x > b[2] + r || *z < b[1] - r || *z > b[3] + r) continue;
                for (s = 0; s < nh; s++) {
                    float p[3] = { *x, feet + h[s], *z }, c[3] = { 0, 0, 0 }, v[3], d2, d, hl;
                    float pd = nn[0] * p[0] + nn[1] * p[1] + nn[2] * p[2] - nn[3];
                    if (pd > r || pd < -r) continue;
                    closest_on_face(in, fi, p, c);
                    v[0] = p[0] - c[0]; v[1] = p[1] - c[1]; v[2] = p[2] - c[2];
                    d2 = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
                    if (d2 >= r * r) continue;
                    d = sqrtf(d2);
                    /* push out horizontally: along the XZ part of (p - c), or of the face normal when p is on it */
                    if (d < 1e-3f) { v[0] = nn[0]; v[2] = nn[2]; d = 0; }
                    hl = sqrtf(v[0] * v[0] + v[2] * v[2]);
                    if (hl < 1e-4f) continue;
                    {
                        float push = (r - d) + 0.05f;
                        if (d > 0) push = (r * r - v[1] * v[1] > 0 ? sqrtf(r * r - v[1] * v[1]) : 0) - hl + 0.05f;
                        if (push <= 0) continue;
                        *x += v[0] / hl * push; *z += v[2] / hl * push;
                    }
                    moved = touched = 1;
                    if (hit_owner) *hit_owner = ids[i];
                }
            }
        }
        if (!moved) break;
    }
    return touched;
}

/* the first face a segment meets: t in 0..1, -1 for none; the instance hit or -1 (the terrain) */
float world_ray(const float a[3], const float b[3], int *owner, int *face) {
    static int ids[1024];
    float d[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, best = 2.f, len, step, t;
    int i, n, fi;
    *owner = -1; if (face) *face = -1;
    len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (len < 1e-3f) return -1;
    /* the terrain: march */
    if (g_wld) {
        step = 64.f / len;
        for (t = 0; t <= 1.f; t += step) {
            float x = a[0] + d[0] * t, y = a[1] + d[1] * t, z = a[2] + d[2] * t;
            if (y < wld_height(g_wld, x, z)) { best = t; break; }
        }
    }
    /* the meshes along the segment, a cell at a time */
    {
        float mx = (a[0] + b[0]) * 0.5f, mz = (a[2] + b[2]) * 0.5f;
        n = near_list(mx, mz, len * 0.5f + 8.f, ids, 1024);
    }
    for (i = 0; i < n; i++) {
        const inst_t *in = &g_inst[ids[i]];
        const mesh_t *m = in->m;
        float oc[3] = { in->cx - a[0], in->cy - a[1], in->cz - a[2] }, tc, dd;
        if (in->hidden) continue;
        tc = (oc[0] * d[0] + oc[1] * d[1] + oc[2] * d[2]) / (len * len);
        if (tc < 0) tc = 0;
        if (tc > 1) tc = 1;
        dd = (a[0] + d[0] * tc - in->cx) * (a[0] + d[0] * tc - in->cx) + (a[1] + d[1] * tc - in->cy) * (a[1] + d[1] * tc - in->cy) +
             (a[2] + d[2] * tc - in->cz) * (a[2] + d[2] * tc - in->cz);
        if (dd > in->rad * in->rad) continue;
        for (fi = 0; fi < m->nf; fi++) {
            const float *nn = in->fn + fi * 4;
            float den = nn[0] * d[0] + nn[1] * d[1] + nn[2] * d[2], tt, p[3];
            const face_t *f = &m->f[fi];
            int k, inside = 1;
            if (fabsf(den) < 1e-6f) continue;
            tt = (nn[3] - (nn[0] * a[0] + nn[1] * a[1] + nn[2] * a[2])) / den;
            if (tt < 0 || tt >= best) continue;
            p[0] = a[0] + d[0] * tt; p[1] = a[1] + d[1] * tt; p[2] = a[2] + d[2] * tt;
            for (k = 0; k < f->n; k++) {
                const float *q0 = in->wv + m->idx[f->first + k] * 3, *q1 = in->wv + m->idx[f->first + (k + 1) % f->n] * 3;
                float e[3] = { q1[0] - q0[0], q1[1] - q0[1], q1[2] - q0[2] }, w[3] = { p[0] - q0[0], p[1] - q0[1], p[2] - q0[2] };
                float c[3] = { e[1] * w[2] - e[2] * w[1], e[2] * w[0] - e[0] * w[2], e[0] * w[1] - e[1] * w[0] };
                if (c[0] * nn[0] + c[1] * nn[1] + c[2] * nn[2] < -1e-3f) { inside = 0; break; }
            }
            if (!inside) continue;
            best = tt; *owner = ids[i]; if (face) *face = fi;
        }
    }
    return best <= 1.f ? best : -1.f;
}

/* development: meshes near (x, z) whose lowest point floats over the terrain */
void world_dump_floating(float x, float z, float rad) {
    int i, k;
    for (i = 0; i < g_ninst; i++) {
        const inst_t *in = &g_inst[i];
        float lo = 1e30f, g, dx = in->x - x, dz = in->z - z;
        if (!in->m || !in->wv || dx * dx + dz * dz > rad * rad) continue;
        for (k = 0; k < in->m->nv; k++) if (in->wv[k * 3 + 1] < lo) lo = in->wv[k * 3 + 1];
        g = g_wld ? wld_height(g_wld, in->x, in->z) : lo;
        if (lo - g > 40.f) fprintf(stderr, "  inst %3d ent %4d %-8s at (%6.0f %5.0f %6.0f) lowest %5.0f ground %5.0f: %4.0f over\n", i, in->ent,
                                   g_map->names[g_map->ent[in->ent].name], in->x, in->y, -in->z, lo, g, lo - g);
    }
}

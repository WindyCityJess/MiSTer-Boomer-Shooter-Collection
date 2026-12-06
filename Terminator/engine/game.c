/* xnengine game: a level (MAP + WLD), the soldier on foot (docs/game-logic/player-movement.md) and the view.
 * Phase 2a: walk the maps; the rules (robots, weapons, triggers, the campaign) come next. */
#include "xn.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

camera_t g_cam;

typedef struct {
    mesh_t *m;
    float R[9];
    float x, y, z;
    float *wv;          /* the vertices in world space (static meshes) */
    float cx, cy, cz, rad;
} inst_t;

typedef struct { tex_t *t; float x, y, z, scale; } spr_t;

static map_t *s_map;
static wld_t *s_wld;
static int s_mapnum;
static inst_t *s_inst; static int s_ninst;
static spr_t *s_spr; static int s_nspr;

/* the player: feet position, velocity */
static float s_px, s_py, s_pz, s_vy, s_vf, s_vs, s_eye = 75.f;
static int s_onground, s_fly;
static char s_status[160];

static void rotation(int yaw, int pitch, int roll, float R[9]) {
    /* DOS FUN_0014e100 in the Y-up frame: R = Rz(-roll) Rx(pitch) Ry(yaw), column vectors (skynet-sdl Level.Rotation) */
    float a = (yaw & 0x7FF) * 2.f * (float)M_PI / 2048.f, b = (pitch & 0x7FF) * 2.f * (float)M_PI / 2048.f;
    float c = -((roll & 0x7FF) * 2.f * (float)M_PI / 2048.f);
    float ca = cosf(a), sa = sinf(a), cb = cosf(b), sb = sinf(b), cc = cosf(c), sc = sinf(c);
    float Ry[9] = { ca, 0, sa, 0, 1, 0, -sa, 0, ca };
    float Rx[9] = { 1, 0, 0, 0, cb, -sb, 0, sb, cb };
    float Rz[9] = { cc, -sc, 0, sc, cc, 0, 0, 0, 1 };
    float T[9]; int i, j, k;
    for (i = 0; i < 3; i++) for (j = 0; j < 3; j++) { T[i * 3 + j] = 0; for (k = 0; k < 3; k++) T[i * 3 + j] += Rx[i * 3 + k] * Ry[k * 3 + j]; }
    for (i = 0; i < 3; i++) for (j = 0; j < 3; j++) { R[i * 3 + j] = 0; for (k = 0; k < 3; k++) R[i * 3 + j] += Rz[i * 3 + k] * T[k * 3 + j]; }
}

static int is_pickup(int sprite) { (void)sprite; return 0; }   /* the DOS item table comes with the rules */

static void level_free(void) {
    int i;
    for (i = 0; i < s_ninst; i++) free(s_inst[i].wv);
    free(s_inst); s_inst = NULL; s_ninst = 0;
    free(s_spr); s_spr = NULL; s_nspr = 0;
    map_free(s_map); s_map = NULL;
    free(s_wld); s_wld = NULL;
}

/* the highest walkable floor under (x, z) between lo and hi: the terrain and the meshes' up-facing faces */
static float floor_at(float x, float z, float lo, float hi, int *found) {
    float best = -1e30f; int i, fi;
    *found = 0;
    if (s_wld) { float h = wld_height(s_wld, x, z); if (h <= hi) { best = h; *found = 1; } }
    for (i = 0; i < s_ninst; i++) {
        const inst_t *in = &s_inst[i];
        const mesh_t *m = in->m;
        float dx = x - in->cx, dz = z - in->cz;
        if (dx * dx + dz * dz > in->rad * in->rad) continue;
        for (fi = 0; fi < m->nf; fi++) {
            const face_t *f = &m->f[fi];
            float ny = in->R[3] * f->nx + in->R[4] * f->ny + in->R[5] * f->nz, nx, nz, h;
            const float *a;
            int k, inside = 0, n = f->n;
            if (ny < 0.5f) continue;
            /* point in polygon (x, z) */
            for (k = 0; k < n; k++) {
                const float *p = in->wv + m->idx[f->first + k] * 3, *q = in->wv + m->idx[f->first + (k + 1) % n] * 3;
                if ((p[2] > z) != (q[2] > z) && x < p[0] + (z - p[2]) * (q[0] - p[0]) / (q[2] - p[2])) inside = !inside;
            }
            if (!inside) continue;
            nx = in->R[0] * f->nx + in->R[1] * f->ny + in->R[2] * f->nz;
            nz = in->R[6] * f->nx + in->R[7] * f->ny + in->R[8] * f->nz;
            a = in->wv + m->idx[f->first] * 3;
            h = a[1] - (nx * (x - a[0]) + nz * (z - a[2])) / ny;
            if (h >= lo && h <= hi && h > best) { best = h; *found = 1; }
        }
    }
    return best;
}

int game_init(const char *datadir, int game, int mapnum) {
    int i, start = -1, face = -1;
    float best = 1e30f;
    snprintf(g_datadir, sizeof g_datadir, "%s", datadir);
    g_game = game;
    if (!load_palette()) { fprintf(stderr, "xn: no palette in %s\n", datadir); return 0; }
    r_init();
    level_free();
    s_map = map_load(mapnum);
    if (!s_map) { fprintf(stderr, "xn: no MAP.%03d\n", mapnum); return 0; }
    s_mapnum = mapnum;
    if (s_map->outdoor) {
        s_wld = wld_load(mapnum);
        if (!s_wld) fprintf(stderr, "xn: MAP.%03d is outdoor but has no WLD.%03d\n", mapnum, mapnum);
    }
    s_inst = calloc(s_map->nent, sizeof *s_inst);
    s_spr = calloc(s_map->nent, sizeof *s_spr);
    for (i = 0; i < s_map->nent; i++) {
        const ent_t *e = &s_map->ent[i];
        if (e->variant == 1 && e->name < s_map->nnames && s_map->names[e->name][0]) {
            inst_t *in = &s_inst[s_ninst];
            int k;
            in->m = mesh_get(s_map->names[e->name]);
            if (!in->m) continue;
            rotation(e->yaw, e->pitch, e->roll, in->R);
            in->x = (float)e->x; in->y = (float)-e->y; in->z = (float)-e->z;
            in->wv = malloc(sizeof(float) * 3 * in->m->nv);
            for (k = 0; k < in->m->nv; k++) {
                const float *v = in->m->v + k * 3;
                in->wv[k * 3] = in->x + in->R[0] * v[0] + in->R[1] * v[1] + in->R[2] * v[2];
                in->wv[k * 3 + 1] = in->y + in->R[3] * v[0] + in->R[4] * v[1] + in->R[5] * v[2];
                in->wv[k * 3 + 2] = in->z + in->R[6] * v[0] + in->R[7] * v[1] + in->R[8] * v[2];
            }
            in->cx = in->x; in->cy = in->y; in->cz = in->z; in->rad = in->m->rad + 2;
            s_ninst++;
        } else if (e->variant == 3 && e->marker < 0) {
            tex_t *t = tex_get(e->sprite >> 7, e->sprite & 0x7F);
            spr_t *s;
            float scale, h, base;
            if (!t) continue;
            s = &s_spr[s_nspr++];
            scale = is_pickup(e->sprite) ? 1.f : 2.f;
            h = (t->sprite ? t->fh[0] : t->h) * scale;
            base = (float)-e->y - 16.f;
            if (s_map->outdoor && s_wld) base = wld_height(s_wld, (float)e->x, (float)-e->z);
            s->t = t; s->x = (float)e->x; s->y = base + h * 0.5f; s->z = (float)-e->z; s->scale = scale;
        } else if (e->variant == 3 && e->marker == 0 && start < 0) start = i;
    }
    if (start >= 0) {
        const ent_t *s = &s_map->ent[start];
        for (i = 0; i < s_map->nent; i++) {
            const ent_t *e = &s_map->ent[i];
            float dx, dz, d;
            if (e->variant != 3 || e->marker != 1) continue;
            dx = (float)(e->x - s->x); dz = (float)(e->z - s->z); d = dx * dx + dz * dz;
            if (d < best) { best = d; face = i; }
        }
        s_px = (float)s->x; s_py = (float)-(s->y + 16) - 75.f; s_pz = (float)-s->z;
        g_cam.yaw = 0;
        if (face >= 0) {
            float dx = (float)s_map->ent[face].x - s_px, dz = (float)-s_map->ent[face].z - s_pz;
            g_cam.yaw = atan2f(-dx, -dz);
        }
    } else {
        s_px = 128 * 256.f; s_pz = 128 * 256.f - 65536.f; s_py = 2000.f;
    }
    {
        int found; float f = floor_at(s_px, s_pz, s_py - 200.f, s_py + 200.f, &found);
        if (found) s_py = f;
    }
    g_cam.pitch = 0;
    s_vy = s_vf = s_vs = 0;
    fprintf(stderr, "xn: MAP.%03d %s, %d entities, %d meshes, %d sprites, start %s (%.0f, %.0f, %.0f)\n", mapnum,
            s_map->outdoor ? "outdoor" : "indoor", s_map->nent, s_ninst, s_nspr, start >= 0 ? "marker 0" : "none", s_px, s_py, s_pz);
    return 1;
}

static float approach(float v, float target, float step) {
    if (v < target) return v + step > target ? target : v + step;
    return v - step < target ? target : v - step;
}

void game_tick(const input_t *in, float dt) {
    float fwd_cap = in->run ? 400.f : 250.f, back_cap = 250.f, str_cap = in->run ? 310.f : 210.f;
    float tf = in->fwd > 0 ? in->fwd * fwd_cap : in->fwd * back_cap, ts = in->strafe * str_cap;
    float sy, cy, nx, nz, eye_target;
    int found;
    if (dt > 0.1f) dt = 0.1f;
    g_cam.yaw -= in->turn * 3.0f * dt;
    g_cam.pitch += in->look * (float)M_PI * dt;
    if (g_cam.pitch > 1.178f) g_cam.pitch = 1.178f;
    if (g_cam.pitch < -1.178f) g_cam.pitch = -1.178f;
    s_vf = approach(s_vf, tf, 1500.f * dt);
    s_vs = approach(s_vs, ts, 1500.f * dt);
    sy = sinf(g_cam.yaw); cy = cosf(g_cam.yaw);
    nx = s_px + (-sy * s_vf + cy * s_vs) * dt;
    nz = s_pz + (-cy * s_vf - sy * s_vs) * dt;
    if (s_fly) {
        s_px = nx; s_pz = nz;
        s_py += (in->jump ? 400.f : 0) * dt - (in->crouch ? 400.f : 0) * dt;
    } else {
        float f = floor_at(nx, nz, s_py - 80.f, s_py + 25.f, &found);
        if (found || !s_wld) { s_px = nx; s_pz = nz; }
        f = floor_at(s_px, s_pz, s_py - 1e5f, s_py + 25.f, &found);
        if (s_onground && in->jump) { s_vy = 177.f; s_onground = 0; }
        s_vy -= 392.f * dt;
        s_py += s_vy * dt;
        if (found && s_py <= f) { s_py = f; s_vy = 0; s_onground = 1; }
        else if (found && s_onground && s_py - f < 25.f) { s_py = f; s_vy = 0; }
        else s_onground = 0;
        if (!found && s_py < -20000.f) s_py = -20000.f;
    }
    eye_target = in->crouch && !s_fly ? 35.f : 75.f;
    s_eye = approach(s_eye, eye_target, 100.f * dt * 4);
    g_cam.x = s_px; g_cam.y = s_py + s_eye; g_cam.z = s_pz;
    snprintf(s_status, sizeof s_status, "MAP.%03d x %.0f y %.0f z %.0f yaw %.0f", s_mapnum, s_px, s_py, -s_pz,
             fmodf(g_cam.yaw * 180.f / (float)M_PI + 3600.f, 360.f));
}

void game_set_fly(int on) { s_fly = on; }

void game_draw(void) {
    int i;
    r_begin(&g_cam, s_map && s_map->outdoor ? 0x11 : 0);
    if (s_wld) r_terrain(s_wld);
    for (i = 0; i < s_ninst; i++) r_mesh(s_inst[i].m, s_inst[i].R, s_inst[i].x, s_inst[i].y, s_inst[i].z);
    for (i = 0; i < s_nspr; i++) r_sprite(s_spr[i].t, 0, s_spr[i].x, s_spr[i].y, s_spr[i].z, s_spr[i].scale);
    if (s_map && s_map->outdoor) r_stars();
}

const char *game_status(void) { return s_status; }

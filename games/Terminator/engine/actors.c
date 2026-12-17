/* xnengine actors: the robots (docs/game-logic/enemies-ai.md). Enemy markers (variant 3, marker type 2, the type
 * at sub+10 & 0x7F) build a robot of the type table (enemies_tab.c, SKYNET.EXE v1.01 0x44E00) with its child
 * segments; the AIS script (the ops and animation blocks of the table) drives its animation and its variables;
 * the state family moves it (6 hover, 7 walker, 9 flyer, 13 tank, 2 turret, 11 path vehicle); it perceives the
 * player within 2000 units with a line of sight, fires by DOS's roll and dies by its death spec (parts, the
 * explosion, the blast of 75). Actors tick only in the 5 x 5 MAP cells around the player. */
#include "xn.h"
#include "enemies_tab.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

void rotation(int yaw, int pitch, int roll, float R[9]);

#define MAX_ACTORS 384
#define TRAIL 150

typedef struct {
    int live, type, state, dead, hidden;
    float dormant;                 /* > 0: dormant until the player is this near */
    int parent;                    /* -1 root */
    float lx, ly, lz;              /* the offset in the parent's frame (Y up) */
    float lR[9];                   /* the segment's own turn */
    float x, y, z, yaw;            /* root: position, heading (radians, 0 = -Z) */
    float aim;                     /* turret: the aim angle (radians) on its axis */
    float R[9], wx, wy, wz;        /* world transform */
    float hp;
    mesh_t *m; int frame;
    /* the brain */
    int pc, freeze, anim, anim_flags;
    float wait, cursor, acc;
    int vk[8], vv[8], nv;
    /* perception and fire */
    int sense_count, perceived, alert, blocked;
    float fire_acc;
    int twin;
    /* the map */
    int ent, act, mstate;
    /* a flying part (state 1) */
    float vx, vy, vz, spin[3], ang[3], travel;
    int node;                      /* the trail point it heads for, -1 none */
    float blast_t;                 /* > 0: the death blast is due */
} actor_t;

static actor_t s_a[MAX_ACTORS];
static int s_na;
static float s_trail[TRAIL][3];
static int s_trail_head = -1, s_trail_n;
static unsigned s_rng = 12345;
int g_difficulty = 1;   /* 0 LOW, 1 MED, 2 HIGH (damage-hud.md) */
static const float FIRE_F[3] = { 0.25f, 0.625f, 1.f }, HIT_F[3] = { 1.5f, 1.25f, 1.f }, PLAYER_F[3] = { 0.75f, 1.f, 1.f };

static int rnd(void) { s_rng = s_rng * 1103515245u + 12345u; return (int)((s_rng >> 16) & 0x7fff); }

static const ais_op_t *op_at(int va) {
    int lo = 0, hi = T_NAIS_OPS - 1;
    while (lo <= hi) { int m = (lo + hi) / 2; if (T_AIS_OPS[m].va == va) return &T_AIS_OPS[m]; if (T_AIS_OPS[m].va < va) lo = m + 1; else hi = m - 1; }
    return NULL;
}
static int anim_at(int va) {
    int lo = 0, hi = T_NAIS_ANIMS - 1;
    while (lo <= hi) { int m = (lo + hi) / 2; if (T_AIS_ANIMS[m].va == va) return m; if (T_AIS_ANIMS[m].va < va) lo = m + 1; else hi = m - 1; }
    return -1;
}

static int var_get(actor_t *a, int k, int def) { int i; for (i = 0; i < a->nv; i++) if (a->vk[i] == k) return a->vv[i]; return def; }
static int var_has(actor_t *a, int k) { int i; for (i = 0; i < a->nv; i++) if (a->vk[i] == k) return 1; return 0; }
static void var_set(actor_t *a, int k, int v) {
    int i; for (i = 0; i < a->nv; i++) if (a->vk[i] == k) { a->vv[i] = v; return; }
    if (a->nv < 8) { a->vk[a->nv] = k; a->vv[a->nv++] = v; }
}

static void matmul(const float A[9], const float B[9], float C[9]) {
    int i, j; for (i = 0; i < 3; i++) for (j = 0; j < 3; j++) C[i * 3 + j] = A[i * 3] * B[j] + A[i * 3 + 1] * B[3 + j] + A[i * 3 + 2] * B[6 + j];
}
static void mat_yaw(float a, float R[9]) { float c = cosf(a), s = sinf(a); float M[9] = { c, 0, s, 0, 1, 0, -s, 0, c }; memcpy(R, M, sizeof M); }
static void mat_pitch(float a, float R[9]) { float c = cosf(a), s = sinf(a); float M[9] = { 1, 0, 0, 0, c, -s, 0, s, c }; memcpy(R, M, sizeof M); }

static mesh_t *type_mesh(int type) { return type >= 0 && type < T_NENEMY && T_ENEMY[type].model[0] ? mesh_get(T_ENEMY[type].model) : NULL; }

static int add_actor(int type, int parent) {
    actor_t *a; const enemy_type_t *t;
    if (s_na >= MAX_ACTORS || type < 0 || type >= T_NENEMY) return -1;
    a = &s_a[s_na]; memset(a, 0, sizeof *a);
    t = &T_ENEMY[type];
    a->live = 1; a->type = type; a->state = t->state; a->parent = parent; a->ent = -1; a->node = -1;
    a->hp = (float)(t->hp > 0 ? t->hp : 1);
    a->m = type_mesh(type);
    a->anim = -1;
    a->pc = t->script;
    rotation(0, 0, 0, a->lR);
    rotation(0, 0, 0, a->R);
    a->sense_count = s_na & 3;
    return s_na++;
}

/* a robot and its child segments; returns the root */
static int build(int type, int parent, float lx, float ly, float lz, int p, int y, int r) {
    int id = add_actor(type, parent), k;
    const enemy_type_t *t;
    if (id < 0) return -1;
    s_a[id].lx = lx; s_a[id].ly = ly; s_a[id].lz = lz;
    rotation(y, p, r, s_a[id].lR);
    t = &T_ENEMY[type];
    for (k = 0; k < t->nseg; k++)
        build(t->seg[k].type, id, (float)t->seg[k].x, (float)-t->seg[k].y, (float)-t->seg[k].z, t->seg[k].pitch, t->seg[k].yaw, t->seg[k].roll);
    return id;
}

static int root_of(int i) { while (s_a[i].parent >= 0) i = s_a[i].parent; return i; }

static void pose(int i) {
    actor_t *a = &s_a[i];
    if (a->parent < 0) {
        float Y[9];
        mat_yaw(a->yaw, Y);
        if (a->state == 1) {
            float P[9], Q[9], T[9];
            mat_pitch(a->ang[0], P); mat_yaw(a->ang[1], Q); matmul(Q, P, T); memcpy(a->R, T, sizeof T);
        } else memcpy(a->R, Y, sizeof Y);
        a->wx = a->x; a->wy = a->y; a->wz = a->z;
        /* walkers and tanks stand on the floor (a->y): their meshes have the origin mid-body (RAPTOR -42..37,
         * T800RFL -30..35, SPIDBOT -109..70), so the mesh is lifted by its lowest point; before (2026-12-07) they
         * stood half in the ground and WindyCityJess saw no robots at all */
        if ((a->state == 7 || a->state == 13) && a->m && a->m->miny < 0) a->wy -= a->m->miny;
    } else {
        actor_t *p = &s_a[a->parent];
        float T[9], A[9], U[9];
        const enemy_type_t *t = &T_ENEMY[a->type];
        if (t->axis == 1) mat_yaw(a->aim, A);
        else if (t->axis == 0) mat_pitch(a->aim, A);
        else rotation(0, 0, 0, A);
        matmul(p->R, a->lR, T); matmul(T, A, U); memcpy(a->R, U, sizeof U);
        a->wx = p->wx + p->R[0] * a->lx + p->R[1] * a->ly + p->R[2] * a->lz;
        a->wy = p->wy + p->R[3] * a->lx + p->R[4] * a->ly + p->R[5] * a->lz;
        a->wz = p->wz + p->R[6] * a->lx + p->R[7] * a->ly + p->R[8] * a->lz;
    }
}

/* a root and its segments (they follow it in the array) */
static void pose_tree(int root) {
    int i;
    pose(root);
    for (i = root + 1; i < s_na && s_a[i].parent >= 0; i++) if (root_of(i) == root) pose(i);
}

void actors_reset(void) { s_na = 0; s_trail_head = -1; s_trail_n = 0; }

/* the enemy markers of the map */
void actors_spawn(const map_t *m) {
    int i;
    actors_reset();
    for (i = 0; i < m->nent; i++) {
        const ent_t *e = &m->ent[i];
        int type, id, st;
        if (e->variant != 3 || e->marker != 2) continue;
        type = e->act & 0x7F;
        if (type >= T_NENEMY || !T_ENEMY[type].model[0]) continue;
        id = build(type, -1, 0, 0, 0, 0, 0, 0);
        if (id < 0) break;
        st = T_ENEMY[type].state;
        s_a[id].x = (float)e->x; s_a[id].y = (float)-(e->y + 16); s_a[id].z = (float)-e->z;
        s_a[id].ent = i; s_a[id].act = e->p4; s_a[id].mstate = e->state;
        if (e->p2 != 0 && st != 11) s_a[id].dormant = (float)e->p2;
        if (st == 7 || st == 13 || st == 0 || st == 10) {
            int found, walk, own;
            float f = world_floor(s_a[id].x, s_a[id].z, s_a[id].y - 200.f, s_a[id].y + 60.f, &found, &walk, &own);
            if (found) s_a[id].y = f;
        }
        if (st == 11) s_a[id].y = (float)-e->y + 16.f;
        pose_tree(id);
    }
    fprintf(stderr, "xn: %d robot segments\n", s_na);
}

int actors_count_alive(void) {
    int i, n = 0;
    for (i = 0; i < s_na; i++) if (s_a[i].live && !s_a[i].dead && s_a[i].parent < 0 && s_a[i].state != 1) n++;
    return n;
}

/* ------------------------------------------------------------------ the player's trail (a point per 5 units, 150 points) */
static void trail_tick(void) {
    float x = g_cam.x, y = g_cam.y - 75.f, z = g_cam.z;
    if (s_trail_head >= 0) {
        const float *p = s_trail[s_trail_head];
        if ((p[0] - x) * (p[0] - x) + (p[2] - z) * (p[2] - z) < 25.f) return;
    }
    s_trail_head = (s_trail_head + 1) % TRAIL;
    s_trail[s_trail_head][0] = x; s_trail[s_trail_head][1] = y; s_trail[s_trail_head][2] = z;
    if (s_trail_n < TRAIL) s_trail_n++;
}

/* ------------------------------------------------------------------ perception */
static float dos_dist(float dx, float dy, float dz) {
    float x = fabsf(dx), y = fabsf(dy), z = fabsf(dz), mx = x > y ? (x > z ? x : z) : (y > z ? y : z);
    return mx + (x + y + z - mx) / 4.f;
}

static int line_clear(const float a[3], const float b[3]) { int own; return world_ray(a, b, &own, NULL) < 0; }

static int perceive(actor_t *a) {
    float px = g_cam.x, py = g_cam.y - 35.f, pz = g_cam.z;
    if (a->sense_count > 0) { a->sense_count--; return a->perceived; }
    a->sense_count = 3;
    if (a->alert) { a->alert = 0; return a->perceived = 1; }
    if (g_pl.health <= 0) return a->perceived = 0;
    if (dos_dist(px - a->wx, py - a->wy, pz - a->wz) > 2000.f) return a->perceived = 0;
    {
        /* a turret (states 2, 8) looks from DOS's eye height, 0xF above its record: from 40 the hidden cannons of
           MAP.283 saw only the inside of their covers (skynet-sdl 1.9.12, their #89; 2026-12-09) */
        int turret = T_ENEMY[a->type].state == 2 || T_ENEMY[a->type].state == 8;
        float from[3] = { a->wx, a->wy + (turret ? 15.f : 40.f), a->wz }, to[3] = { px, py + 20.f, pz };
        return a->perceived = line_clear(from, to);
    }
}

/* ------------------------------------------------------------------ the AIS brain */
static void set_frame(actor_t *a, int f) {
    const enemy_type_t *t = &T_ENEMY[a->type];
    int k;
    if (f == a->frame) return;
    a->frame = f;
    for (k = 0; k < t->nevents; k++) if (t->events[k].frame == f) sound_play(t->events[k].sound, (float[3]){ a->wx, a->wy + 40.f, a->wz });
}

static void play_anim(actor_t *a, int va) {
    int idx = anim_at(va);
    if (idx == a->anim && (a->anim_flags & 8)) return;
    a->anim = idx;
    if (idx < 0 || T_AIS_ANIMS[idx].count == 0) { a->anim_flags = 0; return; }
    a->anim_flags = T_AIS_ANIMS[idx].flags; a->cursor = 0;
    set_frame(a, T_AIS_ANIMS[idx].fr[0].frame);
}

static void step_anim(actor_t *a, float dt) {
    const ais_anim_t *b; int n;
    if (a->anim < 0 || a->freeze) return;
    b = &T_AIS_ANIMS[a->anim]; n = b->count;
    if (b->fps <= 0 || n <= 0) return;
    if (n == 1) { set_frame(a, b->fr[0].frame); return; }
    a->cursor += b->fps * dt;
    a->anim_flags &= ~2;
    if (a->cursor >= n) {
        if (a->anim_flags & 4) { a->cursor = (float)(n - 1); a->anim_flags |= 1; }
        else { a->cursor = fmodf(a->cursor, (float)n); a->anim_flags |= 2; }
    }
    { int c = (int)a->cursor; if (c < 0) c = 0; if (c > n - 1) c = n - 1; set_frame(a, b->fr[c].frame); }
}

typedef struct { int see; float dist; int bearing, angle; } senses_t;

static int predicate(actor_t *a, int p, int arg, const senses_t *s) {
    switch (p) {
    case PR_SEE: return s->see ? 0 : 1;
    case PR_DIST: return (int)(s->dist < 1e8f ? s->dist : 1e8f);
    case PR_BEARING: return s->bearing & 0x7FF;
    case PR_BEARABS: { int b = s->bearing & 0x7FF; return b < 2048 - b ? b : 2048 - b; }
    case PR_RANDOM: return rnd() & 1023;
    case PR_ANGLE: return s->angle & 0x7FF;
    case PR_ANIMFLAGS: return a->anim_flags & arg;
    case PR_FLAGS: return (a->blocked ? 0x1000 : 0) & arg;
    }
    return 0;
}

static void run_script(actor_t *a, float dt, const senses_t *s) {
    int i;
    if (a->pc == 0) return;
    if (a->wait > 0) { a->wait -= dt; if (a->wait > 0) return; a->freeze = 0; }
    for (i = 0; i < 64; i++) {
        const ais_op_t *op = op_at(a->pc);
        if (!op || op->kind == OP_END) { a->pc = 0; return; }
        switch (op->kind) {
        case OP_IF: {
            int v = predicate(a, op->pred, op->b, s), j = 0;
            switch (op->cmp) { case CMP_LE: j = v <= op->b; break; case CMP_LT: j = v < op->b; break; case CMP_GT: j = v > op->b; break;
                               case CMP_EQ0: j = v == 0; break; case CMP_NE0: j = v != 0; break; }
            a->pc = j ? op->target : op->va + 16;
            break;
        }
        case OP_GOTO: a->pc = op->target; break;
        case OP_SOUND: sound_play(op->a, (float[3]){ a->wx, a->wy + 40.f, a->wz }); a->pc = op->va + 16; break;
        case OP_WAIT: a->wait = op->a / 70.f; a->freeze = op->c != 0; a->pc = op->va + 16; return;
        case OP_ANIM: play_anim(a, op->anim); a->pc = op->va + 16; return;
        case OP_SET: var_set(a, op->a, op->b); a->pc = op->va + 16; return;
        case OP_ADD: var_set(a, op->a, var_get(a, op->a, 0) + op->b); a->pc = op->va + 16; return;
        case OP_SETFN: var_set(a, op->a, predicate(a, op->pred, 0, s)); a->pc = op->va + 16; return;
        default: a->pc = op->va + 16; return;
        }
    }
}

/* ------------------------------------------------------------------ fire (0x137d10: range, aim cone, the roll a DOS frame) */
static void enemy_fire(actor_t *a, const enemy_fire_t *f, float dt, int walker) {
    float tx = g_cam.x, ty = g_cam.y - (walker ? 18.f : 0.f), tz = g_cam.z, dx, dy, dz, d, fwd[3], dot, rate;
    int rolls;
    if (f->rate <= 0 || g_pl.health <= 0) return;
    dx = tx - a->wx; dy = ty - a->wy; dz = tz - a->wz; d = sqrtf(dx * dx + dy * dy + dz * dz);
    if (d > f->range || d < 1) return;
    fwd[0] = -a->R[2]; fwd[1] = -a->R[5]; fwd[2] = -a->R[8];
    dot = (fwd[0] * dx + fwd[1] * dy + fwd[2] * dz) / d;
    if (dot < (d < 140.f ? 0.7071f : f->gate / 65536.f)) return;
    a->fire_acc += dt;
    rolls = (int)(a->fire_acc * 35.f);
    a->fire_acc -= rolls / 35.f;
    rate = f->rate * FIRE_F[g_difficulty];
    while (rolls-- > 0) {
        if ((rnd() & 1023) < (int)rate) {
            float mx = (float)f->mx, o[3], dir[3];
            if (f->speed < 0) { a->twin = !a->twin; if (a->twin) mx = -mx; }
            o[0] = a->wx + a->R[0] * mx + a->R[1] * -f->my + a->R[2] * -f->mz;
            o[1] = a->wy + a->R[3] * mx + a->R[4] * -f->my + a->R[5] * -f->mz;
            o[2] = a->wz + a->R[6] * mx + a->R[7] * -f->my + a->R[8] * -f->mz;
            dx = tx - o[0]; dy = ty - o[1]; dz = tz - o[2]; d = sqrtf(dx * dx + dy * dy + dz * dz);
            if (d < 1) return;
            dir[0] = dx / d; dir[1] = dy / d; dir[2] = dz / d;
            enemy_shoot(f->ammo, (float)abs(f->speed), o, dir);
            break;
        }
    }
}

/* ------------------------------------------------------------------ movement */
static float wrap(float a) { while (a > (float)M_PI) a -= 2.f * (float)M_PI; while (a < -(float)M_PI) a += 2.f * (float)M_PI; return a; }
static float approach_ang(float cur, float target, float step) {
    float d = wrap(target - cur);
    if (fabsf(d) <= step) return target;
    return cur + (d > 0 ? step : -step);
}

static int blocked_at(actor_t *a, float nx, float nz) {
    float x = nx, z = nz, r = a->m ? (a->m->rad * 0.5f > 60.f ? 60.f : a->m->rad * 0.5f) : 20.f;
    float h[2] = { 40.f, 80.f };
    if (r < 12.f) r = 12.f;
    world_push(&x, a->y, &z, r, h, 2, NULL);
    return fabsf(x - nx) > 0.5f || fabsf(z - nz) > 0.5f;
}

static void move_root(int i, float dt, const senses_t *s) {
    actor_t *a = &s_a[i];
    const enemy_type_t *t = &T_ENEMY[a->type];
    float tx = g_cam.x, ty = g_cam.y - 75.f, tz = g_cam.z, dx, dz, dist, speed = (float)t->speed, want, turn;
    int moving = 1;
    /* the goal: the player when perceived, else the trail point held (hovers and walkers hunt along it) */
    if (a->state == 6 || a->state == 7) {
        if (s->see && s_trail_head >= 0) a->node = s_trail_head;
        if (!s->see && a->node >= 0) { tx = s_trail[a->node][0]; ty = s_trail[a->node][1]; tz = s_trail[a->node][2]; }
        else if (!s->see) moving = 0;
        if (a->node >= 0) {
            float ddx = s_trail[a->node][0] - a->x, ddz = s_trail[a->node][2] - a->z;
            if (ddx * ddx + ddz * ddz < (a->state == 7 ? 625.f : 225.f) && a->node != s_trail_head) a->node = (a->node + 1) % TRAIL;
        }
    }
    dx = tx - a->x; dz = tz - a->z; dist = sqrtf(dx * dx + dz * dz);
    want = dist > 1 ? atan2f(-dx, -dz) : a->yaw;
    if (a->state == 13) {
        want = var_has(a, 44) ? var_get(a, 44, 0) / 2048.f * 2.f * (float)M_PI : want;
        speed = (float)var_get(a, 48, t->speed);
    } else if (a->state == 9) speed = (float)var_get(a, 56, t->fwdspeed ? t->fwdspeed : 400);
    turn = (t->turn > 0 ? t->turn : 512) / 2048.f * 2.f * (float)M_PI;
    a->yaw = wrap(approach_ang(a->yaw, want, turn * dt));
    if (a->state == 7) {
        float de = dos_dist(g_cam.x - a->x, g_cam.y - a->y, g_cam.z - a->z);
        if (a->pc) moving &= (a->anim_flags & 8) && !a->freeze && a->anim >= 0;
        if (de <= t->near_) moving = 0;
    } else if (a->state == 6) {
        float d3 = sqrtf(dx * dx + (ty + 40.f - a->y) * (ty + 40.f - a->y) + dz * dz);
        if (d3 <= t->near_) moving = 0;
    } else if (a->state == 13) moving = fabsf(speed) > 0.5f;
    a->blocked = 0;
    float ox = a->x, oz = a->z;
    if (moving && fabsf(speed) > 0.5f) {
        float fx = -sinf(a->yaw), fz = -cosf(a->yaw), nx, nz;
        if (a->state == 6 && dist > 1) { fx = dx / dist; fz = dz / dist; }
        nx = a->x + fx * speed * dt; nz = a->z + fz * speed * dt;
        if ((a->state == 7 || a->state == 13) && blocked_at(a, nx, nz)) {
            a->blocked = 1;
            if (a->node >= 0) a->node = (a->node + TRAIL - 3) % TRAIL;
        } else { a->x = nx; a->z = nz; }
    }
    if (a->state == 7 || a->state == 13) {
        int found, walk, own;
        float f = world_floor(a->x, a->z, a->y - 80.f, a->y + 40.f, &found, &walk, &own);
        if (found) a->y = f;
        else if (a->state == 7 && (a->x != ox || a->z != oz)) {
            /* no floor in reach there (a raised catwalk's edge): DOS does not step off; stay and turn back as when
               blocked (skynet-sdl 1.9.16, their #87; 2026-12-09) */
            a->x = ox; a->z = oz; a->blocked = 1;
            if (a->node >= 0) a->node = (a->node + TRAIL - 3) % TRAIL;
        }
    } else if (a->state == 6) {
        float want_y = ty + 40.f, dy, step = 150.f * dt;
        if (g_wld) { float g = wld_height(g_wld, a->x, a->z) + 20.f; if (want_y < g) want_y = g; }
        dy = want_y - a->y;
        a->y += dy > step ? step : dy < -step ? -step : dy;
    } else if (a->state == 9) {
        float floor_y = g_wld ? wld_height(g_wld, a->x, a->z) : -1e9f, minalt = (float)((t->altitude ? t->altitude : 384) - 100);
        float want_y = g_cam.y + 31.f, dy, vmax;
        if (want_y < floor_y + minalt) want_y = floor_y + minalt;
        dy = want_y - a->y;
        vmax = (dy > 0 ? 300.f : 250.f) * dt;
        a->y += dy > vmax ? vmax : dy < -vmax ? -vmax : dy;
    }
}

/* a turret segment turns toward the player (in range, seen) or toward its rest pose (x, y - 200, z - 300) */
static void aim_turret(int i, float dt, int see) {
    actor_t *a = &s_a[i];
    const enemy_type_t *t = &T_ENEMY[a->type];
    float tx, ty, tz, want, lim0, lim1, step, Pr[9], lx, ly, lz;
    if (see) { tx = g_cam.x; ty = g_cam.y - 20.f; tz = g_cam.z; }
    else { tx = a->wx; ty = a->wy - 200.f; tz = a->wz - 300.f; }
    if (a->parent >= 0) matmul(s_a[a->parent].R, a->lR, Pr);
    else { float Y[9]; mat_yaw(a->yaw, Y); matmul(Y, a->lR, Pr); }
    lx = Pr[0] * (tx - a->wx) + Pr[3] * (ty - a->wy) + Pr[6] * (tz - a->wz);
    ly = Pr[1] * (tx - a->wx) + Pr[4] * (ty - a->wy) + Pr[7] * (tz - a->wz);
    lz = Pr[2] * (tx - a->wx) + Pr[5] * (ty - a->wy) + Pr[8] * (tz - a->wz);
    if (t->axis == 1) want = atan2f(-lx, -lz);
    else if (t->axis == 0) want = atan2f(ly, sqrtf(lx * lx + lz * lz));
    else return;
    lim0 = t->amin / 2048.f * 2.f * (float)M_PI; lim1 = t->amax / 2048.f * 2.f * (float)M_PI;
    if (t->amax - t->amin < 2048) { if (want < lim0) want = lim0; if (want > lim1) want = lim1; }
    step = (t->turn > 0 ? t->turn : 512) / 2048.f * 2.f * (float)M_PI * dt;
    a->aim = approach_ang(a->aim, want, step);
}

/* ------------------------------------------------------------------ death (EnemyKill 0x129f30) */
static void kill(int i, int from_enemy);

static void throw_parts(int i) {
    const enemy_type_t *t = &T_ENEMY[s_a[i].type];
    int k, rootid = root_of(i);
    int n = t->death_kind == 0 ? (t->ndeath > 0 ? 1 : 0) : t->ndeath;
    for (k = 0; k < n; k++) {
        int id = add_actor(t->death[k].type, -1);
        float ox = (float)t->death[k].x, oy = (float)-t->death[k].y, oz = (float)-t->death[k].z, hx, hz, l, up, ll, sp;
        actor_t *a, *p;
        if (id < 0) return;
        a = &s_a[i]; p = &s_a[id];
        if (t->death_kind == 0) { ox = oy = oz = 0; }
        p->state = 1;
        p->x = a->wx + a->R[0] * ox + a->R[1] * oy + a->R[2] * oz;
        p->y = a->wy + a->R[3] * ox + a->R[4] * oy + a->R[5] * oz;
        p->z = a->wz + a->R[6] * ox + a->R[7] * oy + a->R[8] * oz;
        hx = p->x - s_a[rootid].wx; hz = p->z - s_a[rootid].wz; l = sqrtf(hx * hx + hz * hz);
        if (l > 0.01f) { hx /= l; hz /= l; } else { hx = (rnd() & 1) ? 1.f : -1.f; hz = 0; }
        up = 2.f + (rnd() & 1023) / 512.f; ll = sqrtf(hx * hx + up * up + hz * hz); sp = 120.f + (rnd() & 0x7f);
        p->vx = hx / ll * sp; p->vy = up / ll * sp; p->vz = hz / ll * sp;
        p->spin[0] = ((rnd() & 1) ? 1 : -1) * (1024 + (rnd() & 0x3ff)) / 2048.f * 2.f * (float)M_PI;
        p->spin[1] = ((rnd() & 1) ? 1 : -1) * (1024 + (rnd() & 0x3ff)) / 2048.f * 2.f * (float)M_PI;
        p->hp = 10;
        pose(id);
    }
}

int g_stat_kills;   /* robots the player destroyed in this mission (the WELL DONE screen, xn_stats.py) */
static void kill(int i, int from_enemy) {
    int k;
    if (s_a[i].dead) return;
    s_a[i].dead = 1;
    if (!from_enemy && s_a[i].parent < 0) g_stat_kills++;
    for (k = i + 1; k < s_na; k++) if (s_a[k].parent == i && !s_a[k].dead) kill(k, from_enemy);
    if (s_a[i].state != 1) throw_parts(i);
    if (T_ENEMY[s_a[i].type].death_kind != 0) {   /* spec 1 and kind 1 explode; kind 0 throws its part only */
        actor_t *a = &s_a[i];
        fx_spawn((363 << 7) | 0, a->wx, a->wy + 30.f, a->wz, 2.f);
        sound_play(33 + (rnd() & 3), (float[3]){ a->wx, a->wy, a->wz });
        a->blast_t = 0.375f;
    }
    if (s_a[i].parent < 0 && s_a[i].ent >= 0 && (s_a[i].mstate & 4)) rules_enemy_died(s_a[i].ent);
}

void actor_damage(int i, float dmg, int from_enemy) {
    actor_t *a;
    int k, r;
    if (i < 0 || i >= s_na) return;
    a = &s_a[i];
    if (a->dead || a->dormant > 0) return;
    if (T_ENEMY[a->type].hp == 0 && a->state == 11) return;   /* indestructible path vehicles */
    a->hp -= dmg * HIT_F[g_difficulty];
    r = root_of(i);
    s_a[r].alert = 1; s_a[r].sense_count = 0;
    for (k = r + 1; k < s_na && s_a[k].parent >= 0; k++) if (root_of(k) == r) { s_a[k].alert = 1; s_a[k].sense_count = 0; }
    if (a->hp <= 0) kill(i, from_enemy);
}

/* the props: the rules (destructibles) */
void actor_hit(int inst, float dmg, int from_enemy) { rules_obj_hit(inst, dmg * HIT_F[g_difficulty], from_enemy); }

/* ------------------------------------------------------------------ hits */
int actors_ray(const float p0[3], const float p1[3], float *tout) {
    float d[3] = { p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2] }, l2 = d[0] * d[0] + d[1] * d[1] + d[2] * d[2], best = 2.f;
    int i, hit = -1;
    if (l2 < 1e-6f) return -1;
    for (i = 0; i < s_na; i++) {
        const actor_t *a = &s_a[i];
        float c[3], t, q[3], r, dd, tt;
        if (!a->live || a->dead || a->dormant > 0 || a->hidden || a->state == 1) continue;
        r = a->m ? a->m->rad * 0.75f : 20.f;
        c[0] = a->wx; c[1] = a->wy + (a->m ? (a->m->maxy + a->m->miny) * 0.5f : 0); c[2] = a->wz;
        t = ((c[0] - p0[0]) * d[0] + (c[1] - p0[1]) * d[1] + (c[2] - p0[2]) * d[2]) / l2;
        q[0] = p0[0] + d[0] * t - c[0]; q[1] = p0[1] + d[1] * t - c[1]; q[2] = p0[2] + d[2] * t - c[2];
        dd = q[0] * q[0] + q[1] * q[1] + q[2] * q[2];
        if (dd > r * r) continue;
        tt = t - sqrtf((r * r - dd) / l2);
        if (tt < 0) tt = 0;
        if (tt > 1 || tt >= best) continue;
        best = tt; hit = i;
    }
    if (hit >= 0) *tout = best;
    return hit;
}

void actors_blast(float x, float y, float z, float s, float R, int from_enemy) {
    int i;
    for (i = 0; i < s_na; i++) {
        actor_t *a = &s_a[i];
        float d, dmg;
        if (!a->live || a->dead || a->dormant > 0 || a->state == 1) continue;
        d = sqrtf((a->wx - x) * (a->wx - x) + (a->wy + 30.f - y) * (a->wy + 30.f - y) + (a->wz - z) * (a->wz - z));
        dmg = s * (R - d + 40.f) / R;
        if (dmg < s * 0.5f) continue;
        actor_damage(i, dmg / HIT_F[g_difficulty], from_enemy);
    }
    rules_blast(x, y, z, s, R);
}

/* the player's body against the robots: pushed out of their spheres; contact costs 4 a DOS frame */
void actors_push(float *x, float feet, float *z, float dt) {
    int i;
    for (i = 0; i < s_na; i++) {
        const actor_t *a = &s_a[i];
        float r, dx, dz, d, cy;
        if (!a->live || a->dead || a->dormant > 0 || a->hidden || a->state == 1 || !a->m) continue;
        r = a->m->rad * 0.6f + 15.f;
        cy = a->wy + (a->m->maxy + a->m->miny) * 0.5f;
        if (feet > cy + a->m->rad || feet + 90.f < cy - a->m->rad) continue;
        dx = *x - a->wx; dz = *z - a->wz; d = sqrtf(dx * dx + dz * dz);
        if (d >= r || d < 0.01f) continue;
        *x = a->wx + dx / d * r; *z = a->wz + dz / d * r;
        if (a->state != 11 && a->parent < 0) player_damage(4.f * 35.f * dt, 0);
        if (getenv("XN_PUSHLOG")) {   /* testing: which actor the player touches */
            static float since;
            since += dt;
            if (since > 1.f) { since = 0; fprintf(stderr, "push: actor %d type %d state %d parent %d hp %d at %.0f %.0f %.0f, d %.1f r %.1f\n", i, a->type, a->state, a->parent, (int)T_ENEMY[a->type].hp, a->wx, a->wy, a->wz, d, r); }
        }
    }
}

/* ------------------------------------------------------------------ the tick */
void actors_tick(float dt) {
    int i;
    int pcx = (int)floorf(g_cam.x / 1024.f), pcz = (int)floorf(-g_cam.z / 1024.f);
    trail_tick();
    for (i = 0; i < s_na; i++) {
        actor_t *a = &s_a[i];
        const enemy_type_t *t;
        senses_t s;
        int k;
        if (!a->live) continue;
        t = &T_ENEMY[a->type];
        if (a->blast_t > 0) { a->blast_t -= dt; if (a->blast_t <= 0) blast(a->wx, a->wy + 30.f, a->wz, 75.f, 1); a = &s_a[i]; }
        if (a->dead) { if (a->blast_t <= 0) a->live = 0; continue; }
        /* a flying part: gravity and spin; it goes off where it lands or 2000 units on */
        if (a->state == 1) {
            float p0[3] = { a->x, a->y, a->z }, p1[3]; int own;
            a->vy -= 392.f * dt;
            p1[0] = a->x + a->vx * dt; p1[1] = a->y + a->vy * dt; p1[2] = a->z + a->vz * dt;
            a->travel += sqrtf(a->vx * a->vx + a->vy * a->vy + a->vz * a->vz) * dt;
            a->ang[0] += a->spin[0] * dt; a->ang[1] += a->spin[1] * dt;
            if (world_ray(p0, p1, &own, NULL) >= 0 || a->travel > 2000.f) { kill(i, 1); continue; }
            a->x = p1[0]; a->y = p1[1]; a->z = p1[2];
            pose(i);
            continue;
        }
        if (a->parent >= 0) continue;   /* the segments tick with their root */
        {
            int cx = (int)floorf(a->x / 1024.f), cz = (int)floorf(-a->z / 1024.f);
            if (abs(cx - pcx) > 2 || abs(cz - pcz) > 2) continue;
        }
        if (a->hidden) continue;
        if (a->dormant > 0) {
            float d = sqrtf((g_cam.x - a->x) * (g_cam.x - a->x) + (g_cam.y - 75.f - a->y) * (g_cam.y - 75.f - a->y) + (g_cam.z - a->z) * (g_cam.z - a->z));
            if (d <= a->dormant) {
                a->dormant = 0;
                fx_spawn((367 << 7) | 0, (a->x + g_cam.x) * 0.5f, a->y + 40.f, (a->z + g_cam.z) * 0.5f, 2.f);
                sound_play(0x26, (float[3]){ a->x, a->y, a->z });
            }
            continue;
        }
        if (a->state == 11) { rules_path_vehicle(i, dt); pose_tree(i); continue; }
        pose_tree(i);
        s.see = perceive(a);
        {
            float dx = g_cam.x - a->x, dz = g_cam.z - a->z;
            int ang = ((int)lroundf(atan2f(-dx, -dz) / (2.f * (float)M_PI) * 2048.f)) & 0x7FF;
            int facing = ((int)lroundf(a->yaw / (2.f * (float)M_PI) * 2048.f)) & 0x7FF;
            s.dist = sqrtf(dx * dx + dz * dz); s.angle = ang; s.bearing = (ang - facing) & 0x7FF;
        }
        step_anim(a, dt);
        a->acc += dt;
        if (a->pc && a->acc >= 1.f / 12.f) { float e = a->acc; a->acc = 0; run_script(a, e, &s); }
        if (a->anim < 0 && a->m && a->m->nframes > 1 && (a->state == 6 || a->state == 9)) {
            a->cursor += dt * 10.f; a->frame = ((int)a->cursor) % a->m->nframes;
        }
        if (g_pl.health > 0 && (a->state == 6 || a->state == 7 || a->state == 9 || a->state == 13) && t->speed + t->fwdspeed > 0) move_root(i, dt, &s);
        pose_tree(i);
        /* the segments: turrets aim, guns fire */
        for (k = i; k < s_na && (k == i || s_a[k].parent >= 0); k++) {
            actor_t *g;
            const enemy_type_t *gt;
            if (k != i && root_of(k) != i) continue;
            g = &s_a[k]; gt = &T_ENEMY[g->type];
            if (g->dead) continue;
            if (gt->state == 2 || gt->state == 8) {
                int see = k == i ? s.see : perceive(g);
                float dx = g_cam.x - g->wx, dy = g_cam.y - 35.f - g->wy, dz = g_cam.z - g->wz;
                if (sqrtf(dx * dx + dy * dy + dz * dz) > (gt->range ? gt->range : 800)) see = 0;
                aim_turret(k, dt, see);
                pose_tree(i);
                if (see && gt->has_fire) enemy_fire(g, &gt->fire, dt, 0);
            } else if (k == i && gt->has_fire && s.see) {
                int gate = 1;
                if ((a->state == 7 || a->state == 6) && a->pc) gate = (a->anim_flags & 0x100) != 0;
                if (gate) enemy_fire(g, &gt->fire, dt, a->state == 7);
            }
        }
    }
}

void actors_draw(void) {
    int i;
    for (i = 0; i < s_na; i++) {
        const actor_t *a = &s_a[i];
        if (!a->live || a->dead || a->hidden || a->dormant > 0 || !a->m) continue;
        r_mesh_frame(a->m, a->frame, a->R, a->wx, a->wy, a->wz);
    }
}

/* for the rules: path vehicles and spawn flats */
void actor_get(int i, float *x, float *y, float *z, float *yaw, int *ent) { *x = s_a[i].x; *y = s_a[i].y; *z = s_a[i].z; *yaw = s_a[i].yaw; *ent = s_a[i].ent; }
void actor_set(int i, float x, float y, float z, float yaw) { s_a[i].x = x; s_a[i].y = y; s_a[i].z = z; s_a[i].yaw = yaw; pose_tree(i); }
int actors_n(void) { return s_na; }
int actor_root_alive(int i) { return s_a[i].live && !s_a[i].dead && s_a[i].parent < 0; }
void actor_hide(int i, int on) {
    int k;
    s_a[i].hidden = on;
    for (k = i + 1; k < s_na && s_a[k].parent >= 0; k++) if (root_of(k) == i) s_a[k].hidden = on;
}

/* damage-hud.md: 1000 points; armour A takes A' = max(0, A - 82/65536 D) and the loss is (1 - A') D; in a vehicle the hull
 * takes it 1:1 */
/* the pad's rumble: nothing here; main_mister.c has the MiSTer one (2026-12-14) */
__attribute__((weak)) void xn_rumble(int strong, int weak, float sec) { (void)strong; (void)weak; (void)sec; }

/* the damage direction marker (xn_hitdir.py) */
float g_hit_angle, g_hit_t;
static float s_hit_x, s_hit_z; static int s_hit_have;
void player_hit_from(float x, float z) { s_hit_x = x; s_hit_z = z; s_hit_have = 1; }

void player_damage(float dmg, int direct) {
    float a;
    {   /* the source named for this hit, if any: its angle from the view (yaw 0 looks along -Z, positive turns left) */
        int have = s_hit_have; s_hit_have = 0;
        if (have && !g_pl.god && g_pl.health > 0) {
            float dx = s_hit_x - g_cam.x, dz = s_hit_z - g_cam.z, sy = sinf(g_cam.yaw), cy = cosf(g_cam.yaw);
            float ahead = dx * -sy + dz * -cy, right = dx * cy + dz * -sy;
            if (dx * dx + dz * dz > 1.f) { g_hit_angle = atan2f(right, ahead); g_hit_t = 1.0f; }
        }
    }
    if (g_pl.god || g_pl.health <= 0) return;
    if (g_pl.mode != 0) { g_pl.hull -= dmg; if (g_pl.hull <= 0) { g_pl.hull = 0; g_pl.health = 0; g_pl.dead = 1; sound_play(108, NULL); } return; }
    if (direct) dmg *= PLAYER_F[g_difficulty];
    a = g_pl.armour - 82.f / 65536.f * dmg;
    if (a < 0) a = 0;
    g_pl.armour = a;
    g_pl.health -= (1.f - a) * dmg;
    g_pl.hurt_t = 0.2f;
    { int s = 120 + (int)(dmg * 2.f); xn_rumble(s > 255 ? 255 : s, 80, 0.15f + (dmg > 60.f ? 0.25f : dmg / 240.f)); }   /* a hit: heavier with the damage */
    if (g_pl.health <= 0) { g_pl.health = 0; g_pl.dead = 1; sound_play(108, NULL); }
}

/* development: the robots and what they are doing */
void actors_dump(void) {
    int i;
    for (i = 0; i < s_na; i++) {
        const actor_t *a = &s_a[i];
        if (!a->live || a->parent >= 0) continue;
        fprintf(stderr, "  robot %3d type %3d %-9s state %2d hp %4.0f at (%6.0f %5.0f %6.0f) dist %5.0f%s%s%s frame %d anim %d pc %d\n", i, a->type,
                T_ENEMY[a->type].model, a->state, a->hp, a->x, a->y, -a->z,
                sqrtf((g_cam.x - a->x) * (g_cam.x - a->x) + (g_cam.z - a->z) * (g_cam.z - a->z)),
                a->dead ? " DEAD" : "", a->dormant > 0 ? " dormant" : "", a->perceived ? " sees" : "", a->frame, a->anim, a->pc);
    }
}

/* the map record (rules.c's overlay): the markers of the robots that are gone, and their removal on a return */
int actors_dead_ents(int *out, int max) {
    int i, n = 0;
    for (i = 0; i < s_na && n < max; i++) if (s_a[i].parent < 0 && s_a[i].ent >= 0 && (!s_a[i].live || s_a[i].dead)) out[n++] = s_a[i].ent;
    return n;
}
void actors_remove_ent(int ent) {
    int i, k;
    for (i = 0; i < s_na; i++) if (s_a[i].parent < 0 && s_a[i].ent == ent) {
        s_a[i].live = 0; s_a[i].dead = 1;
        for (k = i + 1; k < s_na && s_a[k].parent >= 0; k++) if (root_of(k) == i) { s_a[k].live = 0; s_a[k].dead = 1; }
    }
}

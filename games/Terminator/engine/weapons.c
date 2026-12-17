/* xnengine weapons (docs/game-logic/weapons-ammo.md, throwables.md): the soldier's guns and thrown items, the ammo
 * pools, the shots (instant, lobbed under gravity, straight bolts with a .3D model), the impact effects and the
 * radial blast (damage-hud.md: R = clamp(S, 5, 500), damage(d) = S (R - d + 40) / R, applied when >= S / 2). */
#include "xn.h"
#include "tables.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

player_t g_pl;

#define MAX_FX 128
#define MAX_SHOTS 64
typedef struct { int live; tex_t *t; float x, y, z, t0, fps, scale; } fx_t;
typedef struct { int live, ammo, weapon, from_enemy; float x, y, z, vx, vy, vz, gy, life, bounce; } shot_t;
static fx_t s_fx[MAX_FX];
static shot_t s_shot[MAX_SHOTS];
static float s_clock;

/* the DOS frame rate the cooldowns count in (skynet-sdl WeaponRecord.Cooldown) */
static float cooldown_of(int rec) {
    int rate = T_WEAPONS[rec].rate, dft = 0x1000000 / (35 << 8);
    if (rate <= 0) return 1.f;
    return (float)((0x10000 / rate + dft - 1) / dft) / 35.f;
}

void weapons_new_game(void) {
    int i; const int *start = g_game == GAME_SKYNET ? T_START_SKYNET : T_START_FSHOCK;
    memset(&g_pl, 0, sizeof g_pl);
    g_pl.health = 1000.f; g_pl.armour = 0;
    for (i = 0; i < 13; i++) g_pl.pool[i] = T_POOLS[i].initial;
    for (i = 0; start[i] >= 0; i++) g_pl.owned[start[i]] = 1;
    if (g_game == GAME_SKYNET) g_pl.owned[13] = 1;
    g_pl.primary = g_game == GAME_SKYNET ? 2 : 0;
    g_pl.thrown = 15;
    g_pl.gun_visible = 1;
}

void weapons_reset_level(void) {
    memset(s_fx, 0, sizeof s_fx);
    memset(s_shot, 0, sizeof s_shot);
}

int weapon_count(int rec) {
    int pool = T_WEAPONS[rec].pool;
    return pool >= 0 ? g_pl.pool[pool] : -1;
}

/* the next owned on-foot gun (0..12) in direction dir */
static int s_last_gun = -1;   /* the gun held before the current one (the last-weapon chord, xn_lastweapon.py) */
int g_last_swaps;             /* swaps done (tests) */
void weapon_note_last(int gun) { if (gun >= 0 && gun <= 12) s_last_gun = gun; }   /* (a pickup changed the gun: rules.c) */
void weapon_cycle(int dir) {
    int r = g_pl.primary, k;
    for (k = 0; k < 13; k++) {
        r = (r + dir + 13) % 13;
        if (g_pl.owned[r] && r != 13) {
            if (r != g_pl.primary) s_last_gun = g_pl.primary;
            g_pl.primary = r; g_pl.anim_t = -1; sound_play(T_WEAPONS[r].select_sound, NULL); return;
        }
    }
}
/* QOL.txt "quick-swap to the last weapon" (2026-12-17): back to the gun held before this one, if it is still
 * owned; the two then swap on every press */
void weapon_last(void) {
    int r = s_last_gun;
    if (r < 0 || r > 12 || r == g_pl.primary || !g_pl.owned[r]) return;
    s_last_gun = g_pl.primary;
    g_pl.primary = r; g_pl.anim_t = -1; sound_play(T_WEAPONS[r].select_sound, NULL);
    g_last_swaps++;
}

void thrown_cycle(int dir) {
    int r = g_pl.thrown, k;
    for (k = 0; k < 6; k++) {
        r = 14 + ((r - 14 + dir + 6) % 6);
        if (g_pl.owned[r] && r != 17) { g_pl.thrown = r; return; }
    }
}

void fx_spawn(int sprite, float x, float y, float z, float scale) {
    int i; tex_t *t;
    if (sprite <= 0) return;
    t = tex_get(sprite >> 7, sprite & 0x7F);
    if (!t) return;
    for (i = 0; i < MAX_FX; i++) if (!s_fx[i].live) break;
    if (i == MAX_FX) return;
    s_fx[i].live = 1; s_fx[i].t = t; s_fx[i].x = x; s_fx[i].y = y; s_fx[i].z = z; s_fx[i].t0 = s_clock;
    s_fx[i].fps = 20.f; s_fx[i].scale = scale;
}

/* a blast of strength s at p: the player and everything else damageable in reach, behind no wall */
void blast(float x, float y, float z, float s, int from_enemy) {
    float R = s < 5 ? 5 : s > 500 ? 500 : s;
    float dx = g_cam.x - x, dy = (g_cam.y - 40.f) - y, dz = g_cam.z - z, d = sqrtf(dx * dx + dy * dy + dz * dz), dmg;
    dmg = s * (R - d + 40.f) / R;
    if (dmg >= s * 0.5f) {
        float a[3] = { x, y + 4.f, z }, b[3] = { g_cam.x, g_cam.y - 20.f, g_cam.z }; int own;
        if (world_ray(a, b, &own, NULL) < 0) { player_hit_from(x, z); player_damage(dmg, 0); }
    }
    actors_blast(x, y, z, s, R, from_enemy);
}

/* a shot meets something at (x, y, z): the instance `owner` (-1 the ground) */
static void impact(int ammo, float x, float y, float z, int owner, int from_enemy) {
    const ammo_rec_t *a = &T_AMMO[ammo];
    float s = fabsf((float)a->damage);
    if (a->effect > 0) fx_spawn(a->effect, x, y, z, a->size > 0 ? a->size / 128.f : 1.f);
    sound_play(a->impact_sound, (float[3]){ x, y, z });
    if (owner >= 0) actor_hit(owner, s, from_enemy);
    if (a->damage < 0) blast(x, y, z, s, from_enemy);
}

/* fire weapon record rec from the eye along the view (or from (ox, oy, oz) along (dx, dy, dz) for an enemy) */
void shoot(int rec, const float o[3], const float d[3], int from_enemy) {
    const weapon_rec_t *w = &T_WEAPONS[rec];
    const ammo_rec_t *a = &T_AMMO[w->ammo];
    sound_play(w->fire_sound >= 0 ? w->fire_sound : a->fire_sound, o);
    if (a->reach > 0 || a->family == AMMO_HITSCAN) {
        float reach = a->reach > 0 ? (float)a->reach : 8000.f, b[3], t; int owner, face;
        b[0] = o[0] + d[0] * reach; b[1] = o[1] + d[1] * reach; b[2] = o[2] + d[2] * reach;
        t = world_ray(o, b, &owner, &face);
        {
            /* the actors (robots) are hit by their own spheres */
            float at; int actor = actors_ray(o, b, &at);
            if (actor >= 0 && (t < 0 || at < t)) {
                float p[3] = { o[0] + (b[0] - o[0]) * at, o[1] + (b[1] - o[1]) * at, o[2] + (b[2] - o[2]) * at };
                if (a->effect > 0) fx_spawn(a->effect, p[0], p[1], p[2], a->size > 0 ? a->size / 128.f : 1.f);
                actor_damage(actor, fabsf((float)a->damage), from_enemy);
                if (a->damage < 0) blast(p[0], p[1], p[2], fabsf((float)a->damage), from_enemy);
                return;
            }
        }
        if (from_enemy) {
            /* an enemy's instant shot at the player: the body is a 15-unit column */
            float px = g_cam.x - o[0], py = (g_cam.y - 35.f) - o[1], pz = g_cam.z - o[2];
            float along = px * d[0] + py * d[1] + pz * d[2];
            if (along > 0 && (t < 0 || along < t * reach)) {
                float cx = px - d[0] * along, cy = py - d[1] * along, cz = pz - d[2] * along;
                if (cx * cx + cz * cz < 30.f * 30.f && fabsf(cy) < 50.f) { player_hit_from(o[0], o[2]); player_damage(fabsf((float)a->damage), 1); return; }
            }
        }
        if (t >= 0) {
            float p[3] = { o[0] + (b[0] - o[0]) * t - d[0] * 4.f, o[1] + (b[1] - o[1]) * t - d[1] * 4.f, o[2] + (b[2] - o[2]) * t - d[2] * 4.f };
            impact(w->ammo, p[0], p[1], p[2], owner, from_enemy);
        }
        return;
    }
    {
        int i;
        for (i = 0; i < MAX_SHOTS; i++) if (!s_shot[i].live) break;
        if (i == MAX_SHOTS) return;
        memset(&s_shot[i], 0, sizeof s_shot[i]);
        s_shot[i].live = 1; s_shot[i].ammo = w->ammo; s_shot[i].weapon = rec; s_shot[i].from_enemy = from_enemy;
        s_shot[i].x = o[0]; s_shot[i].y = o[1]; s_shot[i].z = o[2];
        s_shot[i].vx = d[0] * w->speed; s_shot[i].vy = d[1] * w->speed + (a->family == AMMO_GRAVITY ? w->lift * 0.5f : 0); s_shot[i].vz = d[2] * w->speed;
        s_shot[i].gy = a->family == AMMO_GRAVITY ? 392.f : 0;
        s_shot[i].life = a->life > 0 ? a->life / 35.f : 3.f;
    }
}

/* a robot's shot of ammo type `ammo` at |speed| u/s from o along d (enemies-ai.md, Fire) */
void enemy_shoot(int ammo, float speed, const float o[3], const float d[3]) {
    const ammo_rec_t *a = &T_AMMO[ammo];
    int i;
    sound_play(a->fire_sound, o);
    if (a->family == AMMO_HITSCAN) {
        float b[3] = { o[0] + d[0] * 4000.f, o[1] + d[1] * 4000.f, o[2] + d[2] * 4000.f }, t; int owner;
        float px = g_cam.x - o[0], py = (g_cam.y - 35.f) - o[1], pz = g_cam.z - o[2], along = px * d[0] + py * d[1] + pz * d[2];
        t = world_ray(o, b, &owner, NULL);
        if (along > 0 && (t < 0 || along < t * 4000.f)) { player_hit_from(o[0], o[2]); player_damage(fabsf((float)a->damage), 1); return; }
        if (t >= 0) impact(ammo, o[0] + (b[0] - o[0]) * t, o[1] + (b[1] - o[1]) * t, o[2] + (b[2] - o[2]) * t, owner, 1);
        return;
    }
    for (i = 0; i < MAX_SHOTS; i++) if (!s_shot[i].live) break;
    if (i == MAX_SHOTS) return;
    memset(&s_shot[i], 0, sizeof s_shot[i]);
    s_shot[i].live = 1; s_shot[i].ammo = ammo; s_shot[i].weapon = -1; s_shot[i].from_enemy = 1;
    s_shot[i].x = o[0]; s_shot[i].y = o[1]; s_shot[i].z = o[2];
    s_shot[i].vx = d[0] * speed; s_shot[i].vy = d[1] * speed; s_shot[i].vz = d[2] * speed;
    s_shot[i].gy = a->family == AMMO_GRAVITY ? 392.f : 0;
    s_shot[i].life = a->life > 0 ? a->life / 35.f : 3.f;
}

/* the view's direction and the muzzle (x right, y down, z ahead of the eye; DOS adds 20 to z) */
static void view_dir(float d[3]) {
    float sy = sinf(g_cam.yaw), cy = cosf(g_cam.yaw), sp = sinf(g_cam.pitch), cp = cosf(g_cam.pitch);
    d[0] = -sy * cp; d[1] = sp; d[2] = -cy * cp;
}

static void muzzle(int rec, float o[3]) {
    const weapon_rec_t *w = &T_WEAPONS[rec];
    float sy = sinf(g_cam.yaw), cy = cosf(g_cam.yaw), d[3];
    float r[3] = { cy, 0, -sy };
    view_dir(d);
    o[0] = g_cam.x + r[0] * w->mx + d[0] * (w->mz + 20); o[1] = g_cam.y - w->my + d[1] * (w->mz + 20); o[2] = g_cam.z + r[2] * w->mx + d[2] * (w->mz + 20);
}

/* QOL.txt "Target lock-on / aim assist" (xn_aim.py, 2026-12-16): 1 = a straight shot whose line passes a live robot
 * within AIM_CONE of the crosshair, in sight and within 4000 units, is turned to that robot (the nearest to the
 * crosshair). A shot already on a robot is left alone. The Options page switches it. */
int g_aim_assist = 1;
int g_aim_assists;   /* shots turned so far (tests) */
#define AIM_CONE 0.105f   /* radians: 6 degrees, as Unreal Tournament's pad aim assist here */
static int aim_assist(float d[3]) {
    static const float H[5] = { 0.f, 25.f, -25.f, 50.f, -50.f };   /* actor_get gives about the middle of the shape */
    float e[3] = { g_cam.x, g_cam.y, g_cam.z }, b[3], t, at, best = AIM_CONE, bd[3] = { 0, 0, 0 };
    int i, n = actors_n(), h, owner, found = 0;
    b[0] = e[0] + d[0] * 8000.f; b[1] = e[1] + d[1] * 8000.f; b[2] = e[2] + d[2] * 8000.f;
    t = world_ray(e, b, &owner, NULL);
    if (actors_ray(e, b, &at) >= 0 && (t < 0 || at < t)) return 0;   /* on a robot already */
    for (i = 0; i < n; i++) {
        float x, y, z, yaw; int ent;
        if (!actor_root_alive(i)) continue;
        actor_get(i, &x, &y, &z, &yaw, &ent);
        for (h = 0; h < 5; h++) {
            float v[3] = { x - e[0], y + H[h] - e[1], z - e[2] }, len = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]), c, ang;
            if (len < 60.f || len > 4000.f) break;
            v[0] /= len; v[1] /= len; v[2] /= len;
            c = v[0] * d[0] + v[1] * d[1] + v[2] * d[2];
            ang = c >= 1.f ? 0.f : acosf(c);
            if (ang >= best) continue;
            b[0] = e[0] + v[0] * 8000.f; b[1] = e[1] + v[1] * 8000.f; b[2] = e[2] + v[2] * 8000.f;
            t = world_ray(e, b, &owner, NULL);
            if (actors_ray(e, b, &at) < 0 || (t >= 0 && t < at)) continue;   /* misses its shape, or a wall first */
            best = ang; bd[0] = v[0]; bd[1] = v[1]; bd[2] = v[2]; found = 1;
        }
    }
    if (getenv("XN_AIMLOG")) fprintf(stderr, "aim: %d robots, found %d, best %.3f\n", n, found, best);
    if (found) { d[0] = bd[0]; d[1] = bd[1]; d[2] = bd[2]; g_aim_assists++; }
    return found;
}

static int try_fire(int rec, float *cool) {
    const weapon_rec_t *w = &T_WEAPONS[rec];
    float o[3], d[3];
    if (*cool > 0) return 0;
    *cool = cooldown_of(rec);
    if (w->pool >= 0) {
        if (g_pl.pool[w->pool] < w->cost && !g_pl.god_ammo) { sound_play(w->dry_sound, NULL); return 0; }
        if (!g_pl.god_ammo) g_pl.pool[w->pool] -= w->cost;
        xn_rumble(0, 140, 0.1f);   /* a shot: a light pulse */
    }
    muzzle(rec, o); view_dir(d);
    if (g_aim_assist && T_AMMO[w->ammo].family != AMMO_GRAVITY) aim_assist(d);
    if (T_AMMO[w->ammo].family == AMMO_HITSCAN) { o[0] = g_cam.x; o[1] = g_cam.y; o[2] = g_cam.z; }
    else if (T_AMMO[w->ammo].family != AMMO_GRAVITY) {
        /* a straight shot leaves the barrel toward what lies under the crosshair, a robot included, as in DOS: along
           the view it passed beside a robot in the middle of the screen (skynet-sdl 1.9.16, their #92; 2026-12-09) */
        float e[3] = { g_cam.x, g_cam.y, g_cam.z }, b[3], t, at, p[3], len; int owner;
        b[0] = e[0] + d[0] * 8000.f; b[1] = e[1] + d[1] * 8000.f; b[2] = e[2] + d[2] * 8000.f;
        t = world_ray(e, b, &owner, NULL);
        if (actors_ray(e, b, &at) >= 0 && (t < 0 || at < t)) t = at;
        if (t < 0) t = 1.f;
        p[0] = e[0] + (b[0] - e[0]) * t - o[0]; p[1] = e[1] + (b[1] - e[1]) * t - o[1]; p[2] = e[2] + (b[2] - e[2]) * t - o[2];
        len = sqrtf(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]);
        if (len > 40.f) { d[0] = p[0] / len; d[1] = p[1] / len; d[2] = p[2] / len; }   /* not into a wall at the gun */
    }
    shoot(rec, o, d, 0);
    return 1;
}

static const float ANIM_FPS[14] = { 18, 16, 16, 16, 12, 8, 12, 13, 16, 16, 16, 16, 16, 4 };

void weapons_tick(const input_t *in, float dt) {
    int i;
    s_clock += dt;
    g_pl.cool -= dt; g_pl.cool2 -= dt;
    if (in->last_weapon) weapon_last();
    else {
        if (in->next_weapon) weapon_cycle(1);
        if (in->prev_weapon) weapon_cycle(-1);
    }
    if (in->next_thrown) thrown_cycle(1);
    if (g_pl.health > 0 && g_pl.mode == 0) {
        if (in->fire && g_pl.primary != 13 && try_fire(g_pl.primary, &g_pl.cool)) g_pl.anim_t = 0;
        if (in->throw_ && g_pl.owned[g_pl.thrown] && try_fire(g_pl.thrown, &g_pl.cool2)) g_pl.dip_t = 0;
    } else if (g_pl.health > 0) {
        /* a vehicle's guns: FIRE {24, 21}, THROW {25, 22} by mode (0x1257a4) */
        if (in->fire) try_fire(g_pl.mode == 4 ? 24 : 21, &g_pl.cool);
        if (in->throw_) try_fire(g_pl.mode == 4 ? 25 : 22, &g_pl.cool2);
    }
    /* the gun's fire animation: frames 0..n-1 once at the weapon's rate */
    if (g_pl.anim_t >= 0) {
        g_pl.anim_t += dt;
        if (g_pl.primary < 14 && g_pl.anim_t * ANIM_FPS[g_pl.primary] >= 8) g_pl.anim_t = -1;
    }
    if (g_pl.dip_t >= 0) { g_pl.dip_t += dt; if (g_pl.dip_t > 0.4f) g_pl.dip_t = -1; }
    /* the shots in flight */
    for (i = 0; i < MAX_SHOTS; i++) {
        shot_t *s = &s_shot[i];
        float a[3], b[3], t; int owner, face, actor; float at;
        if (!s->live) continue;
        s->life -= dt;
        if (s->life <= 0) {
            if (T_AMMO[s->ammo].damage < 0 || T_AMMO[s->ammo].family == AMMO_GRAVITY) impact(s->ammo, s->x, s->y, s->z, -1, s->from_enemy);
            s->live = 0; continue;
        }
        a[0] = s->x; a[1] = s->y; a[2] = s->z;
        s->vy -= s->gy * dt;
        b[0] = s->x + s->vx * dt; b[1] = s->y + s->vy * dt; b[2] = s->z + s->vz * dt;
        t = world_ray(a, b, &owner, &face);
        actor = actors_ray(a, b, &at);
        if (actor >= 0 && (t < 0 || at < t) && !s->from_enemy) {
            float p[3] = { a[0] + (b[0] - a[0]) * at, a[1] + (b[1] - a[1]) * at, a[2] + (b[2] - a[2]) * at };
            impact(s->ammo, p[0], p[1], p[2], -1, 0);
            actor_damage(actor, fabsf((float)T_AMMO[s->ammo].damage), 0);
            s->live = 0; continue;
        }
        if (s->from_enemy) {
            float px = g_cam.x - b[0], py = (g_cam.y - 35.f) - b[1], pz = g_cam.z - b[2];
            if (px * px + pz * pz < 30.f * 30.f && fabsf(py) < 50.f) {
                player_hit_from(s->x - s->vx, s->z - s->vz);   /* where the shot flew in from */
                player_damage(fabsf((float)T_AMMO[s->ammo].damage), 1);
                if (T_AMMO[s->ammo].damage < 0) blast(b[0], b[1], b[2], fabsf((float)T_AMMO[s->ammo].damage), 1);
                s->live = 0; continue;
            }
        }
        if (t >= 0) {
            float p[3] = { a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t };
            if ((T_AMMO[s->ammo].flags & 1) && s->bounce < 3) {   /* a bouncing grenade: back off and reflect */
                s->vx *= -0.4f; s->vz *= -0.4f; s->vy = fabsf(s->vy) * 0.4f; s->bounce++;
                continue;
            }
            impact(s->ammo, p[0], p[1] + 2.f, p[2], owner, s->from_enemy);
            s->live = 0; continue;
        }
        s->x = b[0]; s->y = b[1]; s->z = b[2];
    }
}

void weapons_draw(void) {
    int i;
    for (i = 0; i < MAX_SHOTS; i++) {
        const shot_t *s = &s_shot[i];
        const ammo_rec_t *a;
        if (!s->live) continue;
        a = &T_AMMO[s->ammo];
        if (a->model[0]) {
            char nm[16]; mesh_t *m; size_t k;
            for (k = 0; a->model[k] && a->model[k] != '.' && k < 15; k++) nm[k] = (char)(a->model[k] >= 'a' && a->model[k] <= 'z' ? a->model[k] - 32 : a->model[k]);
            nm[k] = 0;
            m = mesh_get(nm);
            if (m) {
                float R[9]; float yaw = atan2f(-s->vx, -s->vz);
                extern void rotation(int, int, int, float *);
                rotation((int)(yaw * 2048.f / (2.f * (float)M_PI)), 0, 0, R);
                r_mesh(m, R, s->x, s->y, s->z);
                continue;
            }
        }
        if (a->look > 0) { tex_t *t = tex_get(a->look >> 7, a->look & 0x7F); if (t) r_sprite(t, 0, s->x, s->y, s->z, 1.f); }
    }
    for (i = 0; i < MAX_FX; i++) {
        fx_t *f = &s_fx[i];
        int fr;
        if (!f->live) continue;
        fr = (int)((s_clock - f->t0) * f->fps);
        if (fr >= f->t->frames) { f->live = 0; continue; }
        r_sprite(f->t, fr, f->x, f->y, f->z, f->scale);
    }
}

void weapons_hud(hud_t *h) {
    h->vehicle = g_pl.mode != 0;
    if (g_pl.mode) {
        h->gun = g_pl.mode == 4 ? 24 : 21; h->gun_visible = 0; h->count = weapon_count(h->gun);
        h->thrown = g_pl.mode == 4 ? 25 : 22; h->thrown_count = weapon_count(h->thrown);
        h->health = g_pl.health / 1000.f; h->armour = g_pl.hull / (g_pl.mode == 8 ? 1500.f : 1000.f);
        return;
    }
    h->gun = g_pl.primary;
    h->gun_visible = g_pl.gun_visible && g_pl.mode == 0;
    h->gun_x = T_WEAPONS[g_pl.primary].viewx;
    h->gun_frame = 0;
    if (g_pl.anim_t >= 0 && g_pl.primary < 14) {
        h->gun_frame = (int)(g_pl.anim_t * ANIM_FPS[g_pl.primary]);
        { char nm[16]; cfa_t *c; snprintf(nm, sizeof nm, "WEAPON%02d.CFA", g_pl.primary); c = cfa_get(nm); if (c && h->gun_frame >= c->frames) h->gun_frame = 0; }
    }
    h->gun_dip = g_pl.dip_t >= 0 ? (int)(24.f * sinf(g_pl.dip_t / 0.4f * (float)M_PI)) : 0;
    h->count = weapon_count(g_pl.primary);
    h->thrown = g_pl.owned[g_pl.thrown] ? g_pl.thrown : -1;
    h->thrown_count = h->thrown >= 0 ? weapon_count(h->thrown) : -1;
    h->health = g_pl.health / 1000.f;
    h->armour = g_pl.armour;
}

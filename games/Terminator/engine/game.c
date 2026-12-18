/* xnengine game: a level (MAP + WLD), the soldier on foot (docs/game-logic/player-movement.md) and the view. */
#include "xn.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

camera_t g_cam;
map_t *g_map;
int g_mapnum;


/* the player: feet position, velocity */
static float s_px, s_py, s_pz, s_vy, s_vf, s_vs, s_eye = 75.f;
static int s_onground, s_fly;
static float s_dt;
static char s_status[160];

/* the body: spheres of radius 15 (DOS on-foot table 0x38df9), here centred 40, 60 and 80 above the feet: the
 * 25 units under the lowest are what a step may rise */
static const float BODY_H[3] = { 40.f, 60.f, 80.f };
#define BODY_R 15.f

void rotation(int yaw, int pitch, int roll, float R[9]) {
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

static void level_free(void) {
    world_free();
    map_free(g_map); g_map = NULL;
}

void player_place(float x, float eye_y, float z, float yaw) {
    int found, walk, owner; float f;
    s_px = x; s_py = eye_y - 75.f; s_pz = z;
    f = world_floor(s_px, s_pz, s_py - 200.f, s_py + 100.f, &found, &walk, &owner);
    if (found) s_py = f;
    g_cam.yaw = yaw; g_cam.pitch = 0;
    s_vy = s_vf = s_vs = 0; s_onground = 1;
}

/* the start: marker `set` (its Y + 0x10 is the eye), facing the nearest marker set + 1 (DOS PlrSetPosMarker) */
int player_start(int set) {
    int i, start = -1, face = -1; float best = 1e30f;
    for (i = 0; i < g_map->nent; i++) if (g_map->ent[i].variant == 3 && g_map->ent[i].marker == set) { start = i; break; }
    if (start < 0) return 0;
    {
        const ent_t *s = &g_map->ent[start];
        float yaw = 0;
        for (i = 0; i < g_map->nent; i++) {
            const ent_t *e = &g_map->ent[i];
            float dx, dz, d;
            if (e->variant != 3 || e->marker != set + 1) continue;
            dx = (float)(e->x - s->x); dz = (float)(e->z - s->z); d = dx * dx + dz * dz;
            if (d < best) { best = d; face = i; }
        }
        if (face >= 0) {
            float dx = (float)(g_map->ent[face].x - s->x), dz = (float)-(g_map->ent[face].z - s->z);
            yaw = atan2f(-dx, -dz);
        }
        player_place((float)s->x, (float)-(s->y + 16), (float)-s->z, yaw);
    }
    return 1;
}

int level_load(int mapnum, int set) {
    int i;
    level_free();
    g_map = map_load(mapnum);
    if (!g_map) { fprintf(stderr, "xn: no MAP.%03d\n", mapnum); return 0; }
    g_mapnum = mapnum;
    if (g_map->outdoor) {
        g_wld = wld_load(mapnum);
        if (!g_wld) fprintf(stderr, "xn: MAP.%03d is outdoor but has no WLD.%03d\n", mapnum, mapnum);
    }
    g_inst = calloc(g_map->nent, sizeof *g_inst);
    for (i = 0; i < g_map->nent; i++) {
        const ent_t *e = &g_map->ent[i];
        if (e->variant == 1 && e->name < g_map->nnames && g_map->names[e->name][0]) {
            inst_t *in = &g_inst[g_ninst];
            in->m = mesh_get(g_map->names[e->name]);
            if (!in->m) continue;
            rotation(e->yaw, e->pitch, e->roll, in->R);
            in->x = (float)e->x; in->y = (float)-e->y; in->z = (float)-e->z;
            in->ent = i;
            in->movable = rules_is_mover_act(e->act);
            g_ninst++;
        }
    }
    world_build();
    weapons_reset_level();
    actors_spawn(g_map);
    if (!player_start(set) && !player_start(0)) player_place(128 * 256.f, 3000.f, 128 * 256.f - 65536.f, 0);
    g_cam.x = s_px; g_cam.y = s_py + s_eye; g_cam.z = s_pz;
    /* the mission's vehicle on its start map only (vehicles.md) */
    vehicles_level(g_map);
    g_pl.mode = (g_mission.start_map == 0 || mapnum == g_mission.start_map) ? g_pl.vmode : 0;
    if (g_pl.mode) { vehicles_enter(g_pl.mode, s_px, s_py, s_pz, g_cam.yaw); vehicles_tick(&(input_t){ 0 }, 0.f); }
    else vehicles_leave();
    rules_level_start(mapnum);
    msg_clear();
    music_for_map(g_map);
    fprintf(stderr, "xn: MAP.%03d %s, %d entities, %d meshes, player at (%.0f, %.0f, %.0f)\n", mapnum,
            g_map->outdoor ? "outdoor" : "indoor", g_map->nent, g_ninst, s_px, s_py, s_pz);
    return 1;
}

int game_init(const char *datadir, int game, int mapnum) {
    snprintf(g_datadir, sizeof g_datadir, "%s", datadir);
    g_game = game;
    if (!load_palette()) { fprintf(stderr, "xn: no palette in %s\n", datadir); return 0; }
    r_init();
    weapons_new_game();
    mission_begin(mapnum);
    rules_new_mission();
    return level_load(mapnum, 0);
}

static float approach(float v, float target, float step) {
    if (v < target) return v + step > target ? target : v + step;
    return v - step < target ? target : v - step;
}

/* a horizontal move of the feet to (nx, nz): refused when the floor there rises more than 25 or rises at all on a
 * slope that is not walkable; then pushed out of the walls */
static int try_move(float nx, float nz) {
    int found, walk, owner;
    if (!border_ok(nx, nz)) return 0;
    float f = world_floor(nx, nz, s_py - 80.f, s_py + 25.f, &found, &walk, &owner);
    if (found && f > s_py + 0.5f && !walk && s_onground) return 0;
    {
        float x = nx, z = nz;
        world_push(&x, s_py, &z, BODY_R, BODY_H, 3, NULL);
        actors_push(&x, s_py, &z, s_dt);
        /* the push may not carry the body onto a step it could not climb */
        f = world_floor(x, z, s_py - 80.f, s_py + 25.f, &found, &walk, &owner);
        if (found && f > s_py + 0.5f && !walk && s_onground) return 0;
        s_px = x; s_pz = z;
    }
    return 1;
}

void game_tick(const input_t *in, float dt) {
    if (g_hit_t > 0) g_hit_t -= dt;   /* the damage direction marker (xn_hitdir.py) */
    float fwd_cap = in->run ? 400.f : 250.f, back_cap = 250.f, str_cap = in->run ? 310.f : 210.f;
    float tf = in->fwd > 0 ? in->fwd * fwd_cap : in->fwd * back_cap, ts = in->strafe * str_cap;
    float sy, cy, dx, dz, eye_target;
    int found, walk, owner, steps, k;
    if (dt > 0.1f) dt = 0.1f;
    s_dt = dt;
    if (!vehicles_mode()) {
        g_cam.yaw += in->turn * 3.0f * dt;
        g_cam.pitch += in->look * (float)M_PI * dt;
        if (g_cam.pitch > 1.178f) g_cam.pitch = 1.178f;
        if (g_cam.pitch < -1.178f) g_cam.pitch = -1.178f;
    }
    s_vf = approach(s_vf, tf, 1500.f * dt);
    s_vs = approach(s_vs, ts, 1500.f * dt);
    sy = sinf(g_cam.yaw); cy = cosf(g_cam.yaw);
    dx = (-sy * s_vf + cy * s_vs) * dt;
    dz = (-cy * s_vf - sy * s_vs) * dt;
    if (vehicles_mode()) {
        vehicles_tick(in, dt);
        vehicles_pos(&s_px, &s_py, &s_pz);
        s_onground = 1;
    } else if (s_fly) {
        s_px += dx; s_pz += dz;
        s_py += ((in->jump ? 400.f : 0) - (in->crouch ? 400.f : 0)) * dt;
    } else {
        /* the move in steps of at most 8 units, each refused or slid on its own */
        steps = (int)(sqrtf(dx * dx + dz * dz) / 8.f) + 1;
        for (k = 0; k < steps; k++) {
            float sx = dx / steps, sz = dz / steps;
            if (!try_move(s_px + sx, s_pz + sz)) {
                /* slide along the axes */
                if (!try_move(s_px + sx, s_pz)) try_move(s_px, s_pz + sz);
            }
        }
        {   /* QOL.txt input buffering and coyote time (xn_more.py, 2026-12-16): a jump pressed within 0.12 s before
             * the landing happens at the landing; for 0.12 s after walking off an edge a jump still starts */
            static float coyote, buffered; static int was_down;
            int jump = in->jump, fired = 0;
            /* a test on the hardware (XN_JUMPTEST=1, QOL.txt C11): the game presses jump by itself and the log says
             * what happened, timed by the game's own clock as it runs there. 1: a jump, its time in the air.
             * 2: a jump, and jump pressed again 0.08 s before the landing: it must happen at the landing (the 0.12 s
             * buffer). 3: the same pressed 0.25 s before the landing: it must not. Each starts after a second on
             * the ground. */
            static int jt = -1, jt_step, jt_pressed, jt_landed; static float jt_t, jt_air, jt_since_land;
            if (jt < 0) jt = getenv("XN_JUMPTEST") ? 1 : 0;
            if (jt && jt_step < 7) {
                jump = 0;
                jt_t += dt;
                switch (jt_step) {
                case 0: case 2: case 4:   /* a second on the ground, then the jump */
                    if (!s_onground) jt_t = 0;
                    else if (jt_t >= 1.f) { jump = 1; jt_t = 0; jt_pressed = 0; jt_landed = 0; jt_since_land = 0; jt_step++; }
                    break;
                case 1:   /* the time in the air */
                    if (s_onground && jt_t > 0.05f) { jt_air = jt_t; fprintf(stderr, "xn: jump test: %.3f s in the air\n", jt_air); jt_t = 0; jt_step++; }
                    break;
                case 3: case 5: {   /* the second press before the landing, and what follows it */
                    float lead = jt_step == 3 ? 0.08f : 0.25f;
                    if (!jt_pressed && jt_t >= jt_air - lead) { jump = 1; jt_pressed = 1; }
                    if (!jt_landed && s_onground && jt_t > 0.05f) jt_landed = 1;
                    if (jt_landed) jt_since_land += dt;
                    if (jt_landed && jt_since_land >= 0.3f) {
                        fprintf(stderr, "xn: jump test: jump pressed %.2f s before the landing: %s\n", lead,
                                jt_step == 3 ? "NOT jumped at the landing (the buffer failed)" : "not jumped, as it should (outside the 0.12 s buffer)");
                        jt_t = 0; jt_step++;
                    }
                    break; }
                default: break;
                }
                if (jt_step == 6) { fprintf(stderr, "xn: jump test done\n"); jt_step = 7; }
            }
            if (jump && !was_down) buffered = 0.12f; else if (buffered > 0) buffered -= dt;
            was_down = jump;
            if (s_onground) coyote = 0.12f; else if (coyote > 0) coyote -= dt;
            if ((s_onground && (jump || buffered > 0)) || (!s_onground && coyote > 0 && s_vy <= 0 && jump)) {
                s_vy = 177.f; s_onground = 0; coyote = 0; buffered = 0; fired = 1;
            }
            if (jt && fired && (jt_step == 3 || jt_step == 5) && jt_pressed && jt_t > 0.05f) {
                /* a jump after the second press: at the landing, from the buffer */
                fprintf(stderr, "xn: jump test: jump pressed %.2f s before the landing: %s\n", jt_step == 3 ? 0.08f : 0.25f,
                        jt_step == 3 ? "jumped at the landing (buffered)" : "JUMPED (it should not: outside the buffer)");
                jt_t = 0; jt_step++;
            }
        }
        s_vy -= 392.f * dt;
        {
            float f = world_floor(s_px, s_pz, -1e6f, s_py + 25.f, &found, &walk, &owner);
            float ny = s_py + s_vy * dt;
            if (found && ny <= f) { s_py = f; s_vy = 0; s_onground = 1; }
            else if (found && s_onground && s_vy <= 0 && s_py - f <= 25.f) { s_py = f; s_vy = 0; }
            else { s_py = ny; s_onground = 0; }
            if (s_py < -20000.f) s_py = -20000.f;
        }
    }
    eye_target = in->crouch && !s_fly ? 35.f : 75.f;
    s_eye = approach(s_eye, eye_target, 400.f * dt);
    if (!vehicles_mode()) { g_cam.x = s_px; g_cam.y = s_py + s_eye; g_cam.z = s_pz; }
    weapons_tick(in, dt);
    actors_tick(dt);
    {
        int f2, w2, own = -1;
        float fl = world_floor(s_px, s_pz, s_py - 2.f, s_py + 2.f, &f2, &w2, &own);
        (void)fl;
        rules_tick(in, dt, f2 && s_onground ? own : -1);
    }
    {
        int nm, ns;
        if (rules_pending_exit(&nm, &ns)) {
            int from = g_mapnum;
            rules_level_end(from);
            if (!level_load(nm, ns)) level_load(from, 0);
            return;
        }
    }
    snprintf(s_status, sizeof s_status, "MAP.%03d x %.0f y %.0f z %.0f yaw %.0f hp %.0f robots %d", g_mapnum, s_px, s_py, -s_pz,
             fmodf(g_cam.yaw * 180.f / (float)M_PI + 3600.f, 360.f), g_pl.health, actors_count_alive());
}

void game_set_fly(int on) { s_fly = on; }

static void automap_draw(void);   /* (xn_automap.py; below) */
void game_draw(void) {
    int i;
    r_begin(&g_cam, g_map && g_map->outdoor ? 0x11 : 0);
    if (g_wld) r_terrain(g_wld);
    for (i = 0; i < g_ninst; i++) if (!g_inst[i].hidden) r_mesh(g_inst[i].m, g_inst[i].R, g_inst[i].x, g_inst[i].y, g_inst[i].z);
    rules_draw();
    actors_draw();
    weapons_draw();
    vehicles_draw();
    if (g_map && g_map->outdoor) r_stars();
    {
        hud_t h;
        memset(&h, 0, sizeof h);
        h.panel = 1; h.crosshair = g_crosshair;
        h.bearing = -g_cam.yaw;
        weapons_hud(&h);
        msg_hud(&h);
        hud_draw(&h);
        /* QOL.txt damage direction (xn_hitdir.py): a red marker on a ring around the middle of the view (320x160)
         * points to where the last hit came from, for a second; XN_HITDIR=0 turns it off */
        if (g_hit_t > 0) {
            static int red = -1, on = -1;
            if (on < 0) { const char *e = getenv("XN_HITDIR"); on = !(e && e[0] == '0'); }
            if (red < 0) {
                int k, best = 1 << 30;
                for (k = 0; k < 256; k++) {
                    int r = (int)((g_pal[k] >> 16) & 255), g = (int)((g_pal[k] >> 8) & 255), b = (int)(g_pal[k] & 255);
                    int dd = (255 - r) * (255 - r) + g * g + b * b;
                    if (dd < best) { best = dd; red = k; }
                }
            }
            if (on) {
                int cx = 160 + (int)(sinf(g_hit_angle) * 90.f), cy = 80 - (int)(cosf(g_hit_angle) * 55.f), x, y;
                for (y = -4; y <= 4; y++) for (x = -4; x <= 4; x++) {
                    int px = cx + x, py = cy + y;
                    if (abs(x) + abs(y) <= 4 && px >= 0 && px < SCR_W && py >= 0 && py < 160) g_fb[py * SCR_W + px] = (uint8_t)red;
                }
            }
        }
        if (g_automap) automap_draw();
        msg_draw_status();
    }
}

const char *game_status(void) { return s_status; }

/* ------------------------------------------------------------------ the automap (QOL.txt, xn_automap.py 2026-12-17)
 * Top-down over the view (320x160): north up, the player in the middle. Every face that stands upright (a wall, a
 * fence, the side of a rock or a wreck) of the objects within reach is drawn as its outline seen from above, so
 * buildings show as their floor plans; an object with a gate's action is drawn in the brightest colour. The
 * ground itself is not drawn. */
int g_automap;
int g_crosshair = 1;   /* the Options page's CROSSHAIR row (xn_opts2.py) */
static void am_line(int x0, int y0, int x1, int y1, uint8_t c) {
    int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy, n = 0;
    if ((x0 < 0 && x1 < 0) || (x0 >= SCR_W && x1 >= SCR_W) || (y0 < 0 && y1 < 0) || (y0 >= 160 && y1 >= 160)) return;
    for (;;) {
        if (x0 >= 0 && x0 < SCR_W && y0 >= 0 && y0 < 160) g_fb[y0 * SCR_W + x0] = c;
        if ((x0 == x1 && y0 == y1) || ++n > 700) break;
        { int e2 = 2 * e; if (e2 >= dy) { e += dy; x0 += sx; } if (e2 <= dx) { e += dx; y0 += sy; } }
    }
}
static int am_colour(int r, int g, int b) {
    int k, best = 1 << 30, at = 0;
    for (k = 0; k < 256; k++) {
        int dr = (int)((g_pal[k] >> 16) & 255) - r, dg = (int)((g_pal[k] >> 8) & 255) - g, db = (int)(g_pal[k] & 255) - b;
        int dd = dr * dr + dg * dg + db * db;
        if (dd < best) { best = dd; at = k; }
    }
    return at;
}
static void automap_draw(void) {
    static uint32_t pal0 = 1; static int black, green, bright, red;
    const float reach = 3000.f, s = 78.f / reach;
    int i, x, y;
    if (pal0 != g_pal[1] + g_pal[200]) {   /* the palette changed: the colours again */
        pal0 = g_pal[1] + g_pal[200];
        black = am_colour(0, 0, 0); green = am_colour(40, 200, 60); bright = am_colour(255, 255, 160); red = am_colour(255, 0, 0);
    }
    for (y = 0; y < 160; y++) for (x = 0; x < SCR_W; x++) g_fb[y * SCR_W + x] = (uint8_t)black;   /* a plain black ground (a one-pixel checkerboard to dim the view shimmers on a CRT) */
    for (i = 0; i < g_ninst; i++) {
        const inst_t *in = &g_inst[i];
        const mesh_t *m = in->m;
        int f, gate;
        if (in->hidden || !m || !in->wv || !in->fn) continue;
        if (fabsf(in->cx - g_cam.x) > reach + in->rad || fabsf(in->cz - g_cam.z) > reach * 160.f / 320.f * 2.f + in->rad) continue;
        gate = g_map && in->ent >= 0 && in->ent < g_map->nent && g_map->ent[in->ent].act == 0xEF;
        for (f = 0; f < m->nf; f++) {
            const face_t *fc = &m->f[f];
            int k;
            if (fabsf(in->fn[f * 4 + 1]) > 0.5f || fc->n < 2) continue;   /* floors, roofs and slopes are left out */
            for (k = 0; k < fc->n; k++) {
                const float *a = &in->wv[m->idx[fc->first + k] * 3], *b = &in->wv[m->idx[fc->first + (k + 1) % fc->n] * 3];
                int ax = 160 + (int)((a[0] - g_cam.x) * s), ay = 80 + (int)((a[2] - g_cam.z) * s);
                int bx = 160 + (int)((b[0] - g_cam.x) * s), by = 80 + (int)((b[2] - g_cam.z) * s);
                if (ax == bx && ay == by) continue;   /* an upright edge: a point */
                am_line(ax, ay, bx, by, (uint8_t)(gate ? bright : green));
            }
        }
    }
    {   /* the player: an arrow along the view (yaw 0 looks north, up the screen; positive turns left) */
        float fx = -sinf(g_cam.yaw), fy = -cosf(g_cam.yaw);
        int tx = 160 + (int)(fx * 9.f), ty = 80 + (int)(fy * 9.f);
        int lx = 160 + (int)((-fx - fy * .7f) * 6.f), ly = 80 + (int)((-fy + fx * .7f) * 6.f);
        int rx = 160 + (int)((-fx + fy * .7f) * 6.f), ry = 80 + (int)((-fy - fx * .7f) * 6.f);
        am_line(tx, ty, lx, ly, (uint8_t)red); am_line(tx, ty, rx, ry, (uint8_t)red); am_line(lx, ly, rx, ry, (uint8_t)red);
        am_line(160, 80, tx, ty, (uint8_t)red);
    }
    am_line(304, 14, 304, 4, (uint8_t)bright); am_line(304, 4, 301, 8, (uint8_t)bright); am_line(304, 4, 307, 8, (uint8_t)bright);   /* north */
}

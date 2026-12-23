/* Alien Syndrome on the Pinedra GPU core: an autopilot for tests (AS_AUTOPILOT=1). Part of as_view.c.
 *
 * It plays player 1 through the game's own rules with the pad it fills in: in the menus and scenes it presses
 * OK or Start; in a stage it walks to the nearest prisoner still held until the quota is met and then to the
 * exit, by a breadth-first search over the floor in cells of 100 (walls block, doors do not: they open); it
 * fires at the nearest enemy; in a boss room it stays where it starts and fires at the nearest part.
 * It is a test tool, not part of the game: with AS_GOD=1 it shows that every stage can be walked from its start
 * to its exit and every boss room cleared, from the title to the staff roll, in one run.
 */
#define AG 256                                  /* the grid: AG x AG cells of ACELL, the world's middle at its middle */
#define ACELL 50.0f
static int auto_dodge;                           /* AS_AUTODODGE: it moves in the boss rooms too (1: out of the way of what is coming, 2: in circles) */
static int auto_stage = -1, auto_room = -1, auto_stuck, auto_wander;
static uint8_t auto_floor[AG * AG], auto_edge[AG * AG][2];     /* 0 not known, 1 yes, 2 no; edges: to +x, to +z */
static int32_t auto_from[AG * AG];
static float auto_last[3];
static int auto_skip[MAXITEM], auto_goal_item, auto_mark_t;     /* prisoners given up on for a while; the one headed for */
static int auto_log_t, auto_trace = -1;

static void auto_center(int c, float *p) { p[0] = ((float)(c % AG) - AG / 2 + 0.5f) * ACELL; p[1] = 100; p[2] = ((float)(c / AG) - AG / 2 + 0.5f) * ACELL; }
static int auto_cell(const float *p)
{
    int x = (int)floorf(p[0] / ACELL) + AG / 2, z = (int)floorf(p[2] / ACELL) + AG / 2;
    if (x < 0) x = 0; if (x >= AG) x = AG - 1;
    if (z < 0) z = 0; if (z >= AG) z = AG - 1;
    return z * AG + x;
}

static int auto_is_floor(int c)
{
    if (!auto_floor[c]) { float p[3]; auto_center(c, p); auto_floor[c] = over_floor(p) ? 1 : 2; }
    return auto_floor[c] == 1;
}

/* can one walk from cell a to its neighbor b (b = a + 1 or a + AG)? Doors are left out: they open. */
static int auto_open(int a, int dir)
{
    if (!auto_edge[a][dir]) {
        float p[3], q[3];
        uint32_t keep = ndyn;
        auto_center(a, p); auto_center(a + (dir ? AG : 1), q);
        ndyn = 0;
        auto_edge[a][dir] = seg_hits_walls(p, q, NULL) < 0 ? 1 : 2;
        ndyn = keep;
    }
    return auto_edge[a][dir] == 1;
}

/* the next cell on the shortest way from `from` to `to` (or -1), a few cells ahead */
static int auto_path_search(int from, int to);
static int auto_cache_off = -1, auto_path_key[2] = { -1, -1 }, auto_path_val, auto_flood_key = -1;
/* The searches depend only on the room's fixed floor and walls, so their results are kept while the same cells are
 * asked for (on the MiSTer a search every game step took 6 to 9 ms, which bent every frame rate measured with the
 * autopilot). AS_AUTONOCACHE=1: a search every step, as before. Forgotten with the floor notes on a room change. */
static int auto_path(int from, int to)
{
    if (auto_cache_off < 0) auto_cache_off = getenv("AS_AUTONOCACHE") != NULL;
    if (!auto_cache_off && from == auto_path_key[0] && to == auto_path_key[1]) return auto_path_val;
    auto_path_val = auto_path_search(from, to);
    auto_path_key[0] = from; auto_path_key[1] = to;
    return auto_path_val;
}
static int auto_path_search(int from, int to)
{
    static int32_t queue[AG * AG];
    int head = 0, tail = 0, c, k;
    if (!auto_is_floor(to)) return -1;
    for (c = 0; c < AG * AG; c++) auto_from[c] = -1;
    auto_from[to] = to;                         /* searched backward: every cell learns its next step toward the goal */
    queue[tail++] = to;
    while (head < tail) {
        int x, z;
        c = queue[head++];
        if (c == from) break;
        x = c % AG; z = c / AG;
        for (k = 0; k < 4; k++) {
            int n = k == 0 ? c + 1 : k == 1 ? c - 1 : k == 2 ? c + AG : c - AG, ok;
            if ((k == 0 && x == AG - 1) || (k == 1 && x == 0) || (k == 2 && z == AG - 1) || (k == 3 && z == 0)) continue;
            if (auto_from[n] >= 0 || !auto_is_floor(n)) continue;
            ok = k == 0 ? auto_open(c, 0) : k == 1 ? auto_open(n, 0) : k == 2 ? auto_open(c, 1) : auto_open(n, 1);
            if (!ok) continue;
            auto_from[n] = c;
            queue[tail++] = n;
        }
    }
    if (auto_from[from] < 0) return -1;
    /* up to four cells ahead, but only as far as the straight line there stays over the floor (no corner is cut
     * across a pit) */
    {
        int step[5], n = 0, j;
        float a[3], b[3];
        c = from;
        for (k = 0; k < 4 && auto_from[c] != c; k++) { c = auto_from[c]; step[n++] = c; }
        auto_center(from, a);
        for (k = n - 1; k > 0; k--) {
            int ok = 1;
            auto_center(step[k], b);
            for (j = 1; j < 8 && ok; j++) {
                float q[3] = { a[0] + (b[0] - a[0]) * (float)j / 8.0f, 100, a[2] + (b[2] - a[2]) * (float)j / 8.0f };
                ok = over_floor(q);
            }
            if (ok) return step[k];
        }
        return n ? step[0] : from;
    }
}

/* is there floor all the way along a step from p in direction (mx, mz)? (a pit's corner can lie between the
 * player and a far point that is over the floor again) */
static float auto_look = 130;                    /* how far ahead a step is checked: no farther than the point walked to */
static int auto_step_ok(const float *p, float mx, float mz)
{
    static const float at[5] = { 8, 16, 40, 80, 130 };
    int k;
    for (k = 0; k < 5; k++) {
        float s = at[k] < auto_look ? at[k] : auto_look, q[3] = { p[0] + mx * s, 100, p[2] + mz * s };
        if (!over_floor(q)) return 0;
    }
    return 1;
}

/* how many cells it is to walk from `from` to every cell (-1: no way) */
static int32_t auto_dist[AG * AG];
static void auto_flood(int from)
{
    static int32_t queue[AG * AG];
    int head = 0, tail = 0, c, k;
    if (auto_cache_off < 0) auto_cache_off = getenv("AS_AUTONOCACHE") != NULL;
    if (!auto_cache_off && from == auto_flood_key) return;
    auto_flood_key = from;
    for (c = 0; c < AG * AG; c++) auto_dist[c] = -1;
    if (!auto_is_floor(from)) return;
    auto_dist[from] = 0;
    queue[tail++] = from;
    while (head < tail) {
        int x, z;
        c = queue[head++];
        x = c % AG; z = c / AG;
        for (k = 0; k < 4; k++) {
            int n = k == 0 ? c + 1 : k == 1 ? c - 1 : k == 2 ? c + AG : c - AG, ok;
            if ((k == 0 && x == AG - 1) || (k == 1 && x == 0) || (k == 2 && z == AG - 1) || (k == 3 && z == 0)) continue;
            if (auto_dist[n] >= 0 || !auto_is_floor(n)) continue;
            ok = k == 0 ? auto_open(c, 0) : k == 1 ? auto_open(n, 0) : k == 2 ? auto_open(c, 1) : auto_open(n, 1);
            if (!ok) continue;
            auto_dist[n] = auto_dist[c] + 1;
            queue[tail++] = n;
        }
    }
}

/* The boss rooms' dodge (AS_AUTODODGE=1): how dangerous it is to stand at q in the next half second or so. What it
 * looks at is what a player sees coming: the lines of the enemy shots in the air (the stage 4 boss's machine gun
 * bolts), every living enemy part's body, and in stage 4's room the wide laser's line from the moment it starts to
 * charge (the boss's facing shows where it will be), the homing beams and the spark bomb with its blast. */
static float auto_danger(const float *q)
{
    float d = 0, c[3] = { q[0], PRADIUS, q[2] };
    int i;
    for (i = 0; i < MAXESHOT; i++)
        if (eshot[i].on) {
            const EShot *s = &eshot[i];
            float reach = s->speed * 45 + (s->dash ? 256 : 0), a[3] = { s->pos[0], PRADIUS, s->pos[2] };
            float b[3] = { s->pos[0] + s->dir[0] * reach, PRADIUS, s->pos[2] + s->dir[2] * reach }, m = seg_point_dist(a, b, c);
            if (m < 230) d += (230 - m) * 4;
        }
    for (i = 0; i < MAXENEMY; i++) {
        const Enemy *e = &enemy[i];
        float dx, dz, m;
        if (e->state != EN_ALIVE || !e->active) continue;
        dx = e->pos[0] - q[0]; dz = e->pos[2] - q[2]; m = sqrtf(dx * dx + dz * dz) - e->radius;
        if (m < 260) d += (260 - m) * 3;
    }
    if (stage == 3 && b3_on && !b3_dead && !no_enemy) {
        if (b3_state == B3_LASER && b3_laser_frame >= frame_no - 1 && b3_laser_t < 180) {
            float a[3] = { b3_muzzle[0], PRADIUS, b3_muzzle[2] }, b[3] = { b3_end[0], PRADIUS, b3_end[2] }, m = seg_point_dist(a, b, c);
            if (m < 560) d += (560 - m) * 12;
        }
        for (i = 0; i < 6; i++)
            if (b3_beam[i].on) {
                float dx = b3_beam[i].pos[0] - q[0], dz = b3_beam[i].pos[2] - q[2], m = sqrtf(dx * dx + dz * dz);
                if (m < 380) d += (380 - m) * 3;
            }
        if (b3_bomb.state) {
            float dx = b3_bomb.pos[0] - q[0], dz = b3_bomb.pos[2] - q[2], m = sqrtf(dx * dx + dz * dz);
            float r = b3_bomb.state == 1 ? 520 : 67.5f + (477.0f - 67.5f) * b3_bomb.timer / 120.0f + 120;
            if (m < r) d += (r - m) * 6;
        }
    }
    if (stage == 4 && b4_on && !b4_dead && !no_enemy) {     /* stage 5's room: the flame's puffs, the fireballs where they will be, the worms' swipes */
        for (i = 0; i < MAXFIRE; i++)
            if (b4_fire[i].on) {
                const Fire *f = &b4_fire[i];
                float reach = f->kind ? 91.5f : 0.5f * PRADIUS + 0.4f * f->size * (1.0f - f->age / f->life), m;
                float a[3] = { f->pos[0], PRADIUS, f->pos[2] }, b[3] = { f->pos[0] + f->dir[0] * f->speed * 30, PRADIUS, f->pos[2] + f->dir[2] * f->speed * 30 };
                m = seg_point_dist(a, b, c) - reach;
                if (m < 170) d += (170 - m) * 4;
            }
        for (i = 0; i < 10; i++)
            if (b4worm[i] && b4worm[i]->state == EN_ALIVE && worm_state[i] != H_HIDDEN && worm_state[i] != H_DEAD) {
                float dx = b4worm[i]->pos[0] - q[0], dz = b4worm[i]->pos[2] - q[2], m = sqrtf(dx * dx + dz * dz);
                if (m < 420) d += (420 - m) * 4;
            }
    }
    return d;
}

static void autopilot(void)
{
    Pad *in = &pad[0];
    const Player *p = &pl[0];
    float goal[3] = { 0, 0, 0 }, best = 1e30f, d[3];
    int have = 0, i, next;
    memset(in, 0, sizeof *in);
    if (auto_trace < 0) auto_trace = getenv("AS_AUTOLOG") != NULL;
    if (stage != auto_stage || room != auto_room) { memset(auto_skip, 0, sizeof auto_skip); memset(auto_floor, 0, sizeof auto_floor); memset(auto_edge, 0, sizeof auto_edge); auto_path_key[0] = auto_flood_key = -1; auto_stage = stage; auto_room = room; }
    if (++auto_log_t % 600 == 0)
        printf("as_view: autopilot: frame %d stage %d room %d state %d demo %d, at %.0f %.0f, rescued %d of %d, score %d, lives %d\n", frame_no, stage + 1, room,
            gstate, demo, p->pos[0], p->pos[2], pl[0].prisoners, quota, p->score, p->lives);
    /* menus, scenes, result and continue screens: a press every half second */
    if (gstate != GS_PLAY || demo || paused) { if ((frame_no % 30) < 3) in->a = 1; if ((frame_no % 60) >= 30 && (frame_no % 60) < 33 && (demo == 4 || demo == 5 || demo == 8)) in->start = 1; return; }
    if (!p->active || (p->flags & (PF_EXITED | PF_OUT | PF_DEAD | PF_FALL))) return;
    /* fire at the nearest enemy */
    for (i = 0; i < MAXENEMY; i++) {
        const Enemy *e = &enemy[i];
        float dx, dz, dd;
        if (e->state != EN_ALIVE || !e->active || e->hp <= 0) continue;
        dx = e->pos[0] - p->pos[0]; dz = e->pos[2] - p->pos[2]; dd = dx * dx + dz * dz;
        if (dd < best) { best = dd; d[0] = dx; d[2] = dz; }
    }
    if (best < 1400.0f * 1400.0f) { float l = sqrtf(best); if (l > 1) { in->fx = d[0] / l; in->fz = d[2] / l; } }
    if (room == 1 || boss_only) {
        /* a boss room: fire at the nearest part (never at nothing for long). With AS_AUTODODGE it also keeps
         * moving: around the nearest part at a distance, the other way round every few seconds or when it stops */
        static int turn = 1, still;
        static float was[3];
        float aim[3] = { 0, 0, -1 };
        if (best < 1e29f) { float l = sqrtf(best); aim[0] = d[0] / (l > 1 ? l : 1); aim[2] = d[2] / (l > 1 ? l : 1); in->fx = aim[0]; in->fz = aim[2]; }
        else { in->fx = 0; in->fz = -1; }
        if (auto_dodge == 1) {
            /* The dodge: of standing and a step in each of eight directions it takes the one that is least dangerous
               (auto_danger at the step's end and halfway), over the floor with no wall in the way, and nearest to the
               distance it keeps from the nearest part (AS_AUTODIST, 650); the direction it is already walking in is
               preferred a little, so that it does not dither. It keeps firing at the nearest part all the while. */
            static int last = 8;
            float l = best < 1e29f ? sqrtf(best) : 0, keep = getenv("AS_AUTODIST") ? (float)atof(getenv("AS_AUTODIST")) : 650, bs = 1e30f;
            float tgt[3] = { p->pos[0] + (best < 1e29f ? d[0] : 0), 0, p->pos[2] + (best < 1e29f ? d[2] : 0) };
            int k, pick = 8;
            for (k = 0; k < 9; k++) {
                float a = (float)k * (PI / 4), dir[2] = { k < 8 ? sinf(a) : 0, k < 8 ? cosf(a) : 0 };
                float q[3] = { p->pos[0] + dir[0] * 150, 100, p->pos[2] + dir[1] * 150 }, h[3] = { p->pos[0] + dir[0] * 75, 100, p->pos[2] + dir[1] * 75 };
                float from[3] = { p->pos[0], 100, p->pos[2] }, sc, dq;
                if (k < 8 && (!over_floor(q) || !over_floor(h) || seg_hits_walls(from, q, NULL) >= 0)) continue;
                dq = best < 1e29f ? sqrtf((tgt[0] - q[0]) * (tgt[0] - q[0]) + (tgt[2] - q[2]) * (tgt[2] - q[2])) : keep;
                sc = auto_danger(q) + 0.5f * auto_danger(h) + fabsf(dq - keep) * 0.2f + (k == last ? 0.0f : 12.0f);
                if (sc < bs) { bs = sc; pick = k; }
            }
            last = pick;
            if (pick < 8) { in->mx = sinf((float)pick * (PI / 4)); in->mz = cosf((float)pick * (PI / 4)); }
            (void)l; (void)turn; (void)still; (void)was;
        } else if (auto_dodge) {                    /* AS_AUTODODGE=2: the plain circling it had before */
            float l = best < 1e29f ? sqrtf(best) : 0, keep = getenv("AS_AUTODIST") ? (float)atof(getenv("AS_AUTODIST")) : 650, radial = l > keep + 150 ? 0.6f : l < keep - 150 ? -0.8f : 0;
            if (fabsf(p->pos[0] - was[0]) + fabsf(p->pos[2] - was[2]) < 2.0f) still++; else still = 0;
            memcpy(was, p->pos, 12);
            if (still > 20 || frame_no % 400 == 0) { turn = -turn; still = 0; }
            in->mx = -aim[2] * (float)turn + aim[0] * radial; in->mz = aim[0] * (float)turn + aim[2] * radial;
            l = sqrtf(in->mx * in->mx + in->mz * in->mz);
            if (l > 0.01f) { in->mx /= l; in->mz /= l; }
        }
        return;
    }
    /* where to: the nearest prisoner still held, or the exit once the quota is met */
    if (quota_met) {
        for (i = 0; i < ntrig; i++)
            if (trig[i].id == 4) {
                /* The exit takes the player as soon as he is inside its box, so the goal is the cell of the box
                   with the shortest walk, not the box's middle: in stage 3 the middle lies behind a wall across the
                   exit passage (the search found no way there and the autopilot stood at the nearest pit's edge
                   for good: the flow check's "stage 3 stays in the stage"). The middle only when no cell is reached. */
                float x0 = trig[i].mn[0] < trig[i].mx[0] ? trig[i].mn[0] : trig[i].mx[0], x1 = trig[i].mn[0] < trig[i].mx[0] ? trig[i].mx[0] : trig[i].mn[0];
                float z0 = trig[i].mn[2] < trig[i].mx[2] ? trig[i].mn[2] : trig[i].mx[2], z1 = trig[i].mn[2] < trig[i].mx[2] ? trig[i].mx[2] : trig[i].mn[2];
                int cx, cz, bd = 0x7FFFFFFF, tier, found = 0;
                goal[0] = (x0 + x1) * 0.5f; goal[2] = (z0 + z1) * 0.5f; have = 1;
                auto_flood(auto_cell(p->pos));
                /* Stage 2's floor ends 60 inside its exit box (z -3,860; the box -4,000 to -3,800), so the only cells of
                   the box with floor have their middles 25 from its edge: "well inside" by 30 found none, the goal fell
                   back to the box's middle, which has no floor, the search gave no way, and the autopilot walked straight
                   at it from wherever the tenth prisoner was (it stood against the wall at z -1,665 for good, on the
                   MiSTer and on the PC). So: a cell well inside the box, else any cell whose middle is in the box, else
                   the reached cell nearest to the box. */
                for (tier = 0; tier < 3 && !found; tier++) {
                    float m = tier == 0 ? 30.0f : 1.0f, bn = 1e30f;
                    for (cz = 0; cz < AG; cz++)
                        for (cx = 0; cx < AG; cx++) {
                            float c[3], ox, oz, near;
                            int dd = auto_dist[cz * AG + cx];
                            if (dd < 0) continue;
                            auto_center(cz * AG + cx, c);
                            if (tier < 2) {
                                if (dd >= bd || c[0] < x0 + m || c[0] > x1 - m || c[2] < z0 + m || c[2] > z1 - m) continue;
                                bd = dd;
                            } else {
                                ox = c[0] < x0 ? x0 - c[0] : c[0] > x1 ? c[0] - x1 : 0; oz = c[2] < z0 ? z0 - c[2] : c[2] > z1 ? c[2] - z1 : 0;
                                near = ox * ox + oz * oz;
                                if (near > bn || (near == bn && dd >= bd)) continue;
                                bn = near; bd = dd;
                            }
                            goal[0] = c[0]; goal[2] = c[2]; found = 1;
                        }
                }
                break;
            }
    } else {
        /* the prisoner with the shortest walk (not the nearest as the crow flies: that one may be behind a wall) */
        int bd = 0x7FFFFFFF;
        auto_flood(auto_cell(p->pos));
        for (i = 0; i < nitem; i++) {
            int dd;
            if (item[i].type < 9 || item[i].type > 14 || item[i].flags != 0) continue;
            if (auto_skip[i] > 0) { auto_skip[i]--; continue; }
            dd = auto_dist[auto_cell(item[i].pos)];
            if (dd >= 0 && dd < bd) { bd = dd; memcpy(goal, item[i].pos, 12); have = 1; auto_goal_item = i; }
        }
    }
    if (!have) {                                /* none the search can reach: head for the nearest one anyway */
        float bd = 1e30f;
        for (i = 0; i < nitem; i++) {
            float dx = item[i].pos[0] - p->pos[0], dz = item[i].pos[2] - p->pos[2];
            if (item[i].type < 9 || item[i].type > 14 || item[i].flags != 0) continue;
            if (dx * dx + dz * dz < bd) { bd = dx * dx + dz * dz; memcpy(goal, item[i].pos, 12); have = 1; }
        }
        if (!have) return;
    }
    /* stuck (a closed door, a corner): wander for a moment */
    /* no real progress in three seconds: give that prisoner up for a while and wander a moment */
    if (++auto_mark_t >= 180) {
        auto_mark_t = 0;
        if (fabsf(p->pos[0] - auto_last[0]) + fabsf(p->pos[2] - auto_last[2]) < 60.0f) auto_stuck = 1;
        memcpy(auto_last, p->pos, 12);
    }
    if (auto_stuck) { auto_wander = 70; auto_stuck = 0; if (!quota_met && auto_goal_item >= 0 && auto_goal_item < MAXITEM) auto_skip[auto_goal_item] = 1800; }
    auto_look = 130;
    if (auto_wander > 0) {
        float a = (float)(frame_no / 45) * 2.4f;
        auto_wander--;
        if (auto_step_ok(p->pos, cosf(a), sinf(a))) { in->mx = cosf(a); in->mz = sinf(a); }
        return;
    }
    next = auto_path(auto_cell(p->pos), auto_cell(goal));
    auto_look = 130;
    if (next < 0 || next == auto_cell(goal)) { d[0] = goal[0] - p->pos[0]; d[2] = goal[2] - p->pos[2]; }
    else { float c[3]; auto_center(next, c); d[0] = c[0] - p->pos[0]; d[2] = c[2] - p->pos[2]; }
    {
        float l = sqrtf(d[0] * d[0] + d[2] * d[2]);
        if (l > 1) { in->mx = d[0] / l; in->mz = d[2] / l; }
        /* the last steps to the exit's cell: the floor may end right behind it (stage 2: 35 behind the cell's middle),
           so the step is checked as far as that cell's middle, which has floor, and no farther */
        if (quota_met && next >= 0 && next == auto_cell(goal)) auto_look = l > 8 ? l : 8;
    }
    if (auto_trace == 1 && next < 0) {              /* once: what the search reaches from here ('o'), floor it does not reach ('#'), 100 a cell */
        int x, z;
        auto_trace = 2;
        auto_flood(auto_cell(p->pos));
        for (z = 20; z < 200; z += 2) {
            char line[140];
            for (x = 10; x < 210; x += 2) {
                int c = z * AG + x;
                line[(x - 10) / 2] = auto_dist[c] >= 0 ? 'o' : auto_is_floor(c) ? '#' : '.';
            }
            line[100] = 0;
            printf("as_view: auto: reach z %6.0f %s\n", ((float)z - AG / 2) * ACELL, line);
        }
    }
    if (auto_trace && frame_no % 120 == 0) {        /* AS_AUTOLOG=1: where it is, where it wants to go, what the search says */
        float c[3] = { 0, 0, 0 };
        if (next >= 0) auto_center(next, c);
        printf("as_view: auto: frame %d at %.0f %.0f (floor %d) goal %.0f %.0f (floor %d) path %s next %.0f %.0f step %.2f %.2f ok %d\n", frame_no,
            p->pos[0], p->pos[2], auto_is_floor(auto_cell(p->pos)), goal[0], goal[2], auto_is_floor(auto_cell(goal)), next < 0 ? "none" : "found",
            c[0], c[2], in->mx, in->mz, auto_step_ok(p->pos, in->mx, in->mz));
    }
    /* never a step toward where there is no floor (a pit): try the two sideways steps, else stand */
    if (!auto_step_ok(p->pos, in->mx, in->mz)) {
        float mx = in->mx, mz = in->mz;
        if (auto_step_ok(p->pos, -mz, mx)) { in->mx = -mz; in->mz = mx; }
        else if (auto_step_ok(p->pos, mz, -mx)) { in->mx = mz; in->mz = -mx; }
        else { in->mx = in->mz = 0; }
    }
    if (best >= 1400.0f * 1400.0f) { in->fx = in->mx; in->fz = in->mz; }
}

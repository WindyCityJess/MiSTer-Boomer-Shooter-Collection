/* Alien Syndrome on the Pinedra GPU core: the boss of stage 4's boss room (docs/logic_boss04.md).
 * Part of as_view.c, included by as_boss.h.
 *
 * Twelve holes in the floor. The boss (100 hit points, takes 30 % of a hit) stays under the floor for 240 frames,
 * rises out of one of its two holes facing the nearest player, makes one attack and sinks again; it can only be
 * hit while it is up. Its attacks: a flame breath that it sweeps once around itself (32 damage), or six fireballs
 * that steer at the players (32 damage). Ten worms (30 hit points) come up out of the other holes: a head swipe
 * (45 damage) when a player is within 320, one slow bullet (30 damage) within 640. Players cannot walk into the
 * holes. At 50 hit points or less everything in the room runs faster, up to 1.5 times.
 */
enum { H_HIDDEN, H_RISE, H_FLAME, H_BALLS, H_SWIPE, H_SHOT, H_WAIT, H_SINK, H_DEAD };
static const float b4_hole[12][2] = { { -400, -300 }, { 400, 300 }, { -700, -900 }, { 0, -900 }, { 800, -700 }, { 400, -400 },
    { 1100, -100 }, { -1100, 100 }, { -400, 400 }, { -800, 700 }, { 0, 900 }, { 700, 900 } };
static Enemy *b4, *b4worm[10];
static int b4_on, b4_dead, b4_state, b4_anim, b4_fired, b4_turn_dir, worm_state[10], worm_anim[10], worm_fired[10];
static float b4_dead_t, b4_t, b4_anim_t, b4_yaw0, b4_head[3], b4_arm[6][3], worm_t[10], worm_anim_t[10], worm_wait[10];
static int b4_nodes_ok;
typedef struct { int on, kind; float pos[3], dir[3], speed, low, steer, age, life, size; } Fire;   /* kind 0 puff, 1 fireball */
#define MAXFIRE 160
static Fire b4_fire[MAXFIRE];

static int b4_load(void)
{
    int k, ok = 1;
    char name[32];
    for (k = 0; k < 2; k++) {
        if (m_kind[K_B4BODY + k]) { free_model(m_kind[K_B4BODY + k]); m_kind[K_B4BODY + k] = NULL; }
        snprintf(name, sizeof name, "boss4_%d.bin", k);
        m_kind[K_B4BODY + k] = load_model(name, 0);
        ok &= m_kind[K_B4BODY + k] != NULL;
    }
    b4_on = ok;
    return 1;
}

static void b4_enter(void)
{
    int i;
    b4_dead = 0; b4_dead_t = 0;
    memset(b4_fire, 0, sizeof b4_fire);
    if (!b4_on || no_enemy) return;
    {
        float p[3] = { b4_hole[0][0], 0, b4_hole[0][1] };
        if (!(b4 = en_new(K_B4BODY, p, 0))) { b4_on = 0; return; }
    }
    b4->hp = getenv("AS_BOSSHP") ? (float)atof(getenv("AS_BOSSHP")) : 100; b4->resist = 70; b4->score = 500000; b4->active = 1;
    b4->flags |= 1 | 2 | 4; b4->pos[1] = -326;
    b4_state = H_HIDDEN; b4_t = 0; b4_anim = 1; b4_anim_t = 0; b4_nodes_ok = 0;
    for (i = 0; i < 10; i++) {
        float p[3] = { b4_hole[i + 2][0], 0, b4_hole[i + 2][1] };
        Enemy *e = b4worm[i] = en_new(K_B4WORM, p, 0);
        if (!e) { b4_on = 0; return; }
        e->hp = 30; e->score = 200; e->active = 1; e->flags |= 1 | 2 | 4; e->pos[1] = -145;
        worm_state[i] = H_HIDDEN; worm_t[i] = 0; worm_wait[i] = 120 + frand() * 60; worm_anim[i] = 1; worm_anim_t[i] = 0;
    }
}

static float b4_gauge(void) { return (b4_on && !no_enemy && !b4_dead) ? b4->hp / 100.0f : -1.0f; }
static int b4_done(void) { return (!b4_on || no_enemy) ? boss_wait > 600 : (b4_dead && b4_dead_t > 150); }

static Loop b4_flame_snd;                    /* the flame's loop 0x3E */

static int b4_camera(float *pos)
{
    if (!b4_on || no_enemy || b4_dead) return 0;
    pos[0] = 0; pos[1] = 0; pos[2] = 0;         /* the game's point is (0, 0, 0), constant */
    return 1;
}

static void b4_killed(Enemy *e)
{
    int i;
    if (e == b4) {
        float c[3] = { e->pos[0], 200, e->pos[2] };
        burst(c, 60, 26, 60, 0xFF8020);
        burst(c, 40, 14, 40, 0xFFE080);
        shake = 40;
        for (i = 0; i < MAXENEMY; i++) enemy[i].state = EN_FREE;
        memset(eshot, 0, sizeof eshot); memset(b4_fire, 0, sizeof b4_fire);
        loop_off(&b4_flame_snd);
        b4_dead = 1;
        return;
    }
    for (i = 0; i < 10; i++)
        if (e == b4worm[i]) {                   /* a worm sinks back for good */
            worm_state[i] = H_DEAD; worm_anim[i] = 4; worm_anim_t[i] = 0; e->flags |= 4;
            se_play(0x38);
        }
}

static Fire *b4_new_fire(void)
{
    int k;
    for (k = 0; k < MAXFIRE; k++) if (!b4_fire[k].on) { memset(&b4_fire[k], 0, sizeof b4_fire[k]); b4_fire[k].on = 1; return &b4_fire[k]; }
    return NULL;
}

static void b4_update(void)
{
    const Model *m = m_kind[K_B4BODY], *wm = m_kind[K_B4WORM];
    Player *tp;
    float sp, f[3];
    int i, k;
    if (!b4_on) { if (gstate == GS_PLAY) boss_wait += 1; return; }
    if (b4_dead) { b4_dead_t += 1; return; }
    if (gstate != GS_PLAY || enemy_scale <= 0) return;
    sp = b4->hp > 50 ? 1.0f : 1.5f - b4->hp / 100.0f;
    b4_t += sp;
    if (b4_state != H_HIDDEN) b4_anim_t += 0.5f / 24.0f * sp;
    if (b4_state != H_FLAME || b4_t >= 460) loop_off(&b4_flame_snd);

    switch (b4_state) {
    case H_HIDDEN:
        if (b4_t >= 240) {                      /* up out of one of its two holes, facing the nearest player */
            k = (int)(frand() * 2) & 1;
            b4->pos[0] = b4_hole[k][0]; b4->pos[2] = b4_hole[k][1];
            if ((tp = nearest_player(b4->pos, 1))) b4->yaw = atan2f(tp->pos[0] - b4->pos[0], tp->pos[2] - b4->pos[2]) * 180.0f / PI;
            b4_state = H_RISE; b4_t = 0; b4_anim = 1; b4_anim_t = 0; b4_fired = 0; b4->flags &= ~(2 | 4);
        }
        break;
    case H_RISE:
        /* no white flash here: the game starts a screen fade at the break-through, but it does not show (the
           original's picture stays at a mean green of 33..37 from 250 to 370 frames into the fight, pictures
           s5w_f250..f370, while the boss comes up between 270 and 285); the port's flash washed the screen out */
        if (b4_t >= 50 && !b4_fired) { b4_fired = 1; se_play(0x32); shake = 12; burst(b4->pos, 24, 16, 34, 0xC0A080); }
        if (b4_t >= 120) {
            b4_fired = 0; b4_t = 0; b4_anim_t = 0;
            if (frand() < 0.5f) { b4_state = H_FLAME; b4_anim = 2; b4_yaw0 = b4->yaw; b4_turn_dir = frand() < 0.5f ? -1 : 1; }
            else { b4_state = H_BALLS; b4_anim = 3; }
        }
        break;
    case H_FLAME:                               /* burns from game frame 100 to 460 while it turns once around */
        if (b4_t >= 100 && b4_t < 460) {
            float u = (b4_t - 100) / 360.0f, ease = u * u * (3 - 2 * u);
            Fire *p;
            b4->yaw = b4_yaw0 + (float)b4_turn_dir * 360.0f * ease;
            if (!b4_fired) { b4_fired = 1; loop_on(&b4_flame_snd, 0x3E, 0x15FE, 0x1000); }      /* a loop while the flame is on */
            shake = 3;
            if ((p = b4_new_fire())) {
                en_forward(b4, f);
                if (b4_nodes_ok) memcpy(p->pos, b4_head, 12);
                else { p->pos[0] = b4->pos[0] + f[0] * 200; p->pos[1] = 200; p->pos[2] = b4->pos[2] + f[2] * 200; }
                p->pos[1] = 150;
                memcpy(p->dir, f, 12);
                p->speed = 20 + frand() * 4; p->low = 1; p->life = 128; p->size = 256 + frand() * 64;
            }
        }
        if (b4_t >= 540) { b4_state = H_SINK; b4_t = 0; b4_anim = 4; b4_anim_t = 0; b4_fired = 0; }
        break;
    case H_BALLS:                               /* six fireballs leave its arms at game frame 50 */
        if (b4_t >= 50 && !b4_fired) {
            b4_fired = 1;
            se_play(0x3B);
            for (i = 0; i < 6; i++) {
                Fire *p = b4_new_fire();
                float a = RAD(b4->yaw + ((float)i - 2.5f) * 40.0f);
                if (!p) break;
                p->kind = 1;
                if (b4_nodes_ok) memcpy(p->pos, b4_arm[i], 12);
                else { p->pos[0] = b4->pos[0]; p->pos[1] = 300; p->pos[2] = b4->pos[2]; }
                p->dir[0] = sinf(a); p->dir[1] = 0; p->dir[2] = cosf(a);
                p->speed = 18 + frand() * 2; p->low = 8 + frand() * 2; p->steer = 0.03f + frand() * 0.01f; p->life = 240;
            }
        }
        if (b4_t >= 114) { b4_state = H_SINK; b4_t = 0; b4_anim = 4; b4_anim_t = 0; b4_fired = 0; }
        break;
    case H_SINK:
        if (b4_t >= 144) { b4_state = H_HIDDEN; b4_t = 0; b4->flags |= 2 | 4; }
        break;
    }
    b4->pos[1] = b4_state == H_HIDDEN ? -326.0f : 128.0f;
    b4->onscreen = on_screen(b4->pos, 0.6f);
    (void)m; (void)wm;

    /* the worms */
    for (i = 0; i < 10; i++) {
        Enemy *e = b4worm[i];
        float d = 1e9f, dx = 0, dz = 0;
        if (e->state == EN_FREE) continue;
        worm_t[i] += sp;
        if (worm_state[i] != H_HIDDEN) worm_anim_t[i] += 0.5f / 24.0f * sp;
        if ((tp = nearest_player(e->pos, 1))) { dx = tp->pos[0] - e->pos[0]; dz = tp->pos[2] - e->pos[2]; d = sqrtf(dx * dx + dz * dz); }
        switch (worm_state[i]) {
        case H_HIDDEN:
            if (worm_t[i] >= worm_wait[i]) {
                worm_state[i] = H_RISE; worm_t[i] = 0; worm_anim[i] = 1; worm_anim_t[i] = 0; e->flags &= ~(2 | 4);
                if (tp) e->yaw = atan2f(dx, dz) * 180.0f / PI;
            }
            break;
        case H_RISE:
            if (worm_t[i] >= 80) {
                worm_t[i] = 0; worm_anim_t[i] = 0; worm_fired[i] = 0;
                if (tp) e->yaw = atan2f(dx, dz) * 180.0f / PI;
                if (d <= 320) { worm_state[i] = H_SWIPE; worm_anim[i] = 2; se_play(0x30); }
                else if (d <= 640) { worm_state[i] = H_SHOT; worm_anim[i] = 3; }
                else { worm_state[i] = H_WAIT; worm_anim[i] = 0; }
            }
            break;
        case H_SWIPE:                           /* the head sweeps around: 45 to players within its reach, from frame 40 */
            if (worm_t[i] >= 40)
                for (k = 0; k < 2; k++) {
                    float c[3] = { pl[k].pos[0] - e->pos[0], 0, pl[k].pos[2] - e->pos[2] };
                    if (en_player_ok(&pl[k]) && pl[k].inv <= 0 && sqrtf(dot3(c, c)) < 280 + 0.3f * PRADIUS) player_hit(&pl[k], 45);
                }
            if (worm_t[i] >= 94) { worm_state[i] = H_SINK; worm_t[i] = 0; worm_anim[i] = 4; worm_anim_t[i] = 0; }
            break;
        case H_SHOT:
            if (worm_t[i] >= 30 && !worm_fired[i]) {
                worm_fired[i] = 1;
                en_forward(e, f);
                for (k = 0; k < MAXESHOT; k++)
                    if (!eshot[k].on) {
                        EShot *s = &eshot[k];
                        memset(s, 0, sizeof *s);
                        s->on = 1; s->life = 60; s->speed = 8; s->dmg = 30; s->hitr = 0.5f * PRADIUS + 16; s->target = -1;
                        s->pos[0] = e->pos[0] + f[0] * 80; s->pos[1] = PRADIUS; s->pos[2] = e->pos[2] + f[2] * 80;
                        memcpy(s->dir, f, 12);
                        break;
                    }
                se_play(0x31);
            }
            if (worm_t[i] >= 72) { worm_state[i] = H_SINK; worm_t[i] = 0; worm_anim[i] = 4; worm_anim_t[i] = 0; }
            break;
        case H_WAIT:
            if (worm_t[i] >= 120) { worm_state[i] = H_SINK; worm_t[i] = 0; worm_anim[i] = 4; worm_anim_t[i] = 0; }
            break;
        case H_SINK:
            if (worm_t[i] >= 100) { worm_state[i] = H_HIDDEN; worm_t[i] = 0; worm_wait[i] = 120 + frand() * 60; e->flags |= 2 | 4; }
            break;
        case H_DEAD:
            if (worm_anim_t[i] * 24.0f >= 50) e->state = EN_FREE;
            break;
        }
        e->pos[1] = worm_state[i] == H_HIDDEN ? -145.0f : 100.0f;
        e->onscreen = on_screen(e->pos, 0.3f);
    }

    /* nobody walks into a hole: 268 around the boss's two, 68 around the worms' */
    for (k = 0; k < 2; k++) {
        if (!pl[k].active || (pl[k].flags & (PF_EXITED | PF_OUT))) continue;
        for (i = 0; i < 12; i++) {
            float dx = pl[k].pos[0] - b4_hole[i][0], dz = pl[k].pos[2] - b4_hole[i][1], d = sqrtf(dx * dx + dz * dz), r = (i < 2 ? 268.0f : 68.0f) + PRADIUS;
            if (d < r && d > 0.01f) { pl[k].pos[0] = b4_hole[i][0] + dx / d * r; pl[k].pos[2] = b4_hole[i][1] + dz / d * r; }
        }
    }

    /* the flame's puffs and the fireballs */
    for (i = 0; i < MAXFIRE; i++) {
        Fire *p = &b4_fire[i];
        float reach;
        if (!p->on) continue;
        if (bomb_owner >= 0) { p->on = 0; continue; }
        p->age += 1;
        if (p->speed > p->low) p->speed -= p->kind ? 0.1f : 0.2f;
        if (p->kind == 1 && (tp = nearest_player(p->pos, 1))) {
            float d[3] = { tp->pos[0] - p->pos[0], 0, tp->pos[2] - p->pos[2] };
            norm(d);
            p->dir[0] += d[0] * p->steer; p->dir[2] += d[2] * p->steer; p->dir[1] = 0;
            norm(p->dir);
            if (p->pos[1] > PRADIUS) p->pos[1] -= 2;
        }
        p->pos[0] += p->dir[0] * p->speed; p->pos[2] += p->dir[2] * p->speed;
        if (p->kind == 0) p->size += 0.5f;
        reach = p->kind ? 91.5f : 0.5f * PRADIUS + 0.4f * p->size * (1.0f - p->age / p->life);
        for (k = 0; k < 2; k++) {
            float c[3] = { pl[k].pos[0] - p->pos[0], 0, pl[k].pos[2] - p->pos[2] };
            if (en_player_ok(&pl[k]) && pl[k].inv <= 0 && sqrtf(dot3(c, c)) < reach) { player_hit(&pl[k], 32); if (p->kind) p->on = 0; }
        }
        if (p->age >= p->life) p->on = 0;
    }
}

static void b4_draw(void)
{
    static const float bs[3] = { 1, 1, 0.7f }, one[3] = { 1, 1, 1 };
    static const int arms[6] = { 4, 6, 8, 0xB, 0xD, 0xF };
    Model *m = m_kind[K_B4BODY], *wm = m_kind[K_B4WORM];
    int i;
    if (!b4_on || no_enemy || b4_dead) return;
    if (b4_state != H_HIDDEN) {
        const Anim *a = &m->anim[(uint32_t)b4_anim < m->na ? b4_anim : 0];
        Enemy tmp = *b4;
        tmp.pos[1] = 0;
        en_draw_one(&tmp, m, a, b4_anim_t < a->dur ? b4_anim_t : a->dur, 0, bs);
        if (m->nb > 0x14) {
            memcpy(b4_head, &m->world[0x14][9], 12);
            for (i = 0; i < 6; i++) memcpy(b4_arm[i], &m->world[arms[i]][9], 12);
            b4_nodes_ok = 1;
        }
    }
    for (i = 0; i < 10; i++) {
        Enemy *e = b4worm[i];
        const Anim *a;
        Enemy tmp;
        float t;
        if (e->state == EN_FREE || worm_state[i] == H_HIDDEN || !wm || !on_screen(e->pos, 0.3f)) continue;
        if (e->flash > 0 && ((int)e->flash & 2)) continue;
        a = &wm->anim[(uint32_t)worm_anim[i] < wm->na ? worm_anim[i] : 0];
        t = worm_anim[i] == 0 ? fmodf(worm_anim_t[i], a->dur) : (worm_anim_t[i] < a->dur ? worm_anim_t[i] : a->dur);
        tmp = *e; tmp.pos[1] = 0;
        en_draw_cached(&tmp, wm, a, t, 0, one, i);
    }
}

static void b4_lights(void)
{
    int i;
    if (!b4_on || no_enemy || b4_dead) return;
    for (i = 0; i < MAXFIRE; i++) {
        const Fire *p = &b4_fire[i];
        if (!p->on) continue;
        if (p->kind) { spark_t(p->pos, 110, 0xFF6020E0, VT_BLOOD0, 1); spark(p->pos, 50, 0xFFFFC0FF); }
        else if (i % (vfx_light_blast ? 4 : 3) == 0) /* every third puff is drawn (every fourth on the MiSTer), brighter */
            spark_t(p->pos, p->size * (0.25f + 0.45f * p->age / p->life), 0xFF702000 | (uint32_t)(200.0f * (1.0f - p->age / p->life)), VT_BLOOD0, 1);
    }
}

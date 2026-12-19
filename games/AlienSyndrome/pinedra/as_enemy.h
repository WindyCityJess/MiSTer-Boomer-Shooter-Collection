/* Alien Syndrome on the Pinedra GPU core: the enemies of stage 0, the slimes (docs/logic_enemies_stage0.md).
 * Part of as_view.c (included there, after the players' and the collision helpers).
 *
 *   type 0  Pink Slime    57 of them, one per patrol path, 5 per frame along it; only the 10 nearest to the
 *                         players are active (the game has 10 models for them); never come back
 *   type 1  Purple Slime  chases the nearest player, bites within 405, sometimes splits in two
 *   type 2  Yellow Slime  keeps between 320 and 512 from its player and spits a ball
 *   type 3  Yellow Ball   flies straight at 10 per frame, 25 damage
 *
 * An enemy's yaw is atan2(dx, dz): 0 faces +z. Its position is the center of its sphere, 100 above the floor.
 */
enum { EM_NORMAL = 0, EM_BITE = 1, EM_DYING = 3, EM_SPLIT = 6, EM_NEWBORN = 7, EM_SPIT = 8, EM_FADE = 0x11 };
#define EN_ANIM_STEP (1.5f / 24.0f)             /* 1.5 frames of the 24-per-second animations per game frame */

static const float en_radius[4] = { 128, 100, 100, 32 }, en_speed[4] = { 5, 4, 4, 10 };
static const uint32_t en_color[4] = { 0xFF1000, 0xFF20A0, 0x20FF20, 0x20FF80 };
static const int en_pool[4] = { 10, 5, 5, 3 };
static float wave_timer;

static void enemies_load(void)
{
    m_enemy[0] = load_model("enm0.bin", 0);
    m_enemy[1] = load_model("enm1.bin", 0);
    m_enemy[2] = load_model("enm2.bin", 0);
    m_enemy[3] = load_model("ball.bin", 0);
}

static int enemies_alive(void)
{
    int i, n = 0;
    for (i = 0; i < MAXENEMY; i++) n += enemy[i].state != EN_FREE;
    return n;
}

static int en_count(int type)                   /* live ones of a kind, with the births on their way */
{
    int i, n = 0;
    for (i = 0; i < MAXENEMY; i++) {
        if (enemy[i].state == EN_FREE) continue;
        n += enemy[i].type == type;
        n += enemy[i].gen > 0 && ((type == 1 && enemy[i].type == 1) || (type == 3 && enemy[i].type == 2));
    }
    return n;
}

static Enemy *en_new(int type, const float *pos, float yaw)
{
    int i;
    for (i = 0; i < MAXENEMY; i++)
        if (enemy[i].state == EN_FREE) {
            Enemy *e = &enemy[i];
            memset(e, 0, sizeof *e);
            e->state = EN_ALIVE; e->type = type; e->path = -1; e->target = -1;
            e->pos[0] = pos[0]; e->pos[1] = 100; e->pos[2] = pos[2];
            e->yaw = yaw; e->radius = en_radius[type]; e->speed = en_speed[type];
            e->hp = difficulty == 3 ? 0.001f : (type == 3 ? 0.01f : 3.0f);
            e->score = 200;
            e->scale[0] = e->scale[1] = e->scale[2] = 1; e->alpha = 255;
            e->wob[0] = e->wob[1] = e->wob[2] = 1;
            if (type == 0 || type == 3) e->flags |= 1;
            return e;
        }
    return NULL;
}

/* a point of closed path p at t (0..1): a smooth curve through the control points */
static void path_point(const Path *p, float t, float *out)
{
    float u = t * (float)p->n, f;
    int i = (int)u, k;
    const float *c[4];
    f = u - (float)i;
    for (k = 0; k < 4; k++) c[k] = p->p + (size_t)(((i + k - 1) % p->n + p->n) % p->n) * 2;
    for (k = 0; k < 2; k++)
        out[k * 2] = 0.5f * (2 * c[1][k] + (c[2][k] - c[0][k]) * f + (2 * c[0][k] - 5 * c[1][k] + 4 * c[2][k] - c[3][k]) * f * f
            + (3 * c[1][k] - c[0][k] - 3 * c[2][k] + c[3][k]) * f * f * f);
    out[1] = 100;
}

static void enemies_reset(void)
{
    int i;
    memset(enemy, 0, sizeof enemy);
    wave_timer = 300;
    if (no_enemy) return;
    for (i = 0; i < npath; i++) {
        float pos[3] = { path[i].p[0], 100, path[i].p[1] };
        Enemy *e = en_new(0, pos, 0);
        if (!e) break;
        e->path = i;
        e->scale[2] = 0.8f;
    }
}

static void en_die(Enemy *e)
{
    e->mode = EM_DYING; e->anim = 3; e->anim_t = 0; e->gen = 0;
}

static void enemy_killed(Enemy *e, Player *p)
{
    float c[3] = { e->pos[0], 110, e->pos[2] };
    (void)p;
    en_die(e);
    burst(c, 14, 11, 20, en_color[e->type]);
    se_play(0x37);
}

static float turn_toward(float yaw, float want, float part)
{
    float d = wrap360(want - yaw);
    if (d > 180) d -= 360;
    return yaw + d * part;
}

static void en_forward(const Enemy *e, float *f) { f[0] = sinf(RAD(e->yaw)); f[1] = 0; f[2] = cosf(RAD(e->yaw)); }

static void en_wobble(Enemy *e, float range, float part)
{
    int k;
    for (k = 0; k < 3; k++) e->wob[k] += ((1.0f - range + frand() * 2 * range) - e->wob[k]) * part;
}

/* the wave: one Purple or Yellow Slime just outside a screen edge, with floor under it and no wall between it and
 * the players (0x192570). Returns 1 when the timer restarts. */
static int en_wave(void)
{
    static const int chance[4] = { 60, 80, 90, 99 };
    float avg[3] = { 0, PRADIUS, 0 }, sx, sy, ky = tanf(RAD(fov_half_deg)), kx = ky * (float)W / (float)H, d[3], pt[3], t;
    int i, n = 0, edge, type;
    for (i = 0; i < 2; i++)
        if (pl[i].active && !(pl[i].flags & (PF_EXITED | PF_OUT))) { avg[0] += pl[i].pos[0]; avg[2] += pl[i].pos[2]; n++; }
    if (!n || !nearest_player(avg, 1)) return 0;
    avg[0] /= (float)n; avg[2] /= (float)n;
    if ((int)(frand() * 100) < 100 - chance[difficulty]) return 0;
    edge = (int)(frand() * 4) & 3;
    sx = edge == 2 ? -128.0f : edge == 3 ? 768.0f : frand() * 640.0f;
    sy = edge == 0 ? -128.0f : edge == 1 ? 608.0f : frand() * 480.0f;
    sx = sx / 320.0f - 1.0f; sy = 1.0f - sy / 240.0f;
    for (i = 0; i < 3; i++) d[i] = fwd[i] + rgt[i] * sx * kx + up[i] * sy * ky;
    if (d[1] > -1e-4f) return 0;
    t = -eye[1] / d[1];
    pt[0] = eye[0] + d[0] * t; pt[1] = 0; pt[2] = eye[2] + d[2] * t;
    if (!over_floor(pt)) return 0;
    pt[1] = avg[1];
    if (seg_hits_walls(pt, avg, NULL) >= 0 || seg_hits_walls(avg, pt, NULL) >= 0) return 0;
    type = frand() < 0.5f ? 1 : 2;
    if (en_count(type) < en_pool[type]) en_new(type, pt, 0);
    return 1;
}

static void en_walls(Enemy *e, float radius)
{
    float p[3] = { e->pos[0], 100.0f - radius, e->pos[2] };
    push_out_of_walls(p, radius);
    e->pos[0] = p[0]; e->pos[2] = p[2];
}

static void enemies_update(void)
{
    static const float reload[4] = { 60, 30, 15, 0 };
    float avg[3] = { 0, PRADIUS, 0 };
    int i, k, n = 0, order[MAXENEMY], npink = 0;
    float dist[MAXENEMY];

    for (i = 0; i < 2; i++)
        if (pl[i].active && !(pl[i].flags & (PF_EXITED | PF_OUT))) { avg[0] += pl[i].pos[0]; avg[2] += pl[i].pos[2]; n++; }
    if (n) { avg[0] /= (float)n; avg[2] /= (float)n; } else memcpy(avg, cam_target, 12);

    if (gstate == GS_PLAY && enemy_scale > 0 && (wave_timer -= 1) <= 0 && en_wave()) wave_timer = reload[difficulty];

    /* the 10 Pink Slimes nearest to the players are the active ones */
    for (i = 0; i < MAXENEMY; i++) {
        Enemy *e = &enemy[i];
        if (e->state == EN_FREE) continue;
        e->onscreen = on_screen(e->pos, 0.1f);
        if (e->type != 0) { e->active = 1; continue; }
        e->active = 0;
        dist[npink] = (e->pos[0] - avg[0]) * (e->pos[0] - avg[0]) + (e->pos[2] - avg[2]) * (e->pos[2] - avg[2]);
        order[npink++] = i;
    }
    for (k = 0; k < en_pool[0] && k < npink; k++) {
        int best = k, j, t;
        float f;
        for (j = k + 1; j < npink; j++) if (dist[j] < dist[best]) best = j;
        t = order[k]; order[k] = order[best]; order[best] = t;
        f = dist[k]; dist[k] = dist[best]; dist[best] = f;
        enemy[order[k]].active = 1;
    }

    for (i = 0; i < MAXENEMY; i++) {
        Enemy *e = &enemy[i];
        Player *tp;
        float f[3], dx, dz, d;
        if (e->state == EN_FREE) continue;
        for (k = 0; k < 2; k++) if (e->lock[k] > 0) e->lock[k] -= 1;
        if (e->flash > 0) e->flash -= 1;
        if (!e->active) continue;

        if (e->mode == EM_DYING || e->mode == EM_FADE) {        /* the death animation, then fading away */
            const Model *m = m_enemy[e->type];
            const Anim *a = m && m->na > 3 ? &m->anim[3] : NULL;
            if (e->type == 0 && !e->onscreen) { e->state = EN_FREE; continue; }
            if (e->mode == EM_DYING) {
                e->anim_t += EN_ANIM_STEP;
                if (!a || e->anim_t >= a->dur) e->mode = EM_FADE;
            } else if ((e->alpha -= 8) <= 0) e->state = EN_FREE;
            continue;
        }
        if (enemy_scale <= 0 || gstate != GS_PLAY) continue;    /* frozen by the option attack */
        e->anim_t += EN_ANIM_STEP;

        if (e->type == 3) {                                      /* the ball */
            float p[3] = { e->pos[0], 100 - 32, e->pos[2] }, q[3];
            int hit = 0;
            en_forward(e, f);
            e->pos[0] += f[0] * 10; e->pos[2] += f[2] * 10;
            en_wobble(e, 0.5f, 0.5f);
            for (k = 0; k < 3; k++) e->rot[k] += e->spin[k];
            for (k = 0; k < 2; k++) {
                Player *p2 = &pl[k];
                float c[3] = { p2->pos[0] - e->pos[0], PRADIUS - e->pos[1], p2->pos[2] - e->pos[2] };
                if (!p2->active || p2->hp <= 0 || p2->inv > 0 || (p2->flags & (PF_EXITED | PF_OUT | PF_DEAD | PF_FALL))) continue;
                if (sqrtf(dot3(c, c)) < 0.5f * PRADIUS) { player_hit(p2, 25); hit = 1; }
            }
            memcpy(q, p, 12); q[0] = e->pos[0]; q[2] = e->pos[2];
            if (hit || push_out_of_walls(q, 32) || !on_screen(e->pos, 1.5f)) {
                burst(e->pos, 8, 8, 12, 0xFF0000);
                e->state = EN_FREE;
            }
            continue;
        }

        if (e->type == 0) {                                      /* Pink: along its path */
            const Path *p = &path[e->path];
            float a[3], b[3], seg, pt[3];
            int last = (int)(e->path_t * (float)p->n) == p->n - 1;
            a[0] = p->p[last ? (p->n - 1) * 2 : 0]; a[2] = p->p[last ? (p->n - 1) * 2 + 1 : 1];
            b[0] = p->p[last ? 0 : 2]; b[2] = p->p[last ? 1 : 3];
            seg = sqrtf((a[0] - b[0]) * (a[0] - b[0]) + (a[2] - b[2]) * (a[2] - b[2]));
            if (seg < 1) seg = 1;
            e->path_t += (1.0f / (float)p->n) / (seg / e->speed);
            if (e->path_t >= 1) e->path_t -= 1;
            path_point(p, e->path_t, pt);
            if (fabsf(pt[0] - e->pos[0]) + fabsf(pt[2] - e->pos[2]) > 0.01f)
                e->yaw = turn_toward(e->yaw, atan2f(pt[0] - e->pos[0], pt[2] - e->pos[2]) * 180.0f / PI, 0.15f);
            e->pos[0] = pt[0]; e->pos[2] = pt[2];
            en_wobble(e, 0.1f, 0.25f);
        } else {
            /* Purple and Yellow: gone when more than 2000 from the players */
            dx = e->pos[0] - avg[0]; dz = e->pos[2] - avg[2];
            if (sqrtf(dx * dx + dz * dz) > 2000) { e->state = EN_FREE; continue; }
            tp = e->target >= 0 ? &pl[e->target] : NULL;
            if (tp && (!tp->active || tp->hp <= 0 || (tp->flags & (PF_EXITED | PF_OUT | PF_DEAD | PF_FALL)))) { tp = NULL; e->target = -1; }
            en_forward(e, f);
            if (e->gen > 0 && (e->gen -= 1) <= 0) {              /* a birth: the split's child or the spit ball */
                float c[3] = { e->pos[0] + f[0] * e->radius * (e->type == 1 ? 0.5f : 1.0f), 100, e->pos[2] + f[2] * e->radius * (e->type == 1 ? 0.5f : 1.0f) };
                Enemy *ch = en_new(e->type == 1 ? 1 : 3, c, e->yaw);
                if (ch && e->type == 1) {
                    ch->mode = EM_NEWBORN; ch->flags |= 1 | 4; ch->speed = 8; ch->radius = 0; ch->anim = 3;
                    ch->scale[0] = ch->scale[1] = 0.75f; ch->scale[2] = 0.25f;
                    burst(c, 8, 7, 14, en_color[1]);
                    se_play(0x2F);
                } else if (ch) {
                    ch->flags |= 2;
                    for (k = 0; k < 3; k++) ch->spin[k] = (frand() * 2 - 1) * 8;
                    se_play(0x31);
                }
            }
            switch (e->mode) {
            case EM_NORMAL:
                if (!tp) { tp = nearest_player(e->pos, 1); e->target = tp ? (int)(tp - pl) : -1; break; }
                dx = tp->pos[0] - e->pos[0]; dz = tp->pos[2] - e->pos[2];
                d = sqrtf(dx * dx + dz * dz + (PRADIUS - 100) * (PRADIUS - 100));
                e->yaw = turn_toward(e->yaw, atan2f(dx, dz) * 180.0f / PI, e->type == 1 ? 0.1f : 0.15f);
                en_forward(e, f);
                en_wobble(e, 0.1f, 0.25f);
                if (e->type == 1) {
                    float ahead[3] = { e->pos[0] + f[0] * e->radius * 1.5f, 100, e->pos[2] + f[2] * e->radius * 1.5f };
                    float l = sqrtf(dx * dx + dz * dz);
                    e->pos[0] += f[0] * 4; e->pos[2] += f[2] * 4;
                    if ((int)(frand() * 1000) > 990 && d < 640 && en_count(1) < en_pool[1] && seg_hits_walls(e->pos, ahead, NULL) < 0) {
                        e->mode = EM_SPLIT; e->anim = 4; e->anim_t = 0; e->gen = 40;
                    } else if (d <= 3 * PRADIUS && l > 0 && (dx * f[0] + dz * f[2]) / l > 0.99f) {
                        e->mode = EM_BITE; e->anim = 1; e->anim_t = 0; e->bit_done = 0;
                    }
                } else {
                    e->shot_t -= 1;
                    if (d < 320) { e->pos[0] -= f[0] * 4; e->pos[2] -= f[2] * 4; }
                    else if (d > 512) { e->pos[0] += f[0] * 4; e->pos[2] += f[2] * 4; }
                    else if (e->shot_t <= 0) {
                        float a[3] = { e->pos[0], 100, e->pos[2] }, b[3] = { tp->pos[0], 100, tp->pos[2] };
                        if (seg_hits_walls(a, b, NULL) < 0 && seg_hits_walls(b, a, NULL) < 0) {
                            e->shot_t = 180 + frand() * 120;
                            if (en_count(3) < en_pool[3]) { e->mode = EM_SPIT; e->anim = 2; e->anim_t = 0; e->gen = 35; }
                        }
                    }
                }
                break;
            case EM_BITE: {
                float fr = e->anim_t * 24.0f;
                if (fr >= 50 && !e->bit_done) {
                    e->bit_done = 1;
                    for (k = 0; k < 2; k++) {
                        float c[3] = { pl[k].pos[0] - e->pos[0], 0, pl[k].pos[2] - e->pos[2] };
                        if (pl[k].active && pl[k].hp > 0 && !(pl[k].flags & (PF_EXITED | PF_OUT | PF_DEAD | PF_FALL)) && sqrtf(dot3(c, c)) <= 160)
                            player_hit(&pl[k], 10);
                    }
                    se_play(0x2F);
                }
                if (fr > 40) { e->pos[0] += f[0] * 8; e->pos[2] += f[2] * 8; }
                if (fr >= 96) { e->mode = EM_NORMAL; e->anim = 0; e->anim_t = 0; }
                break;
            }
            case EM_SPLIT:
                if (e->anim_t * 24.0f >= 64) { e->mode = EM_NORMAL; e->anim = 0; e->anim_t = 0; }
                break;
            case EM_SPIT:
                if (e->anim_t * 24.0f >= 96) { e->mode = EM_NORMAL; e->anim = 0; e->anim_t = 0; }
                break;
            case EM_NEWBORN:
                for (k = 0; k < 3; k++) e->scale[k] += (1.0f - e->scale[k]) * 0.04f;
                e->pos[0] += f[0] * e->speed; e->pos[2] += f[2] * e->speed;
                e->radius = 100 * e->scale[0];
                if ((e->speed -= 0.15f) <= 0) {
                    e->scale[0] = e->scale[1] = e->scale[2] = 1; e->speed = 4; e->radius = 100;
                    e->mode = EM_NORMAL; e->anim = 0; e->anim_t = 0; e->flags &= ~(1 | 4);
                }
                break;
            }
            /* pushed out of the other slimes that can be hit, and out of walls and doors */
            for (k = 0; k < MAXENEMY; k++) {
                const Enemy *o = &enemy[k];
                float want;
                if (k == i || o->state != EN_ALIVE || o->hp <= 0 || (o->flags & 1) || o->mode == EM_DYING || o->mode == EM_FADE) continue;
                dx = e->pos[0] - o->pos[0]; dz = e->pos[2] - o->pos[2];
                d = sqrtf(dx * dx + dz * dz); want = 0.8f * (e->radius + o->radius);
                if (d < want && d > 0.01f) { e->pos[0] += dx / d * (want - d); e->pos[2] += dz / d * (want - d); }
            }
            en_walls(e, 1.2f * (e->radius > 10 ? e->radius : 10));
        }

        /* touching a player: 10 damage */
        if (e->hp > 0 && e->mode != EM_NEWBORN)
            for (k = 0; k < 2; k++) {
                Player *p = &pl[k];
                float c[3] = { p->pos[0] - e->pos[0], PRADIUS - e->pos[1], p->pos[2] - e->pos[2] };
                if (!p->active || p->hp <= 0 || p->inv > 0 || (p->flags & (PF_EXITED | PF_OUT | PF_DEAD | PF_FALL))) continue;
                if (sqrtf(dot3(c, c)) < 0.1f * PRADIUS + 0.9f * e->radius) player_hit(p, 10);
            }
    }
}

static void enemies_draw(void)
{
    int i;
    for (i = 0; i < MAXENEMY; i++) {
        Enemy *e = &enemy[i];
        Model *m;
        const Anim *a;
        float root[12], cs, sn, t, fade, sc[3];
        if (e->state == EN_FREE || !e->active || !(m = m_enemy[e->type]) || !on_screen(e->pos, 0.3f)) continue;
        if (e->flash > 0 && ((int)e->flash & 2) && e->mode != EM_DYING) continue;
        a = m->na ? &m->anim[(uint32_t)e->anim < m->na ? e->anim : 0] : NULL;
        t = a ? ((e->anim == 0 || e->type == 3) ? fmodf(e->anim_t, a->dur > 0 ? a->dur : 1) : (e->anim_t < a->dur ? e->anim_t : a->dur)) : 0;
        if (e->mode == EM_FADE && a) t = a->dur;
        fade = e->mode == EM_FADE ? e->alpha / 255.0f : 1.0f;      /* the fade is shown as shrinking into the floor */
        sc[0] = e->scale[0] * e->wob[0] * (0.4f + 0.6f * fade);
        sc[1] = e->scale[1] * e->wob[1] * fade;
        sc[2] = e->scale[2] * e->wob[2] * (0.4f + 0.6f * fade);
        cs = cosf(RAD(e->yaw)); sn = sinf(RAD(e->yaw));
        root[0] = cs * sc[0]; root[1] = 0; root[2] = -sn * sc[0];
        root[3] = 0; root[4] = sc[1]; root[5] = 0;
        root[6] = sn * sc[2]; root[7] = 0; root[8] = cs * sc[2];
        root[9] = e->pos[0]; root[10] = e->type == 3 ? 100.0f : 0.0f; root[11] = e->pos[2];
        pose_model(m, root, a, t, NULL, 0);
        draw_model(m);
    }
}

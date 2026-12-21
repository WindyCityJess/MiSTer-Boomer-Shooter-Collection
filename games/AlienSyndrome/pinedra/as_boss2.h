/* Alien Syndrome on the Pinedra GPU core: the boss of stage 2's boss room (docs/logic_boss02.md).
 * Part of as_view.c, included by as_boss.h.
 *
 * An eight-legged walker crosses the room between z = 0 and z = 2000 at 2 per frame, turns for 180 frames at each
 * end and then sends its two eyes out over the floor (40 damage by touch). Shots only count on the legs' lower
 * parts (three spheres each, half damage, 8.75 hit points a leg). With all legs gone it collapses and its body
 * (30 hit points, takes 30 %) can be hurt, while the eyes circle around it. Maggots crawl out of it all the time
 * (10 damage, die on touch), and 80 eggs stand in the room: they block players and shots and can be shot away.
 *
 * Not from the game: the flying eye is drawn with the resting eye's model, and the eye sockets' place on the
 * body is a fixed offset taken from the write-up.
 */
enum { B2_WALK = 0xC, B2_TURN = 0xD, B2_EYES = 1, B2_FALL = 4, B2_DOWN = 5 };
static Model *m_b2[9];                          /* A skeleton, B upper leg, C lower leg, D flying eye, E Maggot, F egg, G shell, H Opa-Opa, I eye */
static Enemy *b2body, *b2armor[8][3], *b2eye[2], *b2egg0;
static int b2_on, b2_dead, b2_state, b2_anim, b2_legs_alive, eye_state[2];
static float b2_dead_t, b2_pos[3], b2_yaw, b2_t, b2_rate, b2_target, b2_frac, b2_yaw0, b2_yaw1, b2_maggot, b2_pause;
static int b2_fall_hold;                     /* frames the collapse animation still stands at its start (the game's blend) */
static float leg_hp[8], eye_delay[2], eye_t[2], b2_node1[3], b2_legmat[8][2][12], opa_scale;
static int b2_mats_ok, b2_eggs_only;

static const int leg_nodes[8][2] = { { 2, 4 }, { 6, 8 }, { 10, 12 }, { 15, 18 }, { 20, 22 }, { 24, 26 }, { 28, 30 }, { 32, 34 } };
static const char *const egg_map[18] = {
    "..X.........X.", ".X.X.......X.X", "..X.........X.", "...X.......X..", "..X.........X.", "...X.......X..",
    "..X.X.....X.X.", ".X.X.X.X.X.X.X", "X.X.X.X.X.X.X.", ".X.X.X.X.X.X.X", "..X.X.X.X.X.X.", "...X.X.X.X.X.X",
    "..X.X.X.X.X.X.", "...X.X.X.X.X..", "..X.X.X.X.X.X.", "...X.X.X.X.X..", "..X.X.....X.X.", ".X.X.........X",
};

static int b2_load(void)
{
    int k, ok = 1;
    char name[32];
    for (k = 0; k < 9; k++) {
        if (m_b2[k]) { free_model(m_b2[k]); m_b2[k] = NULL; }
        snprintf(name, sizeof name, "boss2_%d.bin", k);
        m_b2[k] = load_model(name, 0);
        ok &= m_b2[k] != NULL;
    }
    b2_on = ok;
    return 1;
}

static void b2_set_anim(int a, float rate) { b2_anim = a; b2_t = 0; b2_rate = rate; }

static void b2_enter(void)
{
    static const float origin[3] = { 0, 0, 0 };
    int i, j, r, c;
    b2_dead = 0; b2_dead_t = 0; b2egg0 = NULL;
    if (!b2_on || no_enemy) return;
    b2body = en_new(K_B2BODY, origin, 0);
    if (!b2body) { b2_on = 0; return; }
    b2body->hp = 30; b2body->resist = 100; b2body->score = 300000; b2body->active = 1; b2body->flags |= 1; b2body->pos[1] = 250;
    for (i = 0; i < 8; i++) {
        leg_hp[i] = 8.75f;
        for (j = 0; j < 3; j++) {
            Enemy *e = b2armor[i][j] = en_new(K_B2ARMOR, origin, 0);
            if (!e) { b2_on = 0; return; }
            e->hp = 100; e->resist = 50; e->score = 0; e->active = 1; e->flags |= 1;
        }
    }
    for (i = 0; i < 2; i++) {
        Enemy *e = b2eye[i] = en_new(K_B2EYE, origin, 0);
        if (!e) { b2_on = 0; return; }
        e->hp = 100; e->resist = 100; e->score = 0; e->active = 1; e->flags |= 1 | 2; e->pos[1] = 400;
        eye_state[i] = 0;
    }
    for (r = 0; r < 18; r++)                    /* the eggs: x = 150 * column - 1082, z = 150 * row - 300 */
        for (c = 0; c < 14; c++)
            if (egg_map[r][c] == 'X') {
                float p[3] = { 150.0f * (float)c - 1082.0f, 100, 150.0f * (float)r - 300.0f };
                Enemy *e = en_new(K_B2EGG, p, 0);
                if (!e) continue;
                e->hp = difficulty == 3 ? 0.001f : 10.0f; e->score = 200; e->active = 1; e->flags |= 1;
                if (!b2egg0) b2egg0 = e;
            }
    if (getenv("AS_BOSSHP")) for (i = 0; i < 8; i++) leg_hp[i] = (float)atof(getenv("AS_BOSSHP"));
    memset(b2_pos, 0, sizeof b2_pos); b2_yaw = 0; b2_state = B2_WALK; b2_target = 2000; b2_maggot = 240; b2_pause = 0;
    b2_legs_alive = 8; b2_mats_ok = 0; opa_scale = 0.5f;
    b2_node1[0] = 0; b2_node1[1] = 250; b2_node1[2] = 0;
    b2_set_anim(0, 0.1f);
}

static float b2_gauge(void)
{
    float s = 0;
    int i;
    if (!b2_on || no_enemy || b2_dead) return -1.0f;
    for (i = 0; i < 8; i++) s += leg_hp[i] > 0 ? leg_hp[i] : 0;
    return (s + b2body->hp) / 100.0f;
}

static Loop b2_eye_snd[2], b2_fall_snd;      /* the eyes' flight loops (0x3C) and the collapse's (0x3F) */

static int b2_camera(float *pos)
{
    if (!b2_on || no_enemy || b2_dead) return 0;
    memcpy(pos, b2body->pos, 12);                /* the body node, 250..275 above the floor */
    return 1;
}

static int b2_done(void) { return (!b2_on || no_enemy) ? boss_wait > 600 : (b2_dead && b2_dead_t > 150); }

static void b2_killed(Enemy *e)
{
    int i;
    if (e == b2body) {
        float c[3] = { e->pos[0], 200, e->pos[2] };
        burst(c, 60, 26, 60, 0xC0C0C0);
        burst(c, 40, 14, 40, 0xFFE080);
        shake = 40;
        for (i = 0; i < MAXENEMY; i++) if (enemy[i].state != EN_FREE && enemy[i].type != K_B2EGG) enemy[i].state = EN_FREE;
        loop_off(&b2_eye_snd[0]); loop_off(&b2_eye_snd[1]); loop_off(&b2_fall_snd);
    b2_dead = 1;
        return;
    }
    if (e->type == K_B2MAGGOT || e->type == K_B2EGG) { e->mode = EM_FADE; e->flags |= 4; if (e->type == K_B2EGG) se_play(0x2F); }
    /* an armor sphere that lost all its own hit points to one hit: b2_update takes it off the leg's */
}

/* where eye i is: in its socket, or on its flight path (node 1 of its flight animation, laid on the floor) */
static void b2_eye_place(int i)
{
    static const float sock[2][3] = { { -54, 149, -6 }, { 53, 148, -4 } };
    float cs = cosf(RAD(b2_yaw)), sn = sinf(RAD(b2_yaw)), s[3], side = 0, fwdd = 0, h = 0;
    Enemy *e = b2eye[i];
    s[0] = b2_node1[0] + sock[i][0] * cs + sock[i][2] * sn; s[1] = b2_node1[1] + sock[i][1]; s[2] = b2_node1[2] - sock[i][0] * sn + sock[i][2] * cs;
    if (eye_state[i] == 8 && m_b2[3]) {
        const Anim *a = find_anim(m_b2[3], b2_state == B2_DOWN || b2_state == B2_FALL ? (i ? "eyeR2" : "eyeL2") : (i ? "eyeR" : "eyeL"));
        if (a && a->n > 1) {
            float local[12];
            sample_key(a, 1, eye_t[i] / 24.0f, local);
            side = local[9]; fwdd = -local[10]; h = local[11];
        }
    }
    e->pos[0] = s[0] + side * cs + fwdd * sn; e->pos[1] = s[1] + h; e->pos[2] = s[2] - side * sn + fwdd * cs;
    if (e->pos[1] < 96) e->pos[1] = 96;
}

static void b2_update(void)
{
    static const float steps[15] = { 2, 6, 7, 12, 15, 20, 23, 30, 36, 41, 48, 50, 55, 57, 66 };
    float prev_t, dur;
    int i, j, k;
    if (!b2_on) { if (gstate == GS_PLAY) boss_wait += 1; return; }
    if (b2_dead) {
        b2_dead_t += 1;
        for (i = 0; i < MAXENEMY; i++)          /* the eggs stay and can still be shot away */
            if (enemy[i].state != EN_FREE && enemy[i].type == K_B2EGG && enemy[i].mode == EM_FADE && (enemy[i].alpha -= 8) <= 0) enemy[i].state = EN_FREE;
        return;
    }
    if (gstate != GS_PLAY || enemy_scale <= 0) return;
    dur = m_b2[0]->anim[b2_anim].dur * 24.0f;
    prev_t = b2_t;
    b2_t += b2_rate;

    /* the legs: what the shots took from the armor spheres comes off their leg, at half value */
    if (getenv("AS_LEGSOFF") && frame_no >= atoi(getenv("AS_LEGSOFF")))     /* test aid: from that frame on every leg's armor is shot through */
        for (i = 0; i < 8; i++) if (leg_hp[i] > 0) b2armor[i][0]->hp = 0;
    b2_legs_alive = 0;
    for (i = 0; i < 8; i++) {
        float sum = 0;
        if (leg_hp[i] <= 0) continue;
        for (j = 0; j < 3; j++) { sum += 100 - b2armor[i][j]->hp; b2armor[i][j]->hp = 100; }
        leg_hp[i] -= sum;
        if (leg_hp[i] <= 0) {
            for (j = 0; j < 3; j++) { b2armor[i][j]->hp = 0; b2armor[i][j]->active = 0; b2armor[i][j]->flags |= 4; }
            burst(b2armor[i][2]->pos, 24, 14, 30, 0xC0C0C0);
            add_score(&pl[b2armor[i][0]->lock[1] > b2armor[i][0]->lock[0] ? 1 : 0], 200);
            se_play(0x37);
        } else b2_legs_alive++;
    }
    if (b2_legs_alive == 0 && (b2_state == B2_WALK || b2_state == B2_TURN || b2_state == B2_EYES)) {
        /* The collapse: 92 frames. The game changes animation through a blend (0x14C990 with rate 0.0333 a frame):
           while the blend runs the new animation stands at its start (the per-frame step 0x14F9D0 blends the old
           pose into it for as long as the progress, raised by the rate each frame, is not over 1, then switches):
           31 frames of blend and one of switching, then the animation's own 60 at half speed. Logged in the
           original (the legs' hit points written to 0 in the walk): loop 0x3F on 2 frames after the write, its
           voice stopped 92 frames later, on the frame the first eye's loop 0x3C starts. The port had 60. */
        b2_state = B2_FALL; b2_set_anim(1, 0.0f); b2_fall_hold = 32; b2body->resist = 70;
        loop_on(&b2_fall_snd, 0x3F, 0xAFF, 0x1000);     /* a loop from the collapse's start to the first frame it lies (92 frames) */
    }
    if (b2_state != B2_FALL) loop_off(&b2_fall_snd);
    /* Maggots: the first after 240 frames, then one every 30 while fewer than 20 live */
    if ((b2_maggot -= 1) <= 0) {
        b2_maggot = 30;
        if (en_count(K_B2MAGGOT) < 20) {
            Enemy *m = en_new(K_B2MAGGOT, b2body->pos, frand() * 360);
            if (m) {
                m->hp = difficulty == 3 ? 0.001f : 0.1f; m->score = 200; m->active = 1; m->target = -1;
                m->aim[0] = 0.01f + frand() * 0.02f;
                se_play_ex(0x31, 0x57F, 0x1000);        /* (the original's log: volume 0x57F, 20 of them 30 frames apart) */
            }
        }
    }
    switch (b2_state) {
    case B2_WALK:
        if (b2_t >= dur) { b2_t -= dur; prev_t -= dur; }
        for (i = 0; i < 15; i++) if (prev_t < steps[i] && b2_t >= steps[i]) se_play_ex(0x34, 0x57F, 0x999);   /* the steps: volume 0x57F, pitch 0x999 (the original's log) */
        b2_pos[2] += b2_target > b2_pos[2] ? 2.0f : -2.0f;
        if ((b2_target > 1000 && b2_pos[2] >= b2_target) || (b2_target < 1000 && b2_pos[2] <= b2_target)) {
            b2_pos[2] = b2_target;
            b2_target = b2_target > 1000 ? 0.0f : 2000.0f;
            b2_state = B2_TURN; b2_set_anim(3, 0.5f);
            b2_frac = 0; b2_yaw0 = b2_yaw; b2_yaw1 = b2_target > 1000 ? 0.0f : 180.0f;
        }
        break;
    case B2_TURN:
        if (b2_t >= dur) b2_t -= dur;
        if ((int)(prev_t / 10) != (int)(b2_t / 10)) se_play_ex(0x34, 0x57F, 0x999);
        b2_frac += 1.0f / 180.0f;
        if (b2_frac >= 1) {
            b2_frac = 1;
            b2_state = B2_EYES; b2_set_anim(2, 0.5f);
            for (i = 0; i < 2; i++) { eye_state[i] = 1; eye_delay[i] = 30.0f * (float)i; }
        }
        b2_yaw = b2_yaw0 + b2_frac * (b2_yaw1 - b2_yaw0);
        break;
    case B2_EYES:
        if (b2_t >= dur) b2_t -= dur;
        if (eye_state[0] == 0 && eye_state[1] == 0) { b2_state = B2_WALK; b2_set_anim(0, 0.1f); }
        break;
    case B2_FALL:
        if (b2_fall_hold > 0 && --b2_fall_hold == 0) b2_rate = 0.5f;
        if (b2_t >= dur) {
            b2_t = dur; b2_rate = 0; b2_state = B2_DOWN; shake = 30;
            burst(b2body->pos, 32, 16, 40, 0x606060);
        }
        break;
    case B2_DOWN:                               /* the eyes circle it, with 120 frames between their flights */
        if (eye_state[0] == 0 && eye_state[1] == 0 && (b2_pause -= 1) <= 0) {
            b2_pause = 120;
            for (i = 0; i < 2; i++) { eye_state[i] = 1; eye_delay[i] = 30.0f * (float)i; }
        }
        break;
    }
    /* the eyes */
    for (i = 0; i < 2; i++) {
        /* an eye's flight has its own looping 0x3C (the game's record: volume 0x8CC, pitch 0xCCC) from its launch
           until it is back at rest */
        if (eye_state[i] == 1 && (eye_delay[i] -= 1) <= 0) { eye_state[i] = 8; eye_t[i] = 0; loop_on(&b2_eye_snd[i], 0x3C, 0x8CC, 0xCCC); }
        else if (eye_state[i] == 8) {
            eye_t[i] += 0.1f + 0.25f * sinf(PI * eye_t[i] / 96.0f);
            if (eye_t[i] >= 96) eye_state[i] = 0;
        }
        if (eye_state[i] == 0) loop_off(&b2_eye_snd[i]);
        b2_eye_place(i);
        b2eye[i]->onscreen = on_screen(b2eye[i]->pos, 0.3f);
        en_touch(b2eye[i], 40);
    }
    /* the body's sphere is on skeleton node 1; the armor spheres are in a row down each lower leg */
    b2body->pos[0] = b2_mats_ok ? b2_node1[0] : b2_pos[0]; b2body->pos[1] = b2_node1[1]; b2body->pos[2] = b2_mats_ok ? b2_node1[2] : b2_pos[2];
    b2body->onscreen = on_screen(b2body->pos, 0.5f);
    en_touch(b2body, 10);
    for (i = 0; i < 8; i++)
        for (j = 0; j < 3 && leg_hp[i] > 0; j++) {
            Enemy *e = b2armor[i][j];
            const float *w = b2_legmat[i][1];
            float off = (i == 3 ? 112.0f : -112.0f) * (float)j;
            if (b2_mats_ok) { e->pos[0] = w[9] + w[0] * off; e->pos[1] = w[10] + w[1] * off; e->pos[2] = w[11] + w[2] * off; }
            e->onscreen = on_screen(e->pos, 0.3f);
            en_touch(e, 20);
        }
    /* Maggots and eggs */
    for (i = 0; i < MAXENEMY; i++) {
        Enemy *e = &enemy[i];
        if (e->state == EN_FREE) continue;
        if (e->type == K_B2EGG) {
            e->onscreen = on_screen(e->pos, 0.3f);
            if (e->mode == EM_FADE) { if ((e->alpha -= 8) <= 0) e->state = EN_FREE; continue; }
            for (k = 0; k < 2; k++) {           /* solid for the players */
                float dx = pl[k].pos[0] - e->pos[0], dz = pl[k].pos[2] - e->pos[2], d = sqrtf(dx * dx + dz * dz);
                if (pl[k].active && !(pl[k].flags & (PF_EXITED | PF_OUT)) && d < PRADIUS && d > 0.01f) {
                    pl[k].pos[0] = e->pos[0] + dx / d * PRADIUS; pl[k].pos[2] = e->pos[2] + dz / d * PRADIUS;
                }
            }
        } else if (e->type == K_B2MAGGOT) {
            Player *tp;
            int touched = 0;
            e->onscreen = on_screen(e->pos, 0.3f);
            if (e->mode == EM_FADE) { if ((e->alpha -= 8) <= 0) e->state = EN_FREE; continue; }
            e->anim_t += 1.0f / 24.0f;
            tp = e->target >= 0 ? &pl[e->target] : NULL;
            if (tp && !en_player_ok(tp)) { tp = NULL; e->target = -1; }
            if (!tp) {
                k = (int)(frand() * 2) & 1;
                e->target = en_player_ok(&pl[k]) ? k : en_player_ok(&pl[1 - k]) ? 1 - k : -1;
            } else {
                float g[3];
                e->yaw = turn_toward(e->yaw, atan2f(tp->pos[0] - e->pos[0], tp->pos[2] - e->pos[2]) * 180.0f / PI, e->aim[0]);
                en_forward(e, g);
                e->pos[0] += g[0] * 5; e->pos[2] += g[2] * 5; e->pos[1] = 100;
                en_walls(e, 57.6f);
            }
            for (k = 0; k < 2; k++) {
                float c[3] = { pl[k].pos[0] - e->pos[0], PRADIUS - e->pos[1], pl[k].pos[2] - e->pos[2] };
                if (en_player_ok(&pl[k]) && pl[k].inv <= 0 && sqrtf(dot3(c, c)) < 0.1f * PRADIUS + 0.9f * e->radius) { player_hit(&pl[k], 10); touched = 1; }
            }
            if (touched) { burst(e->pos, 12, 8, 14, 0xFF0000); se_play(0x37); e->mode = EM_FADE; e->flags |= 4; e->hp = 0; }
        }
    }
    if ((!b2egg0 || b2egg0->state == EN_FREE || b2egg0->type != K_B2EGG || b2egg0->mode == EM_FADE) && opa_scale < 1.5f) { b2egg0 = NULL; opa_scale += 0.025f; }
}

static void b2_draw(void)
{
    static const float one[3] = { 1, 1, 1 };
    Model *m = m_b2[0];
    const Anim *a;
    float root[12], t;
    int i, k;
    if (!b2_on || no_enemy) return;
    /* the eggs, the Opa-Opa hidden in the first one, and the Maggots */
    for (i = 0; i < MAXENEMY; i++) {
        Enemy *e = &enemy[i];
        Model *em = e->type == K_B2EGG ? m_b2[5] : e->type == K_B2MAGGOT ? m_b2[4] : NULL;
        float sc[3], fade;
        if (e->state == EN_FREE || !em || !on_screen(e->pos, 0.25f)) continue;
        if (e->flash > 0 && ((int)e->flash & 2)) continue;
        fade = e->mode == EM_FADE ? e->alpha / 255.0f : 1.0f;
        sc[0] = sc[2] = 0.4f + 0.6f * fade; sc[1] = fade;
        en_draw_one(e, em, em->na ? &em->anim[0] : NULL, e->type == K_B2MAGGOT && em->na ? fmodf((float)frame_no / 24.0f, em->anim[0].dur) : 0, 0, sc);
    }
    if (b2_eggs_only) return;                   /* the entry demo: only the eggs */
    if (m_b2[7]) {
        Enemy tmp;
        float sc[3] = { opa_scale, opa_scale, opa_scale };
        memset(&tmp, 0, sizeof tmp);
        tmp.pos[0] = -782; tmp.pos[2] = -300; tmp.yaw = 90;
        if (on_screen(tmp.pos, 0.3f)) en_draw_one(&tmp, m_b2[7], m_b2[7]->na ? &m_b2[7]->anim[0] : NULL, 0, 100, sc);
    }
    if (b2_dead) return;
    /* the skeleton model carries the walk; the shell hangs on its node 1, the leg pieces on their nodes */
    a = &m->anim[b2_anim];
    t = b2_t / 24.0f; if (t > a->dur) t = a->dur;
    root_at(root, b2_yaw, b2_pos, 1.0f);
    pose_model(m, root, a, t, NULL, 0);
    if (m->nb > 34) {
        memcpy(b2_node1, &m->world[1][9], 12);
        for (i = 0; i < 8; i++) for (k = 0; k < 2; k++) memcpy(b2_legmat[i][k], m->world[leg_nodes[i][k]], 48);
        b2_mats_ok = 1;
    }
    if (b2body->flash > 0 && ((int)b2body->flash & 2)) return;
    draw_model(m);
    if (m_b2[6]) {
        float r[12];
        memcpy(r, m->world[1], 48);
        pose_model(m_b2[6], r, m_b2[6]->na ? &m_b2[6]->anim[0] : NULL, 0, NULL, 0);
        draw_model(m_b2[6]);
    }
    for (i = 0; i < 8; i++) {
        if (leg_hp[i] <= 0) continue;
        if (b2armor[i][0]->flash > 0 && ((int)b2armor[i][0]->flash & 2)) continue;
        for (k = 0; k < 2; k++) {
            Model *lm = m_b2[1 + k];
            float r[12];
            int j;
            if (!lm) continue;
            memcpy(r, b2_legmat[i][k], 48);
            for (j = 3; j < 9; j++) r[j] *= 1.5f;                   /* drawn one and a half times as thick */
            if (i == 3 && k == 1) for (j = 0; j < 6; j++) r[j] = -r[j];
            pose_model(lm, r, lm->na ? &lm->anim[0] : NULL, 0, NULL, 0);
            draw_model(lm);
        }
    }
    for (i = 0; i < 2; i++)
        if (m_b2[8]) {
            Enemy tmp = *b2eye[i];
            tmp.yaw = b2_yaw;
            en_draw_one(&tmp, m_b2[8], m_b2[8]->na ? &m_b2[8]->anim[0] : NULL, 0, tmp.pos[1], one);
        }
}

static void b2_lights(void)
{
    int i;
    if (!b2_on || no_enemy || b2_dead) return;
    for (i = 0; i < 2; i++)
        if (eye_state[i] == 8) { spark_t(b2eye[i]->pos, 200, 0x60FFC090, VT_BLOOD0, 1); spark(b2eye[i]->pos, 60, 0xC0FFFFC0); }
}

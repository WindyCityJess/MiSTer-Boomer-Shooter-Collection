/* Alien Syndrome on the Pinedra GPU core: the last boss, stage 6 (docs/logic_boss06.md).
 * Part of as_view.c, included by as_boss.h.
 *
 * It stands at (0, 0, -350) and never moves. Only its head (a sphere of 64 on its swaying neck) takes damage, in
 * full; 100 hit points. Players are kept 555 away from it.
 * After 256 frames it repeats a round of 2560: three swipes (each sends three energy balls down one side and,
 * 40 frames later, three down the other, on fixed paths; a ball is 100 damage, which kills), then the flame
 * (one puff a frame for 178 frames, swung from side to side; 50 damage).
 */
enum { F_IDLE, F_SWIPE, F_BACK, F_RISE, F_FLAME, F_DOWN };
static Enemy *b6, *b6head;
static int b6_on, b6_dead, b6_state, b6_anim, b6_swipes, b6_launches, b6_lead, b6_nodes_ok, ball_on[2];
static float b6_dead_t, b6_t, b6_anim_t, b6_launch_t, ball_t[2], b6_head_p[3], b6_body_p[3], b6_mouth[3], b6_n3[12];
static Fire b6_fire[MAXFIRE];

static int b6_load(void)
{
    int k, ok = 1;
    char name[32];
    for (k = 0; k < 4; k++) {
        if (m_kind[K_B6BODY + k]) { free_model(m_kind[K_B6BODY + k]); m_kind[K_B6BODY + k] = NULL; }
        snprintf(name, sizeof name, "boss6_%d.bin", k);
        m_kind[K_B6BODY + k] = load_model(name, 0);
        ok &= m_kind[K_B6BODY + k] != NULL;
    }
    b6_on = ok;
    return 1;
}

static Loop b6_flame_snd;                    /* the flame's loop 0x3E */
static void b6_set(int state, int anim) { b6_state = state; b6_anim = anim; b6_anim_t = 0; b6_t = 0; loop_off(&b6_flame_snd); }

static void b6_enter(void)
{
    static const float at[3] = { 0, 0, -350 };
    static const int score[4] = { 1000000, 1500000, 2000000, 2500000 };
    b6_dead = 0; b6_dead_t = 0;
    memset(b6_fire, 0, sizeof b6_fire);
    if (!b6_on || no_enemy) return;
    b6 = en_new(K_B6BODY, at, 0); b6head = en_new(K_B6HEAD, at, 0);
    if (!b6 || !b6head) { b6_on = 0; return; }
    b6->hp = 100; b6->resist = 100; b6->score = 0; b6->active = 1; b6->flags |= 1 | 2;
    b6head->hp = getenv("AS_BOSSHP") ? (float)atof(getenv("AS_BOSSHP")) : 100; b6head->resist = 0; b6head->score = (float)score[difficulty];
    b6head->active = 1; b6head->flags |= 1; b6head->pos[1] = 300;
    b6_swipes = 0; b6_lead = 0; b6_nodes_ok = 0; ball_on[0] = ball_on[1] = 0;
    b6_set(F_IDLE, 0);
}

static float b6_gauge(void) { return (b6_on && !no_enemy && !b6_dead) ? b6head->hp / 100.0f : -1.0f; }
static int b6_done(void) { return (!b6_on || no_enemy) ? boss_wait > 600 : (b6_dead && b6_dead_t > 150); }

static int b6_camera(float *pos)
{
    if (!b6_on || no_enemy || b6_dead) return 0;
    pos[0] = 0; pos[1] = 130; pos[2] = -350;
    return 1;
}

static void b6_killed(Enemy *e)
{
    int i;
    float c[3] = { 0, 300, -350 };
    if (e != b6head) return;
    burst(c, 60, 30, 70, 0xFF6020);
    burst(e->pos, 40, 16, 40, 0xFFE080);
    shake = 60;
    for (i = 0; i < MAXENEMY; i++) enemy[i].state = EN_FREE;
    memset(b6_fire, 0, sizeof b6_fire);
    loop_off(&b6_flame_snd);
    b6_dead = 1;
}

/* the place of ball k (0..2) of group g: node k + 1 of that group's path model, 192 frames from start to end */
static int b6_ball(int g, int k, float *p)
{
    Model *pm = m_kind[K_B6BODY + 1 + g];
    static const float ident[12] = { 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0 };
    if (!ball_on[g] || !pm || !pm->na || pm->nb < 4) return 0;
    pose_model(pm, ident, &pm->anim[0], ball_t[g] / 192.0f * pm->anim[0].dur, NULL, 0);
    memcpy(p, &pm->world[k + 1][9], 12);
    return 1;
}

static void b6_update(void)
{
    float fr, p[3];
    int i, k, g;
    if (!b6_on) { if (gstate == GS_PLAY) boss_wait += 1; return; }
    if (b6_dead) { b6_dead_t += 1; return; }
    if (gstate != GS_PLAY || enemy_scale <= 0) return;
    b6->hp = 100;                               /* the body only stops shots */
    b6_t += 1;
    b6_anim_t += 0.5f / 24.0f;
    fr = b6_anim_t * 24.0f;

    switch (b6_state) {
    case F_IDLE:
        if (b6_t >= 256) { b6_set(F_SWIPE, 1 + b6_lead); b6_launches = 0; b6_launch_t = 80; }
        break;
    case F_SWIPE:                               /* one side's three balls at frame 80, the other side's at 120 */
        if (b6_launches < 2 && (b6_launch_t -= 1) <= 0) {
            g = b6_launches == 0 ? b6_lead : 1 - b6_lead;
            b6_launch_t = 40; b6_launches++;
            ball_on[g] = 1; ball_t[g] = 0;
            se_play(0x3B);
        }
        if (b6_t >= 256) b6_set(F_BACK, 3);
        break;
    case F_BACK:
        if (b6_t >= 256) {
            b6_lead ^= 1;
            if (++b6_swipes >= 3) { b6_swipes = 0; b6_set(F_RISE, 4); }
            else { b6_set(F_SWIPE, 1 + b6_lead); b6_launches = 0; b6_launch_t = 80; }
        }
        break;
    case F_RISE:
        if (b6_t >= 256) b6_set(F_FLAME, 5);
        break;
    case F_FLAME:                               /* a puff a frame in game frames 121..299, swung from side to side */
        if (b6_t > 120 && b6_t < 300) {
            float a = RAD(18.6f * sinf((b6_t - 120) * (2 * PI / 180.0f)));
            for (k = 0; k < MAXFIRE; k++)
                if (!b6_fire[k].on) {
                    Fire *q = &b6_fire[k];
                    memset(q, 0, sizeof *q);
                    q->on = 1;
                    if (b6_nodes_ok) memcpy(q->pos, b6_mouth, 12); else { q->pos[0] = 0; q->pos[1] = 138; q->pos[2] = -65; }
                    q->pos[1] = 150;
                    q->dir[0] = sinf(a); q->dir[1] = 0; q->dir[2] = cosf(a);
                    q->speed = 20 + frand() * 4; q->low = 1; q->life = 128; q->size = 256 + frand() * 64;
                    break;
                }
            if (b6_t < 122) { loop_on(&b6_flame_snd, 0x3E, 0x15FE, 0x1000); trail(192.0f / 255.0f, 120); }   /* the blur overlay, set again every frame of the flame (docs/logic_boss06.md) */   /* a loop while the flame is on */
            shake = 3;
        }
        if (b6_t >= 300) loop_off(&b6_flame_snd);
        if (b6_t >= 512) b6_set(F_DOWN, 6);
        break;
    case F_DOWN:
        if (b6_t >= 256) { b6_set(F_SWIPE, 1 + b6_lead); b6_launches = 0; b6_launch_t = 80; }
        break;
    }
    (void)fr;

    /* the spheres: the head on its node, the body on node 3 */
    if (b6_nodes_ok) { memcpy(b6head->pos, b6_head_p, 12); memcpy(b6->pos, b6_body_p, 12); }
    b6->onscreen = on_screen(b6->pos, 0.8f);
    b6head->onscreen = on_screen(b6head->pos, 0.5f);

    /* nobody comes nearer than 555 */
    for (k = 0; k < 2; k++) {
        float dx = pl[k].pos[0], dz = pl[k].pos[2] + 350, d = sqrtf(dx * dx + dz * dz);
        if (pl[k].active && !(pl[k].flags & (PF_EXITED | PF_OUT)) && d < 555 && d > 0.01f) { pl[k].pos[0] = dx / d * 555; pl[k].pos[2] = -350 + dz / d * 555; }
    }
    /* the energy balls: 100 within 195.5 */
    for (g = 0; g < 2; g++) {
        if (!ball_on[g]) continue;
        if ((ball_t[g] += 1) >= 192) { ball_on[g] = 0; continue; }
        for (i = 0; i < 3; i++) {
            if (!b6_ball(g, i, p)) continue;
            for (k = 0; k < 2; k++) {
                float c[3] = { pl[k].pos[0] - p[0], PRADIUS - p[1], pl[k].pos[2] - p[2] };
                if (en_player_ok(&pl[k]) && pl[k].inv <= 0 && sqrtf(dot3(c, c)) < 195.5f) player_hit(&pl[k], 100);
            }
        }
    }
    /* the flame's puffs: 50 */
    for (i = 0; i < MAXFIRE; i++) {
        Fire *q = &b6_fire[i];
        if (!q->on) continue;
        if (bomb_owner >= 0) { q->on = 0; continue; }
        q->age += 1;
        if (q->speed > q->low) q->speed -= 0.2f;
        q->pos[0] += q->dir[0] * q->speed; q->pos[2] += q->dir[2] * q->speed;
        q->size += 0.5f;
        for (k = 0; k < 2; k++) {
            float c[3] = { pl[k].pos[0] - q->pos[0], 0, pl[k].pos[2] - q->pos[2] };
            if (en_player_ok(&pl[k]) && pl[k].inv <= 0 && sqrtf(dot3(c, c)) < 0.5f * PRADIUS + 0.4f * q->size * (1.0f - q->age / q->life)) player_hit(&pl[k], 50);
        }
        if (q->age >= q->life) q->on = 0;
    }
}

static void b6_draw(void)
{
    static const float one[3] = { 1, 1, 1 };
    Model *m = m_kind[K_B6BODY], *face = m_kind[K_B6BODY + 3];
    const Anim *a;
    Enemy tmp;
    float t;
    if (!b6_on || no_enemy || b6_dead) return;
    a = &m->anim[(uint32_t)b6_anim < m->na ? b6_anim : 0];
    t = b6_anim == 0 ? fmodf(b6_anim_t, a->dur) : (b6_anim_t < a->dur ? b6_anim_t : a->dur);
    memset(&tmp, 0, sizeof tmp);
    tmp.pos[2] = -350;
    {
        float root[12] = { 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, -350 };
        pose_model(m, root, a, t, NULL, 0);     /* posed also in a flash frame: the spheres' places come from it */
        if (m->nb > 0x3B) {
            memcpy(b6_head_p, &m->world[0x35][9], 12); memcpy(b6_body_p, &m->world[3][9], 12); memcpy(b6_mouth, &m->world[0x3B][9], 12);
            memcpy(b6_n3, m->world[3], 48);
            b6_nodes_ok = 1;
        }
        if (b6head->flash > 0 && ((int)b6head->flash & 2)) return;
        draw_model(m);
        if (face) model_morph(face, morph_at(face, fmodf((float)frame_no / 48.0f, morph_len(face) > 0 ? morph_len(face) : 1), 1));      /* the face's expression */
        if (face && b6_nodes_ok) { pose_model(face, b6_n3, face->na ? &face->anim[0] : NULL, 0, NULL, 0); draw_model(face); }
    }
    (void)one;
}

static void b6_lights(void)
{
    float p[3];
    int i, g;
    if (!b6_on || no_enemy || b6_dead) return;
    for (g = 0; g < 2; g++)
        for (i = 0; i < 3; i++)
            if (b6_ball(g, i, p)) { spark_t(p, 230, 0x60A0FFC0, VT_SMOKE, 1); spark(p, 110, 0xFFFFFFFF); }
    for (i = 0; i < MAXFIRE; i++) {
        const Fire *q = &b6_fire[i];
        if (q->on && i % 3 == 0) spark_t(q->pos, q->size * (0.25f + 0.45f * q->age / q->life), 0xFF702000 | (uint32_t)(200.0f * (1.0f - q->age / q->life)), VT_BLOOD0, 1);
    }
    spark(b6head->pos, 70, 0xFF404050);         /* the weak point */
}

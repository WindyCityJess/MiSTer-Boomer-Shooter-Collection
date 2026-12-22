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
static float b4_dead_t, b4_t, b4_anim_t, b4_yaw0, b4_head[3], b4_arm[6][3], b4_root[2][3], worm_t[10], worm_anim_t[10], worm_wait[10];
static int b4_nodes_ok;
static float worm_tip[10][3], worm_base[10][3], worm_ptip[10][3], worm_pbase[10][3];    /* a swiping worm's head tip and base, now and at the pose before */
static int worm_pose_f[10], worm_ppose_f[10];   /* the frames of those two poses */
typedef struct { int on, kind; float pos[3], dir[3], speed, low, steer, age, life, size; } Fire;   /* kind 0 puff, 1 fireball */
#define MAXFIRE 160
static Fire b4_fire[MAXFIRE];
static struct { int on; float pos[3], ax[3], R, Rt, W, kr, kw, f; } b4_ring[6];      /* the fireballs' launch rings (b4_rings) */
static int b4_ring_frame = -1;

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

static void b4_holefire_reset(void);
static void b4_enter(void)
{
    b4_holefire_reset();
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
    {   /* a test: AS_B4POS=x,z keeps player 1 there (beside a worm's hole: its swipe); hits are printed with AS_TELE */
        static int tp4 = -1;
        static float px, pz;
        if (tp4 < 0) { const char *e = getenv("AS_B4POS"); tp4 = e && sscanf(e, "%f,%f", &px, &pz) == 2; }
        if (tp4) { pl[0].pos[0] = px; pl[0].pos[2] = pz; }
    }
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
        if (b4_t >= 50 && !b4_fired) { b4_fired = 1; se_play_ex(0x32, 0x57F, 0x1000); shake = 12; burst(b4->pos, 24, 16, 34, 0xC0A080); }
        if (b4_t >= 120) {
            b4_fired = 0; b4_t = 0; b4_anim_t = 0;
            if (frand() < 0.5f && !getenv("AS_B4BALLS")) { b4_state = H_FLAME;      /* (AS_B4BALLS: a test, always the fireballs) */ b4_anim = 2; b4_yaw0 = b4->yaw; b4_turn_dir = frand() < 0.5f ? -1 : 1; }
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
            trail(192.0f / 255.0f, 60);         /* the blur overlay, set again every frame of the flame (docs/logic_boss04.md) */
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
            se_play(0x3B); se_play(0x2A);           /* (both in the original's log, on the same frame) */
            for (i = 0; i < 6; i++) {
                Fire *p = b4_new_fire();
                float a = RAD(b4->yaw + ((float)i - 2.5f) * 40.0f);
                if (!p) break;
                p->kind = 1;
                if (b4_nodes_ok) memcpy(p->pos, b4_arm[i], 12);
                else { p->pos[0] = b4->pos[0]; p->pos[1] = 300; p->pos[2] = b4->pos[2]; }
                p->dir[0] = sinf(a); p->dir[1] = 0; p->dir[2] = cosf(a);
                /* the game: away from the root of the ball's own arm, in space (0x1742FC; nodes 4, 6, 8 hang on node 2
                   and 0xB, 0xD, 0xF on node 9). The port had a flat fan of 200 degrees. */
                if (b4_nodes_ok) {
                    int kk;
                    for (kk = 0; kk < 3; kk++) p->dir[kk] = b4_arm[i][kk] - b4_root[i / 3][kk];
                    norm(p->dir);
                }
                p->speed = 18 + frand() * 2; p->low = 8 + frand() * 2; p->steer = 0.03f + frand() * 0.01f; p->life = 240;
                /* the ring a ball leaves where it starts (Boss04HFlameProc 0x1746F0 -> VFXND_Ring 0x13CC30) */
                b4_ring[i].on = 1; memcpy(b4_ring[i].pos, p->pos, 12); memcpy(b4_ring[i].ax, p->dir, 12);
                b4_ring[i].R = b4_ring[i].W = 64; b4_ring[i].Rt = 224 + 32 * frand(); b4_ring[i].kr = 0.075f + 0.025f * frand();
                b4_ring[i].kw = 0.1f + 0.05f * frand(); b4_ring[i].f = 1;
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
        /* (the game's choice goes by the distance in space from the player's place, 135 high, to the hole on the floor:
           0x18EE30; ninth pass) */
        if ((tp = nearest_player(e->pos, 1))) { dx = tp->pos[0] - e->pos[0]; dz = tp->pos[2] - e->pos[2]; d = sqrtf(dx * dx + dz * dz + PRADIUS * PRADIUS); }
        switch (worm_state[i]) {
        case H_HIDDEN:
            if (worm_t[i] >= worm_wait[i]) {
                worm_state[i] = H_RISE; worm_t[i] = 0; worm_anim[i] = 1; worm_anim_t[i] = 0; e->flags &= ~(2 | 4);
                /* every worm's rise asks for 0x32 at volume 0x57F, as the boss's (the original's log, logs_open23_4.txt:
                   ten of them between 112 and 159 frames into the fight, and again with every wave) */
                se_play_ex(0x32, 0x57F, 0x1000);
                if (tp) e->yaw = atan2f(dx, dz) * 180.0f / PI;
            }
            break;
        case H_RISE:
            if (worm_t[i] >= 80) {
                worm_t[i] = 0; worm_anim_t[i] = 0; worm_fired[i] = 0;
                if (tp) e->yaw = atan2f(dx, dz) * 180.0f / PI;
                if (d <= 320) { worm_state[i] = H_SWIPE; worm_anim[i] = 2; worm_pose_f[i] = worm_ppose_f[i] = -100; }
                else if (d <= 640) { worm_state[i] = H_SHOT; worm_anim[i] = 3; }
                else { worm_state[i] = H_WAIT; worm_anim[i] = 0; }
            }
            break;
        case H_SWIPE:
            /* Ninth pass (0x174B30, raw 0x175968..; the original run with the player 250 from a swiping worm's hole:
               logs_o8_worm.txt): the swipe's sound 0x30 comes on its 41st frame (121 frames after the rise's 0x32; the
               port had it at the swipe's start), and from that frame to the animation's end the head hurts: 45 to a
               player (not blinking) within 40.5 of the path the head's tip or its base has swept since the last
               frame (tip = base + 1.1 times (node 0xE - node 0xC)), all at the players' height. The original's
               player standing 250 from the hole is not reached; the port had hurt everybody within 320 of the hole.
               The two points come from the worm's posed bones (b4_draw): a worm that is not on the screen hurts
               nobody. */
            if (worm_t[i] > 40.001f && !worm_fired[i]) { worm_fired[i] = 1; se_play(0x30); }
            if (worm_t[i] > 40.001f && worm_pose_f[i] >= frame_no - 3 && worm_ppose_f[i] >= worm_pose_f[i] - 4)
                for (k = 0; k < 2; k++) {
                    float c[3] = { pl[k].pos[0], PRADIUS, pl[k].pos[2] };
                    float t0[3] = { worm_ptip[i][0], PRADIUS, worm_ptip[i][2] }, t1[3] = { worm_tip[i][0], PRADIUS, worm_tip[i][2] };
                    float b0[3] = { worm_pbase[i][0], PRADIUS, worm_pbase[i][2] }, b1[3] = { worm_base[i][0], PRADIUS, worm_base[i][2] };
                    if (en_player_ok(&pl[k]) && pl[k].inv <= 0 && (seg_point_dist(t0, t1, c) < 0.3f * PRADIUS || seg_point_dist(b0, b1, c) < 0.3f * PRADIUS))
                        player_hit(&pl[k], 45);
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
                se_play_ex(0x31, 0x699, 0x1000);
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
        if (p->speed > p->low) p->speed -= 0.2f;       /* (the game's 0.2 for the balls too; the port had 0.1) */
        if (p->kind == 1 && (tp = nearest_player(p->pos, 1))) {
            /* steered in space toward the player's place (Vec3SteerToward 0x141EC0), never under 32 */
            float d[3] = { tp->pos[0] - p->pos[0], PRADIUS - p->pos[1], tp->pos[2] - p->pos[2] };
            norm(d);
            p->dir[0] += d[0] * p->steer; p->dir[1] += d[1] * p->steer; p->dir[2] += d[2] * p->steer;
            norm(p->dir);
        }
        if (p->kind == 1 && p->pos[1] < 32) p->pos[1] = 32;
        if (p->kind == 1 && fx_tex) {
            /* The game gives every fireball a stream of sprites (VFXND_DischargeSprite: the splat picture added as
               light, 128..160 across growing 4..8 a frame, drifting back along the path at 2..4, 31 frames, from
               (255, 160, 16) to (16, 16, 255) with no alpha) and a ribbon of 60 points, 32 wide, in the same
               colors (Boss04HFlameProc 0x174140). Seen in the original (pictures o23e_e3B_1_19, o23e_f1500): yellow-
               orange flame tongues that drag long violet trails. The port drew a round orange glow. Here: one
               orange sprite and one violet streak (the path's last step, fading over 60 frames) a frame; on the
               MiSTer every second frame.
               Ninth pass (read: launch 0x174484, DischargeSprite 0x13AC30, TraceVEC3 0x13B460): a sprite's four
               channels all step from (255, 160, 16, 255) to (16, 16, 255, 0) over its 31 frames, so the stream turns
               violet as it thins (the port's stayed orange); the ribbon is 32 half wide at the head and nothing at
               its 60th point, in the same two colors along its length: here a piece a frame that goes that way
               over 60 frames. The MiSTer keeps its pair as it was. */
            float back[3] = { -p->dir[0], -p->dir[1], -p->dir[2] };
            if (!vfx_light_blast || (frame_no & 1)) {
                VP *q;
                if (!vfx_light_blast) { vp_clerp = 1; vp_rgb2 = 0x1010FF; }
                vp_scatter(VT_BLOOD0, 1, 1, p->pos, back, 0.2f, 0, 128, 160, 4, 8, 2, 4, 0, 0, 4, 0, -10000, 31, 31, 0xFFA010, 255, 0);
                vp_clerp = 0;
                if ((q = vp_new())) {
                    float step = p->speed * (vfx_light_blast ? 2.0f : 1.0f);
                    q->tex = VT_SHOT; q->blend = 1; q->kind = VK_STREAK;
                    memcpy(q->pos, p->pos, 12); memcpy(q->d, p->dir, 12);
                    q->len = step + 6; q->hw = 16; q->alpha = 200; q->astep = 200.0f / 60.0f; q->rgb = 0x7050FF;
                    if (!vfx_light_blast) { q->hw = 32; q->alpha = 255; q->astep = 255.0f / 60.0f; q->rgb = 0xFFA010; q->rgb2 = 0x1010FF; q->clerp = 1; }
                }
            }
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
            memcpy(b4_root[0], &m->world[2][9], 12); memcpy(b4_root[1], &m->world[9][9], 12);      /* the two arms' roots */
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
        if (worm_state[i] == H_SWIPE) icache[i].ok = 0;         /* posed anew every picture: its head's place is taken below */
        en_draw_cached(&tmp, wm, a, t, 0, one, i);
        if (worm_state[i] == H_SWIPE && wm->nb > 0xE && worm_pose_f[i] != frame_no) {      /* the swipe's two points (b4_update) */
            int kk;
            memcpy(worm_ptip[i], worm_tip[i], 12); memcpy(worm_pbase[i], worm_base[i], 12); worm_ppose_f[i] = worm_pose_f[i];
            memcpy(worm_base[i], &wm->world[0xC][9], 12);
            for (kk = 0; kk < 3; kk++) worm_tip[i][kk] = worm_base[i][kk] + 1.1f * (wm->world[0xE][9 + kk] - worm_base[i][kk]);
            worm_pose_f[i] = frame_no;
        }
    }
}

/* The fire in the pools: the boss task puts one of the game's FireLine effects into each of the twelve holes before
 * anything else (0x174B30 through 0x1425D0; the effect itself 0x138A90, read from the program), and they burn through
 * the entry demo and the fight until the boss dies. Seen in the original as thin pale sparks that rise from the pools
 * (pictures s5b_d60, s5b_d120). Per hole 32 lines (the two large ones, scale s = 1.5) or 16 (s = 1): a line starts at
 * the hole's middle 128 under the floor in a chance direction, its head `length` (16 s .. 24 s) ahead of its tail;
 * every frame the tail follows the head at that length, the direction is pulled by 0.1 toward a point 512 s above
 * the start (off by up to 32 s each way) and the head moves 8 s .. 16 s along it; the line goes from full to nothing
 * over 30 to 60 frames and starts again. Colors (255, 224, 224) at the head and (255, 128, 32) at the tail, added as
 * light. The game draws one-pixel lines; here quads a little over a pixel wide at their distance, as the
 * port draws no GL lines anywhere. 224 small quads: no cost to speak of. */
typedef struct { int on; float head[3], tail[3], tgt[3], d[3], len, speed, a, astep; } HoleLine;
static HoleLine b4_hl[2 * 32 + 10 * 16];
static int b4_hl_frame = -1;
static void b4_holefire_reset(void) { memset(b4_hl, 0, sizeof b4_hl); }

static void b4_holefire(void)
{
    int h, i, k, at = 0;
    if (frame_no != b4_hl_frame) {
        b4_hl_frame = frame_no;
        for (h = 0; h < 12; h++) {
            float s = h < 2 ? 1.5f : 1.0f;
            int n = h < 2 ? 32 : 16;
            for (i = 0; i < n; i++, at++) {
                HoleLine *l = &b4_hl[at];
                float v[3], m;
                if (!l->on) {
                    if (b4_dead) continue;          /* told to end at the boss's death: no new lines */
                    l->tail[0] = b4_hole[h][0]; l->tail[1] = -128; l->tail[2] = b4_hole[h][1];
                    for (k = 0; k < 3; k++) { l->tgt[k] = l->tail[k] + (k == 1 ? 512 * s : 0) + 32 * s * rnd11(); l->d[k] = rnd11(); }
                    norm(l->d);
                    l->len = rr(16 * s, 24 * s); l->speed = rr(8 * s, 16 * s);
                    for (k = 0; k < 3; k++) l->head[k] = l->tail[k] + l->d[k] * l->len;
                    l->a = 255; l->astep = 255.0f / rr(30, 60); l->on = 1;
                    continue;
                }
                for (k = 0; k < 3; k++) v[k] = l->tail[k] - l->head[k];
                norm(v);
                for (k = 0; k < 3; k++) l->tail[k] = l->head[k] + v[k] * l->len;
                if ((l->a -= l->astep) <= 0) l->on = 0;
                for (k = 0; k < 3; k++) v[k] = l->tgt[k] - l->head[k];
                norm(v);
                for (k = 0; k < 3; k++) l->d[k] += v[k] * 0.1f;
                norm(l->d);
                m = l->speed;
                for (k = 0; k < 3; k++) l->head[k] += l->d[k] * m;
            }
        }
    }
    glDisable(GL_TEXTURE_2D);
    glBegin(GL_QUADS);
    for (i = 0; i < (int)(sizeof b4_hl / sizeof b4_hl[0]); i++) {
        const HoleLine *l = &b4_hl[i];
        float toeye[3], along[3], side[3], hw;
        if (!l->on || (l->head[1] < 0 && l->tail[1] < 0)) continue;    /* under the floor: hidden by the pool anyway */
        for (k = 0; k < 3; k++) { toeye[k] = l->head[k] - eye[k]; along[k] = l->tail[k] - l->head[k]; }
        hw = dot3(toeye, fwd) * tanf(RAD(fov_half_deg)) / 240.0f * 0.6f;     /* a little over a pixel wide at its distance */
        if (hw <= 0) continue;
        cross(side, toeye, along);
        norm(side);
        side[0] *= hw / 1.7f; side[1] *= hw / 1.7f; side[2] *= hw / 1.7f;
        glColor4ub(255, 224, 224, (uint8_t)l->a);
        glVertex3f(l->head[0] - side[0] * 1.7f, l->head[1] - side[1] * 1.7f, l->head[2] - side[2] * 1.7f);
        glVertex3f(l->head[0] + side[0] * 1.7f, l->head[1] + side[1] * 1.7f, l->head[2] + side[2] * 1.7f);
        glColor4ub(255, 128, 32, (uint8_t)l->a);
        glVertex3f(l->tail[0] + side[0] * 1.7f, l->tail[1] + side[1] * 1.7f, l->tail[2] + side[2] * 1.7f);
        glVertex3f(l->tail[0] - side[0] * 1.7f, l->tail[1] - side[1] * 1.7f, l->tail[2] - side[2] * 1.7f);
    }
    glEnd();
    glEnable(GL_TEXTURE_2D);
}

/* The fireballs' launch rings (VFXND_Ring 0x13CC30 with the arguments of 0x1746F0, read in the eighth pass): 32
   untextured quads, two-sided, added as light, in the plane across the ball's direction at the place it started
   from: outer edge at R in (255, 160, 16), inner edge at R - W in (16, 16, 255) with no alpha; R from 64 toward
   224..256 by 0.075..0.1 of the rest a frame, W from 64 toward 32 by 0.1..0.15, fading in a straight line over 60
   frames: a disc 128 across that opens into a thin ring about 480 across. 16 segments on the MiSTer. */
static void b4_rings(void)
{
    int i, k, j, seg = vfx_light_blast ? 16 : 32, step = frame_no != b4_ring_frame, begun = 0;
    GLboolean cull = glIsEnabled(GL_CULL_FACE);
    b4_ring_frame = frame_no;
    for (i = 0; i < 6; i++) {
        float u[3], v[3], upv[3] = { 0, 1, 0 };
        if (!b4_ring[i].on) continue;
        cross(u, b4_ring[i].ax, upv);
        norm(u);
        cross(v, b4_ring[i].ax, u);
        norm(v);
        if (!begun) { glDisable(GL_TEXTURE_2D); if (cull) glDisable(GL_CULL_FACE); glBegin(GL_QUADS); begun = 1; }
        for (j = 0; j < seg; j++) {
            float a0 = 2 * PI * (float)j / (float)seg, a1 = 2 * PI * (float)(j + 1) / (float)seg, ro = b4_ring[i].R, ri = b4_ring[i].R - b4_ring[i].W;
            float c0 = cosf(a0), s0 = sinf(a0), c1 = cosf(a1), s1 = sinf(a1), q[4][3];
            for (k = 0; k < 3; k++) {
                q[0][k] = b4_ring[i].pos[k] + (u[k] * c0 + v[k] * s0) * ro; q[1][k] = b4_ring[i].pos[k] + (u[k] * c1 + v[k] * s1) * ro;
                q[2][k] = b4_ring[i].pos[k] + (u[k] * c1 + v[k] * s1) * ri; q[3][k] = b4_ring[i].pos[k] + (u[k] * c0 + v[k] * s0) * ri;
            }
            glColor4ub(255, 160, 16, (uint8_t)(255 * b4_ring[i].f)); glVertex3fv(q[0]); glVertex3fv(q[1]);
            glColor4ub(16, 16, 255, 0); glVertex3fv(q[2]); glVertex3fv(q[3]);
        }
        if (step) {
            b4_ring[i].R += b4_ring[i].kr * (b4_ring[i].Rt - b4_ring[i].R); b4_ring[i].W += b4_ring[i].kw * (32 - b4_ring[i].W);
            if ((b4_ring[i].f -= 1.0f / 60.0f) <= 0) b4_ring[i].on = 0;
        }
    }
    if (begun) { glEnd(); glEnable(GL_TEXTURE_2D); if (cull) glEnable(GL_CULL_FACE); }
}

static void b4_lights(void)
{
    int i;
    if (b4_on && !no_enemy) b4_holefire();
    if (!b4_on || no_enemy || b4_dead) return;
    b4_rings();
    for (i = 0; i < MAXFIRE; i++) {
        const Fire *p = &b4_fire[i];
        if (!p->on) continue;
        if (p->kind) { spark_t(p->pos, 70, 0xFFA010E0, VT_BLOOD0, 1); spark(p->pos, 40, 0xFFFFC0FF); }
        else {
            /* A puff of the flame, in the game's colors (Boss04FlameProc 0x1738E0): (96, 32, 255) at the mouth to
               (255, 128, 16) at its end, alpha 255 to nothing, over its 128 frames; the splat picture `size` across,
               added as light. Seen in the original (pictures o23e_f540, o23e_f600): a purple stream with a pink-
               white middle that ends orange. The port's was orange all along, every third puff.
               On the MiSTer every third puff, twice as strong in color. */
            float g = p->age / p->life;
            int cr = (int)(96 + 159 * g), cg = (int)(32 + 96 * g), cb = (int)(255 - 239 * g);
            if (vfx_light_blast) { if (i % 3) continue; cr = cr * 2 > 255 ? 255 : cr * 2; cg = cg * 2 > 255 ? 255 : cg * 2; cb = cb * 2 > 255 ? 255 : cb * 2; }
            spark_t(p->pos, p->size * 0.5f, (uint32_t)cr << 24 | (uint32_t)cg << 16 | (uint32_t)cb << 8 | (uint32_t)(255.0f * (1.0f - g)), VT_BLOOD0, 1);
        }
    }
}

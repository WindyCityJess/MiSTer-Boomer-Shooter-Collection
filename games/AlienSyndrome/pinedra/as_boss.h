/* Alien Syndrome on the Pinedra GPU core: the boss of stage 0's boss room (docs/logic_boss00.md).
 * Part of as_view.c, after as_enemy.h. Stage 1's boss is in as_boss1.h, stage 2's in as_boss2.h, stage 3's in as_boss3.h; a boss room without
 * a boss is cleared after
 * a wait.
 *
 * 36 parts, all in the enemy list so that the players' shots find them:
 *   part 0       the boss: 100 hit points, radius 300. Phase 1: stands at the origin behind two turning rings and
 *                takes 5 % of a shot's damage; every 120 frames it casts out its walkers. Phase 2 (rings gone, or
 *                50 hit points left): walks at a player, slams (450 around its hand, 50 damage) and throws three
 *                bombs in turn, faster the weaker it is.
 *   parts 1-8    walkers: fly out as blobs, hatch, walk at the nearest player; 3 hit points
 *   parts 9-11   bombs: bounce, come to rest, explode 60 frames later (512, 50 damage); can be shot down
 *   parts 12-35  ring slimes: 10 at 450 and 14 at 620 around the room's middle; 10 hit points
 */
enum { BS_IDLE = 0, BS_CAST = 1, BS_WALK = 4, BS_CHANGE = 7, BS_SLAM = 8, BS_THROW = 9, BS_TURN = 0xC };
enum { PS_WALK = 0, PS_ARMED = 1, PS_DIE = 3, PS_BOOM = 8, PS_FLY = 0xC, PS_HATCH = 0xD, PS_FADE = 0x11, PS_OFF = 0x12 };
#define BPARTS 36
static Enemy *bpart[BPARTS];
static int b_on, b_state, b_toggle, b_next, b_done_once, b_dead, b_suicide, b_target;
static float b_timer, b_anim_t, b_ring1, b_ring2, b_node8[3], b_node26[3], b_aim[2], b_dead_t, b_slam[3];
static int b_anim;
static float boss_wait;

#include "as_boss1.h"
#include "as_boss2.h"
#include "as_boss3.h"
#include "as_boss4.h"
#include "as_boss5.h"
#include "as_boss6.h"

/* every boss kind's models, and the stage 3 boss's own set */
static void boss_models_free(void)
{
    int k;
    icache_reset();
    for (k = K_STAGE_END; k < NKIND; k++) if (m_kind[k]) { free_model(m_kind[k]); m_kind[k] = NULL; }
    for (k = 0; k < 9; k++) if (m_b2[k]) { free_model(m_b2[k]); m_b2[k] = NULL; }
}

static int boss_load(void)
{
    if (stage == 1) return b1_load();
    if (stage == 2) return b2_load();
    if (stage == 3) return b3_load();
    if (stage == 4) return b4_load();
    if (stage == 5) return b5_load();
    if (stage == 6) return b6_load();
    {
    static const int kinds[5] = { K_BOSS0, K_ASLIME, K_BSLIME, K_GSLIME, K_TSLIME };
    int k, ok = 1;
    char name[32];
    for (k = 0; k < 5; k++) {
        if (m_kind[kinds[k]]) { free_model(m_kind[kinds[k]]); m_kind[kinds[k]] = NULL; }
        snprintf(name, sizeof name, "boss%d_%d.bin", stage, k);
        m_kind[kinds[k]] = load_model(name, 0);
        ok &= m_kind[kinds[k]] != NULL;
    }
    b_on = ok && stage == 0;
    }
    return 1;                                   /* the room itself can always be entered */
}

static void bpart_off(Enemy *e) { e->mode = PS_OFF; e->hp = 0; e->active = 0; e->flags |= 4; }

/* b_anim_hold: frames for which a new animation stands at its start: the game changes some animations through a
 * blend (0x14F7B0 with its blend flag), during which the new one does not run: floor(1 / rate) + 2 frames. Of this
 * boss's changes the cast (rate 1.0: 3 frames) and the change of form (rate 3.0: 2 frames) blend; the others are
 * set at once. (Confirmed in the original on two other blends: the stage 3 boss's collapse, 32 frames, and a
 * rescued prisoner's release, 4 frames.) */
static float b_anim_hold;
static void boss_set_anim(int a) { b_anim = a; b_anim_t = 0; b_done_once = 0; b_anim_hold = 0; }

/* The boss's hum (sound 0x33, a looping sample): the game starts it with the boss's task and again whenever the
 * boss walks, and stops it when an attack is chosen and at death (docs/logic_boss00.md; the original's log shows
 * the start before the entry demo and the stop at the death). */
static int b_hum;
static void b_hum_on(void) { if (!b_hum) b_hum = se_loop_ex(0x33, 0xAFF, 0x1000); }

static void boss_enter(void)
{
    static const float origin[3] = { 0, 0, 0 };
    int i;
    boss_wait = 0; b_dead = 0; b_dead_t = 0;
    if (stage == 1) { b1_enter(); return; }
    if (stage == 2) { b2_enter(); return; }
    if (stage == 3) { b3_enter(); return; }
    if (stage == 4) { b4_enter(); return; }
    if (stage == 5) { b5_enter(); return; }
    if (stage == 6) { b6_enter(); return; }
    if (!b_on || no_enemy) return;
    for (i = 0; i < BPARTS; i++) {
        int k = i == 0 ? K_BOSS0 : i < 9 ? K_ASLIME : i < 12 ? K_BSLIME : K_GSLIME;
        Enemy *e = bpart[i] = en_new(k, origin, 0);
        if (!e) { b_on = 0; return; }
        e->resist = 10;                         /* the helpers take 90 % of a hit */
        e->active = 1;
        if (i == 0) { e->resist = 95; e->score = 100000; e->pos[1] = 110; e->flags |= 2; if (getenv("AS_BOSSHP")) e->hp = (float)atof(getenv("AS_BOSSHP")); }
        else if (i < 12) bpart_off(e);
        else { e->pos[1] = 164; e->anim = i - 12 < 10 ? 1 : 0; }
    }
    b_state = BS_IDLE; b_timer = 120; b_toggle = 0; b_suicide = 0; b_target = -1;
    b_ring1 = b_ring2 = 0;
    boss_set_anim(0);
    b_hum = 0; b_hum_on();
    b_node8[0] = b_node8[2] = b_node26[0] = b_node26[2] = 0; b_node8[1] = 100; b_node26[1] = 300;
}

/* a helper or the boss has lost its last hit point to a player's shot */
static void boss_child_killed(Enemy *e)
{
    int i;
    if (stage == 1) { b1_killed(e); return; }
    if (stage == 2) { b2_killed(e); return; }
    if (stage == 3) { b3_killed(e); return; }
    if (stage == 4) { b4_killed(e); return; }
    if (stage == 5) { b5_killed(e); return; }
    if (stage == 6) { b6_killed(e); return; }
    if (e == bpart[0]) {                        /* the boss: everything goes at once */
        float c[3] = { e->pos[0], 200, e->pos[2] };
        burst(c, 60, 26, 60, 0xFF4020);
        burst(c, 40, 14, 40, 0xFFE080);
        shake = 40;
        for (i = 0; i < BPARTS; i++) bpart[i]->state = EN_FREE;
        memset(eshot, 0, sizeof eshot);
        b_dead = 1;
        se_stop(&b_hum);
        return;
    }
    for (i = 12; i < BPARTS; i++)
        if (e == bpart[i]) { e->mode = PS_DIE; e->anim = 2; e->anim_t = -3 * 0.5f / 24.0f; return; }     /* (a blend of rate 1.0: 3 frames at its start) */
    e->mode = PS_FADE;                          /* a walker or a bomb: fades away (a bomb shot down does not explode) */
}

static int boss_done(void)
{
    if (stage == 1) return b1_done();
    if (stage == 2) return b2_done();
    if (stage == 3) return b3_done();
    if (stage == 4) return b4_done();
    if (stage == 5) return b5_done();
    if (stage == 6) return b6_done();
    if (!b_on || no_enemy) return boss_wait > 600;
    return b_dead && b_dead_t > 150;
}

static int boss_camera(float *pos)
{
    if (stage == 1) return b1_camera(pos);
    if (stage == 2) return b2_camera(pos);
    if (stage == 3) return b3_camera(pos);
    if (stage == 4) return b4_camera(pos);
    if (stage == 5) return b5_camera(pos);
    if (stage == 6) return b6_camera(pos);
    if (!b_on || no_enemy || b_dead) return 0;
    pos[0] = bpart[0]->pos[0]; pos[1] = 266; pos[2] = bpart[0]->pos[2];
    return 1;
}

static float boss_gauge(void)
{
    if (stage == 1) return b1_gauge();
    if (stage == 2) return b2_gauge();
    if (stage == 3) return b3_gauge();
    if (stage == 4) return b4_gauge();
    if (stage == 5) return b5_gauge();
    if (stage == 6) return b6_gauge();
    return (b_on && !no_enemy && !b_dead) ? bpart[0]->hp / 100.0f : -1.0f;
}

/* every living player whose center is within r of c: an attack's hit (0x18D350, no test of the blink timer here) */
static void boss_blast(const float *c, float r, float dmg)
{
    int k;
    for (k = 0; k < 2; k++) {
        float d[3] = { pl[k].pos[0] - c[0], PRADIUS - c[1], pl[k].pos[2] - c[2] };
        if (en_player_ok(&pl[k]) && sqrtf(dot3(d, d)) < r) player_hit(&pl[k], dmg);
    }
}

static void boss_update(void)
{
    Enemy *b;
    Player *tp;
    float sp, f[3], fr, dur;
    int i, rings = 0;
    /* test aid AS_BOSSDIE=<frame>: the stage 3 boss's body is killed at that frame of the run (its legs and the
       eggs in the way make it slow to reach with a scripted pad) */
    if (stage == 2 && getenv("AS_BOSSDIE") && frame_no == atoi(getenv("AS_BOSSDIE")) && b2_on && !b2_dead) b2_killed(b2body);
    if (stage == 4 && getenv("AS_BOSSDIE") && frame_no == atoi(getenv("AS_BOSSDIE")) && b4_on && !b4_dead) b4_killed(b4);   /* (it is under the floor most of the time) */
    if (stage == 6 && getenv("AS_BOSSDIE") && frame_no == atoi(getenv("AS_BOSSDIE")) && b6_on && !b6_dead) b6_killed(b6head);   /* (only its swaying head takes damage) */
    if (stage == 1) { b1_update(); return; }
    if (stage == 2) { b2_update(); return; }
    if (stage == 3) { b3_update(); return; }
    if (stage == 4) { b4_update(); return; }
    if (stage == 5) { b5_update(); return; }
    if (stage == 6) { b6_update(); return; }
    if (!b_on) { if (gstate == GS_PLAY) boss_wait += 1; return; }
    if (b_dead) { b_dead_t += 1; return; }
    if (gstate != GS_PLAY || enemy_scale <= 0) return;
    b = bpart[0];
    /* below half its hit points the boss's own clock runs faster, up to twice */
    sp = b->hp > 50 ? 1.0f : 2.0f - b->hp / 50.0f;
    if (b_anim_hold > 0) b_anim_hold -= 1; else b_anim_t += 0.5f / 24.0f * sp;
    fr = b_anim_t * 24.0f;
    dur = m_kind[K_BOSS0]->anim[b_anim].dur;
    for (i = 12; i < BPARTS; i++) rings += bpart[i]->hp > 0;
    tp = b_target >= 0 ? &pl[b_target] : NULL;
    if (tp && !en_player_ok(tp)) { tp = NULL; b_target = -1; }
    en_forward(b, f);

    switch (b_state) {
    case BS_IDLE:
        if (rings == 0 || b->hp <= 50) { b_state = BS_CHANGE; boss_set_anim(2); b_anim_hold = 2; b_suicide = 1; b->resist = 50; break; }
        if ((b_timer -= sp) <= 0) {
            for (i = 1; i < 9; i++) if (bpart[i]->mode == PS_OFF) break;
            if (i < 9) { b_timer = 120; b_state = BS_CAST; boss_set_anim(1); b_anim_hold = 3; }
        }
        break;
    case BS_CAST:
        if (fr >= 25 && !b_done_once) {         /* every free walker is cast out, in eight fixed directions */
            int any = 0;
            b_done_once = 1;
            for (i = 1; i < 9; i++) {
                Enemy *e = bpart[i];
                float yaw = 22.5f + 45.0f * (float)(i - 1), v[3] = { 0, 0.70710678f, 0.70710678f };
                if (e->mode != PS_OFF) continue;
                memcpy(e->pos, b_node26, 12);
                e->vel[0] = sinf(RAD(yaw)) * v[2] * (14 + frand() * 4); e->vel[1] = v[1] * (14 + frand() * 4);
                e->vel[2] = cosf(RAD(yaw)) * v[2] * (14 + frand() * 4);
                e->yaw = yaw; e->mode = PS_FLY; e->hp = difficulty == 3 ? 0.001f : 3.0f; e->alpha = 255; e->active = 1;
                e->flags |= 4; e->target = -1; e->anim = 0; e->anim_t = 0;
                any = 1;
            }
            if (any) { se_play(0x2F); burst(b_node26, 16, 12, 24, 0xFF4020); }
        }
        if (b_anim_t >= dur) { b_state = BS_IDLE; boss_set_anim(0); }
        break;
    case BS_CHANGE:
        if (b_anim_t >= dur) { b_state = BS_WALK; boss_set_anim(6); b_hum_on(); }
        break;
    case BS_WALK:
        if (!tp) { tp = nearest_player(b->pos, 1); b_target = tp ? (int)(tp - pl) : -1; }
        else {
            b->yaw = turn_toward(b->yaw, atan2f(tp->pos[0] - b->pos[0], tp->pos[2] - b->pos[2]) * 180.0f / PI, 0.01f * sp);
            en_forward(b, f);
            b->pos[0] += f[0] * 3 * sp; b->pos[2] += f[2] * 3 * sp;
            if (b->pos[0] < -800) b->pos[0] = -800;
            if (b->pos[0] > 800) b->pos[0] = 800;
            if (b->pos[2] < -800) b->pos[2] = -800;
            if (b->pos[2] > 1500) b->pos[2] = 1500;
        }
        if ((b_timer -= sp) <= 0) {             /* a slam at the nearest player, then a throw at a random one, in turn */
            Player *t2 = NULL;
            if (b_toggle == 0) { b_timer = 90; t2 = nearest_player(b->pos, 1); }
            else {
                int k = (int)(frand() * 2) & 1;
                b_timer = 180;
                t2 = en_player_ok(&pl[k]) ? &pl[k] : en_player_ok(&pl[1 - k]) ? &pl[1 - k] : NULL;
            }
            if (t2) {
                b_target = (int)(t2 - pl); b_aim[0] = t2->pos[0]; b_aim[1] = t2->pos[2];
                b_next = b_toggle == 0 ? BS_SLAM : BS_THROW; b_toggle ^= 1; b_state = BS_TURN; se_stop(&b_hum);
            }
        }
        break;
    case BS_TURN: {
        float want = atan2f(b_aim[0] - b->pos[0], b_aim[1] - b->pos[2]) * 180.0f / PI, d;
        b->yaw = turn_toward(b->yaw, want, 0.1f * sp);
        d = wrap360(want - b->yaw);
        if (d > 180) d -= 360;
        if (fabsf(d) < 1.0f) {
            b_state = b_next; boss_set_anim(b_next == BS_SLAM ? 4 : 5);
            if (b_next == BS_SLAM) se_play(0x2F);
        }
        break;
    }
    case BS_SLAM:
        if (fr >= 31 && !b_done_once) {
            b_done_once = 1; shake = 30;
            memcpy(b_slam, b_node8, 12);
            burst(b_slam, 40, 20, 40, 0xC0A0A0);
            se_play(0x2C);
        }
        if (b_done_once) boss_blast(b_slam, 450, 50);
        if (b_anim_t >= dur) { b_state = BS_WALK; boss_set_anim(6); b_hum_on(); }
        break;
    case BS_THROW:
        if (fr >= 20 && !b_done_once) {
            b_done_once = 1;
            se_play(0x31);
            for (i = 0; i < 3; i++) {
                Enemy *e = bpart[9 + i];
                float yaw = b->yaw + (float)(i - 1) * 65.0f;
                memcpy(e->pos, b_node26, 12);
                e->vel[0] = sinf(RAD(yaw)) * (14 + frand() * 4); e->vel[1] = 0; e->vel[2] = cosf(RAD(yaw)) * (14 + frand() * 4);
                e->mode = PS_WALK; e->hp = 5; e->alpha = 255; e->active = 1; e->flags &= ~4; e->gen = 60; e->shot_t = 0;
            }
        }
        if (b_anim_t >= dur) { b_state = BS_WALK; boss_set_anim(6); b_hum_on(); }
        break;
    }
    b->pos[1] = 110;

    /* at the change of phase the walkers and ring slimes left over die one by one, without score */
    if (b_suicide && (frame_no & 1)) {
        for (i = 1; i < BPARTS; i++) {
            Enemy *e = bpart[i];
            if ((i >= 9 && i < 12) || e->hp <= 0 || e->mode == PS_FLY || e->mode == PS_HATCH) continue;
            e->hp = 0;
            burst(e->pos, 10, 10, 18, kind[e->type].color);
            se_play(0x37);
            boss_child_killed(e);
            break;
        }
        if (i == BPARTS) b_suicide = 0;
    }

    /* the rings turn around the room's middle */
    b_ring1 = wrap360(b_ring1 + 0.8f); b_ring2 = wrap360(b_ring2 - 0.8f);
    for (i = 12; i < BPARTS; i++) {
        Enemy *e = bpart[i];
        int j = i - 12;
        float ang = j < 10 ? 36.0f * (float)j + b_ring1 : 25.714285f * (float)j + b_ring2, r = j < 10 ? 450.0f : 620.0f;
        if (e->mode == PS_OFF) continue;
        e->anim_t += 0.5f / 24.0f;
        if (e->mode == PS_DIE) { if (e->anim_t * 24.0f >= 32) e->mode = PS_FADE; continue; }
        if (e->mode == PS_FADE) { if ((e->alpha -= 8) <= 0) bpart_off(e); continue; }
        e->pos[0] = sinf(RAD(ang)) * r; e->pos[2] = cosf(RAD(ang)) * r; e->pos[1] = 164;
        e->yaw = ang + (j < 10 ? 90.0f : -90.0f);
    }

    /* walkers */
    for (i = 1; i < 9; i++) {
        Enemy *e = bpart[i];
        Player *t2;
        switch (e->mode) {
        case PS_FLY:
            e->pos[0] += e->vel[0]; e->pos[1] += e->vel[1]; e->pos[2] += e->vel[2];
            e->vel[1] -= 0.5f;
            en_wobble(e, 0.1f, 0.25f);
            /* the launched balls leave the same pink haze as the bombs (seen in the original's first wave, pictures
               ob_700 and ob_800; each slot has its effects in the game) */
            if (fx_tex && (frame_no & 1))
                vp_scatter(VT_BLOOD0, 1, 1, e->pos, vfx_up, 0.3f, 0, 150, 200, 2, 4, 0, 2, 0, 0, 1, 0, -10000, 20, 28, 0xFF30C0, 110, 0);
            if (e->pos[1] <= 0) {
                e->pos[1] = 0;
                e->vel[0] *= 0.25f; e->vel[1] *= -0.25f; e->vel[2] *= 0.25f;
                if (fabsf(e->vel[1]) < 0.5f) { e->mode = PS_HATCH; e->gen = 29; }
            }
            break;
        case PS_HATCH:
            if ((e->gen -= 1) <= 0) { e->mode = PS_WALK; e->flags &= ~4; e->pos[1] = 100; e->anim = 0; e->anim_t = 0; }
            break;
        case PS_WALK:
            e->anim_t += 0.5f / 24.0f;
            en_wobble(e, 0.1f, 0.25f);
            t2 = e->target >= 0 ? &pl[e->target] : NULL;
            if (t2 && !en_player_ok(t2)) { t2 = NULL; e->target = -1; }
            if (!t2) { t2 = nearest_player(e->pos, 1); e->target = t2 ? (int)(t2 - pl) : -1; }
            else {
                float g[3];
                e->yaw = turn_toward(e->yaw, atan2f(t2->pos[0] - e->pos[0], t2->pos[2] - e->pos[2]) * 180.0f / PI, 0.01f);
                en_forward(e, g);
                e->pos[0] += g[0] * 4; e->pos[2] += g[2] * 4; e->pos[1] = 100;
                en_walls(e, 1.2f * e->radius);
            }
            break;
        case PS_FADE:
            if ((e->alpha -= 8) <= 0) bpart_off(e);
            break;
        }
    }

    /* bombs: mode PS_WALK = in flight here */
    for (i = 9; i < 12; i++) {
        Enemy *e = bpart[i];
        float old[3], n[3], to[3], t, l;
        switch (e->mode) {
        case PS_WALK:
            memcpy(old, e->pos, 12);
            e->pos[0] += e->vel[0]; e->pos[1] += e->vel[1]; e->pos[2] += e->vel[2];
            e->vel[1] -= 0.5f;
            en_wobble(e, 0.25f, 0.25f);
            /* the bomb's trail (the game: effect kind 0xC, the blood jet, in the bomb's color at half alpha; seen in
               the original as a dim pink haze a ball or two long, pictures ob_700, ob_800): a puff every other frame */
            if (fx_tex && (frame_no & 1))
                vp_scatter(VT_BLOOD0, 1, 1, e->pos, vfx_up, 0.3f, 0, 150, 200, 2, 4, 0, 2, 0, 0, 1, 0, -10000, 20, 28, 0xFF30C0, 110, 0);
            l = sqrtf(dot3(e->vel, e->vel));
            to[0] = e->pos[0] + (l > 0 ? e->vel[0] / l : 0) * e->radius; to[1] = e->pos[1]; to[2] = e->pos[2] + (l > 0 ? e->vel[2] / l : 0) * e->radius;
            if ((t = seg_hits_walls(old, to, n)) >= 0) {
                float k = 2 * (e->vel[0] * n[0] + e->vel[2] * n[2]);
                e->pos[0] = old[0] + (to[0] - old[0]) * t + n[0] * e->radius; e->pos[2] = old[2] + (to[2] - old[2]) * t + n[2] * e->radius;
                e->vel[0] -= k * n[0]; e->vel[2] -= k * n[2];
            }
            if (e->pos[1] <= 100) {
                e->pos[1] = 100;
                e->vel[0] *= 0.5f; e->vel[1] *= -0.3f; e->vel[2] *= 0.5f;
                if (fabsf(e->vel[1]) < 0.5f) { e->mode = PS_ARMED; e->gen = 60; }
            }
            break;
        case PS_ARMED:
            if ((e->gen -= 1) <= 0) {
                e->mode = PS_BOOM; e->gen = 60; e->hp = 0; e->pos[1] = 256; shake = 40;
                burst(e->pos, 40, 24, 50, 0xFF40FF);
                se_play(0x4A);
            }
            break;
        case PS_BOOM:
            boss_blast(e->pos, 512, 50);
            if ((e->gen -= 1) <= 0) bpart_off(e);
            break;
        case PS_FADE:
            if ((e->alpha -= 8) <= 0) bpart_off(e);
            break;
        }
    }

    /* the boss and every living helper hurt by touch: 20 */
    for (i = 0; i < BPARTS; i++) {
        Enemy *e = bpart[i];
        e->onscreen = on_screen(e->pos, 0.3f);
        if (e->hp > 0 && !(e->flags & 4)) en_touch(e, 20);
    }
}

static int b_rings_only;        /* the entry demo: the demo's own model stands for the boss, the slimes are drawn */

static void boss_draw(void)
{
    static const float one[3] = { 1, 1, 1 };
    int i;
    if (stage == 1) { b1_draw(); return; }
    if (stage == 2) { b2_draw(); return; }
    if (stage == 3) { b3_draw(); return; }
    if (stage == 4) { b4_draw(); return; }
    if (stage == 5) { b5_draw(); return; }
    if (stage == 6) { b6_draw(); return; }
    if (!b_on || no_enemy || b_dead) return;
    for (i = 0; i < BPARTS; i++) {
        Enemy *e = bpart[i];
        Model *m = m_kind[e->type];
        const Anim *a;
        float sc[3], fade = e->mode == PS_FADE ? e->alpha / 255.0f : 1.0f, t;
        if (e->mode == PS_OFF || e->mode == PS_BOOM || !m) continue;
        if (b_rings_only && i == 0) continue;
        if (e->flash > 0 && ((int)e->flash & 2)) { if (i) continue; }
        if (i == 0) {
            a = &m->anim[b_anim];
            t = b_anim == 6 || b_anim == 0 ? fmodf(b_anim_t, a->dur) : (b_anim_t < a->dur ? b_anim_t : a->dur);
            model_morph(m, morph_at(m, fmodf((float)frame_no / 48.0f, morph_len(m) > 0 ? morph_len(m) : 1), 1));          /* its pulse */
            en_draw_one(e, m, a, t, 10, one);
            if (m->nb > 26) { memcpy(b_node8, &m->world[8][9], 12); memcpy(b_node26, &m->world[26][9], 12); }
            if (e->flash > 0 && ((int)e->flash & 2)) continue;      /* posed for the node places, not drawn: the flash */
            continue;
        }
        if (!on_screen(e->pos, 0.4f)) continue;
        sc[0] = e->wob[0] * (0.4f + 0.6f * fade); sc[1] = e->wob[1] * fade; sc[2] = e->wob[2] * (0.4f + 0.6f * fade);
        if (b_rings_only) { if (i < 9) continue; sc[0] = sc[1] = sc[2] = 1; }       /* before the fight nothing has set their wobble */
        if (i < 9 && (e->mode == PS_FLY || e->mode == PS_HATCH)) {   /* the flying blob that hatches into a walker */
            Model *tm = m_kind[K_TSLIME];
            /* the blob rises into the walker's shape while it hatches (29 frames, 90 % of the morph) */
            model_morph(tm, e->mode == PS_HATCH ? morph_at(tm, (29.0f - e->gen) / 48.0f, 0) : 0.0f);
            if (tm) en_draw_one(e, tm, tm->na ? &tm->anim[0] : NULL, 0, e->pos[1], sc);
            continue;
        }
        a = m->na ? &m->anim[(uint32_t)e->anim < m->na ? e->anim : 0] : NULL;
        /* the walkers and the ring slimes step in time (one clock): each kind is skinned once */
        t = a ? (e->mode == PS_DIE || e->mode == PS_FADE ? (e->anim_t < 0 ? 0 : e->anim_t < a->dur ? e->anim_t : a->dur) : fmodf((float)frame_no * 0.5f / 24.0f, a->dur > 0 ? a->dur : 1)) : 0;
        en_draw_one(e, m, a, t, i >= 9 && i < 12 ? e->pos[1] - 100 : 0, sc);
    }
}

/* the bombs' blasts and the slam, drawn with the other lights */
static void boss_lights(void)
{
    int i;
    if (stage == 1) { b1_lights(); return; }
    if (stage == 2) { b2_lights(); return; }
    if (stage == 3) { b3_lights(); return; }
    if (stage == 4) { b4_lights(); return; }
    if (stage == 5) { b5_lights(); return; }
    if (stage == 6) { b6_lights(); return; }
    if (!b_on || no_enemy || b_dead) return;
    for (i = 9; i < 12; i++)
        if (bpart[i]->mode == PS_BOOM) {
            float r = 512.0f * (1.0f - bpart[i]->gen / 60.0f * 0.5f);
            disc(bpart[i]->pos, 20, r, 0xFF40FF70);
            spark(bpart[i]->pos, r * 0.6f, 0xFFC0FFA0);
        } else if (bpart[i]->mode == PS_ARMED && ((int)bpart[i]->gen & 4)) disc(bpart[i]->pos, 6, 512, 0xFF202030);
    if (b_state == BS_SLAM && b_done_once) disc(b_slam, 8, 450, 0xFFFFFF30);
}

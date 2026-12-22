/* Alien Syndrome on the Pinedra GPU core: the boss of stage 1's boss room, in two forms (docs/logic_boss01.md).
 * Part of as_view.c, included by as_boss.h.
 *
 * Form A floats around the room as one body of six parts: base, head (a mortar), parasite (three homing
 * bullets), cannon (launches walking bombs, the Zakos), eyelid and eye. Shots on the body count 10 %; the eye
 * counts in full, but only while its lid is open (150 frames of every 270). 100 hit points.
 * When form A is beaten it sinks flat, its parasite flies off to hunt the players, and form B comes out of it:
 * 100 hit points, takes 70 % of a hit, glides, turns at a player and attacks with its limbs (40 damage), faster
 * the weaker it is. The gauge shows both forms' hit points together.
 *
 * Not from the game: the lid's and the head's shape changes (morph targets) are left out; the open eye is shown
 * by not drawing the lid.
 */
enum { A_BASE, A_HEAD, A_PARA, A_CANNON, A_LID, A_EYE, A_PARTS };
static Enemy *b1p[A_PARTS], *b1fb, *b1fp;
static int b1_on, b1_dead, a_mode, a_count, a_dying, head_fired, para_state, para_fired, cannon_state, cannon_fired, lid_state, lid_step;
static int fb_state, fb_anim, fb_next, fb_count, fb_once, fb_step;
static float b1_dead_t, a_hp, a_pos[3], a_yaw, a_phase, a_rate, a_dir[3], a_aim[2], a_wait, a_tyaw, a_scale[3], a_fade;
static float head_t, para_timer, para_t, para_yaw, cannon_timer, cannon_t, lid_timer, eye_rot[2];
static float fb_anim_t, fb_phase, fb_rate, fb_dir[3], fb_aim[3], fb_pos[3], fb_seg[8][2][3], fp_fuse, fp_dir[3];
static int fb_seg_ok;
static struct { int on, n, i; float pos[3], vel[3], target[3]; } shell;

static const float a_off[A_PARTS][3] = { { 0, 0, 0 }, { 0, 0, 0 }, { 102, 272.7f, 191.5f }, { 0, 0, 0 }, { 0, 0, 0 }, { 0, 64.9f, 315.3f } };
static const float a_ctr[A_PARTS][3] = { { 0, 128, 32 }, { 0, 256, 0 }, { 0, 64, 0 }, { 0, 128, 256 }, { 0, 84.9f, 335.3f }, { 0, 0, 0 } };

/* a point of the base's own space in the world */
/* The mortar's burst, the same at the muzzle when it fires and where the shell lands (the game's shell effect
 * 0x134FC0 with its size factor 1.5: a ScatterSprite of 16 sprites of the drops picture, added as light, 384..480
 * across and growing 3..6 a frame, flying apart at 24..48, 20 frames, in the shell's color (192, 255, 64) at half
 * strength). Seen in the original 9 to 23 frames after the firing sound (pictures o13b_e0_*): a yellow flash as
 * wide as the head, then yellow-green drops around it. The port had nothing at the muzzle. 8 sprites in the light
 * mode (the MiSTer's default). */
static void b1_shell_burst(const float *at)
{
    static const float upv[3] = { 0, 1, 0 };
    vp_scatter(VT_BLOOD1, 1, vfx_light_blast ? 8 : 16, at, upv, 1.0f, 0, 384, 480, 3, 6, 24, 48, 0, 1.5f, 6, 0.075f, -10000, 20, 20, 0xC0FF40, vfx_light_blast ? 190 : 128, 0);
}

static void a_point(const float *p, float *o)
{
    float cs = cosf(RAD(a_yaw)), sn = sinf(RAD(a_yaw)), x = p[0] * a_scale[0], y = p[1] * a_scale[1], z = p[2] * a_scale[2];
    o[0] = a_pos[0] + x * cs + z * sn; o[1] = a_pos[1] + y; o[2] = a_pos[2] - x * sn + z * cs;
}

static int b1_load(void)
{
    int k, ok = 1;
    char name[32];
    for (k = 0; k < 8; k++) {
        if (m_kind[K_B1BASE + k]) { free_model(m_kind[K_B1BASE + k]); m_kind[K_B1BASE + k] = NULL; }
        snprintf(name, sizeof name, "boss1_%d.bin", k);
        m_kind[K_B1BASE + k] = load_model(name, 0);
        ok &= m_kind[K_B1BASE + k] != NULL;
    }
    b1_on = ok;
    return 1;
}

static void b1_enter(void)
{
    static const float origin[3] = { 0, 0, 0 };
    int i;
    b1_dead = 0; b1_dead_t = 0; b1fb = b1fp = NULL;
    memset(&shell, 0, sizeof shell);
    if (!b1_on || no_enemy) return;
    for (i = 0; i < A_PARTS; i++) {
        Enemy *e = b1p[i] = en_new(K_B1BASE + i, origin, 0);
        if (!e) { b1_on = 0; return; }
        e->hp = 100; e->score = 0; e->active = 1; e->flags |= 1;
        e->resist = i == A_EYE ? 100 : 90;              /* the body counts 10 %; the eye in full while its lid is open */
        if (i == A_CANNON || i == A_LID) e->flags |= 2 | 4;
    }
    a_hp = (getenv("AS_BOSSHP")) ? (float)atof(getenv("AS_BOSSHP")) : 100;
    memset(a_pos, 0, sizeof a_pos); a_yaw = 0; a_mode = 0; a_rate = 0; a_count = 0; a_dying = 0; a_fade = 255;
    a_scale[0] = a_scale[1] = a_scale[2] = 1;
    head_t = -1; para_state = 0; para_timer = 180; para_yaw = 0; cannon_state = 0; cannon_timer = 180; cannon_t = 0;
    lid_state = 0; lid_timer = 120; lid_step = 0; eye_rot[0] = eye_rot[1] = 0;
}

static float b1_gauge(void)
{
    if (!b1_on || no_enemy || b1_dead) return -1.0f;
    return ((a_dying ? 0 : a_hp) + (b1fb ? b1fb->hp : 100)) / 200.0f;
}

static int b1_camera(float *pos)
{
    if (!b1_on || no_enemy || b1_dead) return 0;
    /* the camera point is the base sphere's center, at its own height (the camera takes the point as it is) */
    if (b1fb) memcpy(pos, b1fb->pos, 12);
    else memcpy(pos, b1p[A_BASE]->pos, 12);
    return 1;
}

static int b1_done(void) { return (!b1_on || no_enemy) ? boss_wait > 600 : (b1_dead && b1_dead_t > 150); }

static Loop b1_hum_a, b1_hum_b;              /* the loops of form A (0x33, then 0x3F) and of form B (0x33): see b1_form_a */

static void b1_killed(Enemy *e)
{
    int i;
    if (e == b1fb) {                            /* form B: the fight is over, everything goes */
        float c[3] = { e->pos[0], 200, e->pos[2] };
        burst(c, 60, 26, 60, 0x6020FF);
        burst(c, 40, 14, 40, 0xFFE080);
        shake = 40;
        for (i = 0; i < MAXENEMY; i++) enemy[i].state = EN_FREE;
        memset(eshot, 0, sizeof eshot);
        shell.on = 0; b1fb = b1fp = NULL;
        loop_off(&b1_hum_b); loop_off(&b1_hum_a);
        b1_dead = 1;
        return;
    }
    if (e == b1fp) { burst(e->pos, 24, 12, 22, 0xFF20FF); e->state = EN_FREE; b1fp = NULL; return; }
    if (e->type == K_B1ZAKO) { burst(e->pos, 16, 10, 18, 0xFF0000); e->state = EN_FREE; return; }
    /* a part of form A lost its own hit points to one big hit: b1_update takes it off the body's */
}

/* an enemy bullet with the fields the parasite's shots need (as_enemy.h moves and tests them) */
static void b1_bullet(const float *from, const float *dir, int target)
{
    int k;
    for (k = 0; k < MAXESHOT; k++)
        if (!eshot[k].on) {
            EShot *s = &eshot[k];
            memset(s, 0, sizeof *s);
            s->on = 1; s->life = 300; s->speed = 8; s->dmg = 32; s->hitr = 0.5f * PRADIUS + 32; s->target = target; s->homing = 0.01f;
            s->rgb = 0xC0FF40; s->alpha = 128;      /* the game's colors for this shot: (192, 255, 64, 128); seen yellow-green and dim in the original */
            memcpy(s->pos, from, 12); memcpy(s->dir, dir, 12);
            return;
        }
}

/* The loops (docs/logic_boss01.md; the form A part seen in the original's sound log, as-compare/logs_open6_1.txt):
 * 0x33 while form A glides (started again in mode 0 whenever it is off, stopped when the glides are done and a
 * player is found), stopped for good and 0x3F started when form A is beaten, 0x3F stopped when it has sunk flat
 * (180 frames); form B has its own 0x33 from its first frame, stopped when it has chosen an attack, started again
 * in its glide, stopped at its death. */
static void b1_form_a(void)
{
    Player *tp;
    float sum = 0, c[3], d[3];
    int i;
    /* what the shots took from the parts' own hit points comes off the body's */
    for (i = 0; i < A_PARTS; i++) { sum += 100 - b1p[i]->hp; b1p[i]->hp = 100; }
    {   /* a test: AS_B1FORMB=1: the first form falls at once (the second form at its full hit points); AS_B1FORMB=x,z: and player 1 is put there */
        static int tb = -1;
        const char *e;
        if (tb < 0) tb = getenv("AS_B1FORMB") != NULL;
        if (tb && !a_dying) { sum = 1000; if ((e = getenv("AS_B1FORMB")) && strchr(e, ',')) sscanf(e, "%f,%f", &pl[0].pos[0], &pl[0].pos[2]); }
    }
    if (!a_dying && sum > 0) {
        a_hp -= sum;
        if (a_hp <= 0) {                        /* beaten: form B comes out, the parasite flies free */
            a_hp = 0; a_dying = 1;
            for (i = 0; i < A_PARTS; i++) b1p[i]->resist = 100;
            if ((b1fb = en_new(K_B1FORMB, a_pos, a_yaw))) {
                b1fb->hp = 100; b1fb->resist = 30; b1fb->score = 200000; b1fb->active = 1; b1fb->flags |= 4 | 2;
                b1fb->pos[1] = 256;
                memcpy(fb_pos, a_pos, 12);
                fb_state = 7; fb_anim = 6; fb_anim_t = -0.5f / 24.0f; fb_count = 0; fb_step = 0; fb_seg_ok = 0;     /* (its first update is the next frame: the original's hum stops 333 frames after the fall) */
            }
            if ((b1fp = en_new(K_B1PARA, b1p[A_PARA]->pos, para_yaw))) {
                b1fp->hp = 10; b1fp->score = 200; b1fp->active = 1; b1fp->resist = 100; b1fp->speed = 4; b1fp->anim = 2;
                fp_fuse = 120; fp_dir[0] = sinf(RAD(para_yaw)); fp_dir[1] = 0; fp_dir[2] = cosf(RAD(para_yaw));
            }
            b1p[A_PARA]->active = 0; b1p[A_PARA]->flags |= 4;
            loop_off(&b1_hum_a); loop_on(&b1_hum_a, 0x3F, 0xAFF, 0x1000);
            loop_on(&b1_hum_b, 0x33, 0xAFF, 0x1000);
        }
    }
    if (a_dying) {                              /* sinks flat over 180 frames, then fades */
        if (a_scale[1] > 0.1f) {
            a_scale[0] += 0.005f; a_scale[2] += 0.005f; a_scale[1] -= 0.005f;
            if ((frame_no % 6) == 0) burst(b1p[1 + (int)(frand() * 4.99f)]->pos, 10, 10, 24, 0xFF0000);
        } else {
            loop_off(&b1_hum_a);
            if ((a_fade -= 8) <= 0) {
                for (i = 0; i < A_PARTS; i++) { b1p[i]->active = 0; b1p[i]->flags |= 4; b1p[i]->hp = 0; }
                a_dying = 2;
            }
        }
    } else {
        /* the body: three glides, aim at the nearest player, fire the mortar, turn away */
        switch (a_mode) {
        case 0:
            loop_on(&b1_hum_a, 0x33, 0xAFF, 0x1000);
            if (a_rate == 0) {
                float t[3] = { frand() * 1600 - 800, 0, frand() * 1600 - 800 };
                a_phase = 0; a_rate = 0.05235988f;
                a_dir[0] = a_pos[0] - t[0]; a_dir[1] = 0; a_dir[2] = a_pos[2] - t[2];
                norm(a_dir);
            } else {
                a_phase += a_rate;
                a_pos[0] += a_dir[0] * -8 * sinf(a_phase); a_pos[2] += a_dir[2] * -8 * sinf(a_phase);
                if (a_phase >= PI) { a_phase = 0; a_count++; }
            }
            if (a_count >= 3) {
                a_count = 0; a_rate = 0;
                if ((tp = nearest_player(b1p[A_BASE]->pos, 1))) { a_aim[0] = tp->pos[0]; a_aim[1] = tp->pos[2]; a_mode = 1; loop_off(&b1_hum_a); }
            }
            break;
        case 1: {
            float want = atan2f(a_aim[0] - a_pos[0], a_aim[1] - a_pos[2]) * 180.0f / PI, df;
            a_yaw = turn_toward(a_yaw, want, 0.05f);
            df = wrap360(want - a_yaw); if (df > 180) df -= 360;
            if (fabsf(df) < 1) { a_mode = 2; a_wait = 180; head_t = 0; head_fired = 0; }
            break;
        }
        case 2:
            if ((a_wait -= 1) <= 0) { a_mode = 3; a_tyaw = frand() * 180 - 90; }
            break;
        case 3: {
            float df;
            a_yaw = turn_toward(a_yaw, a_tyaw, 0.025f);
            df = wrap360(a_tyaw - a_yaw); if (df > 180) df -= 360;
            if (fabsf(df) < 1) a_mode = 0;
            break;
        }
        }
        /* the head's mortar: fires at game frame 40 of its 120 frames; the shell lands where the player stood */
        if (head_t >= 0) {
            head_t += 1;
            if (head_t >= 40 && !head_fired) {
                static const float muzzle[3] = { 0, 326, 201 };
                float y, vy;
                head_fired = 1;
                tp = nearest_player(b1p[A_HEAD]->pos, 1);
                a_point(muzzle, shell.pos);
                shell.target[0] = tp ? tp->pos[0] : 0; shell.target[1] = PRADIUS; shell.target[2] = tp ? tp->pos[2] : 0;
                for (shell.n = 0, y = shell.pos[1], vy = 20; shell.n < 400 && (vy > 0 || y > shell.target[1]); shell.n++) { y += vy; vy -= 0.5f; }
                shell.vel[0] = (shell.target[0] - shell.pos[0]) / (float)shell.n; shell.vel[1] = 20;
                shell.vel[2] = (shell.target[2] - shell.pos[2]) / (float)shell.n;
                shell.i = 0; shell.on = 1;
                se_play(0x3B);
                b1_shell_burst(shell.pos);          /* the muzzle flash */
            }
            if (head_t >= 120) head_t = -1;
        }
        /* the parasite: turns at a player on its side, three homing bullets every 308 frames */
        tp = nearest_player(b1p[A_PARA]->pos, 1);
        if (para_state == 0) {
            float side[3] = { 0.70710678f, 0, 0.70710678f }, o0[3] = { 0, 0, 0 }, w0[3], w1[3], cdot = -1;
            a_point(o0, w0); a_point(side, w1);
            if (tp) {
                d[0] = tp->pos[0] - b1p[A_PARA]->pos[0]; d[1] = 0; d[2] = tp->pos[2] - b1p[A_PARA]->pos[2];
                norm(d);
                cdot = d[0] * (w1[0] - w0[0]) + d[2] * (w1[2] - w0[2]);
                if (cdot > 0) para_yaw = turn_toward(para_yaw, atan2f(d[0], d[2]) * 180.0f / PI, 0.05f);
            }
            if ((para_timer -= 1) <= 0) {
                para_timer = 180;
                if (tp && cdot > 0.2f) { para_state = 1; para_t = 0; para_fired = 0; }
            }
        } else {
            para_t += 0.5f;
            if (para_t >= 24 && !para_fired) {
                para_fired = 1;
                if (tp) {
                    d[0] = tp->pos[0] - b1p[A_PARA]->pos[0]; d[1] = PRADIUS - b1p[A_PARA]->pos[1]; d[2] = tp->pos[2] - b1p[A_PARA]->pos[2];
                    norm(d);
                    for (i = -1; i <= 1; i++) {
                        float a = RAD(67.5f * (float)i), v[3] = { d[0] * cosf(a) + d[2] * sinf(a), d[1], d[2] * cosf(a) - d[0] * sinf(a) };
                        b1_bullet(b1p[A_PARA]->pos, v, (int)(tp - pl));
                    }
                    se_play(0x31);
                }
            }
            if (para_t >= 64) para_state = 0;
        }
        /* the cannon: a Zako every 240 frames, leaving at frame 85 of its 180 */
        if (cannon_state == 0) {
            if ((cannon_timer -= 1) <= 0 && nearest_player(a_pos, 0)) {
                cannon_timer = 60;
                if (en_count(K_B1ZAKO) < 10) { cannon_state = 6; cannon_t = 0; cannon_fired = 0; }
            }
        } else {
            cannon_t += 1;
            if (cannon_t >= 85 && !cannon_fired) {
                Enemy *z = en_new(K_B1ZAKO, b1p[A_CANNON]->pos, a_yaw);
                cannon_fired = 1;
                if (z) {
                    float v[3] = { 0, 0.4472136f, 0.8944272f }, cs = cosf(RAD(a_yaw)), sn = sinf(RAD(a_yaw));
                    z->pos[1] = b1p[A_CANNON]->pos[1];
                    z->vel[0] = v[2] * sn * 12; z->vel[1] = v[1] * 12; z->vel[2] = v[2] * cs * 12;
                    z->mode = 7; z->active = 1; z->resist = 0; z->score = 200; z->hp = difficulty == 3 ? 0.001f : 3.0f;
                    z->scale[0] = z->scale[1] = z->scale[2] = 1; z->anim_t = frand();
                    se_play(0x2F);
                }
            }
            if (cannon_t >= 180) { cannon_state = 0; cannon_t = 0; }
        }
    }
    /* the lid: closed 120, opening 15, open 120, closing 15; the eye counts only while it is not closed */
    if (lid_state == 0) {
        if (!a_dying) b1p[A_EYE]->resist = 100;
        if ((lid_timer -= 1) <= 0) { lid_state = 2; lid_step = 0; lid_timer = 15; if (!a_dying) b1p[A_EYE]->resist = 0; }
    } else if ((lid_timer -= 1) <= 0) {
        if (lid_step == 0) { lid_step = 1; lid_timer = 120; }
        else if (lid_step == 1) { lid_step = 2; lid_timer = 15; }
        else { lid_state = 0; lid_timer = 120; }
    }
    /* the parts' spheres follow the body; touching any of them costs 10 */
    for (i = 0; i < A_PARTS; i++) {
        float p[3] = { a_off[i][0] + a_ctr[i][0], a_off[i][1] + a_ctr[i][1], a_off[i][2] + a_ctr[i][2] };
        a_point(p, b1p[i]->pos);
        b1p[i]->onscreen = on_screen(b1p[i]->pos, 0.3f);
        if (!a_dying) en_touch(b1p[i], 10);
    }
    (void)c;
}

static void b1_form_b(void)
{
    static const int pairs[8][2] = { { 21, 24 }, { 30, 33 }, { 4, 6 }, { 7, 9 }, { 26, 29 }, { 34, 37 }, { 10, 12 }, { 13, 15 } };
    Enemy *b = b1fb;
    const Model *m = m_kind[K_B1FORMB];
    float sp = 2.0f - b->hp / 100.0f, dur = m->anim[fb_anim].dur, fr;
    int i, k;
    (void)pairs;
    /* Ninth pass: the second form run in the original at its normal speed (its hit points left at 100; the earlier
       log had held them at 1) and its routine read again (0x165F20). The animation clock gains half a frame of the
       24 a second each update and its frame number sits just under n / 2; an animation of L updates (emerge 240, the
       close swipe 84, the long attack 200) ends ON its update L, and the gliding state's first step runs in that
       same frame. The original's log (frames from the first form's fall): the hum off at 333; the long attack's
       0x32 77 frames after its turn ends and the hum on again 123 after that; the close swipe's 0x30 80 frames
       before the hum comes back (its 4th frame); a dash's hum 160 to 162 after its 0x3B. The port had the long
       attack's sound one frame early and the attack three frames long. */
#define FB_END() (fb_anim_t * 48.0f >= floorf(dur * 48.0f + 0.5f) - 0.01f)
    fb_anim_t += 0.5f / 24.0f * sp;
    fr = fb_anim_t * 24.0f - 0.001f;
fb_again:
    switch (fb_state) {
    case 7:                                     /* coming out: cannot be hit */
        if (FB_END()) { fb_state = 0; fb_anim = 1; fb_anim_t = 0; b->flags &= ~(4 | 2); fb_step = 0; goto fb_again; }
        break;
    case 0:
        loop_on(&b1_hum_b, 0x33, 0xAFF, 0x1000);
        if (fb_step == 0) {
            float t[3] = { frand() * 2048 - 1024, 0, frand() * 2048 - 1024 };
            fb_phase = 0; fb_rate = 0.10471976f; fb_step = 1;
            fb_dir[0] = fb_pos[0] - t[0]; fb_dir[1] = 0; fb_dir[2] = fb_pos[2] - t[2];
            norm(fb_dir);
        } else {
            fb_phase += fb_rate * sp;
            fb_pos[0] += fb_dir[0] * -8 * sinf(fb_phase) * sp; fb_pos[2] += fb_dir[2] * -8 * sinf(fb_phase) * sp;
            if (fb_phase >= PI) { fb_phase = 0; fb_count++; }
        }
        if (fb_count >= 3) {                    /* then an attack on a random living player, chosen by the distance */
            Player *t2;
            fb_count = 0; fb_step = 0;
            k = (int)(frand() * 2) & 1;
            t2 = en_player_ok(&pl[k]) ? &pl[k] : en_player_ok(&pl[1 - k]) ? &pl[1 - k] : NULL;
            if (t2) {
                float d[3] = { t2->pos[0] - b->pos[0], PRADIUS - b->pos[1], t2->pos[2] - b->pos[2] }, l = sqrtf(dot3(d, d));
                memcpy(fb_aim, t2->pos, 12);
                if (l < 600) fb_next = 1;
                else if (l < 1050) fb_next = 8;
                else {
                    float h = sqrtf(d[0] * d[0] + d[2] * d[2]);
                    fb_next = 0xD;
                    if (h > 1) { fb_aim[0] -= d[0] / h * 435; fb_aim[2] -= d[2] / h * 435; }
                }
                fb_state = 0xC;
                loop_off(&b1_hum_b);
            }
        }
        break;
    case 0xC: {
        float want = atan2f(fb_aim[0] - fb_pos[0], fb_aim[2] - fb_pos[2]) * 180.0f / PI, df;
        df = wrap360(want - b->yaw); if (df > 180) df -= 360;      /* (the game tests the difference it had BEFORE this frame's step) */
        b->yaw = turn_toward(b->yaw, want, 0.1f * sp);
        if (fabsf(df) < 1) {
            fb_state = fb_next; fb_anim = fb_next == 0xD ? 5 : fb_next == 8 ? 4 : 2; fb_anim_t = 0; fb_once = 0;
            if (fb_next == 0xD) se_play(0x3B);
        }
        break;
    }
    case 1:
        /* (on the 4th update: the original's hum comes back 80 frames after this sound, the animation is 84; so early
           in an animation the clock's frame number is still exact) */
        if (fr + 0.0015f >= 2 && !fb_once) { fb_once = 1; se_play(0x30); }
        if (FB_END()) { fb_state = 0; fb_anim = 1; fb_anim_t = 0; goto fb_again; }
        break;
    case 8:
        if (fr >= 38 && !fb_once) { fb_once = 1; se_play(0x32); }
        if (FB_END()) { fb_state = 0; fb_anim = 1; fb_anim_t = 0; goto fb_again; }
        break;
    case 0xD:                                   /* the dash: 5 % of the way to the aim point per frame */
        if (fr >= 19.5f && !fb_once) { fb_once = 1; trail(192.0f / 255.0f, 180); }     /* the blur overlay, 192 of 255 to nothing over 180 frames */
        if (fr >= 19.5f) {
            float sx = (fb_aim[0] - fb_pos[0]) * 0.05f * sp, sz = (fb_aim[2] - fb_pos[2]) * 0.05f * sp;
            fb_pos[0] += sx; fb_pos[2] += sz;
            /* (the swipe that ends a dash asks for no sound: five dashes in the original's log, logs_open23_1b.txt,
               0x3B each, and not one 0x30) */
            if (sqrtf(sx * sx + sz * sz) < 5) { fb_state = 1; fb_anim = 2; fb_anim_t = 0; fb_once = 1; }
        }
        break;
    }
    b->pos[0] = fb_pos[0]; b->pos[1] = 256; b->pos[2] = fb_pos[2];
    b->onscreen = on_screen(b->pos, 0.4f);
    /* the limbs hurt on every frame of the two attacks: 40 */
    if ((fb_state == 1 || fb_state == 8) && fb_seg_ok)
        for (i = 0; i < 8; i++)
            for (k = 0; k < 2; k++) {
                float c[3] = { pl[k].pos[0], PRADIUS, pl[k].pos[2] };
                if (en_player_ok(&pl[k]) && seg_point_dist(fb_seg[i][0], fb_seg[i][1], c) < PRADIUS) player_hit(&pl[k], 40);
            }
    en_touch(b, 40);
}

static void b1_update(void)
{
    int i, k;
    if (!b1_on) { if (gstate == GS_PLAY) boss_wait += 1; return; }
    if (b1_dead) { b1_dead_t += 1; return; }
    if (gstate != GS_PLAY || enemy_scale <= 0) return;
    if (a_dying < 2) b1_form_a();
    if (b1fb) b1_form_b();
    if (b1_dead) return;

    /* the mortar's shell */
    if (shell.on) {
        if (bomb_owner >= 0) shell.on = 0;
        shell.pos[0] += shell.vel[0]; shell.pos[1] += shell.vel[1]; shell.pos[2] += shell.vel[2];
        shell.vel[1] -= 0.5f;
        if (shell.on && ++shell.i >= shell.n) {
            shell.on = 0; shake = 12;
            for (k = 0; k < 2; k++) {
                float c[3] = { pl[k].pos[0] - shell.target[0], 0, pl[k].pos[2] - shell.target[2] };
                if (en_player_ok(&pl[k]) && pl[k].inv <= 0 && sqrtf(dot3(c, c)) < 0.5f * PRADIUS + 256) player_hit(&pl[k], 32);
            }
            b1_shell_burst(shell.target);           /* (was the port's own burst of 30 small sparks) */
            se_play(0x3D);
        }
    }
    /* the free parasite: slow and untouchable for 120 frames, then it lights up and gathers speed to 16 */
    if (b1fp) {
        Enemy *e = b1fp;
        Player *tp = nearest_player(e->pos, 1);
        float d[3] = { (tp ? tp->pos[0] : 0) - e->pos[0], 0, (tp ? tp->pos[2] : 0) - e->pos[2] };
        norm(d);
        e->anim_t += 0.5f / 24.0f;
        e->yaw = atan2f(d[0], d[2]) * 180.0f / PI;
        fp_dir[0] += d[0] * 0.03f; fp_dir[2] += d[2] * 0.03f; norm(fp_dir);
        e->pos[0] += fp_dir[0] * e->speed; e->pos[2] += fp_dir[2] * e->speed; e->pos[1] = 100;
        en_walls(e, 96);
        e->onscreen = on_screen(e->pos, 0.3f);
        en_touch(e, 20);
        if (fp_fuse > 0) { if ((fp_fuse -= 1) <= 0) { e->resist = 0; burst(e->pos, 16, 10, 20, 0xFF20FF); se_play(0x2B); } }
        else if (e->speed < 16) e->speed += 1;
    }
    /* the Zakos: lobbed, then walk at the nearest player and burst on touch (25) */
    for (i = 0; i < MAXENEMY; i++) {
        Enemy *e = &enemy[i];
        Player *tp;
        int touched = 0;
        if (e->state == EN_FREE || e->type != K_B1ZAKO) continue;
        e->anim_t += 0.5f / 24.0f;
        for (k = 0; k < 3; k++) if (e->scale[k] < 2) e->scale[k] += 0.02f;
        if (e->mode == 7) {
            e->pos[0] += e->vel[0]; e->pos[1] += e->vel[1]; e->pos[2] += e->vel[2];
            e->vel[1] -= 0.5f;
            if (e->pos[1] <= 64) { e->pos[1] = 100; e->mode = 0; e->target = -1; burst(e->pos, 6, 6, 14, 0x6010A0); }
        } else {
            float old[3], n[3], t;
            tp = e->target >= 0 ? &pl[e->target] : NULL;
            if (tp && !en_player_ok(tp)) { tp = NULL; e->target = -1; }
            memcpy(old, e->pos, 12);
            if (!tp) { tp = nearest_player(e->pos, 1); e->target = tp ? (int)(tp - pl) : -1; }
            else {
                float g[3];
                e->yaw = turn_toward(e->yaw, atan2f(tp->pos[0] - e->pos[0], tp->pos[2] - e->pos[2]) * 180.0f / PI, 0.1f);
                en_forward(e, g);
                e->pos[0] += g[0] * 4; e->pos[2] += g[2] * 4;
            }
            if ((t = seg_hits_walls(old, e->pos, n)) >= 0) { e->pos[0] = old[0] + (e->pos[0] - old[0]) * t; e->pos[2] = old[2] + (e->pos[2] - old[2]) * t; }
        }
        e->onscreen = on_screen(e->pos, 0.3f);
        for (k = 0; k < 2; k++) {
            float c[3] = { pl[k].pos[0] - e->pos[0], PRADIUS - e->pos[1], pl[k].pos[2] - e->pos[2] };
            if (en_player_ok(&pl[k]) && pl[k].inv <= 0 && sqrtf(dot3(c, c)) < 0.1f * PRADIUS + 0.9f * e->radius) { player_hit(&pl[k], 25); touched = 1; }
        }
        if (touched) { burst(e->pos, 16, 10, 18, 0xFF0000); e->state = EN_FREE; }
    }
}

/* the root matrix of a part of form A: its own yaw (parasite) or the body's, at its offset on the body */
static void a_root(float *r, int part)
{
    float yaw = part == A_PARA ? para_yaw : a_yaw, cs = cosf(RAD(yaw)), sn = sinf(RAD(yaw)), p[3];
    a_point(a_off[part], p);
    r[0] = cs * a_scale[0]; r[1] = 0; r[2] = -sn * a_scale[0];
    r[3] = 0; r[4] = a_scale[1]; r[5] = 0;
    r[6] = sn * a_scale[2]; r[7] = 0; r[8] = cs * a_scale[2];
    r[9] = p[0]; r[10] = p[1]; r[11] = p[2];
}

static void b1_draw(void)
{
    static const float one[3] = { 1, 1, 1 };
    int i;
    if (!b1_on || no_enemy || b1_dead) return;
    if (a_dying < 2 && !(a_dying && a_scale[1] <= 0.1f && ((int)a_fade & 16)))
        for (i = 0; i < A_PARTS; i++) {
            Model *m = m_kind[K_B1BASE + i];
            const Anim *a;
            float r[12], t = 0;
            if (!m || (i == A_PARA && a_dying)) continue;
            if (i == A_LID && lid_state != 0 && !(m->nmd && !no_morph)) continue;   /* the open lid: the eye shows */
            /* the shape changes: the base pulses, the head swells for a mortar shot (120 frames), the lid is its
             * morph target when shut and its base shape when open (15 frames each way) */
            if (i == A_BASE) model_morph(m, morph_at(m, fmodf((float)frame_no / 48.0f, morph_len(m) > 0 ? morph_len(m) : 1), 1));
            else if (i == A_HEAD) model_morph(m, head_t >= 0 ? morph_at(m, head_t / 48.0f, 0) : 0.0f);
            else if (i == A_LID) model_morph(m, lid_state == 0 ? 1.0f : lid_step == 0 ? lid_timer / 15.0f : lid_step == 1 ? 0.0f : 1.0f - lid_timer / 15.0f);
            if (b1p[i]->flash > 0 && ((int)b1p[i]->flash & 2) && i != A_BASE) continue;
            a = m->na ? &m->anim[i == A_PARA && para_state == 1 && m->na > 1 ? 1 : 0] : NULL;
            if (a) t = i == A_PARA && para_state == 1 ? para_t / 24.0f : i == A_CANNON ? cannon_t / 24.0f : fmodf((float)frame_no * 0.5f / 24.0f, a->dur > 0 ? a->dur : 1);
            if (a && t > a->dur) t = a->dur;
            a_root(r, i);
            pose_model(m, r, a, t, NULL, 0);
            draw_model(m);
        }
    if (b1fb) {
        static const int pairs[8][2] = { { 21, 24 }, { 30, 33 }, { 4, 6 }, { 7, 9 }, { 26, 29 }, { 34, 37 }, { 10, 12 }, { 13, 15 } };
        Model *m = m_kind[K_B1FORMB];
        const Anim *a = &m->anim[fb_anim];
        Enemy tmp = *b1fb;
        float t = fb_anim == 1 ? fmodf(fb_anim_t, a->dur) : (fb_anim_t < a->dur ? fb_anim_t : a->dur);
        tmp.pos[1] = 0;
        en_draw_one(&tmp, m, a, t, 0, one);       /* posed also in a flash frame: the limbs' places are taken from it */
        for (i = 0; i < 8; i++)
            if ((uint32_t)pairs[i][1] < m->nb) { memcpy(fb_seg[i][0], &m->world[pairs[i][0]][9], 12); memcpy(fb_seg[i][1], &m->world[pairs[i][1]][9], 12); fb_seg_ok = 1; }
    }
    if (b1fp) {
        Model *m = m_kind[K_B1PARA];
        const Anim *a = m->na > 2 ? &m->anim[2] : m->na ? &m->anim[0] : NULL;
        Enemy tmp = *b1fp;
        en_draw_one(&tmp, m, a, a ? fmodf(b1fp->anim_t, a->dur) : 0, 36, one);
    }
    for (i = 0; i < MAXENEMY; i++) {
        Enemy *e = &enemy[i];
        Model *m = m_kind[K_B1ZAKO];
        if (e->state == EN_FREE || e->type != K_B1ZAKO || !m || !on_screen(e->pos, 0.3f)) continue;
        if (e->flash > 0 && ((int)e->flash & 2)) continue;
        en_draw_one(e, m, m->na ? &m->anim[0] : NULL, m->na ? fmodf(e->anim_t, m->anim[0].dur) : 0, e->mode == 7 ? e->pos[1] : 64, e->scale);
    }
}

static void b1_lights(void)
{
    if (!b1_on || no_enemy || b1_dead) return;
    if (shell.on) {
        float g[3] = { shell.target[0], 0, shell.target[2] };
        spark_t(shell.pos, 150, 0xC0FF40C0, VT_BLOOD0, 1); spark(shell.pos, 30, 0xFFFFFFFF);    /* (the game: splat sprites 256..320 across) */
        disc(g, 4, 256, (frame_no & 4) ? 0xFF303040 : 0xFF303020);      /* where it will land */
    }
    if (b1fp && fp_fuse <= 0) spark(b1fp->pos, 90, 0xFF20FF90);
}

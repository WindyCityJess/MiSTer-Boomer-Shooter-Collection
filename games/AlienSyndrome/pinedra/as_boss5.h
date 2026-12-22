/* Alien Syndrome on the Pinedra GPU core: the boss of stage 5's boss room (docs/logic_boss05.md).
 * Part of as_view.c, included by as_boss.h.
 *
 * 100 hit points. Shots on its body count almost nothing (0.6 %); its two weak points count 60 %: the back, open
 * while it crouches for a jump and while it drops its helpers, and the mouth, open while it vomits.
 * It repeats, in this order: jump (crouch 120 frames, a 60-frame arc 640 high to a random place, landing turned at
 * the nearest player), vomit (blobs in a fan ahead; their puddles hurt, 40), jump, drop up to 5 helpers (they
 * bounce, chase and burst on touch, 25), walk at the nearest player. 20 damage by touch. At 50 hit points or less
 * it runs faster, up to 1.5 times.
 *
 * Not from the game: the eight leg spheres (only the body stops shots here) and the blobs' exact flight (they are
 * lobbed 300 to 900 ahead here).
 */
enum { J_CHOOSE, J_CROUCH, J_AIR, J_LAND, J_VOMIT, J_DROP, J_TURN, J_WALK };
static Enemy *b5, *b5back, *b5mouth;
static int b5_on, b5_dead, b5_state, b5_anim, b5_count, b5_nodes_ok, b5_dropped;
static float b5_dead_t, b5_hp, b5_p, b5_anim_t, b5_pos[3], b5_from[3], b5_to[3], b5_yaw0, b5_yaw1, b5_drop_t, b5_blob_t;
static float b5_n1[12], b5_mouth_m[12], b5_hand[3];
typedef struct { int on; float pos[3], vel[3], size, life, grow, ang, spin, alpha, fade; int landed; } Blob;
#define MAXBLOB 96
static Blob b5_blob[MAXBLOB];

static int b5_load(void)
{
    int k, ok = 1;
    char name[32];
    for (k = 0; k < 3; k++) {
        int kd = k == 0 ? K_B5BODY : k == 1 ? K_B5BACK : K_B5ZAKO;
        if (m_kind[kd]) { free_model(m_kind[kd]); m_kind[kd] = NULL; }
        snprintf(name, sizeof name, "boss5_%d.bin", k);
        m_kind[kd] = load_model(name, 0);
        ok &= m_kind[kd] != NULL;
    }
    /* The back cover's green second texture stays at full strength in the fight. In the original the sac goes
       bright and dark every 96 frames (pictures o13ff_*): that is the texture's own UV animation (4 s, zooming
       into the picture's middle and back) running at 1/48 s a frame, see matfx_rate in as_matfx.h; the port
       ran it at 1/60. In the entry demo it shows no added texture at all (the demo model draws no effects: as_matfx.h). */
    b5_on = ok;
    return 1;
}

static void b5_set(int state, int anim) { b5_state = state; b5_anim = anim; b5_anim_t = 0; b5_p = 0; }

static void b5_enter(void)
{
    static const float start[3] = { 0, 0, -320 };
    b5_dead = 0; b5_dead_t = 0;
    memset(b5_blob, 0, sizeof b5_blob);
    if (!b5_on || no_enemy) return;
    b5 = en_new(K_B5BODY, start, 0); b5back = en_new(K_B5BACK, start, 0); b5mouth = en_new(K_B5MOUTH, start, 0);
    if (!b5 || !b5back || !b5mouth) { b5_on = 0; return; }
    b5->hp = b5back->hp = b5mouth->hp = 100;
    b5->resist = 99.4f; b5back->resist = b5mouth->resist = 100;
    b5->score = 0; b5->active = b5back->active = b5mouth->active = 1;
    b5->flags |= 1 | 2; b5back->flags |= 1; b5mouth->flags |= 1;
    b5_hp = getenv("AS_BOSSHP") ? (float)atof(getenv("AS_BOSSHP")) : 100;
    memcpy(b5_pos, start, 12); b5_count = 0; b5_nodes_ok = 0;
    b5_set(J_CHOOSE, 0);
}

static float b5_gauge(void) { return (b5_on && !no_enemy && !b5_dead) ? b5_hp / 100.0f : -1.0f; }
static int b5_done(void) { return (!b5_on || no_enemy) ? boss_wait > 600 : (b5_dead && b5_dead_t > 150); }

static int b5_camera(float *pos)
{
    if (!b5_on || no_enemy || b5_dead) return 0;
    /* the game's point is skeleton node 1 in the world: 31 above the floor at rest (read from the original:
       (0, 31.4, -320)), up to about 910 in a jump, when the camera pulls back */
    if (b5_nodes_ok) memcpy(pos, &b5_n1[9], 12);
    else { pos[0] = b5_pos[0]; pos[1] = b5_pos[1] + 31; pos[2] = b5_pos[2]; }
    return 1;
}

static void b5_killed(Enemy *e)
{
    if (e->type == K_B5ZAKO) { burst(e->pos, 16, 10, 18, 0xFF0000); e->state = EN_FREE; se_play(0x3A); }
    /* a part that lost all its own hit points to one hit: b5_update takes it off the boss's */
}

static void b5_update(void)
{
    Player *tp;
    float sp, sum, f[3], fr;
    int i, k;
    if (!b5_on) { if (gstate == GS_PLAY) boss_wait += 1; return; }
    if (b5_dead) { b5_dead_t += 1; return; }
    if (gstate != GS_PLAY || enemy_scale <= 0) return;

    /* what the shots took from the three spheres comes off the boss's hit points */
    sum = (100 - b5->hp) + (100 - b5back->hp) + (100 - b5mouth->hp);
    b5->hp = b5back->hp = b5mouth->hp = 100;
    if (sum > 0 && (b5_hp -= sum) <= 0) {
        float c[3] = { b5_pos[0], 200, b5_pos[2] };
        burst(c, 60, 26, 60, 0x80C040);
        burst(c, 40, 14, 40, 0xFFE080);
        shake = 40;
        add_score(&pl[b5mouth->lock[1] > b5mouth->lock[0] || b5back->lock[1] > b5back->lock[0] ? 1 : 0], 600000);
        for (i = 0; i < MAXENEMY; i++) enemy[i].state = EN_FREE;
        memset(b5_blob, 0, sizeof b5_blob);
        b5_dead = 1;
        return;
    }
    sp = b5_hp > 50 ? 1.0f : 1.5f - b5_hp / 100.0f;
    b5_anim_t += 0.5f / 24.0f * sp;
    fr = b5_anim_t * 24.0f;
    b5back->resist = b5mouth->resist = 100;
    tp = nearest_player(b5_pos, 1);

    switch (b5_state) {
    case J_CHOOSE:
        if (!tp || (b5_count == 0 && b5_p++ < 1)) break;        /* the fight's first choice one frame later (first jump at 122) */
        switch (b5_count++ % 5) {
        case 0: case 2: b5_set(J_CROUCH, 1); break;
        case 1: b5_set(J_VOMIT, 5); b5_blob_t = 0; break;
        case 3: b5_set(J_DROP, 6); b5_drop_t = 0; b5_dropped = 0; break;
        default: {
            float want = atan2f(tp->pos[0] - b5_pos[0], tp->pos[2] - b5_pos[2]) * 180.0f / PI, d = wrap360(want - b5->yaw);
            if (d > 180) d -= 360;
            if (fabsf(d) > 90) { b5_set(J_TURN, 4); b5_yaw0 = b5->yaw; b5_yaw1 = b5->yaw + d; }
            else { b5_set(J_WALK, 3); b5_p = 241; }     /* 241 frames: the game's count 1.0 - n / 240 reaches 0 one frame late in the PS2's arithmetic */
        }
        }
        break;
    case J_CROUCH:                              /* the back is open while it crouches */
        b5back->resist = 40;
        if ((b5_p += sp) >= 120) {
            b5_set(J_AIR, 2);
            memcpy(b5_from, b5_pos, 12);
            b5_to[0] = frand() * 2048 - 1024; b5_to[1] = 0; b5_to[2] = frand() * 2048 - 1024;
            b5_yaw0 = b5->yaw;
            b5_yaw1 = tp ? atan2f(tp->pos[0] - b5_to[0], tp->pos[2] - b5_to[2]) * 180.0f / PI : b5->yaw;
            se_play(0x35);
        }
        break;
    case J_AIR:
        if ((b5_p += sp / 60.0f) > 1) b5_p = 1;
        for (k = 0; k < 3; k++) b5_pos[k] = b5_from[k] + (b5_to[k] - b5_from[k]) * b5_p;
        b5_pos[1] = 640.0f * sinf(PI * b5_p);
        b5->yaw = b5_yaw0 + (b5_yaw1 - b5_yaw0) * b5_p;
        if (b5_p >= 1) {
            b5_pos[1] = 0; b5_set(J_LAND, 7); shake = 30; burst(b5_pos, 24, 16, 40, 0xA09080);
            se_play_ex(0x1F, 0x1FFF, 0x400);    /* (the landing: volume 0x1FFF, pitch 0x400 in the original's log) */
            if (getenv("AS_TELE")) printf("as_view: tele b5 land frame %d at %.0f %.0f\n", frame_no, b5_pos[0], b5_pos[2]);
        }
        break;
    case J_LAND:
        if ((b5_p += sp) >= 24 - sp) b5_set(J_CHOOSE, 0);       /* the next choice 24 frames after the landing (the animation's end callback) */
        break;
    case J_VOMIT:                               /* the mouth is open; a blob every 2 frames (the vomit task's own timer) while the
                                                   animation frame is past 45 and under 140: state frames 91 to 280, 95 blobs */
        b5mouth->resist = 40;
        if (b5_p == 0) trail(224.0f / 255.0f, 300);     /* the game's blur overlay with the vomit: 224 of 255 to nothing over 300 frames */
        b5_blob_t -= 1;
        if (0.5f * (b5_p + sp) > 45 && 0.5f * (b5_p + sp) <= 140 && b5_blob_t <= 0) {
            b5_blob_t = 2;
            for (k = 0; k < MAXBLOB; k++)
                if (!b5_blob[k].on) {
                    Blob *b = &b5_blob[k];
                    /* the game's blob (hdAsBoss05VomitProc 0x176660): direction (chance -1..1, 1, 1) made a unit and
                       turned by the boss's yaw, speed 16..32, the direction's height falling 0.05 a frame; 256..320
                       across and growing 1..3 a frame; alpha 128 falling to nothing over 180..240 frames, flight and
                       puddle together; sound 0x2F with every blob (the original's log: every 2 frames) */
                    float d[3] = { frand() * 2 - 1, 1, 1 }, cs = cosf(RAD(b5->yaw)), sn = sinf(RAD(b5->yaw)), spd = 16 + frand() * 16;
                    norm(d);
                    memset(b, 0, sizeof *b);
                    b->on = 1;
                    if (b5_nodes_ok) memcpy(b->pos, &b5_mouth_m[9], 12);
                    else { b->pos[0] = b5_pos[0]; b->pos[1] = 300; b->pos[2] = b5_pos[2]; }
                    b->vel[0] = (d[0] * cs + d[2] * sn) * spd; b->vel[1] = d[1] * spd; b->vel[2] = (d[2] * cs - d[0] * sn) * spd;
                    b->life = spd;                  /* (in flight: the speed, for the height's fall) */
                    b->size = 256 + frand() * 64; b->grow = 1 + frand() * 2; b->ang = frand() * 2 * PI; b->spin = RAD(frand() * 6 - 3);
                    b->alpha = 128; b->fade = 128.0f / (180 + frand() * 60);
                    se_play(0x2F);
                    break;
                }
        }
        if ((b5_p += sp) >= 304 - sp) b5_set(J_CHOOSE, 0);
        break;
    case J_DROP:                                /* the back is open; up to five helpers, one every 24 frames */
        b5back->resist = 40;
        if (0.5f * (b5_p + sp) > 10 && (b5_drop_t -= sp) <= 0 && b5_dropped < 5 && en_count(K_B5ZAKO) < 15) {
            Enemy *z;
            b5_drop_t = 24; b5_dropped++;
            en_forward(b5, f);
            if ((z = en_new(K_B5ZAKO, b5_nodes_ok ? b5_hand : b5_pos, frand() * 360))) {
                z->pos[1] = b5_nodes_ok ? b5_hand[1] : 240;
                z->vel[0] = f[2] * (6 + frand() * 4); z->vel[1] = 6; z->vel[2] = -f[0] * (6 + frand() * 4);      /* to its +x side */
                z->mode = 7; z->active = 1; z->hp = 10; z->score = 200; z->flags |= 4; z->resist = 0;
                se_play(0x31);
            }
        }
        if ((b5_p += sp) >= 176 - sp) b5_set(J_CHOOSE, 0);
        break;
    case J_TURN:
        if ((b5_p += sp / 48.0f) > 1) b5_p = 1;
        b5->yaw = b5_yaw0 + (b5_yaw1 - b5_yaw0) * b5_p;
        if (fr > 23.25f) { b5_set(J_WALK, 3); b5_p = 47; }      /* 47 + 47 frames by the game's counts (read, not measured) */
        break;
    case J_WALK:
        if (tp) b5->yaw = turn_toward(b5->yaw, atan2f(tp->pos[0] - b5_pos[0], tp->pos[2] - b5_pos[2]) * 180.0f / PI, 0.02f * sp);
        en_forward(b5, f);
        b5_pos[0] += f[0] * 5 * sp; b5_pos[2] += f[2] * 5 * sp;
        if ((b5_p -= sp) <= 0) b5_set(J_CHOOSE, 0);
        break;
    }
    for (k = 0; k < 3; k += 2) { if (b5_pos[k] < -1024) b5_pos[k] = -1024; if (b5_pos[k] > 1024) b5_pos[k] = 1024; }

    /* the spheres: the body on node 1, the back beside it, the mouth on its node */
    if (b5_nodes_ok) {
        const float *m = b5_n1, *q = b5_mouth_m;
        memcpy(b5->pos, &m[9], 12);
        b5back->pos[0] = m[9] + 160 * m[0] + 160 * m[3] + 64 * m[6]; b5back->pos[1] = m[10] + 160 * m[1] + 160 * m[4] + 64 * m[7];
        b5back->pos[2] = m[11] + 160 * m[2] + 160 * m[5] + 64 * m[8];
        b5mouth->pos[0] = q[9] - 32 * q[0] + 48 * q[3]; b5mouth->pos[1] = q[10] - 32 * q[1] + 48 * q[4]; b5mouth->pos[2] = q[11] - 32 * q[2] + 48 * q[5];
    } else { memcpy(b5->pos, b5_pos, 12); b5->pos[1] += 190; memcpy(b5back->pos, b5->pos, 12); memcpy(b5mouth->pos, b5->pos, 12); }
    b5->onscreen = b5back->onscreen = b5mouth->onscreen = on_screen(b5->pos, 0.6f);
    en_touch(b5, 20);

    /* the blobs fly harmless; their puddles hurt (40) while they last */
    for (i = 0; i < MAXBLOB; i++) {
        Blob *b = &b5_blob[i];
        if (!b->on) continue;
        if (bomb_owner >= 0) { b->on = 0; continue; }
        b->size += b->grow; b->ang += b->spin;
        if ((b->alpha -= b->fade) <= 0) { b->on = 0; continue; }
        if (!b->landed) {
            for (k = 0; k < 3; k++) b->pos[k] += b->vel[k];
            b->vel[1] -= 0.05f * b->life;
            if (b->pos[1] <= 0) {
                b->pos[1] = 0; b->landed = 1; se_play(0x3D);       /* 0x3D with every landing (the original's log) */
                /* the landing splash (hdAsBoss05VomitProc 0x176E7C: 32 spark lines for every blob that lands; 8 stronger
                   ones on the MiSTer) */
                vfx_sparklines(b->pos, vfx_light_blast ? 8 : 32, 24, 32, 16, 32, 0.75f, 0.05f, vfx_light_blast ? 255 : 128, 30, 0x40FF20);
            }
            continue;
        }
        if (b->alpha <= 32) continue;           /* the puddle hurts for its first three quarters */
        for (k = 0; k < 2; k++) {
            float c[3] = { pl[k].pos[0] - b->pos[0], 0, pl[k].pos[2] - b->pos[2] };
            if (en_player_ok(&pl[k]) && pl[k].inv <= 0 && sqrtf(dot3(c, c)) < 0.5f * PRADIUS + 0.4f * b->size) player_hit(&pl[k], 40);
        }
    }
    /* the helpers: thrown, bounce, then chase the nearest player and burst on touch (25) */
    for (i = 0; i < MAXENEMY; i++) {
        Enemy *e = &enemy[i];
        Player *t2;
        int touched = 0;
        if (e->state == EN_FREE || e->type != K_B5ZAKO) continue;
        e->anim_t += 3.0f / 24.0f;
        if (e->mode == 7) {
            e->pos[0] += e->vel[0]; e->pos[1] += e->vel[1]; e->pos[2] += e->vel[2];
            e->vel[1] -= 0.5f;
            if (e->pos[1] <= 64) {
                e->pos[1] = 64;
                e->vel[0] *= 0.25f; e->vel[1] *= -0.25f; e->vel[2] *= 0.25f;
                if (fabsf(e->vel[1]) < 0.5f) { e->mode = 0; e->flags &= ~4; e->pos[1] = 100; e->target = -1; }
            }
        } else {
            t2 = e->target >= 0 ? &pl[e->target] : NULL;
            if (t2 && !en_player_ok(t2)) { t2 = NULL; e->target = -1; }
            if (!t2) { t2 = nearest_player(e->pos, 1); e->target = t2 ? (int)(t2 - pl) : -1; }
            else {
                float g[3];
                e->yaw = turn_toward(e->yaw, atan2f(t2->pos[0] - e->pos[0], t2->pos[2] - e->pos[2]) * 180.0f / PI, 0.1f);
                en_forward(e, g);
                e->pos[0] += g[0] * 6; e->pos[2] += g[2] * 6;
                en_walls(e, 80);
            }
            for (k = 0; k < 2; k++) {
                float c[3] = { pl[k].pos[0] - e->pos[0], PRADIUS - e->pos[1], pl[k].pos[2] - e->pos[2] };
                if (en_player_ok(&pl[k]) && sqrtf(dot3(c, c)) < 0.1f * PRADIUS + 0.9f * e->radius) { player_hit(&pl[k], 25); touched = 1; }
            }
            if (touched) { burst(e->pos, 16, 10, 18, 0xFF0000); e->state = EN_FREE; }
        }
        e->onscreen = on_screen(e->pos, 0.3f);
    }
}

static void b5_draw(void)
{
    static const float s95[3] = { 0.95f, 0.95f, 0.95f }, one[3] = { 1, 1, 1 };
    Model *m = m_kind[K_B5BODY], *cv = m_kind[K_B5BACK], *zm = m_kind[K_B5ZAKO];
    const Anim *a;
    Enemy tmp;
    float t;
    int i;
    if (!b5_on || no_enemy || b5_dead) return;
    a = &m->anim[(uint32_t)b5_anim < m->na ? b5_anim : 0];
    t = (b5_anim == 0 || b5_anim == 3) ? fmodf(b5_anim_t, a->dur) : (b5_anim_t < a->dur ? b5_anim_t : a->dur);
    tmp = *b5; tmp.pos[0] = b5_pos[0]; tmp.pos[2] = b5_pos[2];
    {
        /* posed with the root's height (the jump); also in a flash frame, for the nodes' places */
        float root[12], cs = cosf(RAD(tmp.yaw)), sn = sinf(RAD(tmp.yaw));
        root[0] = cs * 0.95f; root[1] = 0; root[2] = -sn * 0.95f; root[3] = 0; root[4] = 0.95f; root[5] = 0;
        root[6] = sn * 0.95f; root[7] = 0; root[8] = cs * 0.95f; root[9] = b5_pos[0]; root[10] = b5_pos[1]; root[11] = b5_pos[2];
        pose_model(m, root, a, t, NULL, 0);
        if (m->nb > 0x37) {
            memcpy(b5_n1, m->world[1], 48); memcpy(b5_mouth_m, m->world[0x37], 48); memcpy(b5_hand, &m->world[0x22][9], 12);
            b5_nodes_ok = 1;
        }
        if (!(b5->flash > 0 && ((int)b5->flash & 2)) && !(b5back->flash > 0 && ((int)b5back->flash & 2)) && !(b5mouth->flash > 0 && ((int)b5mouth->flash & 2))) {
            draw_model(m);
            if (cv) model_morph(cv, morph_at(cv, fmodf((float)frame_no / 48.0f, morph_len(cv) > 0 ? morph_len(cv) : 1), 1));          /* the back cover's heartbeat */
            if (cv && b5_nodes_ok) { pose_model(cv, b5_n1, cv->na ? &cv->anim[0] : NULL, 0, NULL, 0); draw_model(cv); }
        }
    }
    (void)s95;
    for (i = 0; i < MAXENEMY; i++) {
        Enemy *e = &enemy[i];
        if (e->state == EN_FREE || e->type != K_B5ZAKO || !zm || !on_screen(e->pos, 0.3f)) continue;
        if (e->flash > 0 && ((int)e->flash & 2)) continue;
        en_draw_one(e, zm, zm->na ? &zm->anim[0] : NULL, zm->na ? fmodf(e->anim_t, zm->anim[0].dur) : 0, e->mode == 7 ? e->pos[1] : 64, one);
    }
}

static void b5_lights(void)
{
    int i;
    if (!b5_on || no_enemy || b5_dead) return;
    for (i = 0; i < MAXBLOB; i++) {
        const Blob *b = &b5_blob[i];
        if (!b->on) continue;
        /* The game draws both added as light in (64, 255, 32) at the blob's alpha: the flying blob a sprite of the
           drops picture `size` across, the puddle a floor quad of the splat picture 2 * size across, turned by its
           angle. Seen in the original (pictures o23f_f360..f540): a bright green-yellow glowing pool about 700
           across that stays for three seconds. The port had small blended drops and darker flat puddles.
           On the MiSTer (light blast) every third puddle and every second flying blob is drawn, three / two times
           as strong: ninety added floor quads of that size on top of each other are too much for its GPU. */
        if (!b->landed) {
            if (vfx_light_blast && (i & 1)) continue;
            spark_t(b->pos, b->size * 0.5f, 0x40FF2000 | (uint32_t)(vfx_light_blast ? (b->alpha * 2 > 255 ? 255 : b->alpha * 2) : b->alpha), VT_BLOOD1, 1);
        } else {
            float cs = cosf(b->ang) * b->size, sn = sinf(b->ang) * b->size, a = b->alpha;
            float c[4][3] = { { b->pos[0] - cs + sn, 5, b->pos[2] - sn - cs }, { b->pos[0] + cs + sn, 5, b->pos[2] + sn - cs },
                { b->pos[0] + cs - sn, 5, b->pos[2] + sn + cs }, { b->pos[0] - cs - sn, 5, b->pos[2] - sn + cs } };
            if (vfx_light_blast) { if (i % 3) continue; a = a * 3 > 255 ? 255 : a * 3; }
            if (!fx_tex) { disc(b->pos, 5, b->size, 0x40FF2000 | (uint32_t)a); continue; }
            glBindTexture(GL_TEXTURE_2D, fx_tex);
            glColor4ub(64, 255, 32, (uint8_t)a);
            glBegin(GL_QUADS);
            vfx_quad(c[0], c[1], c[2], c[3], vt_rect[VT_BLOOD0]);
            glEnd();
            glBindTexture(GL_TEXTURE_2D, glow_tex);
        }
    }
    if (b5_state == J_CROUCH || b5_state == J_DROP) spark(b5back->pos, 120, 0xFF404060);      /* the open weak point */
    if (b5_state == J_VOMIT) spark(b5mouth->pos, 80, 0xFF404060);
}

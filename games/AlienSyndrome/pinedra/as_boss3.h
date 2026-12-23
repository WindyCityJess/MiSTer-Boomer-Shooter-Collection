/* Alien Syndrome on the Pinedra GPU core: the boss of stage 3's boss room (docs/logic_boss03.md).
 * Part of as_view.c, included by as_boss.h.
 *
 * The boss sweeps the far side of the room in a figure eight (x = 1700 sin a, z = -250 + 250 sin 2a) and takes a
 * fifth of a shot's damage on one sphere of radius 300; 100 hit points.
 * Phase 1, in its shell, an 840-frame cycle: two machine guns (8 bolts each, 20 damage), then the wide laser
 * (charges 120 frames, fires 120, fades 60; 3000 long, 100 damage).
 * Under 60 hit points the shell bursts off. Phase 2, a 1360-frame cycle: three volleys of two homing beams
 * (50 damage), a spark bomb that follows a player and blasts for 120 frames (50 damage), the wide laser again.
 *
 * Not from the game: the seven small touch spheres on its limbs (only the body hurts by touch here).
 */
enum { B3_IDLE, B3_SMG, B3_LASER, B3_CHANGE, B3_BEAMS, B3_BOMB };
static Enemy *b3;
static int b3_on, b3_dead, b3_phase, b3_state, b3_anim, b3_volleys, b3_bolts, b3_nodes_ok;
static float b3_dead_t, b3_a, b3_rate, b3_clock, b3_t, b3_anim_t, b3_laser_t, b3_laser_charge, b3_bolt_t, b3_volley_t;
static float b3_node[9][3], b3_muzzle[3], b3_end[3];
typedef struct { int on, target, stage; float pos[3], dir[3], speed, life; } Beam;
static Beam b3_beam[6];
static struct { int state, target; float pos[3], dir[3], speed, timer; } b3_bomb;      /* state 1 flying, 2 blasting */
static const int b3_bones[9] = { 3, 4, 0x35, 0x31, 0x2D, 0x29, 0x21, 0x1D, 0x25 };       /* muzzles, beam origins, bomb */

static int b3_load(void)
{
    int k, ok = 1;
    char name[32];
    for (k = 0; k < 2; k++) {
        if (m_kind[K_B3BODY + k]) { free_model(m_kind[K_B3BODY + k]); m_kind[K_B3BODY + k] = NULL; }
        snprintf(name, sizeof name, "boss3_%d.bin", k);
        m_kind[K_B3BODY + k] = load_model(name, 0);
        ok &= m_kind[K_B3BODY + k] != NULL;
    }
    b3_on = ok;
    return 1;
}

static void b3_enter(void)
{
    static const float origin[3] = { 0, 0, -250 };
    b3_dead = 0; b3_dead_t = 0;
    memset(b3_beam, 0, sizeof b3_beam); memset(&b3_bomb, 0, sizeof b3_bomb);
    if (!b3_on || no_enemy) return;
    if (!(b3 = en_new(K_B3BODY, origin, 0))) { b3_on = 0; return; }
    b3->hp = getenv("AS_BOSSHP") ? (float)atof(getenv("AS_BOSSHP")) : 100; b3->resist = 80; b3->score = 400000; b3->active = 1;
    b3_phase = 1; b3_state = B3_IDLE; b3_anim = 6; b3_anim_t = 0; b3_a = 0; b3_rate = 0; b3_clock = 0; b3_nodes_ok = 0;
}

static float b3_gauge(void) { return (b3_on && !no_enemy && !b3_dead) ? b3->hp / 100.0f : -1.0f; }
static int b3_done(void) { return (!b3_on || no_enemy) ? boss_wait > 600 : (b3_dead && b3_dead_t > 150); }

static Loop b3_laser_snd;                    /* the wide laser's loop 0x3C */
static int b3_laser_frame;                   /* the last frame the laser ran (its loop ends when it no longer does) */
static int b3_laser_target = -1;             /* the player the firing beam turns after (nearest when it came on), -1 none */
static float b3_par[6][3];                   /* the parent bones of the six beam origins (a beam leaves along parent -> origin) */

static int b3_camera(float *pos)
{
    if (!b3_on || no_enemy || b3_dead) return 0;
    pos[0] = b3->pos[0]; pos[1] = 100; pos[2] = b3->pos[2];      /* the node: the model's place at y = 100 */
    return 1;
}

static void b3_killed(Enemy *e)
{
    float c[3] = { e->pos[0], 200, e->pos[2] };
    burst(c, 60, 26, 60, 0xFF8020);
    burst(c, 40, 14, 40, 0xFFE080);
    shake = 40;
    e->state = EN_FREE;
    memset(eshot, 0, sizeof eshot);
    loop_off(&b3_laser_snd);
    b3_dead = 1;
}

static void b3_start(int state, int anim)
{
    b3_state = state; b3_t = 0;
    if (anim >= 0) { b3_anim = anim; b3_anim_t = 0; }
}

/* the wide laser: 380 ahead of the body at height 164, 3000 long; players within about 348 of its line take 100 */

/* The beam's picture, by the game's drawing (HdAsBoss03WideLaserProc 0x16DB10, read): a buffer of 128 free quads,
 * added as light (source alpha, one), last pass; quad i starts at muzzle + (end - muzzle) * i / 128 and is 768 long
 * and 1024 * width wide, flat in the boss's plane; texture sphere00 (the round glow) from 0.1 to 0.9 both ways,
 * color (128, 32, 255, 255). The quads lie 23.4 apart, so about 33 of them cover every point of the beam: the blue
 * of the sum is full almost to the rim, the red over most of the width and the green (an eighth a layer) only in
 * the middle: a white core with a purple rim, and a beam that builds up over its first 768 and thins over its last.
 * The sum is the same whatever it is added to (adding clamps once), so it is worked out here once, per channel,
 * into a 64 x 64 picture and drawn as ONE added quad 3744 long: lighter than layers (the port drew six blended
 * layers, four on the MiSTer, whose white and purple widths were fitted to the pictures).
 * Each layer is added as the PS2's graphics chip adds it, in whole steps of 1/255 and cut off: color = (texel *
 * vertex color) >> 7, added part = (color * alpha) >> 7, with the vertex color in the chip's scale (128 = 1: (64,
 * 16, 128), alpha 128) and the texel's alpha in the same scale. Where one layer adds less than a step it adds
 * nothing, which ends the purple rim where the original's ends. */
#define B3_BEAM_LEN (3000.0f * 127.0f / 128.0f + 768.0f)
static GLuint b3_beam_tex;
static float b3_laser_w;                     /* the beam's drawn width this frame (1 = full), with the game's flicker */
static void b3_beam_bake(void)
{
    static uint8_t out[64 * 64 * 4];
    static const int col[3] = { 64, 16, 128 };
    FILE *f = data_open("glow.bin", 0);
    char magic[4];
    uint32_t hd[2] = { 0, 0 };
    uint8_t *px = NULL;
    int i, j, q, c;
    if (f) {
        if (fread(magic, 1, 4, f) == 4 && !memcmp(magic, "ASI1", 4) && fread(hd, 4, 2, f) == 2 && hd[0] && hd[1] && hd[0] <= 256 && hd[1] <= 256
            && (px = malloc(hd[0] * hd[1] * 4)) && fread(px, 4, hd[0] * hd[1], f) != hd[0] * hd[1]) { free(px); px = NULL; }
        fclose(f);
    }
    for (j = 0; j < 64; j++) {
        float s = ((float)j + 0.5f) / 64.0f * B3_BEAM_LEN;
        for (i = 0; i < 64; i++) {
            float u = 0.1f + 0.8f * ((float)i + 0.5f) / 64.0f, sum[3] = { 0, 0, 0 };
            for (q = 0; q < 128; q++) {
                float ds = s - (float)q * (3000.0f / 128.0f), v, fx, fy, t[4];
                int x0, y0, x1, y1;
                if (ds < 0 || ds > 768.0f) continue;
                v = 0.1f + 0.8f * ds / 768.0f;
                if (px) {                           /* the glow's texel, between its four neighbors */
                    fx = u * (float)hd[0] - 0.5f; fy = v * (float)hd[1] - 0.5f;
                    x0 = (int)floorf(fx); y0 = (int)floorf(fy); fx -= (float)x0; fy -= (float)y0;
                    x1 = x0 + 1; y1 = y0 + 1;
                    if (x0 < 0) x0 = 0;
                    if (y0 < 0) y0 = 0;
                    if (x1 >= (int)hd[0]) x1 = (int)hd[0] - 1;
                    if (y1 >= (int)hd[1]) y1 = (int)hd[1] - 1;
                    for (c = 0; c < 4; c++)
                        t[c] = ((float)px[(y0 * hd[0] + x0) * 4 + c] * (1 - fx) + (float)px[(y0 * hd[0] + x1) * 4 + c] * fx) * (1 - fy)
                             + ((float)px[(y1 * hd[0] + x0) * 4 + c] * (1 - fx) + (float)px[(y1 * hd[0] + x1) * 4 + c] * fx) * fy;
                } else {                            /* no file: a plain round falloff */
                    float dx = (u - 0.5f) * 2, dy = (v - 0.5f) * 2, d = 1.0f - sqrtf(dx * dx + dy * dy);
                    if (d < 0) d = 0;
                    t[0] = t[1] = t[2] = 255; t[3] = 255.0f * d;
                }
                {
                    int a128 = (int)(t[3] * 128.0f / 255.0f + 0.5f);
                    for (c = 0; c < 3; c++) sum[c] += (float)(((((int)(t[c] + 0.5f) * col[c]) >> 7) * a128) >> 7);
                }
            }
            for (c = 0; c < 3; c++) out[(j * 64 + i) * 4 + c] = (uint8_t)(sum[c] > 255.0f ? 255.0f : sum[c]);
            out[(j * 64 + i) * 4 + 3] = 255;
        }
    }
    free(px);
    glGenTextures(1, &b3_beam_tex);
    glBindTexture(GL_TEXTURE_2D, b3_beam_tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, out);
}

/* the beam: one added quad from the muzzle along the beam, w across (called among the lights: glow bound, blend
   source alpha + one; both are put back) */
static void b3_beam_draw(const float *a, const float *b, float w)
{
    float d[3] = { b[0] - a[0], 0, b[2] - a[2] }, sx, sz, e[3];
    if (!b3_beam_tex) b3_beam_bake();
    norm(d);
    sx = -d[2] * w * 0.5f; sz = d[0] * w * 0.5f;
    e[0] = a[0] + d[0] * B3_BEAM_LEN; e[1] = a[1]; e[2] = a[2] + d[2] * B3_BEAM_LEN;
    glBindTexture(GL_TEXTURE_2D, b3_beam_tex);
    glBlendFunc(GL_ONE, GL_ONE);
    glColor4ub(255, 255, 255, 255);
    glBegin(GL_QUADS);
    glTexCoord2f(0, 0); glVertex3f(a[0] - sx, a[1], a[2] - sz); glTexCoord2f(1, 0); glVertex3f(a[0] + sx, a[1], a[2] + sz);
    glTexCoord2f(1, 1); glVertex3f(e[0] + sx, e[1], e[2] + sz); glTexCoord2f(0, 1); glVertex3f(e[0] - sx, e[1], e[2] - sz);
    glEnd();
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glBindTexture(GL_TEXTURE_2D, glow_tex);
}

static void b3_laser(float charge)
{
    float f[3];
    int k;
    /* The first frame of the laser: its charge time and the charge sound, 0x23 at pitch 0x200 (the original's log:
       SePlayEx(0x23, 0xAFF, 0x200) 120 frames before the firing). b3_t is 1 here on the state's first frame (it is
       stepped before the states run), so the old test for 0 never held: the laser fired at once, with no charge
       and none of its sounds. */
    if (b3_t <= 1) { b3_laser_charge = charge; se_play_ex(0x23, 0xAFF, 0x200); b3_laser_target = -1; }
    b3_laser_t = b3_t - b3_laser_charge;                         /* < 0 charging, 0 the frame it fires, 1..120 firing, 121..179 fading */
    /* The boss turns only while the beam fires, and after the player who was nearest to it in the frame the beam
       came on: 1.25 % of the angle left a frame (the game's laser task 0x16DB10, state 2; the target is dropped when
       that player dies and not replaced). While it charges and while the beam fades the boss does not turn: the beam
       comes on straight ahead of the boss, wherever the players stand, and then swings slowly. (The port had turned
       the boss toward the nearest player through the whole charge as well, by now 78 % of the way in phase 1: the
       beam came on already aimed at a player who had not moved, and followed during the fade too.) */
    if (b3_laser_t >= 0 && b3_laser_t < 1) { Player *tp = nearest_player(b3->pos, 1); b3_laser_target = tp ? (int)(tp - pl) : -1; }
    if (b3_laser_target >= 0 && !en_player_ok(&pl[b3_laser_target])) b3_laser_target = -1;
    if (b3_laser_t >= 1 && b3_laser_t < 121 && b3_laser_target >= 0) {
        const Player *tp = &pl[b3_laser_target];
        b3->yaw = turn_toward(b3->yaw, atan2f(tp->pos[0] - b3->pos[0], tp->pos[2] - b3->pos[2]) * 180.0f / PI, 0.0125f);
    }
    en_forward(b3, f);
    b3_muzzle[0] = b3->pos[0] + f[0] * 380; b3_muzzle[1] = 164; b3_muzzle[2] = b3->pos[2] + f[2] * 380;
    b3_end[0] = b3_muzzle[0] + f[0] * 3000; b3_end[1] = 164; b3_end[2] = b3_muzzle[2] + f[2] * 3000;
    b3_laser_frame = frame_no;
    /* the laser's 0x3C is a loop from the firing to the end of the fade (180 frames) */
    if (b3_laser_t >= 0 && b3_laser_t < 1) { se_play_ex(0x29, 0xAFF, 0x200); loop_on(&b3_laser_snd, 0x3C, 0xAFF, 0x1000); shake = 10; trail(0.88f, 120); }
    if (b3_laser_t >= 180) loop_off(&b3_laser_snd);
    if (b3_laser_t >= 0 && b3_laser_t < 180) {
        /* the drawn width, which is also the width that hurts: 1 with a flicker of a tenth either way while it fires,
           falling over the 60 frames of the fade with a flicker of a twentieth (the game's states 2 and 3) */
        /* The game's widths frame by frame (0x16DB10): exactly 1 in the frame the beam comes on, 1 with a chance tenth
           either way in each of the 120 firing frames, then 59 fading frames of 59/60 down to 1/60 with a chance
           twentieth either way; the damage line is tested in every one of those 180 frames with that frame's width:
           the player's middle (height 135) within 0.3 * 135 + 512 * 0.6 * width of the line from the muzzle (height
           164) to 3000 ahead, in space (hdAsPlayersHitByLine 0x18EF00). In the last fading frames the chance part can
           make the width less than nothing: the reach is then under 40.5, as in the game (the picture's width stops at 0). */
        float w = b3_laser_t < 1 ? 1.0f : b3_laser_t < 121 ? 1.0f + rnd11() * 0.1f : 1.0f - (b3_laser_t - 120) / 60.0f + rnd11() * 0.05f;
        b3_laser_w = w < 0 ? 0 : w;
        for (k = 0; k < 2; k++) {
            float c[3] = { pl[k].pos[0], PRADIUS, pl[k].pos[2] };
            if (en_player_ok(&pl[k]) && pl[k].inv <= 0 && seg_point_dist(b3_muzzle, b3_end, c) < 512 * 0.6f * w + 0.3f * PRADIUS) player_hit(&pl[k], 100);
        }
    }
}

static void b3_update(void)
{
    const Model *m = m_kind[K_B3BODY];
    float want = 0, top, f[3];
    int i, j, k, slow = 0;
    if (b3_laser_snd.on && frame_no - b3_laser_frame > 1) loop_off(&b3_laser_snd);
    if (!b3_on) { if (gstate == GS_PLAY) boss_wait += 1; return; }
    if (b3_dead) { b3_dead_t += 1; return; }
    if (gstate != GS_PLAY || enemy_scale <= 0) return;
    b3_anim_t += 0.5f / 24.0f;
    b3_clock += 1;
    b3_t += 1;

    switch (b3_state) {
    case B3_IDLE:
        if (b3_phase == 1 && b3->hp < 60) {                      /* the shell bursts off: 60 frames, hits ignored */
            b3_start(B3_CHANGE, 1); b3->resist = 100;
            break;
        }
        if (b3_phase == 1) {
            /* the original's fight (its sound log): the SMG 160 frames in, the laser's charge 180 after that, its
               firing 120 later, the next SMG 842 after the first (the port had 180 / 360 / 840) */
            float c = fmodf(b3_clock, 842);
            if (c >= 160 && c < 161) { b3_start(B3_SMG, -1); b3_bolts = 0; b3_bolt_t = 0; }
            else if (c >= 340 && c < 341) b3_start(B3_LASER, -1);
        } else {
            float c = fmodf(b3_clock, 1360);
            if (c >= 240 && c < 241) { b3_start(B3_BEAMS, 3); b3_volleys = 0; b3_volley_t = 0; }
            else if (c >= 720 && c < 721) { b3_start(B3_BOMB, 4); se_play(0x2E); }
            else if (c >= 1120 && c < 1121) b3_start(B3_LASER, 5);
        }
        break;
    case B3_SMG:                                                  /* 8 bolts a gun, one every 8 frames, 3 degrees of spread */
        if ((b3_bolt_t -= 1) <= 0 && b3_bolts < 8) {
            b3_bolt_t = 8; b3_bolts++;
            en_forward(b3, f);
            for (i = 0; i < 2; i++)
                for (k = 0; k < MAXESHOT; k++)
                    if (!eshot[k].on) {
                        EShot *s = &eshot[k];
                        float a = RAD((frand() * 2 - 1) * 3), side = i ? -72.0f : 72.0f;
                        memset(s, 0, sizeof *s);
                        /* the game's bolt hurts within 0.3 * 135 = 40.5 of its 256-long line, tail to head
                           (hdAsPlayersHitByLine(0, head, tail), 0x170E70); the port had a ball of 83.5 around the tail */
                        s->on = 1; s->life = 60; s->speed = 48; s->dmg = 20; s->hitr = 0.3f * PRADIUS; s->target = -1;
                        s->dash = 1;                            /* the game's bolt: one quad 256 long, no trail (0x170E70; ninth pass) */
                        s->rgb = 0xFF8020; s->alpha = 255;      /* orange (255, 128, 32): the boss document's color, and the original's picture o7b3_e4B (eighth pass); the port had the humans' purple */
                        if (b3_nodes_ok) { s->pos[0] = b3_node[i][0]; s->pos[2] = b3_node[i][2]; }
                        else { s->pos[0] = b3->pos[0] + f[0] * 420 + f[2] * side; s->pos[2] = b3->pos[2] + f[2] * 420 - f[0] * side; }
                        s->pos[1] = 135;
                        s->dir[0] = f[0] * cosf(a) + f[2] * sinf(a); s->dir[1] = 0; s->dir[2] = f[2] * cosf(a) - f[0] * sinf(a);
                        break;
                    }
            se_play(0x4B); se_play(0x4B);               /* each of the two guns asks for its shot's sound */
        }
        if (b3_t >= 60) b3_start(B3_IDLE, -1);
        break;
    case B3_LASER:
        slow = 1;
        b3_laser(b3_phase == 1 ? 120.0f : 60.0f);
        if (b3_t >= b3_laser_charge + 180) b3_start(B3_IDLE, b3_phase == 1 ? 6 : 2);
        break;
    case B3_CHANGE:
        slow = 1;
        if (((int)b3_t & 1) == 0) {
            float c[3] = { b3->pos[0] + (frand() - 0.5f) * 500, 100 + frand() * 300, b3->pos[2] + (frand() - 0.5f) * 500 };
            burst(c, 10, 14, 30, 0xFFA040);
            se_play(0x2C);
        }
        if (b3_t >= 60) { b3_phase = 2; b3->resist = 80; b3_clock = 0; b3_start(B3_IDLE, 2); }
        break;
    case B3_BEAMS:                                                /* three volleys of two, at game frames 74, 134, 194 */
        slow = 1;
        if (b3_t > 74 && (b3_volley_t -= 1) <= 0 && b3_volleys < 3) {
            b3_volley_t = 60;
            for (i = 0; i < 2; i++)
                for (k = 0; k < 6; k++)
                    if (!b3_beam[k].on) {
                        Beam *bm = &b3_beam[k];
                        int n = 2 + b3_volleys * 2 + i;
                        Player *tp;
                        memset(bm, 0, sizeof *bm);
                        bm->on = 1; bm->speed = 20; bm->life = 240;
                        if (b3_nodes_ok) memcpy(bm->pos, b3_node[n], 12);
                        else { bm->pos[0] = b3->pos[0] + (i ? -250.0f : 250.0f); bm->pos[1] = 380; bm->pos[2] = b3->pos[2] + 300; }
                        /* its player is the one nearest to where it starts, and it leaves along the bone it starts
                           from (origin minus the bone before it: nearly straight ahead, a little upward); 0x1717A0.
                           (The port had picked a player by chance and sent the beam steeply up.) */
                        tp = nearest_player(bm->pos, 1);
                        bm->target = tp ? (int)(tp - pl) : -1;
                        if (b3_nodes_ok) { for (j = 0; j < 3; j++) bm->dir[j] = bm->pos[j] - b3_par[n - 2][j]; }
                        else { bm->dir[0] = 0; bm->dir[1] = 0.12f; bm->dir[2] = 1; }
                        if (dot3(bm->dir, bm->dir) < 1e-6f) { bm->dir[0] = 0; bm->dir[1] = 0.12f; bm->dir[2] = 1; }
                        norm(bm->dir);
                        break;
                    }
            b3_volleys++;
            se_play(0x23);
        }
        if (b3_t >= 240) b3_start(B3_IDLE, 2);
        break;
    case B3_BOMB:                                                 /* the spark bomb leaves at game frame 104 */
        if (b3_t >= 104 && b3_t < 105) {
            Player *tp;
            b3_bomb.state = 1; b3_bomb.speed = 24; b3_bomb.timer = 240;
            if (b3_nodes_ok) memcpy(b3_bomb.pos, b3_node[8], 12); else memcpy(b3_bomb.pos, b3->pos, 12);
            b3_bomb.pos[1] = 266;
            tp = nearest_player(b3_bomb.pos, 1);        /* the player nearest to the bomb when it leaves (0x16F3C0; the port had picked one by chance) */
            b3_bomb.target = tp ? (int)(tp - pl) : -1;
            en_forward(b3, b3_bomb.dir);
            se_play(0x2B);
        }
        if (b3_t >= 160) b3_start(B3_IDLE, 2);
        break;
    }
    /* back to straight ahead by 2.5 % of the angle a frame, in the two idle states only (0x1717A0: states 0 and 4);
       in every other state the boss keeps its facing (the port had 1.25 % in every state but the laser's) */
    if (b3_state == B3_IDLE) b3->yaw = turn_toward(b3->yaw, want, 0.025f);
    /* the figure eight; the pace builds up slowly and falls off during the laser, the beams and the change */
    top = b3_phase == 1 ? 0.0075f : 0.01f;
    b3_rate += slow ? -0.0001f : 0.0001f;
    if (b3_rate < 0) b3_rate = 0;
    if (b3_rate > top) b3_rate = top;
    b3_a += b3_rate;
    b3->pos[0] = 1700.0f * sinf(b3_a); b3->pos[1] = 100; b3->pos[2] = -250.0f + 250.0f * sinf(2 * b3_a);
    b3->onscreen = on_screen(b3->pos, 0.6f);
    en_touch(b3, 20);
    (void)m;

    /* homing beams: 20 slowing to 2, then faster by 2 every frame; steer 0.045 at their player; 50 damage */
    for (i = 0; i < 6; i++) {
        Beam *bm = &b3_beam[i];
        float old[3], d[3];
        int end = 0;
        if (!bm->on) continue;
        if (bomb_owner >= 0) { bm->on = 0; continue; }
        /* A beam's frame in the game's order (0x1717A0): its player is dropped when dead; it moves by the size of its
           speed and is kept at height 135 or above; a player within 40.5 + 32 of the frame's path is hit (50); a wall
           on the path ends it; then the speed: above 2 it falls by 0.25 a frame (20 to 2 in 72 frames), from 2 on it
           falls by 2 a frame and the move takes its size (2, 0, 2, 4, 6, ...: it stalls for a frame and then gains 2 a
           frame without limit); then it steers by 0.045 toward its player, at every speed; 240 frames at most.
           (The port had the speed fall twice as fast, steered four times as hard in the fast part and flew toward
           the player's height from above: the beams came sooner and turned much tighter than the game's.) */
        if (bm->target >= 0 && !en_player_ok(&pl[bm->target])) bm->target = -1;
        memcpy(old, bm->pos, 12);
        for (k = 0; k < 3; k++) bm->pos[k] += bm->dir[k] * fabsf(bm->speed);
        if (bm->pos[1] <= PRADIUS) bm->pos[1] = PRADIUS;
        add_fx(1, bm->pos, NULL, 18, 34, 0xFF60C0);
        for (k = 0; k < 2; k++) {
            float c[3] = { pl[k].pos[0], PRADIUS, pl[k].pos[2] };
            if (en_player_ok(&pl[k]) && pl[k].inv <= 0 && seg_point_dist(bm->pos, old, c) < 0.3f * PRADIUS + 32.0f) { player_hit(&pl[k], 50); end = 1; }
        }
        if (seg_hits_walls(old, bm->pos, NULL) >= 0) end = 1;
        if (bm->speed <= 2.0f) bm->speed -= 2.0f; else bm->speed -= 0.25f;
        if (bm->target >= 0) {
            d[0] = pl[bm->target].pos[0] - bm->pos[0]; d[1] = PRADIUS - bm->pos[1]; d[2] = pl[bm->target].pos[2] - bm->pos[2];
            norm(d);
            for (k = 0; k < 3; k++) bm->dir[k] += d[k] * 0.045f;
            norm(bm->dir);
        }
        if (end || (bm->life -= 1) <= 0) { burst(bm->pos, 10, 9, 16, 0xFF60C0); bm->on = 0; }
    }
    /* the spark bomb: follows its player, bursts on touch or after 240 frames; the blast shrinks over 120 frames */
    if (b3_bomb.state == 1) {
        float d[3];
        /* The flying bomb's frame in the game's order (0x16F3C0): it moves level, its speed falls by 0.4 a frame from
           24 to 5 (48 frames; the port had 0.25: 76 frames, 180 farther in that time), a player who can be hurt within
           0.5 * 135 + 0.4 * 480 = 259.5 of it in space takes 50 and sets it off, then it steers by 0.04. */
        b3_bomb.timer -= 1;
        b3_bomb.dir[1] = 0;
        b3_bomb.pos[0] += b3_bomb.dir[0] * b3_bomb.speed; b3_bomb.pos[2] += b3_bomb.dir[2] * b3_bomb.speed;
        if ((b3_bomb.speed -= 0.4f) < 5) b3_bomb.speed = 5;
        for (k = 0; k < 2; k++) {
            float c[3] = { pl[k].pos[0] - b3_bomb.pos[0], PRADIUS - b3_bomb.pos[1], pl[k].pos[2] - b3_bomb.pos[2] };
            if (en_player_ok(&pl[k]) && pl[k].inv <= 0 && sqrtf(dot3(c, c)) < 259.5f) { player_hit(&pl[k], 50); b3_bomb.timer = 0; }
        }
        if (b3_bomb.target >= 0 && en_player_ok(&pl[b3_bomb.target])) {
            d[0] = pl[b3_bomb.target].pos[0] - b3_bomb.pos[0]; d[1] = PRADIUS - b3_bomb.pos[1]; d[2] = pl[b3_bomb.target].pos[2] - b3_bomb.pos[2];
            norm(d);
            b3_bomb.dir[0] += d[0] * 0.04f; b3_bomb.dir[1] += d[1] * 0.04f; b3_bomb.dir[2] += d[2] * 0.04f;
            norm(b3_bomb.dir);
        }
        if (b3_bomb.timer <= 0 || bomb_owner >= 0) { b3_bomb.state = bomb_owner >= 0 ? 0 : 2; b3_bomb.timer = 120; shake = 20; se_play(0x29); se_play(0x2E); }
    } else if (b3_bomb.state == 2) {
        float reach = 67.5f + (477.0f - 67.5f) * b3_bomb.timer / 120.0f;
        for (k = 0; k < 2; k++) {
            /* in space, from the blast's middle at the bomb's height (about 266) to the player's middle at 135
               (hdAsPlayersHitBySphere 0x18F020); the port had measured on the floor plan, 19 to 60 farther out */
            float c[3] = { pl[k].pos[0] - b3_bomb.pos[0], PRADIUS - b3_bomb.pos[1], pl[k].pos[2] - b3_bomb.pos[2] };
            if (en_player_ok(&pl[k]) && pl[k].inv <= 0 && sqrtf(dot3(c, c)) < reach) player_hit(&pl[k], 50);
        }
        if ((b3_bomb.timer -= 1) <= 0) b3_bomb.state = 0;
    }
}

static void b3_draw(void)
{
    static const float s35[3] = { 35, 35, 35 };
    Model *m = m_kind[K_B3BODY], *sh = m_kind[K_B3SHELL];
    const Anim *a;
    Enemy tmp;
    float t;
    int i;
    if (!b3_on || no_enemy || b3_dead) return;
    a = &m->anim[(uint32_t)b3_anim < m->na ? b3_anim : 0];
    t = (b3_anim == 6 || b3_anim == 2) ? fmodf(b3_anim_t, a->dur) : (b3_anim_t < a->dur ? b3_anim_t : a->dur);
    tmp = *b3; tmp.pos[1] = 0;
    en_draw_one(&tmp, m, a, t, 0, s35);         /* posed also in a flash frame: the muzzles' places come from it */
    for (i = 0; i < 9; i++) if ((uint32_t)b3_bones[i] < m->nb) { memcpy(b3_node[i], &m->world[b3_bones[i]][9], 12); b3_nodes_ok = 1; }
    for (i = 0; i < 6; i++) if ((uint32_t)b3_bones[2 + i] < m->nb) memcpy(b3_par[i], &m->world[b3_bones[2 + i] - 1][9], 12);
    if (sh && (b3_phase == 1 && b3_state != B3_CHANGE)) {
        /* the shell is drawn with the matrix of the boss's skeleton node 1 (docs/logic_boss03.md); at the boss's
           root it hung small at the side of the head, where the original shows it closed over the head */
        if (m->nb > 1) {
            float r[12];
            memcpy(r, m->world[1], 48);
            pose_model(sh, r, sh->na ? &sh->anim[0] : NULL, 0, NULL, 0);
            draw_model(sh);
        } else en_draw_one(&tmp, sh, sh->na ? &sh->anim[0] : NULL, 0, 0, s35);
    }
}

/* a thin line of light from p0 to p1 (half width hw), turned to the camera; solid across (the glow's middle) */
static void b3_line(const float *p0, const float *p1, float hw, uint32_t rgba0, uint32_t rgba1)
{
    float toeye[3] = { p0[0] - eye[0], p0[1] - eye[1], p0[2] - eye[2] }, along[3] = { p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2] }, s[3];
    cross(s, toeye, along);
    norm(s);
    glBegin(GL_QUADS);
    glColor4ub((uint8_t)(rgba0 >> 24), (uint8_t)(rgba0 >> 16), (uint8_t)(rgba0 >> 8), (uint8_t)rgba0);
    glTexCoord2f(0.5f, 0.5f); glVertex3f(p0[0] - s[0] * hw, p0[1] - s[1] * hw, p0[2] - s[2] * hw);
    glTexCoord2f(0.5f, 0.5f); glVertex3f(p0[0] + s[0] * hw, p0[1] + s[1] * hw, p0[2] + s[2] * hw);
    glColor4ub((uint8_t)(rgba1 >> 24), (uint8_t)(rgba1 >> 16), (uint8_t)(rgba1 >> 8), (uint8_t)rgba1);
    glTexCoord2f(0.5f, 0.5f); glVertex3f(p1[0] + s[0] * hw, p1[1] + s[1] * hw, p1[2] + s[2] * hw);
    glTexCoord2f(0.5f, 0.5f); glVertex3f(p1[0] - s[0] * hw, p1[1] - s[1] * hw, p1[2] - s[2] * hw);
    glEnd();
}

/* The wide laser's spirals (HdAsBoss03WideLaserProc 0x16DB10, read in the eighth pass): not ribbons but lines, one
   pixel wide, added as light: 32 slots of 8 segments (9 points). While the laser fires or fades one new spiral
   starts a frame: its head circles the beam at radius 480..544 times the beam's width, turning 10..18 degrees a
   frame either way, and runs out along the beam at 20..116 a frame; each point takes the place of the one before
   it and is pushed away from the head (by 6 times its number a frame; the fifth point is left out by the game's
   loop); the line goes from (255, 128, 255) at the head to (128, 32, 255) at the tail and fades over 30..60 frames.
   The spirals stand in the boss's frame at the muzzle. 16 slots on the MiSTer, a new one every second frame. */
static struct { int on; float speed, a, fade, ang, spin, rad, z, p[9][3]; } b3_sp[32];
static int b3_sp_frame = -1;
static void b3_spirals(void)
{
    int firing = b3_state == B3_LASER && b3_laser_frame == frame_no && b3_laser_t >= 0 && b3_laser_t < 180;
    float w = !firing ? 0 : b3_laser_t < 120 ? 1.0f : 1.0f - (b3_laser_t - 120) / 60.0f;
    float f[3] = { (b3_end[0] - b3_muzzle[0]) / 3000.0f, 0, (b3_end[2] - b3_muzzle[2]) / 3000.0f }, r[3] = { f[2], 0, -f[0] };
    float kpix = tanf(RAD(fov_half_deg)) / 240.0f * 0.6f;
    int i, k, j, n = vfx_light_blast ? 16 : 32;
    if (frame_no != b3_sp_frame) {
        int spawned = 0;
        b3_sp_frame = frame_no;
        for (i = 0; i < n; i++) {
            if (!b3_sp[i].on) {
                if (firing && !spawned && (!vfx_light_blast || !(frame_no & 1))) {
                    spawned = 1;
                    b3_sp[i].on = 1; b3_sp[i].ang = RAD(360) * frand(); b3_sp[i].spin = RAD(10 + 8 * frand()) * (frand() < 0.5f ? -1.0f : 1.0f);
                    b3_sp[i].speed = 20 + 96 * frand(); b3_sp[i].a = 1; b3_sp[i].fade = 1.0f / ((0.5f + 0.5f * frand()) * 60.0f);
                    b3_sp[i].rad = 480 + 64 * frand(); b3_sp[i].z = 0;
                    for (k = 0; k < 9; k++) { b3_sp[i].p[k][0] = -sinf(b3_sp[i].ang) * b3_sp[i].rad * w; b3_sp[i].p[k][1] = cosf(b3_sp[i].ang) * b3_sp[i].rad * w; b3_sp[i].p[k][2] = 0; }
                }
                continue;
            }
            for (k = 8; k >= 1; k--) memcpy(b3_sp[i].p[k], b3_sp[i].p[k - 1], 12);
            for (k = 8; k >= 1; k--) {
                float d[3] = { b3_sp[i].p[k][0] - b3_sp[i].p[0][0], b3_sp[i].p[k][1] - b3_sp[i].p[0][1], b3_sp[i].p[k][2] - b3_sp[i].p[0][2] };
                float m = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
                if (k == 4 || m < 1e-6f) continue;
                for (j = 0; j < 3; j++) b3_sp[i].p[k][j] += d[j] / m * (float)k * 6.0f;
            }
            b3_sp[i].z += b3_sp[i].speed; b3_sp[i].ang += b3_sp[i].spin;
            b3_sp[i].p[0][0] = -sinf(b3_sp[i].ang) * b3_sp[i].rad * w; b3_sp[i].p[0][1] = cosf(b3_sp[i].ang) * b3_sp[i].rad * w; b3_sp[i].p[0][2] = b3_sp[i].z;
            if ((b3_sp[i].a -= b3_sp[i].fade) <= 0) b3_sp[i].on = 0;
        }
    }
    for (i = 0; i < n; i++) {
        float q[9][3];
        if (!b3_sp[i].on) continue;
        for (k = 0; k < 9; k++) for (j = 0; j < 3; j++)
            q[k][j] = b3_muzzle[j] + r[j] * b3_sp[i].p[k][0] + (j == 1 ? b3_sp[i].p[k][1] : 0) + f[j] * b3_sp[i].p[k][2];
        for (k = 0; k < 8; k++) {
            float c0 = 255 - 15.875f * (float)k, c1 = 255 - 15.875f * (float)(k + 1), g0 = 128 - 12.0f * (float)k, g1 = 128 - 12.0f * (float)(k + 1);
            float hw = ((q[k][0] - eye[0]) * fwd[0] + (q[k][1] - eye[1]) * fwd[1] + (q[k][2] - eye[2]) * fwd[2]) * kpix;
            if (hw <= 0) continue;
            b3_line(q[k], q[k + 1], hw, (uint32_t)c0 << 24 | (uint32_t)g0 << 16 | 0xFF00 | (uint32_t)(c0 * b3_sp[i].a),
                (uint32_t)c1 << 24 | (uint32_t)g1 << 16 | 0xFF00 | (uint32_t)(c1 * b3_sp[i].a));
        }
    }
}

static void b3_lights(void)
{
    int i;
    if (!b3_on || no_enemy || b3_dead) return;
    b3_spirals();
    if (b3_state == B3_LASER) {
        if (b3_laser_t < 0) {
            /* The charge: the game's VFXND_Charge, 100 streaks of the shot picture drawn into the muzzle from a shell
               up to 1024 around it, white to (255, 32, 255) with no alpha, for the charge's time (docs/logic_boss03.md).
               Seen in the original (picture o23d_f420): thin pale pink streaks standing around the head like a star,
               each a few pixels wide and up to a third of the picture long. The port had a growing purple glow.
               Here 48 thin lines (24 on the MiSTer), each running in over 40 frames; where each stands is the
               port's own (the effect's routine was not read). */
            int n = vfx_light_blast ? 24 : 48;
            float t = b3_laser_charge + b3_laser_t;
            for (i = 0; i < n; i++) {
                float ph = (float)i * 0.618034f + t / 40.0f, cyc = floorf(ph), f = ph - cyc;
                float h1 = sinf((float)i * 12.9898f + cyc * 78.233f) * 43758.5453f, h2 = sinf((float)i * 39.3467f + cyc * 11.135f) * 24634.6345f;
                float az, el, r1, r0, d[3], p0[3], p1[3], a;
                h1 -= floorf(h1); h2 -= floorf(h2);
                az = h1 * 2 * PI; el = (h2 - 0.3f) * 1.4f;
                d[0] = cosf(az) * cosf(el); d[1] = sinf(el); d[2] = sinf(az) * cosf(el);
                r1 = (700 + 500 * h2) * (1 - f) + 40; r0 = r1 * 0.3f;
                a = 170 * sinf(PI * f);
                p0[0] = b3_muzzle[0] + d[0] * r0; p0[1] = b3_muzzle[1] + d[1] * r0; p0[2] = b3_muzzle[2] + d[2] * r0;
                p1[0] = b3_muzzle[0] + d[0] * r1; p1[1] = b3_muzzle[1] + d[1] * r1; p1[2] = b3_muzzle[2] + d[2] * r1;
                b3_line(p0, p1, 4.0f, 0xFFFFFF00 | (uint32_t)a, 0xFF20FF00);
            }
            spark(b3_muzzle, 40 + t * 0.5f, 0xFFC0FF80);
        } else if (b3_laser_t < 180) {
            /* The beam: the game lays 128 overlapping quads of the round glow, each 1024 * width wide, in (128, 32, 255)
               along it; so many added layers go white over most of the width and stay purple at the rim. Seen in the
               original (pictures o23d_f540, o23d_f600): a white beam about 700 across with a purple rim, which is
               also where it hurts (within about 350 of its middle line). Drawn as the sum of the game's quads
               (b3_beam_draw above): one added quad. The thin spirals the game winds around the beam: b3_spirals. */
            b3_beam_draw(b3_muzzle, b3_end, 1024 * b3_laser_w);
        }
    }
    for (i = 0; i < 6; i++) if (b3_beam[i].on) { spark(b3_beam[i].pos, 80, 0x40FFA0C0); spark(b3_beam[i].pos, 34, 0xC0FFC0FF); }
    if (b3_bomb.state == 1) {                   /* the ball: sprites of the ball picture, 256 across and flickering by 64 */
        int k;
        for (k = 0; k < (vfx_light_blast ? 4 : 16); k++) spark_t(b3_bomb.pos, 128 + 32 * (frand() * 2 - 1), 0x2080FF80, VT_BALL, 1);
    }
    else if (b3_bomb.state == 2) {
        float reach = 67.5f + (477.0f - 67.5f) * b3_bomb.timer / 120.0f;
        disc(b3_bomb.pos, 30, reach, 0x60A0FF70);
        spark(b3_bomb.pos, reach * 0.8f, 0xC0E0FFB0);
    }
}

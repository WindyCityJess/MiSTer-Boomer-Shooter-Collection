/* Alien Syndrome on the Pinedra GPU core: the effects a player sees all the time, after the game's effect code
 * (docs/logic_effects.md). Part of as_view.c.
 *
 * One kind of particle does most of it (the game's ScatterSprite, 0x13E280): a unit direction bent by gravity,
 * a speed, a size that grows, a turn, an alpha that falls to nothing over the life; sizes are the sprite's full
 * edge. Streaks are quads from a point along a direction with a half width. Blood leaves flat decals on the
 * floor, 128 of them in a ring, each fading over 192 frames.
 *   a shot on a wall: 8 streaks of the shot picture; a shot on an enemy: 6 blood sprites, up or in a jet, and a decal
 *   an enemy dies: by chance (weapons 0, 1, 6) a fountain on the body for 60 frames, four blood trails, or the
 *     burst into pieces (always for grenade and missile): a blood cloud, a big decal, 6 chunks that bounce four
 *     times, each leaving a decal per bounce and a blood sprite every 4 frames; killed by fire: one explosion
 *   the muzzle flash of weapon 0: five quads for three frames; a player hit: 16 red glows flying apart
 *
 * Not from the game: the fountain's and the trails' exact slot logic (rates are matched instead), the decals'
 * turn, the other weapons' muzzle effects, pickups and rescue (those stay the port's own glows).
 */
enum { VT_BLOOD0, VT_BLOOD1, VT_MINCE0, VT_MINCE1, VT_GLOW, VT_SMOKE, VT_SHOT, VT_MUZZLE, VT_EXP, VT_BALL };
enum { VK_SPRITE, VK_STREAK, VK_CHUNK, VK_EMITTER, VK_FOUNTAIN, VK_SQUIRT, VK_FRAG, VK_RESCUE, VK_HEAL };
typedef struct {
    int on, tex, blend, kind, bounces, decal, tick;
    float pos[3], d[3], speed, loss, low, grav, floor, size, grow, rot, turn, alpha, astep, len, hw, t, T, scale;
    float lgrow;                /* a streak's far end moves out by this much a frame (the game's Flash3D rays) */
    uint32_t rgb, rgb2;         /* rgb2: with far0, the color of a streak's far end (its alpha there is 0) */
    int far0;
    float smax, amin;           /* the lighter death demos (vfx_lfx): the sprite grows no larger than smax; it is not drawn under the alpha amin */
} VP;
#define MAXVP 1400              /* the PC build draws the boss death's 768 blood sprites in full */
#ifdef MISTER_PINEDRA
#define MAXVP_USED 700          /* the MiSTer build uses 700 of them (all 1400 with AS_FULLFX=1: main) */
#else
#define MAXVP_USED MAXVP
#endif
#define MAXDECAL 128
static VP vp[MAXVP];
static int vp_max = MAXVP_USED;

/* The death demos drawn lighter (the MiSTer build's default; AS_FULLFX=1 there gives the PC build's full effects,
 * AS_FULLFX=2 the level before this one; on the PC AS_LIGHTFX=1 draws what the MiSTer draws). Layers that fill the
 * screen are what the Pinedra GPU is slow at: the boss death scenes ran at 42 to 44 frames a second with the
 * "light blast" counts alone. vfx_lfx is up while a death demo is stepped (demo_step) and the effects made then are:
 *   boss death of stages 3, 4, 6, 7 (vfx_boss_death_burst): 2 smoke sprites in place of 12 (one in the first and
 *     one in the third burst) and three sprites of the round glow at the point for the white ball and its orange
 *     light (5 screen-filling layers for 12; the glow is not the game's picture there: the ball is rounder and
 *     smoother than the smoke's); 6 blood sprites a jet in place of 10 (96 for 160) at alpha 230 in place of 192,
 *     not drawn once under alpha 20 (their last 10 frames, when they are largest); every second one leaves a floor
 *     mark, and none that lands under alpha 48 (the marks are large and stay to the demo's end: about 120 of them
 *     were 6 to 13 screens of blending a frame);
 *   the gray "big burst" (vfx_demo_bigburst2, death demos of stages 1 and 3): 10 sprites in place of 16 at alpha 255
 *     in place of 240, growing to 1.5 times the largest start size at most (720; the game's reach about 1200), not
 *     drawn under alpha 20;
 *   the blood jet (vfx_demo_jet, stage 5's death demo): 6 sprites in place of 10 with more green and blue each to
 *     keep the foot pale, not drawn under alpha 16.
 * Start times and lives are unchanged. The entry demos and the fights keep the "light blast" level.
 * Measured on the PC build (AS_FILLSTAT=1, in screens of blending a frame while the ball stands, "light blast" ->
 * this): stage 6's death 15.1 -> 7.9 (highest frame 16.8 -> 8.6), stage 4's 17.7 -> 8.4 (19.8 -> 8.5); the PC
 * build's full effect is 52 and 41. Not yet measured on the hardware. */
static int vfx_light_fx, vfx_lfx;
static float vp_smax, vp_amin;  /* given to the sprites vp_scatter makes */

/* AS_FILLSTAT=1 (a test): the screen area of every quad vfx_draw sends, summed over a frame, in screens (the part
 * inside the picture; what the depth test then rejects is still counted): [0] floor marks, [1] blended, [2] added */
static int vfx_fillstat, vfx_fill_n;
static float vfx_fill[3];
static void vfx_fill_add(int what, float c[4][3])
{
    float ky = tanf(RAD(fov_half_deg)), kx = ky * (float)W / (float)H, a[10][3], b[10][3], area = 0;
    int n = 4, m, i, cut;
    for (i = 0; i < 4; i++) {
        float d[3] = { c[i][0] - eye[0], c[i][1] - eye[1], c[i][2] - eye[2] };
        a[i][0] = d[0] * rgt[0] + d[1] * rgt[1] + d[2] * rgt[2];
        a[i][1] = d[0] * up[0] + d[1] * up[1] + d[2] * up[2];
        a[i][2] = d[0] * fwd[0] + d[1] * fwd[1] + d[2] * fwd[2];
    }
    for (cut = 0; cut < 5 && n > 2; cut++) {       /* cut by the near plane and the picture's four edges */
        m = 0;
#define FILL_D(v) (cut == 0 ? (v)[2] - znear : cut == 1 ? kx * (v)[2] - (v)[0] : cut == 2 ? kx * (v)[2] + (v)[0] : cut == 3 ? ky * (v)[2] - (v)[1] : ky * (v)[2] + (v)[1])
        for (i = 0; i < n; i++) {
            const float *p = a[i], *q = a[(i + 1) % n];
            float dp = FILL_D(p), dq = FILL_D(q);
            if (dp >= 0) { memcpy(b[m], p, 12); m++; }
            if ((dp >= 0) != (dq >= 0)) { float t = dp / (dp - dq); int k; for (k = 0; k < 3; k++) b[m][k] = p[k] + (q[k] - p[k]) * t; m++; }
        }
#undef FILL_D
        memcpy(a, b, sizeof a); n = m;
    }
    if (n < 3) return;
    for (i = 0; i < n; i++) {
        const float *p = a[i], *q = a[(i + 1) % n];
        area += p[0] / (kx * p[2]) * (q[1] / (ky * q[2])) - q[0] / (kx * q[2]) * (p[1] / (ky * p[2]));
    }
    vfx_fill[what] += fabsf(area) * 0.125f;      /* (the picture is 2 x 2 in these units) */
    vfx_fill_n++;
}
static struct { float x, z, hs, rot, alpha; int dark; } decal[MAXDECAL];     /* dark: a scorch mark (black) instead of blood */
static int decal_at;
static const float vt_rect[10][4] = { { 256, 128, 64, 64 }, { 320, 128, 64, 64 }, { 384, 128, 32, 32 }, { 416, 128, 32, 32 }, { 0, 128, 64, 64 },
    { 128, 128, 64, 64 }, { 192, 128, 64, 128 }, { 448, 128, 32, 64 }, { 0, 0, 64, 64 }, { 64, 128, 64, 64 } };

static void vfx_quad(const float *c0, const float *c1, const float *c2, const float *c3, const float *r);
static float rnd11(void) { return frand() * 2.0f - 1.0f; }
static float rr(float a, float b) { return a + (b - a) * frand(); }

static VP *vp_new(void)
{
    int i;
    for (i = 0; i < vp_max; i++) if (!vp[i].on) { memset(&vp[i], 0, sizeof vp[i]); vp[i].on = 1; vp[i].floor = -10000; vp[i].scale = 1; return &vp[i]; }
    return NULL;
}

static int decal_max = MAXDECAL;                 /* AS_DECALS=n: how many decals are kept (the game: 128) */
static void decal_add(float x, float z, float hs)
{
    if (decal_max <= 0) return;
    if (decal_at >= decal_max) decal_at = 0;
    decal[decal_at].x = x; decal[decal_at].z = z; decal[decal_at].hs = hs; decal[decal_at].rot = frand() * 2 * PI; decal[decal_at].alpha = 192;
    decal[decal_at].dark = 0;
    decal_at = (decal_at + 1) % decal_max;
}

/* the game's ScatterSprite: n sprites from a center along a direction */
static void vp_scatter(int tex, int blend, int n, const float *c, const float *dir, float spread, float pstart, float s0, float s1, float g0, float g1,
    float v0, float v1, float loss, float low, float turn, float grav, float floor, float l0, float l1, uint32_t rgb, float alpha, int leave)
{
    int i, k;
    for (i = 0; i < n; i++) {
        VP *p = vp_new();
        float life = rr(l0, l1);
        if (!p) return;
        p->tex = tex; p->blend = blend; p->kind = VK_SPRITE;
        for (k = 0; k < 3; k++) p->d[k] = dir[k] + spread * rnd11();
        norm(p->d);
        for (k = 0; k < 3; k++) p->pos[k] = c[k] + p->d[k] * pstart * frand();
        p->size = rr(s0, s1); p->grow = rr(g0, g1); p->speed = rr(v0, v1); p->loss = loss; p->low = low;
        p->rot = frand() * 2 * PI; p->turn = RAD(turn) * rnd11(); p->grav = grav; p->floor = floor;
        p->alpha = alpha; p->astep = alpha / (life > 1 ? life : 1); p->rgb = rgb; p->decal = leave;
        p->smax = vp_smax; p->amin = vp_amin;
    }
}

/* a shot ends on a wall: 8 streaks of the shot picture thrown back from it */
static void vfx_wall_hit(const float *at, const float *normal)
{
    int i, k;
    for (i = 0; i < 8; i++) {
        VP *p = vp_new();
        if (!p) return;
        p->tex = VT_SHOT; p->blend = 1; p->kind = VK_STREAK;
        for (k = 0; k < 3; k++) p->d[k] = normal[k] + 0.5f * rnd11();
        norm(p->d);
        memcpy(p->pos, at, 12);
        p->len = rr(32, 48); p->hw = rr(16, 24); p->speed = rr(8, 32); p->grav = 0.05f; p->floor = 0;
        p->alpha = 255; p->astep = 25.5f; p->rgb = 0xFFC090;
    }
}

/* a shot hits an enemy: blood, upward or in a jet, and a decal on the floor */
static void vfx_enemy_hit(const float *at, float s)
{
    static const float upv[3] = { 0, 1, 0 };
    if (frand() < 0.5f)
        vp_scatter(VT_BLOOD0, 0, 6, at, upv, 1.0f, 0, 256 * s, 320 * s, 2 * s, 4 * s, 16 * s, 32 * s, 0, 0, 1, 0.075f, -10000, 10, 10, 0xFF0000, 192, 0);
    else {
        float dir[3] = { rnd11(), 0.5f - 0.75f * frand(), rnd11() };
        int i;
        norm(dir);
        for (i = 0; i < 6; i++) {               /* six in a row, each faster than the last */
            float v = 4 + 4 * (float)i;
            vp_scatter(VT_BLOOD0, 0, 1, at, dir, rr(0.1f, 0.2f), 0, 128 * s, 128 * s, s, s, v * s, (v + 4) * s, 0, 0, 1, 0.05f, 0, 30, 30, 0xFF0000, 192, 1);
        }
    }
    decal_add(at[0] + 128 * rnd11(), at[2] + 128 * rnd11(), rr(128, 256) * s);
}

/* the explosion picture: n sprites that all show frame t * 16 / T */
static void vfx_explosion(const float *at, int n, float s0, float s1, float T, uint32_t rgb)
{
    int i, k;
    for (i = 0; i < n; i++) {
        VP *p = vp_new();
        if (!p) return;
        p->tex = VT_EXP; p->blend = 1; p->kind = VK_SPRITE;
        for (k = 0; k < 3; k++) p->pos[k] = at[k] + 32 * rnd11();
        p->d[1] = 1; p->speed = 4; p->size = rr(s0, s1); p->grow = rr(1, 2); p->rot = frand() * 2 * PI; p->turn = RAD(0.5f) * rnd11();
        p->alpha = 255; p->astep = 0; p->T = T; p->rgb = rgb;
    }
}

/* an enemy dies: by the weapon that killed it (docs/logic_effects.md 2.2) */
static void vfx_death(const float *at, uint32_t color, int weapon, float s)
{
    static const float upv[3] = { 0, 1, 0 };
    int choice = weapon == 2 || weapon == 5 ? 2 : weapon == 3 || weapon == 4 ? 3 : (int)(frand() * 2.999f), i, k;
    if (choice == 3) { vfx_explosion(at, 1, 512, 800, 16, 0xFFE0C0); return; }       /* burnt */
    if (choice == 2) {                          /* into pieces */
        vp_scatter(VT_BLOOD0, 0, 16, at, upv, 0.5f, 320 * s, 320 * s, 480 * s, 2 * s, 4 * s, 4 * s, 8 * s, 0, 0, 1, 0.05f, 0, 30, 40, 0xFF0000, 192, 0);
        decal_add(at[0], at[2], rr(320, 480) * s);
        for (i = 0; i < 6; i++) {
            VP *p = vp_new();
            if (!p) return;
            p->tex = frand() < 0.5f ? VT_MINCE0 : VT_MINCE1; p->blend = 0; p->kind = VK_CHUNK;
            p->d[0] = rnd11(); p->d[1] = 0.5f + 0.5f * frand(); p->d[2] = rnd11();
            norm(p->d);
            for (k = 0; k < 3; k++) p->pos[k] = at[k] + p->d[k] * rr(128, 160);
            p->speed = rr(8, 32) * s; p->size = rr(32, 80) * s; p->rot = frand() * 2 * PI; p->turn = RAD(16) * rnd11();
            p->grav = 0.05f; p->floor = 0; p->alpha = 255; p->rgb = color; p->scale = s; p->T = 600;
        }
        return;
    }
    if (choice == 0) {                          /* a fountain on the body for 60 frames */
        VP *p = vp_new();
        if (!p) return;
        p->kind = VK_FOUNTAIN; memcpy(p->pos, at, 12); p->T = 60; p->scale = s; p->alpha = 1;
        return;
    }
    for (i = 0; i < 4; i++) {                   /* four trails thrown from the body */
        VP *p = vp_new();
        if (!p) return;
        p->kind = VK_EMITTER; memcpy(p->pos, at, 12);
        p->d[0] = rnd11(); p->d[1] = 0.6f + 0.4f * frand(); p->d[2] = rnd11();
        norm(p->d);
        p->speed = rr(24, 48) * s; p->grav = 0.05f; p->floor = 0; p->scale = s; p->alpha = 1; p->T = 90;
    }
}

/* weapon 0's muzzle flash: four tongues fanned around the shot's axis and one straight ahead, three frames */
static void vfx_muzzle(const float *at, const float *dir, int n, float alpha, float astep)
{
    int i, k;
    for (i = 0; i < n; i++) {
        VP *p = vp_new();
        int ahead = i == n - 1;
        float side[3] = { -dir[2], 0, dir[0] }, f = ahead ? 0 : (i & 1 ? 0.6f : -0.6f), u = ahead ? 0 : (i & 2 ? 0.5f : -0.2f);
        if (!p) return;
        p->tex = VT_MUZZLE; p->blend = 1; p->kind = VK_STREAK;
        for (k = 0; k < 3; k++) { p->d[k] = dir[k] + side[k] * f; p->pos[k] = at[k] + dir[k] * 16; }
        p->d[1] += u;
        norm(p->d);
        p->len = ahead ? rr(96, 112) : rr(64, 80); p->hw = ahead ? rr(20, 28) : rr(14, 18);
        p->alpha = alpha; p->astep = astep; p->rgb = 0xFFE0C0;
    }
}

/* a player is hit: 16 red glows flying apart and slowing */
static void vfx_player_hit(const float *at)
{
    static const float upv[3] = { 0, 0.2f, 0 };
    vp_scatter(VT_GLOW, 1, 16, at, upv, 1.0f, 0, 96, 128, -8, -4, 16, 24, 2, 4, 0, 0, -10000, 30, 40, 0xFF2020, 255, 0);
}

/* the weapons' own smoke, glow and blast effects (docs/logic_effects.md 2.3, 2.4, 2.6, 2.7) */
static const float vfx_any[3] = { 0, 0, 0 }, vfx_up[3] = { 0, 1, 0 };
static int vfx_light_blast;

static void vfx_laser_muzzle(const float *at)      /* 16 blue glows that shrink */
{
    vp_scatter(VT_GLOW, 1, 16, at, vfx_any, 1.0f, 0, 96, 128, -4, -2, 8, 16, 1, 0, 0, 0, -10000, 30, 40, 0x40A0FF, 255, 0);
}

static void vfx_grenade_thrown(const float *at)    /* 8 puffs of blue-gray smoke */
{
    vp_scatter(VT_SMOKE, 1, 8, at, vfx_any, 1.0f, 64, 128, 160, 1, 2, 4, 8, 1, 0.5f, 2, 0, -10000, 60, 70, 0x406080, 255, 0);
}

static void vfx_grenade_blast(const float *at)     /* 8 blue explosion sprites of 60 frames and a column of smoke */
{
    float c[3] = { at[0], 10, at[2] };
    int i;
    /* The game: 8 sprites of 800..960 and 16 puffs of smoke, all additive, for 60 frames. Layers that fill the
     * screen are what the Pinedra GPU is slow at (a stage fell from 59 to 52 frames a second under grenades), so
     * vfx_light_blast (the default on the MiSTer build; AS_FULLBLAST=1 for the game's count) draws 3 and 6. */
    int n_exp = vfx_light_blast ? 3 : 8, n_smoke = vfx_light_blast ? 6 : 16;
    vfx_explosion(at, n_exp, 800, 960, 60, 0x2040FF);
    for (i = 0; i < n_smoke; i++)
        vp_scatter(VT_SMOKE, 1, 1, c, vfx_up, 0.05f, 0, 256, 256, 1, 1, 4 + 28 * (float)i / (float)(n_smoke - 1), 4 + 28 * (float)i / (float)(n_smoke - 1), 0, 0, 4, 0.025f, -10000, 60, 60, 0x4080FF, 255, 0);
}

static void vfx_missile_launch(const float *at)    /* 8 puffs of gray smoke */
{
    vp_scatter(VT_SMOKE, 0, 8, at, vfx_any, 1.0f, 24, 128, 160, 2, 4, 6, 12, 0.5f, 0.5f, 2, 0, -10000, 20, 30, 0x808080, 255, 0);
}

static void vfx_missile_end(const float *at)       /* 16 balls that shrink fast */
{
    vp_scatter(VT_BALL, 1, 16, at, vfx_any, 1.0f, 32, 256, 320, -10, -10, 2, 4, 0, 0, 0, 0, -10000, 26, 32, 0xFFC080, 255, 0);
}

/* A prisoner is rescued (the game's "Forward" effect; its code was not read, the look and the times are from the
 * original's pictures open1_r9_*, open1_r12_*: frames from the pickup): a round blue glow on the prisoner that
 * stands for about 85 frames and is gone by 95, and blue streaks that rise from around him all the time, about
 * ten in sight, thinning from 95 and gone by 120. (The port had two tall glows and 32 streaks for 60 frames.)
 * An emitter (VK_RESCUE) starts one streak a frame; the glow is two sprites whose alpha above 255 holds them. */
static void vfx_rescue(const float *at)
{
    int i;
    VP *p;
    for (i = 0; i < 3; i++) {
        if (!(p = vp_new())) return;
        p->tex = VT_GLOW; p->blend = 1; p->kind = VK_SPRITE;
        p->pos[0] = at[0]; p->pos[1] = 90; p->pos[2] = at[2];
        p->size = i == 2 ? 190 : i ? 300 : 560; p->alpha = i ? 700 : 560; p->astep = p->alpha / 95.0f; p->rgb = i == 2 ? 0xC0F0FF : i ? 0x70D0FF : 0x2868FF;
    }
    if (!(p = vp_new())) return;
    p->kind = VK_RESCUE; p->pos[0] = at[0]; p->pos[1] = 0; p->pos[2] = at[2]; p->T = 95; p->alpha = 1;
}

/* LIFE UP (the prisoner of kind 12; open1_r12_*): thin green-white lines that circle the player for about 70
 * frames while the glow turns green, then green sparks that drift away until about 110 */
static void vfx_heal_ring(const float *at)
{
    VP *p = vp_new();
    if (!p) return;
    p->kind = VK_HEAL; p->pos[0] = at[0]; p->pos[1] = 0; p->pos[2] = at[2]; p->T = 95; p->alpha = 1;
    if (!(p = vp_new())) return;
    p->tex = VT_GLOW; p->blend = 1; p->kind = VK_SPRITE;
    p->pos[0] = at[0]; p->pos[1] = 90; p->pos[2] = at[2];
    p->size = 380; p->alpha = 480; p->astep = p->alpha / 80.0f; p->rgb = 0x30FFA0;
}

/* a flame puff, drawn where the shot is (the game: the explosion's third frame, 64 across and 16 more each
 * frame, color (255, 160, 96), gone after 32 frames); called with the lights' additive blending on */
static void vfx_flame_puff(const float *at, float age)
{
    float h = (64 + 16 * age) * 0.5f, a = 255.0f - age * 8.0f, c[4][3];
    static const float r[4] = { 128, 0, 64, 64 };
    int k;
    if (a <= 0) return;
    for (k = 0; k < 3; k++) {
        c[0][k] = at[k] - (rgt[k] + up[k]) * h; c[1][k] = at[k] + (rgt[k] - up[k]) * h;
        c[2][k] = at[k] + (rgt[k] + up[k]) * h; c[3][k] = at[k] - (rgt[k] - up[k]) * h;
    }
    glBindTexture(GL_TEXTURE_2D, fx_tex);
    glColor4ub(255, 160, 96, (uint8_t)a);
    glBegin(GL_QUADS);
    vfx_quad(c[0], c[1], c[2], c[3], r);
    glEnd();
    glBindTexture(GL_TEXTURE_2D, glow_tex);
}

/* The effects on a player (docs/logic_effects.md 2.5). The game draws these with line strands whose motion was
 * not read; the counts, sizes, colors and times are the game's, the paths are the port's. */
static void vfx_weapon_change(const float *at)     /* a short blue burst of lines: 24 thin streaks here */
{
    int i, k;
    for (i = 0; i < 24; i++) {
        VP *p = vp_new();
        if (!p) return;
        p->tex = VT_SHOT; p->blend = 1; p->kind = VK_STREAK;
        for (k = 0; k < 3; k++) p->d[k] = rnd11();
        norm(p->d);
        p->pos[0] = at[0]; p->pos[1] = 100; p->pos[2] = at[2];
        p->len = rr(32, 128); p->hw = 4; p->speed = rr(4, 10); p->alpha = 255; p->astep = 255.0f / rr(12, 20); p->rgb = i & 1 ? 0x80C0FF : 0x20C0FF;
    }
}

static void vfx_heal(const float *at)              /* green glows that climb around the player for 20 to 40 frames */
{
    int i;
    for (i = 0; i < 18; i++) {
        VP *p = vp_new();
        float a = (float)i * (2 * PI / 6.0f) + (float)(i / 6) * 0.5f, r = rr(48, 64);
        if (!p) return;
        p->tex = VT_GLOW; p->blend = 1; p->kind = VK_SPRITE;
        p->pos[0] = at[0] + cosf(a) * r; p->pos[1] = 20 + 50 * (float)(i / 6); p->pos[2] = at[2] + sinf(a) * r;
        p->d[0] = -sinf(a) * 0.6f; p->d[1] = 0.8f; p->d[2] = cosf(a) * 0.6f;
        p->speed = 6; p->size = 60; p->grow = -1; p->alpha = 255; p->astep = 255.0f / rr(20, 40); p->rgb = i & 1 ? 0x80FF80 : 0x40FF80;
    }
}

/* drawn every frame with the lights: the invincibility item's six orange lights circling the player, the timed
 * weapon's red streaks on the player */
static void vfx_auras(void)
{
    int n, i;
    for (n = 0; n < 2; n++) {
        const Player *p = &pl[n];
        if (!p->active || (p->flags & (PF_HIDDEN | PF_EXITED | PF_OUT))) continue;
        if (p->shield > 0)
            for (i = 0; i < 6; i++) {
                float a = (float)frame_no * 0.12f + (float)i * (2 * PI / 6.0f), q[3] = { p->pos[0] + cosf(a) * 90, 40 + 22 * (float)i, p->pos[2] + sinf(a) * 90 };
                spark(q, 34, 0xFF800000 | (uint32_t)(p->shield > 60 ? 220 : p->shield * 3.6f));
            }
        if (p->w6_time > 0)
            for (i = 0; i < 8; i++) {
                float a = (float)i * (2 * PI / 8.0f) + (float)frame_no * 0.05f, y = fmodf((float)frame_no * 3 + (float)i * 37, 160);
                float q[3] = { p->pos[0] + cosf(a) * 60, y, p->pos[2] + sinf(a) * 60 };
                spark(q, 16, 0xFF1010C0);
            }
    }
}

/* the fireball: an orange arc of the game's wave picture across the shot, and a trail of orange splats that
 * shrink and redden (16 alive at a time) */
static void vfx_fire_trail(const float *at)
{
    VP *p = vp_new();
    int k;
    if (!p) return;
    p->tex = VT_BLOOD0; p->blend = 1; p->kind = VK_SPRITE;
    for (k = 0; k < 3; k++) { p->d[k] = rnd11(); p->pos[k] = at[k]; }
    norm(p->d);
    p->size = rr(128, 256); p->grow = -rr(1, 2); p->speed = rr(2, 8); p->loss = 0.1f; p->rot = frand() * 2 * PI; p->turn = RAD(4) * rnd11();
    p->alpha = 255; p->astep = 255.0f / 16.0f; p->rgb = 0xFF8018;
}

static void vfx_fire_wave(const float *tail, const float *head, float radius)
{
    static const float r[4] = { 0, 192, 128, 32 };
    float d[3] = { head[0] - tail[0], 0, head[2] - tail[2] }, sx, sz, c[4][3], hw = radius * (0.9f + 0.2f * frand()), back = 48;
    norm(d);
    sx = -d[2] * hw; sz = d[0] * hw;
    c[0][0] = head[0] - d[0] * back - sx; c[0][1] = head[1]; c[0][2] = head[2] - d[2] * back - sz;
    c[1][0] = head[0] - d[0] * back + sx; c[1][1] = head[1]; c[1][2] = head[2] - d[2] * back + sz;
    c[2][0] = head[0] + sx; c[2][1] = head[1]; c[2][2] = head[2] + sz;
    c[3][0] = head[0] - sx; c[3][1] = head[1]; c[3][2] = head[2] - sz;
    glBindTexture(GL_TEXTURE_2D, fx_tex);
    glColor4ub(255, 160, 32, 255);
    glBegin(GL_QUADS);
    vfx_quad(c[0], c[1], c[2], c[3], r);
    glEnd();
    glBindTexture(GL_TEXTURE_2D, glow_tex);
}

/* The bosses' effect kinds (docs/logic_effects.md 3), as far as their fields were read. */

/* A light drawn with one of the sheet's pictures in place of the glow (the boss write-ups name the picture of
 * each effect: the splat for flames and fireballs, the smoke for the last boss's glows, the ball for the spark
 * bomb); with the lights' additive blending, or normal blending for blend 0. */
static void spark_t(const float *p, float r, uint32_t rgba, int vt, int blend)
{
    float c[4][3];
    int k;
    if (!fx_tex) { spark(p, r, rgba); return; }
    for (k = 0; k < 3; k++) {
        c[0][k] = p[k] - (rgt[k] + up[k]) * r; c[1][k] = p[k] + (rgt[k] - up[k]) * r;
        c[2][k] = p[k] + (rgt[k] + up[k]) * r; c[3][k] = p[k] - (rgt[k] - up[k]) * r;
    }
    glBindTexture(GL_TEXTURE_2D, fx_tex);
    if (!blend) glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4ub((uint8_t)(rgba >> 24), (uint8_t)(rgba >> 16), (uint8_t)(rgba >> 8), (uint8_t)rgba);
    glBegin(GL_QUADS);
    vfx_quad(c[0], c[1], c[2], c[3], vt_rect[vt]);
    glEnd();
    if (!blend) glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glBindTexture(GL_TEXTURE_2D, glow_tex);
}

/* Flash3D: n rays of the shot picture from a point in all directions, for `life` frames */
static void vfx_rays(const float *at, int n, float len0, float len1, float hw, float life, uint32_t rgb)
{
    int i, k;
    for (i = 0; i < n; i++) {
        VP *p = vp_new();
        if (!p) return;
        p->tex = VT_SHOT; p->blend = 1; p->kind = VK_STREAK;
        for (k = 0; k < 3; k++) { p->d[k] = rnd11(); p->pos[k] = at[k]; }
        norm(p->d);
        p->len = rr(len0, len1); p->hw = hw; p->alpha = 255; p->astep = 255.0f / life; p->rgb = rgb;
    }
}

/* The demos' "burst" (the death demos of stages 1, 2 and 5, one every 20 frames; the game's 0x2A0EA0, read from the
 * program): 64 sprites of the smoke picture added as light, dark red (128, 0, 0, 255), around the demo model's node 1
 * (start spread 400): 64..128 across growing 1.25..2.5 a frame, speed 1..2, and the direction's height RISING by 0.5
 * a frame (gravity -0.5), turning up to 2 degrees a frame, 50 to 80 frames. The port had 64 large blended sprites
 * (200..360) at a chance place for 30 to 44 frames. On the MiSTer (light blast) 16, each three times as strong. */
static void vfx_demo_burst(const float *at)
{
    vp_scatter(VT_SMOKE, 1, vfx_light_blast ? 16 : 64, at, vfx_any, 1.0f, 400, 64, 128, 1.25f, 2.5f, 1, 2, 1, 1, 2, -0.5f, 0, 50, 80,
        vfx_light_blast ? 0xFF0000 : 0x800000, vfx_light_blast ? 380 : 255, 0);
}

/* The demos' "big burst" (0x142990 called by 0x2A1AC0, 0x2A1EB0, 0x2A2060 and 0x2A2990; the stack arguments read
 * from the raw code): n sprites (64; stage 6's entry 32) of the smoke picture, blended, gray (96, 96, 96) at the
 * given alpha (160; stage 6's entry 128), at the model's node: s0..480 across (s0 = 256; 320 in stage 6's entry)
 * growing 2..4 a frame, speed 8..16 losing 1 a frame down to 2 (3), start spread s0, floor at 0, life l0..l1 (150..180;
 * 110..120), everything times the scale (1; 1.5 in stage 3's entry, 2 in stage 6's). The port's cloud lived 30 to
 * 44 frames at 200..360 across: the "thinner" dust of the stage 3 demos. On the MiSTer a quarter of the sprites,
 * stronger; in a death demo there (vfx_lfx, see the top) 10 of 64 at full alpha that grow to 720 at most. */
static void vfx_demo_bigburst2(const float *at, int alpha, int n, float s0, float l0, float l1, float low, float sc)
{
    if (vfx_lfx) { n = n * 10 / 64; alpha = 255; vp_smax = 720 * sc; vp_amin = 20; }
    else if (vfx_light_blast) { n /= 4; alpha = alpha * 3 / 2; if (alpha > 255) alpha = 255; }
    vp_scatter(VT_SMOKE, 0, n, at, vfx_any, 1.0f, s0 * sc, s0 * sc, 480 * sc, 2 * sc, 4 * sc, 8 * sc, 16 * sc, 1 * sc, low * sc, 2, 0, 0, l0, l1, 0x606060, (float)alpha, 0);
    vp_smax = vp_amin = 0;
}

/* The demos' "blood burst" of size s (stage 5's boss scenes; the game's VfxBloodBurst 0x142460, read from the
 * program): a jet of 32 sprites of the blood picture, added as light, from the floor under the boss (y = 10)
 * straight up (spread 0.1): each 512 * s across and growing s a frame, sprite i of 32 at the speed 4 s + i * (20 s -
 * 4 s) / 32, the direction's height falling 0.015 a frame, turning up to a degree a frame, color (255, 16, 16), alpha
 * 255 to nothing over 120 frames. In the original's entry demo (pictures s5b_d96..d210) it is a bright red column
 * with a pink-white foot that fills the picture six frames after its start and is gone 120 frames later (mean red
 * of the picture's band 69 before, 117 / 139 / 135 / 127 / 121 at +6 / +18 / +30 / +54 / +72, 36 at +126). The port
 * had a cloud of 16 dim sprites that came up over 90 frames, fitted to the death demo alone (where the game's jet
 * runs at half speed and rises into the picture): in the entry demo it showed next to nothing.
 * The MiSTer (light blast) gets 10 sprites, each three times as strong in green and blue to keep the foot pale. */
static void vfx_demo_jet(const float *at, float s, uint32_t rgb, float alpha, int blend)
{
    int i, k, n = vfx_lfx ? 6 : vfx_light_blast ? 10 : 32;
    for (i = 0; i < n; i++) {
        VP *p = vp_new();
        if (!p) return;
        if (vfx_lfx) p->amin = 16;
        p->tex = VT_BLOOD0; p->blend = blend; p->kind = VK_SPRITE;
        p->pos[0] = at[0]; p->pos[1] = 10; p->pos[2] = at[2];
        for (k = 0; k < 3; k++) p->d[k] = (k == 1 ? 1.0f : 0.0f) + 0.1f * rnd11();
        norm(p->d);
        p->size = 512 * s; p->grow = s; p->speed = 4 * s + (float)i * (20 * s - 4 * s) / (float)n;
        p->rot = frand() * 2 * PI; p->turn = RAD(1) * rnd11(); p->grav = 0.015f;
        p->alpha = alpha; p->astep = alpha / 120.0f; p->rgb = rgb;
    }
}

/* (in a death demo on the MiSTer, vfx_lfx: 6 sprites, five times as strong in green and blue) */
static void vfx_demo_blood(const float *at, float s) { vfx_demo_jet(at, s, vfx_lfx ? 0xFF5050 : vfx_light_blast ? 0xFF3030 : 0xFF1010, 255, 1); }

/* The game's boss death of stages 3, 4, 6 and 7 (VFXND_Boss06Death 0x129380 with S = 2, read from the program; its
 * rays are a VFXND_Flash3D 0x13D290). At the point 256 above the model's place (160 in stage 3):
 *   frame 0: 48 rays, each from the point in a chance direction, (256..512) S long and 10 S half wide at both ends,
 *     whose far end runs out by (64..128) S a frame; white at the point and (255, 128, 32) with no alpha at the far
 *     end; they fade over 60 frames; sound 0x23.
 *   frame 30: the model is hidden; a 4-frame white flash; sounds 0x29 and 0x2B; 60 frames of pad vibration;
 *     4 smoke bursts, each 16 sprites of the smoke picture added as light at a place up to 128 S from the point (start
 *     spread 256 S): (480..800) S across growing (0.5..1) S a frame, speed (1..4) S losing S a frame down to S, 300
 *     to 360 frames, in the colors (255, 192, 192), (255, 192, 128), (255, 128, 32), (255, 64, 16);
 *     16 blood jets, each 48 sprites of the blood picture, blended, (255, 0, 0, 192): a jet starts 256..320 from the
 *     point in a chance direction (height 0..0.5 before it is made a unit) and its sprites fly along it (spread
 *     0.5..0.6) at speeds stepped from (4..8) S to (24..32) S, 128 S across growing S a frame, the direction's height
 *     falling 0.025 a frame, 120 frames; a sprite that reaches the floor leaves a mark of twice its size.
 * That is all: there are no later bursts. In the original's stage 6 (pictures o13fk_280..580): rays at 280, at 300
 * the red cloud before the white ball, red pieces over the white until about 400, the ball white to 500 and gone
 * by about 600. The port had fitted rays, a smoke burst every 20 frames for 200 frames and, for stage 6 only, a
 * blood cloud made from the pictures.
 * On the MiSTer (light blast): 24 rays, 3 smoke sprites a burst (held at full strength for most of their life: the
 * game's 64 piled-up sprites stay white that long) and 10 sprites a jet. That still cost a third of the frame rate
 * there, so the MiSTer's default is lighter again (vfx_lfx, see the top: 2 smoke sprites and 3 of the round glow, 6
 * blood sprites a jet, fewer floor marks). */
static void vfx_boss_death(const float *at, float s)
{
    int i, k, n = vfx_light_blast ? 24 : 48;
    for (i = 0; i < n; i++) {
        VP *p = vp_new();
        if (!p) return;
        p->tex = VT_SHOT; p->blend = 1; p->kind = VK_STREAK;
        for (k = 0; k < 3; k++) { p->d[k] = rnd11(); p->pos[k] = at[k]; }
        norm(p->d);
        p->len = rr(256 * s, 512 * s); p->hw = 10 * s; p->lgrow = rr(64 * s, 128 * s);
        p->alpha = 255; p->astep = 255.0f / 60.0f; p->rgb = 0xFFFFFF; p->rgb2 = 0xFF8020; p->far0 = 1;
    }
}

static float vfx_b6c[3];                 /* the last boss death burst's middle (for its blood's drawing order) */
static int vfx_decal_hold;               /* the floor marks do not fade (the game's stop while a demo's flag is up) */
static void vfx_boss_death_burst(const float *at, float s)
{
    memcpy(vfx_b6c, at, sizeof vfx_b6c);
    /* the jets' marks stay on the floor to the demo's end: the game's marks lose no alpha while game flag 0x1 or 0x8 is
       up (docs/logic_effects.md 2.1), and the original's stage 3 room shows dark stains at demo frames 480 and 540
       (pictures s3k_480, s3k_540), 300 frames after the burst */
    vfx_decal_hold = 1;
    static const uint32_t col[4] = { 0xFFC0C0, 0xFFC080, 0xFF8020, 0xFF4010 };
    int i, j, k, per = vfx_lfx ? 6 : vfx_light_blast ? 10 : 48;
    /* the lighter death demo: one smoke sprite in the first and the third burst, and for the white middle and the
       orange light around it that the piled-up smoke gave, three sprites of the round glow that stay near the point:
       two pale ones and a wider orange one (the glow picture is solid where the smoke picture is thin: one layer of
       it is as bright as several of smoke) */
    if (vfx_lfx) {      /* (they grow to their size in the first second) */
        vp_smax = 1200 * s;
        vp_scatter(VT_GLOW, 1, 2, at, vfx_any, 1.0f, 160 * s, 700 * s, 800 * s, 5 * s, 5 * s, 0, 0, 0, 0, 0, 0, -1e6f, 300, 330, 0xFFE8B8, 1300, 0);
        vp_smax = 1600 * s;
        vp_scatter(VT_GLOW, 1, 1, at, vfx_any, 1.0f, 0, 800 * s, 800 * s, 12 * s, 12 * s, 0, 0, 0, 0, 0, 0, -1e6f, 330, 360, 0xFF9040, 1300, 0);
        vp_smax = 0;
    }
    for (i = 0; i < 4; i++) {
        float d[3] = { rnd11(), rnd11(), rnd11() }, p[3];
        norm(d);
        for (k = 0; k < 3; k++) p[k] = at[k] + d[k] * 128 * s;
        if (vfx_lfx) {
            if (!(i & 1)) vp_scatter(VT_SMOKE, 1, 1, p, vfx_any, 1.0f, 256 * s, 480 * s, 800 * s, 0.5f * s, 1 * s, 1 * s, 4 * s, 1 * s, 1 * s, 0.5f, 0, -1e6f,
                300, 360, col[i], 1300, 0);
        } else
        vp_scatter(VT_SMOKE, 1, vfx_light_blast ? 3 : 16, p, vfx_any, 1.0f, 256 * s, 480 * s, 800 * s, 0.5f * s, 1 * s, 1 * s, 4 * s, 1 * s, 1 * s, 0.5f, 0, -1e6f,
            300, 360, col[i], vfx_light_blast ? 1300 : 255, 0);
    }
    for (j = 0; j < 16; j++) {
        float d[3] = { rnd11(), 0.5f * frand(), rnd11() }, c[3], v0 = rr(4, 8) * s, v1 = rr(24, 32) * s, spread = rr(0.5f, 0.6f);
        norm(d);
        for (k = 0; k < 3; k++) c[k] = at[k] + d[k] * rr(256, 320);
        for (i = 0; i < per; i++) {
            VP *p = vp_new();
            if (!p) return;
            p->tex = VT_BLOOD0; p->blend = 0; p->kind = VK_SPRITE;       /* (its pass is chosen when it is drawn: vfx_draw) */
            memcpy(p->pos, c, 12);
            for (k = 0; k < 3; k++) p->d[k] = d[k] + spread * rnd11();
            norm(p->d);
            p->size = 128 * s; p->grow = s; p->speed = v0 + (float)i * (v1 - v0) / (float)per;
            p->rot = frand() * 2 * PI; p->turn = RAD(4) * rnd11(); p->grav = 0.025f; p->floor = 0;
            p->alpha = 192; p->astep = 192.0f / 120.0f; p->rgb = 0xFF0000; p->decal = 4;
            if (vfx_lfx) { p->alpha = 230; p->astep = 230.0f / 120.0f; p->amin = 20; p->tick = i & 1; }     /* (tick: leaves no mark) */
        }
    }
}

/* The fountain of a boss's death demo (stages 1, 2, 5), with the numbers the demo's tail gives the effect (0x2A1200):
 * 16 squirts 640..1280 long, 128..256 half wide, 60..90 frames; 32 drops 256..640 across at 32..64 a frame for 50..60
 * frames; color (255, 0, 0, 255). The port had used the enemies' fountain at twice its size: the same sizes and
 * speeds, but half the pieces living half as long, so the cloud stayed near the boss (the original's fills the
 * picture: o13bk_80..160). Half the pieces in the light mode (the MiSTer's default). */
#define DEMO_BLOOD_ALPHA 180     /* (the game's 255 made a flat red wall in stage 5's close shots; fitted to the pictures) */
static void vfx_fountain_boss(const float *at, float frames)
{
    VP *p = vp_new();
    if (!p) return;
    p->kind = VK_FOUNTAIN; memcpy(p->pos, at, 12); p->T = frames; p->scale = 2; p->alpha = 1; p->bounces = 1;
}

/* Explode (the game's effect kind 0x18, VFXND_Explode 0x129DF0, read; seen in the original's escape scene, pictures
 * e1y_390..e1y_720): 48 long rays for 30 frames, a glow burst (32 sprites of the round glow, added, 480..800 across
 * and growing 1..2 a frame, speed 0.25..0.5, life 240..300, (255, 192, 128)), debris that flies apart, and eight
 * smoke bursts, all made in the same frame (vfx_explode_smoke, burst k of 8). The rings are left out.
 * Counts: the game's are 32 glow sprites, 16 smoke sprites a burst and 640 debris triangles; the PC build draws
 * the game's 32 and 16 with the game's plain fade, and 360 pieces of debris; the MiSTer (light blast) 6 / 3 / 160,
 * its few sprites held at full strength for most of their life to stand for the many (a stand-in, not measured on
 * the hardware): every glow and smoke sprite is a blended layer over a third of the picture. */
static void vfx_explode(const float *at, float s)
{
    int i, k, nfrag = vfx_light_blast ? 160 : 360;
    vfx_rays(at, vfx_light_blast ? 24 : 48, 1600 * s, 2400 * s, 32 * s, 30, 0xFFE0C0);
    if (vfx_light_blast) vp_scatter(VT_GLOW, 1, 6, at, vfx_any, 1.0f, 256 * s, 480 * s, 800 * s, 1 * s, 2 * s, 1 * s, 3 * s, 0, 0, 0.5f, 0, -1e9f, 240, 300, 0xFFC080, 520, 0);
    else vp_scatter(VT_GLOW, 1, 32, at, vfx_any, 1.0f, 256 * s, 480 * s, 800 * s, 1 * s, 2 * s, 0.25f * s, 0.5f * s, 0, 0.1f * s, 0.5f, 0, -1e9f, 240, 300, 0xFFC080, 255, 0);
    for (i = 0; i < nfrag; i++) {               /* debris: gray triangles that tumble outward for 480..600 frames */
        VP *p = vp_new();
        if (!p) return;
        p->tex = VT_GLOW; p->blend = 0; p->kind = VK_FRAG;
        for (k = 0; k < 3; k++) p->d[k] = rnd11();
        norm(p->d);
        for (k = 0; k < 3; k++) p->pos[k] = at[k] + p->d[k] * 512 * s * frand();
        p->size = rr(16, 32) * s * 2; p->speed = rr(4, 24) * s; p->rot = frand() * 2 * PI; p->turn = RAD(4) * rnd11();
        p->alpha = 255; p->astep = 255.0f / rr(480, 600); p->rgb = 0x707070; p->floor = -1e9f;
    }
}

/* One blast of the time bomb (VFXND_TimeBomb 0x12ADB0, one every 5 to 10 frames for 300 frames; seen in the
 * original, pictures open1_c_1904..open1_c_2209): the explosion picture growing from 640..896 to twice that over
 * 30 to 60 frames, 8 puffs of black smoke (960..1280 across, 30..40 frames), 16 dark pieces of debris and a
 * scorch mark on the floor. On the MiSTer (light blast): 3 puffs and 6 pieces. */
static void vfx_timebomb_blast(const float *at)
{
    int i, k, nfrag = vfx_light_blast ? 6 : 16;
    VP *p = vp_new();
    if (!p) return;
    p->tex = VT_EXP; p->blend = 1; p->kind = VK_SPRITE;
    memcpy(p->pos, at, 12);
    p->T = rr(30, 60); p->size = rr(640, 896); p->grow = p->size / p->T; p->rot = frand() * 2 * PI;
    p->alpha = 255; p->astep = 0; p->rgb = 0xFFFFFF;
    vp_scatter(VT_SMOKE, 0, vfx_light_blast ? 3 : 8, at, vfx_any, 1.0f, 320, 960, 1280, 2, 4, 4, 8, 0, 0, 2, 0, -10000, 30, 40, 0x000000, 255, 0);
    for (i = 0; i < nfrag; i++) {
        if (!(p = vp_new())) return;
        p->tex = VT_GLOW; p->blend = 0; p->kind = VK_FRAG;
        for (k = 0; k < 3; k++) { p->d[k] = rnd11(); p->pos[k] = at[k]; }
        p->d[1] = fabsf(p->d[1]) + 0.3f;
        norm(p->d);
        p->size = rr(16, 24) * 2; p->speed = rr(16, 96) * 0.25f; p->rot = frand() * 2 * PI; p->turn = RAD(16) * rnd11();
        p->grav = 0.05f; p->alpha = 255; p->astep = 255.0f / rr(30, 60); p->rgb = 0x202020; p->floor = -1e9f;
    }
    /* the scorch mark on the floor under the blast: one of the port's floor decals, drawn black (the game's mark
       was not read: its size here is the port's) */
    if (decal_max > 0) {
        decal_add(at[0], at[2], rr(280, 420));
        decal[(decal_at + decal_max - 1) % decal_max].dark = 1;
    }
}

/* smoke burst k (0..7) of the explosion, by the game's code (0x129DF0): 16 sprites of the smoke picture around a
 * point 128 * S from the middle in a chance direction; the even bursts blended, the odd ones added as light; color by
 * k mod 4: (255, 192, 192), (255, 192, 128), (255, 128, 32), (255, 64, 16), all alpha 255; 480..800 * S across and
 * growing 0.75..1.5 * S a frame, speed 1..4 * S losing S down to S, start spread 256 * S, life 300..360 frames. All
 * eight are made in the frame of the blast. (Before this was read the port made them 10 frames apart, all added,
 * the pale ones short-lived, with a fitted hold at full strength.)
 * On the MiSTer: 3 sprites a burst, all added, held at full strength for the first part of their life (an alpha
 * above 255): a stand-in for the game's 16. */
static void vfx_explode_smoke(const float *at, float s, int k)
{
    static const uint32_t col[4] = { 0xFFC0C0, 0xFFC080, 0xFF8020, 0xFF4010 };
    float c[3] = { rnd11(), rnd11(), rnd11() };
    int j;
    norm(c);
    for (j = 0; j < 3; j++) c[j] = at[j] + c[j] * 128 * s;
    if (vfx_light_blast) {
        vp_scatter(VT_SMOKE, 1, 3, c, vfx_any, 1.0f, 256 * s, 480 * s, 800 * s, 0.75f * s, 1.5f * s, 1 * s, 4 * s, 1 * s, 1 * s, 0.5f, 0, -1e9f,
            300, 360, col[k & 3], (k & 3) < 2 ? 400 : 560, 0);
        return;
    }
    vp_scatter(VT_SMOKE, k & 1, 16, c, vfx_any, 1.0f, 256 * s, 480 * s, 800 * s, 0.75f * s, 1.5f * s, 1 * s, 4 * s, 1 * s, 1 * s, 0.5f, 0, -1e9f,
        300, 360, col[k & 3], 255, 0);
}

/* an enemy's straight shot: the head and the 15 sprites it left behind, one a frame: each 80 across and shrinking,
 * drifting upward, from (192, 64, 255) to nothing in 15 frames; drawn with the lights (additive, the game's glow) */
static void vfx_enemy_shot(const float *at, const float *dir, float speed, uint32_t rgb, int alpha)
{
    int j;
    for (j = 0; j < 15; j += vfx_light_blast ? 2 : 1) {
        float p[3] = { at[0] - dir[0] * speed * (float)j, at[1] - dir[1] * speed * (float)j + 6.0f * (float)j, at[2] - dir[2] * speed * (float)j };
        spark(p, 40 - 0.3f * (float)j, rgb << 8 | (uint32_t)((255 - 17 * j) * alpha / 255));
    }
}

static void vfx_reset(void) { memset(vp, 0, sizeof vp); memset(decal, 0, sizeof decal); vfx_decal_hold = 0; }

static void vfx_update(void)
{
    static const float upv[3] = { 0, 1, 0 };
    int i, k;
    if (!vfx_decal_hold) for (i = 0; i < MAXDECAL; i++) if (decal[i].alpha > 0) decal[i].alpha -= 1;
    for (i = 0; i < vp_max; i++) {
        VP *p = &vp[i];
        if (!p->on) continue;
        p->t += 1;
        switch (p->kind) {
        case VK_FOUNTAIN:
            if (p->bounces) {                   /* a boss's death demo: 32 drops of 50..60 frames, 16 squirts of 60..90 */
                float k = vfx_light_blast ? 0.5f : 1.0f;         /* (not lighter again in vfx_lfx: its pieces are small and short-lived) */
                if (frand() < 0.58f * k) {
                    float dir[3] = { rnd11(), 1, rnd11() };
                    norm(dir);
                    vp_scatter(VT_BLOOD0, 0, 1, p->pos, dir, 0, 0, 256, 640, 0, 0, 32, 64, 0, 0, 0, 0.05f, -10000, 50, 60, 0xFF0000, DEMO_BLOOD_ALPHA, 0);        /* (no floor marks: the original's floor is clean behind the cloud, s5k_300) */
                }
                if (frand() < 0.21f * k) {
                    VP *q = vp_new();
                    if (q) {
                        q->tex = VT_BLOOD0; q->blend = 0; q->kind = VK_SQUIRT; memcpy(q->pos, p->pos, 12);
                        q->d[0] = rnd11(); q->d[1] = frand(); q->d[2] = rnd11();
                        norm(q->d);
                        q->len = rr(640, 1280); q->hw = rr(128, 256); q->T = rr(60, 90); q->alpha = DEMO_BLOOD_ALPHA; q->rgb = 0xFF0000;
                    }
                }
                if (p->t >= p->T) p->on = 0;
                continue;
            }
            /* 16 drops of 20..30 frames and 8 squirts of 30..60: started at the rates that keep so many alive */
            if (frand() < 0.6f) {
                float dir[3] = { rnd11(), 1, rnd11() };
                norm(dir);
                vp_scatter(VT_BLOOD0, 0, 1, p->pos, dir, 0, 0, 128 * p->scale, 320 * p->scale, 0, 0, 16 * p->scale, 32 * p->scale, 0, 0, 0, 0.05f, 0, 20, 30, 0xFF0000, 192, 2);
            }
            if (frand() < 0.18f) {
                VP *q = vp_new();
                if (q) {
                    q->tex = VT_BLOOD0; q->blend = 0; q->kind = VK_SQUIRT; memcpy(q->pos, p->pos, 12);
                    q->d[0] = rnd11(); q->d[1] = frand(); q->d[2] = rnd11();
                    norm(q->d);
                    q->len = rr(320, 640) * p->scale; q->hw = rr(64, 128) * p->scale; q->T = rr(30, 60); q->alpha = 192; q->rgb = 0xFF0000;
                }
            }
            if (p->t >= p->T) p->on = 0;
            continue;
        case VK_SQUIRT:
            if (p->t >= p->T) p->on = 0;
            continue;
        case VK_RESCUE: {                       /* one rising blue streak a frame around the place */
            VP *q = vp_new();
            float a = frand() * 2 * PI, r = 20 + frand() * 75;
            if (q) {
                q->tex = VT_SHOT; q->blend = 1; q->kind = VK_STREAK;
                q->pos[0] = p->pos[0] + cosf(a) * r; q->pos[1] = frand() * 160; q->pos[2] = p->pos[2] + sinf(a) * r; q->d[1] = 1;
                q->len = rr(150, 260); q->hw = rr(11, 17); q->speed = rr(8, 15); q->alpha = 255; q->astep = 255.0f / rr(24, 32); q->rgb = 0x4080FF;
            }
            if (p->t >= p->T) p->on = 0;
            continue;
        }
        case VK_HEAL:
            if (p->t < 70) {                    /* two lines circling, each a chain of short streaks */
                for (k = 0; k < 2; k++) {
                    VP *q = vp_new();
                    float a = p->t * 0.21f + (float)k * PI, r = 78 + 14 * sinf(p->t * 0.13f + (float)k);
                    if (!q) break;
                    q->tex = VT_SHOT; q->blend = 1; q->kind = VK_STREAK;
                    q->pos[0] = p->pos[0] + cosf(a) * r; q->pos[1] = 60 + 50 * sinf(p->t * 0.09f + (float)k * 2); q->pos[2] = p->pos[2] + sinf(a) * r;
                    q->d[0] = -sinf(a); q->d[1] = 0.1f; q->d[2] = cosf(a);
                    q->len = 44; q->hw = 6; q->alpha = 255; q->astep = 255.0f / 12.0f; q->rgb = 0x90FFC0;
                }
            } else if (((int)p->t & 1) == 0) {     /* the green sparks at its end */
                float c[3] = { p->pos[0], 90, p->pos[2] };
                vp_scatter(VT_GLOW, 1, 1, c, vfx_up, 1.0f, 60, 26, 34, -0.3f, -0.2f, 2, 5, 0, 0, 0, 0, -10000, 28, 38, 0x40FF70, 200, 0);
            }
            if (p->t >= p->T) p->on = 0;
            continue;
        case VK_EMITTER:
            for (k = 0; k < 3; k++) p->pos[k] += p->d[k] * p->speed;
            p->d[1] -= p->grav;
            if (((int)p->t & 1) == 0) {
                float sz = rr(64, 96) * p->scale + 64 * p->scale * frand();
                vp_scatter(VT_BLOOD0, 0, 1, p->pos, upv, 0, 0, sz, sz, sz * 0.1f, sz * 0.2f, 0, 0, 0, 0, 1, 0, -10000, 14, 18, 0xFF0000, 192, 0);
            }
            if (p->pos[1] <= 0 || p->t >= p->T) { decal_add(p->pos[0], p->pos[2], 256); p->on = 0; }
            continue;
        case VK_CHUNK:
            if (p->bounces < 4) {
                for (k = 0; k < 3; k++) p->pos[k] += p->d[k] * p->speed;
                p->d[1] -= p->grav;
                p->rot += p->turn;
                if (p->pos[1] <= p->floor + p->size * 0.5f) {
                    p->pos[1] = p->floor + p->size * 0.5f;
                    p->turn *= rr(0.5f, 0.75f);
                    decal_add(p->pos[0], p->pos[2], p->size * 2);
                    p->d[0] *= rr(0.5f, 0.75f); p->d[2] *= rr(0.5f, 0.75f); p->d[1] *= -rr(0.25f, 0.5f);
                    p->bounces++;
                }
                if (((int)p->t & 3) == 0) {     /* its blood trail */
                    float sz = rr(96, 128) * p->scale * 1.5f;
                    VP *q = vp_new();
                    if (q) {
                        q->tex = VT_BLOOD0; q->kind = VK_SPRITE; memcpy(q->pos, p->pos, 12); q->d[1] = -1; q->speed = 0.5f;
                        q->size = sz; q->rot = frand() * 2 * PI; q->alpha = 192; q->astep = 6; q->rgb = 0xFF0000;
                    }
                }
            } else if (p->t > p->T || (p->alpha -= 2) <= 0) p->on = 0;     /* (the game keeps a stopped chunk until its effect ends) */
            continue;
        default:
            break;
        }
        /* sprites and streaks: the game's order - grow, bounce, move, bend, slow, turn, fade */
        p->len += p->lgrow;
        p->size += p->grow;
        if (p->size < 0) p->size = 0;
        if (p->smax > 0 && p->size > p->smax) p->size = p->smax;
        if (p->pos[1] <= p->floor) {
            if (p->decal == 4 && p->amin > 0 && (p->tick || p->alpha < 48)) { p->on = 0; continue; }     /* (the lighter death demo: half the marks, no faint ones) */
            if (p->decal) {                     /* blood that reaches the floor stays there as a decal */
                decal_add(p->pos[0], p->pos[2], p->decal == 4 ? p->size * 2 : p->decal >= 2 ? p->size * 1.5f : p->size);
                /* a boss death's jet (4): the mark has the sprite's own alpha at that moment */
                if (p->decal == 4 && decal_max > 0) decal[(decal_at + decal_max - 1) % decal_max].alpha = p->alpha;
                /* a boss death demo's drops (3): the mark starts at half strength. Fitted: with full marks the picture
                   stayed twice as red as the original's after the shots (red over green, original 21 / 17 / 17 at
                   demo frames 340 / 380 / 420 in o13bk_*, port 59 / 40 / 32). */
                if (p->decal == 3 && decal_max > 0) decal[(decal_at + decal_max - 1) % decal_max].alpha = 96;
                p->on = 0;
                continue;
            }
            p->pos[1] = p->floor;
            p->d[1] *= -(0.25f + 0.25f * frand()); p->d[0] *= 0.5f + 0.25f * frand(); p->d[2] *= 0.5f + 0.25f * frand();
        }
        for (k = 0; k < 3; k++) p->pos[k] += p->d[k] * p->speed;
        p->d[1] -= p->grav;
        p->speed -= p->loss;
        if (p->speed < p->low) p->speed = p->low;
        p->rot += p->turn;
        p->alpha -= p->astep;
        if (p->alpha <= 0 || (p->tex == VT_EXP && p->t >= p->T)) p->on = 0;
    }
}

static void vfx_quad(const float *c0, const float *c1, const float *c2, const float *c3, const float *r)
{
    float u0 = r[0] / 512.0f, v0 = r[1] / 256.0f, u1 = (r[0] + r[2]) / 512.0f, v1 = (r[1] + r[3]) / 256.0f;
    glTexCoord2f(u0, v1); glVertex3fv(c0); glTexCoord2f(u1, v1); glVertex3fv(c1);
    glTexCoord2f(u1, v0); glVertex3fv(c2); glTexCoord2f(u0, v0); glVertex3fv(c3);
}

/* drawn with the other lights: depth test on, depth write off; first the decals, then pass 0 (normal blend) and
 * pass 1 (additive) */
static void vfx_draw(void)
{
    int i, k, pass, begun;
    if (!fx_tex) return;
    glBindTexture(GL_TEXTURE_2D, fx_tex);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glBegin(GL_QUADS);
    for (i = 0; i < MAXDECAL; i++) {
        float cs, sn, c[4][3];
        if (decal[i].alpha <= 0) continue;
        cs = cosf(decal[i].rot) * decal[i].hs; sn = sinf(decal[i].rot) * decal[i].hs;
        for (k = 0; k < 4; k++) {
            float ax = (k == 0 || k == 3) ? -1.0f : 1.0f, az = k < 2 ? -1.0f : 1.0f;
            c[k][0] = decal[i].x + ax * cs - az * sn; c[k][1] = 3; c[k][2] = decal[i].z + ax * sn + az * cs;
        }
        glColor4ub(decal[i].dark ? 0 : 255, 0, 0, (uint8_t)decal[i].alpha);
        vfx_quad(c[0], c[1], c[2], c[3], vt_rect[VT_BLOOD0]);
        if (vfx_fillstat) vfx_fill_add(0, c);
    }
    glEnd();
    /* pass 0 normal blending, pass 1 added as light, pass 2 the debris pieces (normal blending again): they are
       drawn last so that they stand dark against a fire ball, as in the original's escape scene (drawn with the
       other blended sprites they were washed out by the fire added over them). A sprite whose alpha has fallen
       under 3 of 255 is not drawn: nothing of it shows, and the large ones cost a screen's worth of blending. */
    for (pass = 0; pass < 3; pass++) {
        glBlendFunc(GL_SRC_ALPHA, pass == 1 ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
        begun = 0;
        for (i = 0; i < vp_max; i++) {
            const VP *p = &vp[i];
            float c[4][3], r[4], a = p->alpha > 255 ? 255 : p->alpha;
            if (!p->on || p->kind == VK_EMITTER || p->kind == VK_FOUNTAIN || p->kind == VK_RESCUE || p->kind == VK_HEAL) continue;
            int in_pass = p->kind == VK_FRAG ? 2 : p->blend;
            if (p->kind == VK_SPRITE && p->len > 0 && p->t < p->len) a *= p->t / p->len;       /* a sprite that fades in */
            /* A boss death's blood (decal 4): in the original the white smoke hides the blood behind it and the blood
               in front of it lies over the white (pictures o13fk_300..380: red pieces with hard white gaps; the game's
               sprites write depth). Here: blood farther from the camera than the burst's middle is drawn before the
               added smoke, nearer blood after it. */
            if (p->decal == 4 && p->kind == VK_SPRITE)
                in_pass = (p->pos[0] - vfx_b6c[0]) * fwd[0] + (p->pos[1] - vfx_b6c[1]) * fwd[1] + (p->pos[2] - vfx_b6c[2]) * fwd[2] > 0 ? 0 : 2;
            if (in_pass != pass || a < 3 || a < p->amin) continue;
            memcpy(r, vt_rect[p->tex], sizeof r);
            if (p->tex == VT_EXP) { int fr = (int)(p->t * 16.0f / (p->T > 0 ? p->T : 1)); if (fr > 15) fr = 15; r[0] = (float)(fr % 8) * 64; r[1] = (float)(fr / 8) * 64; }
            if (p->kind == VK_STREAK || p->kind == VK_SQUIRT) {
                float len = p->kind == VK_SQUIRT ? p->len * rr(0.8f, 1.0f) : p->len, hw = p->kind == VK_SQUIRT ? p->hw * (1.0f - p->t / p->T) : p->hw;
                float p1[3] = { p->pos[0] + p->d[0] * len, p->pos[1] + p->d[1] * len, p->pos[2] + p->d[2] * len };
                float toeye[3] = { p->pos[0] - eye[0], p->pos[1] - eye[1], p->pos[2] - eye[2] }, along[3] = { p1[0] - p->pos[0], p1[1] - p->pos[1], p1[2] - p->pos[2] }, side[3];
                cross(side, toeye, along);
                norm(side);
                for (k = 0; k < 3; k++) {
                    c[0][k] = p->pos[k] - side[k] * hw; c[1][k] = p->pos[k] + side[k] * hw;
                    c[2][k] = p1[k] + side[k] * hw; c[3][k] = p1[k] - side[k] * hw;
                }
            } else {
                float h = p->size * 0.5f, cs = cosf(p->rot) * h, sn = sinf(p->rot) * h;
                for (k = 0; k < 3; k++) {
                    float ax = rgt[k] * cs + up[k] * sn, ay = -rgt[k] * sn + up[k] * cs;
                    c[0][k] = p->pos[k] - ax - ay; c[1][k] = p->pos[k] + ax - ay; c[2][k] = p->pos[k] + ax + ay; c[3][k] = p->pos[k] - ax + ay;
                }
                if (p->kind == VK_FRAG) {       /* a plain triangle: the glow's solid middle, two corners in one */
                    r[0] += r[2] * 0.45f; r[1] += r[3] * 0.45f; r[2] *= 0.1f; r[3] *= 0.1f;
                    memcpy(c[3], c[2], sizeof c[3]);
                }
            }
            if (vfx_fillstat) vfx_fill_add(pass == 1 ? 2 : 1, c);
            if (!begun) { glBegin(GL_QUADS); begun = 1; }
            glColor4ub((uint8_t)(p->rgb >> 16), (uint8_t)(p->rgb >> 8), (uint8_t)p->rgb, (uint8_t)(a < 0 ? 0 : a));
            if (p->far0) {                      /* a ray: its far end in the second color with no alpha; a band that is solid
                                                   across its width (the game's flame picture is a white strip with soft ends) */
                float u0 = (r[0] + r[2] * 0.35f) / 512.0f, v0 = (r[1] + r[3] * 0.3f) / 256.0f, u1 = (r[0] + r[2] * 0.65f) / 512.0f, v1 = (r[1] + r[3] * 0.7f) / 256.0f;
                glTexCoord2f(u0, v1); glVertex3fv(c[0]); glTexCoord2f(u1, v1); glVertex3fv(c[1]);
                glColor4ub((uint8_t)(p->rgb2 >> 16), (uint8_t)(p->rgb2 >> 8), (uint8_t)p->rgb2, 0);
                glTexCoord2f(u1, v0); glVertex3fv(c[2]); glTexCoord2f(u0, v0); glVertex3fv(c[3]);
                continue;
            }
            vfx_quad(c[0], c[1], c[2], c[3], r);
        }
        if (begun) glEnd();
    }
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glBindTexture(GL_TEXTURE_2D, glow_tex);
}

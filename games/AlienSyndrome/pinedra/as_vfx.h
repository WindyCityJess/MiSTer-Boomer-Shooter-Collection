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
enum { VK_SPRITE, VK_STREAK, VK_CHUNK, VK_EMITTER, VK_FOUNTAIN, VK_SQUIRT, VK_FRAG, VK_RESCUE, VK_HEAL, VK_FLAT };
typedef struct {
    int on, tex, blend, kind, bounces, decal, tick;
    float pos[3], d[3], speed, loss, low, grav, floor, size, grow, rot, turn, alpha, astep, len, hw, t, T, scale;
    float lgrow;                /* a streak's far end moves out by this much a frame (the game's Flash3D rays) */
    uint32_t rgb, rgb2;         /* rgb2: with far0, the color of a streak's far end (its alpha there is 0) */
    int far0;                   /* 1: a ray (see vfx_draw); 2: far end alpha 0, the whole picture; 3: near end alpha 0; 4: a debris triangle in space */
    int owner;                  /* a rescue's streak: its emitter's slot + 1 */
    int grp;                    /* 1..10: a sprite of the explosion's buffers, drawn buffer by buffer writing depth (vfx_draw) */
    float tri[9], eul[3], espin[3];     /* a debris triangle (far0 4): corners about its middle, three angles and their turn a frame */
    float smax, amin;           /* the lighter death demos (vfx_lfx): the sprite grows no larger than smax; it is not drawn under the alpha amin */
    int clerp;                  /* the color goes from rgb to rgb2 as the alpha falls from 255 to 0 (the stage 5 boss's fireball
                                   trails: DischargeSprite 0x13AC30 steps all four channels each frame); a streak also narrows */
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
static int vp_grp;              /* and their buffer number (the explosion) */
static int vp_clerp;            /* and the color course (VP.clerp) to vp_rgb2 */
static uint32_t vp_rgb2;
/* a VP's color now: rgb, or on the way to rgb2 by its alpha (clerp) */
static uint32_t vp_color(const VP *p, float a)
{
    float f;
    int k;
    uint32_t c = 0;
    if (!p->clerp) return p->rgb;
    f = a < 0 ? 0 : a > 255 ? 1 : a / 255.0f;
    for (k = 16; k >= 0; k -= 8) {
        float c1 = (float)(p->rgb >> k & 255), c2 = (float)(p->rgb2 >> k & 255);
        c |= (uint32_t)(c2 + (c1 - c2) * f) << k;
    }
    return c;
}
/* The depth rule of the game's effect pass, on by default on the PC path (AS_EXPDEPTH=0 turns it off; never in the
 * MiSTer's lighter effects). Read in the eighth pass from the display list the game builds (the graphics chip's
 * register writes in EE memory, out of save states taken at the escape's fire ball and at a boss death): depth
 * test on (GEQUAL), depth write on (ZBUF ZMSK 0), and for textured sprites the alpha test ATE 1, GEQUAL, AREF 64
 * (128 is full), AFAIL FB_ONLY: a pixel under half alpha goes to the picture only, a pixel from half alpha on also
 * writes depth. Untextured batches (the debris) have no alpha test: every pixel writes depth. The buffers are
 * drawn in the order the effects were made, each sorted far to near (0x1516A0). So a later buffer's sprite does not
 * show where an earlier, nearer one was at least half solid. (The seventh pass had tried "every pixel writes depth"
 * and "every pixel of any alpha": both wrong in the threshold, and the picture came out dark and torn.) */
static int vfx_exp_depth;
/* Ninth pass: the rule holds for every buffer of the game's effect pass 1 (the effect draw 0x1501E0 sets depth test
 * and depth write for the whole pass and no effect kind sets a state of its own; the alpha test is the driver's):
 * every ScatterSprite effect, the bursts of the demos, the blood, the time bomb's blasts. So every call of vp_scatter
 * now makes a buffer of its own, numbered in the order the effects are made (vfx_bufs), and vfx_draw draws all
 * numbered sprites buffer by buffer, far to near inside a buffer, by the rule. Only on the PC path (vfx_exp_depth). */
static int vp_grp_next = 1;
static int vfx_bufs(int n) { int b = vp_grp_next; if (!vfx_exp_depth) return 0; vp_grp_next += n; return b; }
static int vfx_exp_base;        /* the explosion's first buffer number - 1 (vfx_explode, vfx_explode_smoke) */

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
    int i, k, g = vp_grp;
    if (!g && !vfx_lfx && n > 0) g = vfx_bufs(1);       /* a buffer of its own (0 off the PC path) */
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
        p->smax = vp_smax; p->amin = vp_amin; p->grp = g;
        if (vp_clerp) { p->clerp = 1; p->rgb2 = vp_rgb2; }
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
    /* the lighter effects (vfx_light_fx, the MiSTer's default; Jess, 2026-12-22): half the blood sprites of hits and
       of "into pieces" deaths, at full alpha instead of 192: in play with shooting they were the largest part of
       the blended area (stages 2 and 4 ran 51 frames a second on the SS1, 59 with the effects left out) */
    if (frand() < 0.5f)
        vp_scatter(VT_BLOOD0, 0, vfx_light_fx ? 3 : 6, at, upv, 1.0f, 0, 256 * s, 320 * s, 2 * s, 4 * s, 16 * s, 32 * s, 0, 0, 1, 0.075f, -10000, 10, 10, 0xFF0000, vfx_light_fx ? 255 : 192, 0);
    else {
        float dir[3] = { rnd11(), 0.5f - 0.75f * frand(), rnd11() };
        int i;
        norm(dir);
        for (i = 0; i < 6; i += vfx_light_fx ? 2 : 1) {     /* six in a row, each faster than the last (lighter: every other one) */
            float v = 4 + 4 * (float)i;
            vp_scatter(VT_BLOOD0, 0, 1, at, dir, rr(0.1f, 0.2f), 0, 128 * s, 128 * s, s, s, v * s, (v + 4) * s, 0, 0, 1, 0.05f, 0, 30, 30, 0xFF0000, vfx_light_fx ? 255 : 192, 1);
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
        vp_scatter(VT_BLOOD0, 0, vfx_light_fx ? 8 : 16, at, upv, 0.5f, 320 * s, 320 * s, 480 * s, 2 * s, 4 * s, 4 * s, 8 * s, 0, 0, 1, 0.05f, 0, 30, 40, 0xFF0000, vfx_light_fx ? 255 : 192, 0);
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

/* A prisoner is rescued: the game's VFXND_Forward (0x133240 through 0x142030; read), added as light in (64, 128,
 * 255). The glow: two identical FLAT quads of the round glow on the floor, corners 256 out on the x and z axes;
 * their alpha comes up over 16 frames, stands 60, then the quads shrink to nothing over 30 at full alpha (106
 * frames). The streaks: 32 slots of the shot picture; from frame 16 to 106 up to four free slots start a frame:
 * half width 16..32, length 128..256, rising 32..48 a frame for 10..20 frames (alpha 255 to 0), around the place at
 * 48..64; a quad that faces the camera from the head down, full at the head and nothing at the tail. In the
 * original's pictures (o6pop_*): a flat blue-white pool at the feet and tall thin blue streaks. (Before this was
 * read the port had three upright glows and one slow streak a frame.) On the MiSTer 16 slots. */
static void vfx_rescue(const float *at)
{
    int i;
    VP *p;
    for (i = 0; i < 2; i++) {
        if (!(p = vp_new())) return;
        p->tex = VT_GLOW; p->blend = 1; p->kind = VK_FLAT;
        p->pos[0] = at[0]; p->pos[1] = at[1] + 3; p->pos[2] = at[2];
        p->size = 256; p->alpha = 0; p->rgb = 0x4080FF;
    }
    if (!(p = vp_new())) return;
    p->kind = VK_RESCUE; memcpy(p->pos, at, 12); p->T = 106; p->alpha = 1;
}

/* LIFE UP (the prisoner of kind 12): the game's VFXND_Cure (0x1305E0) with its child VFXND_PlayerAura (0x132A30),
 * both read, both hanging on the player (his place is read every frame).
 * The strands: 6 chains of 16 one-pixel line segments, added as light. For 60 frames a strand that has died starts
 * again at once. A start: all 17 points at one place 48..64 from the player in a chance direction; a direction
 * across the upright; speed 10..20; strength 1 falling by 1 / 20..40 a frame. A frame: every point takes the place
 * of the one before it; points 16 to 1 (but not 8) move away from the head by their number; the head moves on and
 * its direction bends toward the player by a quarter. Colors from (128, 255, 128) at the head to (64, 255, 128)
 * with no alpha at the tail.
 * The aura: 36 sprites of the round glow in (64, 255, 128), four along each of nine bones (the trunk 160 across,
 * arms and legs 96), coming up to alpha 128 over 60 frames; then each drifts off (speed 2..10, bending toward a
 * point 512 above the player), shrinks to nothing in 54..66 frames and fades over 60. The port has no bone places
 * at hand here: the sprites lie along a standing figure's trunk, arms and legs. On the MiSTer every second sprite.
 * (Eighth pass: they now lie on the player's posed bones: cure_aura_at.) */
#define CURE_STRANDS 6
typedef struct {
    int on;
    const float *src;
    float t, tgt[3];
    struct { int on; float pts[17][3], dir[3], speed, a, astep; } s[CURE_STRANDS];
    struct { float pos[3], dir[3], size, shrink, speed; } au[36];
} Cure;
static Cure cure[2];

static void cure_strand_start(Cure *c, int n)
{
    float v[3] = { rnd11(), rnd11(), rnd11() }, r[3] = { rnd11(), rnd11(), rnd11() };
    static const float upv[3] = { 0, 1, 0 };
    int j, k;
    norm(v);
    for (k = 0; k < 3; k++) v[k] *= rr(48, 64);
    for (j = 0; j < 17; j++) memcpy(c->s[n].pts[j], v, 12);
    cross(c->s[n].dir, r, upv);
    if (fabsf(c->s[n].dir[0]) + fabsf(c->s[n].dir[2]) < 1e-4f) c->s[n].dir[0] = 1;
    norm(c->s[n].dir);
    c->s[n].speed = rr(10, 20); c->s[n].a = 1; c->s[n].astep = 1.0f / rr(20, 40); c->s[n].on = 1;
}

/* the aura's 36 places about the player's feet: nine bones of a standing figure, four sprites each */
static void cure_aura_place(int i, float *off, float *size)
{
    static const float seg[9][6] = {
        { 0, 95, 0, 0, 150, 0 },
        { -28, 140, 0, -42, 112, 0 }, { -42, 112, 0, -38, 85, 15 }, { 28, 140, 0, 42, 112, 0 }, { 42, 112, 0, 38, 85, 15 },
        { -12, 82, 0, -14, 46, 0 }, { -14, 46, 0, -14, 10, 0 }, { 12, 82, 0, 14, 46, 0 }, { 14, 46, 0, 14, 10, 0 } };
    const float *g = seg[i / 4];
    float f = (float)(i % 4) / 3.0f;
    int k;
    for (k = 0; k < 3; k++) off[k] = g[k] + (g[k + 3] - g[k]) * f;
    *size = i < 4 ? 160.0f : 96.0f;
}

/* Eighth pass: the places on the player's own posed bones (draw_player fills them every frame it draws him: four
   along each of the game's nine bone pairs, table 0x2D3170: 10-12, 13-14, 14-22, 25-26, 26-34, 2-3, 3-5, 6-7, 7-9);
   the standing figure above is only used while the player is not drawn. */
static float cure_bone[2][36][3];
static const float *cure_bone_src[2];
static int cure_bone_frame[2] = { -100, -100 };
static void cure_aura_at(const float *src, int n, float *q, float *size)
{
    float off[3];
    int w;
    cure_aura_place(n, off, size);
    for (w = 0; w < 2; w++)
        if (cure_bone_src[w] == src && frame_no - cure_bone_frame[w] <= 2) { memcpy(q, cure_bone[w][n], 12); return; }
    q[0] = src[0] + off[0]; q[1] = off[1]; q[2] = src[2] + off[2];
}

static void vfx_heal_ring(const float *at)         /* the strands (at: the player's place, kept as a pointer) */
{
    Cure *c = &cure[cure[0].on && cure[0].src != at ? 1 : 0];
    int n;
    memset(c, 0, sizeof *c);
    c->on = 1; c->src = at;
    for (n = 0; n < CURE_STRANDS; n++) cure_strand_start(c, n);
    for (n = 0; n < 36; n++) { float off[3]; cure_aura_place(n, off, &c->au[n].size); }
}

static void cure_update(void)
{
    int ci, n, j, k;
    for (ci = 0; ci < 2; ci++) {
        Cure *c = &cure[ci];
        if (!c->on) continue;
        c->t += 1;
        for (n = 0; n < CURE_STRANDS; n++) {
            float v[3];
            if (!c->s[n].on) { if (c->t <= 60) cure_strand_start(c, n); continue; }
            for (j = 16; j >= 1; j--) memcpy(c->s[n].pts[j], c->s[n].pts[j - 1], 12);
            for (j = 16; j >= 1; j--) {
                float l;
                if (j == 8) continue;
                for (k = 0; k < 3; k++) v[k] = c->s[n].pts[j][k] - c->s[n].pts[0][k];
                l = sqrtf(dot3(v, v));
                if (l < 1e-4f) continue;            /* (a point on the head has no direction away from it) */
                for (k = 0; k < 3; k++) c->s[n].pts[j][k] += v[k] / l * (float)j;
            }
            for (k = 0; k < 3; k++) c->s[n].pts[0][k] += c->s[n].dir[k] * c->s[n].speed;
            for (k = 0; k < 3; k++) v[k] = -c->s[n].pts[0][k];
            norm(v);
            for (k = 0; k < 3; k++) c->s[n].dir[k] += v[k] * 0.25f;
            norm(c->s[n].dir);
            if ((c->s[n].a -= c->s[n].astep) <= 0) c->s[n].on = 0;
        }
        if (c->t == 60) {
            c->tgt[0] = c->src[0]; c->tgt[1] = c->src[1] + PRADIUS + 512; c->tgt[2] = c->src[2];
            for (n = 0; n < 36; n++) {
                float sz;
                cure_aura_at(c->src, n, c->au[n].pos, &sz);
                c->au[n].shrink = sz / rr(54, 66); c->au[n].speed = rr(2, 10);
                c->au[n].dir[0] = rnd11(); c->au[n].dir[1] = frand(); c->au[n].dir[2] = rnd11();
                norm(c->au[n].dir);
            }
        } else if (c->t > 60) {
            for (n = 0; n < 36; n++) {
                float v[3];
                for (k = 0; k < 3; k++) c->au[n].pos[k] += c->au[n].dir[k] * c->au[n].speed;
                for (k = 0; k < 3; k++) v[k] = c->tgt[k] - c->au[n].pos[k];
                norm(v);
                for (k = 0; k < 3; k++) c->au[n].dir[k] += v[k] * 0.05f;
                norm(c->au[n].dir);
                if ((c->au[n].size -= c->au[n].shrink) < 0) c->au[n].size = 0;
            }
        }
        if (c->t >= 120) c->on = 0;
    }
}

/* drawn with the lights (additive blending on, the round glow bound) */
static void cure_draw(void)
{
    int ci, n, j, k;
    for (ci = 0; ci < 2; ci++) {
        const Cure *c = &cure[ci];
        float al;
        int begun = 0;
        if (!c->on) continue;
        al = c->t < 60 ? 128.0f * c->t / 60.0f : 128.0f * (1.0f - (c->t - 60) / 60.0f);
        for (n = 0; n < 36; n += vfx_light_blast ? 2 : 1) {
            float q[3], sz;
            if (c->t < 60) cure_aura_at(c->src, n, q, &sz);
            else { memcpy(q, c->au[n].pos, 12); sz = c->au[n].size; }
            if (sz > 1 && al >= 1) {
                float h = sz * 0.5f, cc[4][3];
                for (k = 0; k < 3; k++) {
                    cc[0][k] = q[k] - (rgt[k] + up[k]) * h; cc[1][k] = q[k] + (rgt[k] - up[k]) * h;
                    cc[2][k] = q[k] + (rgt[k] + up[k]) * h; cc[3][k] = q[k] - (rgt[k] - up[k]) * h;
                }
                if (!begun) { glBindTexture(GL_TEXTURE_2D, fx_tex); glBegin(GL_QUADS); begun = 1; }
                glColor4ub(64, 255, 128, (uint8_t)al);
                vfx_quad(cc[0], cc[1], cc[2], cc[3], vt_rect[VT_GLOW]);
            }
        }
        if (begun) { glEnd(); glBindTexture(GL_TEXTURE_2D, glow_tex); }
        glDisable(GL_TEXTURE_2D);
        glBegin(GL_QUADS);
        for (n = 0; n < CURE_STRANDS; n++) {
            if (!c->s[n].on) continue;
            for (j = 0; j < 16; j++) {
                float p0[3], p1[3], toeye[3], along[3], side[3], hw, f0 = (float)j / 16.0f, f1 = (float)(j + 1) / 16.0f;
                for (k = 0; k < 3; k++) { p0[k] = c->src[k] + (k == 1 ? PRADIUS : 0) + c->s[n].pts[j][k]; p1[k] = c->src[k] + (k == 1 ? PRADIUS : 0) + c->s[n].pts[j + 1][k]; toeye[k] = p0[k] - eye[k]; along[k] = p1[k] - p0[k]; }
                if (dot3(along, along) < 1e-6f) continue;
                hw = dot3(toeye, fwd) * tanf(RAD(fov_half_deg)) / 240.0f * 0.6f;     /* a little over a pixel wide at its distance */
                if (hw <= 0) continue;
                cross(side, toeye, along);
                norm(side);
                glColor4ub((uint8_t)(128 - 64 * f0), 255, 128, (uint8_t)(255 * (1 - f0) * c->s[n].a));
                glVertex3f(p0[0] - side[0] * hw, p0[1] - side[1] * hw, p0[2] - side[2] * hw);
                glVertex3f(p0[0] + side[0] * hw, p0[1] + side[1] * hw, p0[2] + side[2] * hw);
                glColor4ub((uint8_t)(128 - 64 * f1), 255, 128, (uint8_t)(255 * (1 - f1) * c->s[n].a));
                glVertex3f(p1[0] + side[0] * hw, p1[1] + side[1] * hw, p1[2] + side[2] * hw);
                glVertex3f(p1[0] - side[0] * hw, p1[1] - side[1] * hw, p1[2] - side[2] * hw);
            }
        }
        glEnd();
        glEnable(GL_TEXTURE_2D);
    }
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

static void vfx_heal(const float *at) { (void)at; }     /* LIFE UP's aura is part of the Cure effect (vfx_heal_ring) */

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
    int i, j, k, per = vfx_lfx ? 6 : vfx_light_blast ? 10 : 48, gb = vfx_lfx ? 0 : vfx_bufs(20) - 1;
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
        } else {
        vp_grp = vfx_exp_depth ? gb + i + 1 : 0;        /* (the game's buffers: the four smoke bursts, then the sixteen jets) */
        vp_scatter(VT_SMOKE, 1, vfx_light_blast ? 3 : 16, p, vfx_any, 1.0f, 256 * s, 480 * s, 800 * s, 0.5f * s, 1 * s, 1 * s, 4 * s, 1 * s, 1 * s, 0.5f, 0, -1e6f,
            300, 360, col[i], vfx_light_blast ? 1300 : 255, 0);
        vp_grp = 0;
        }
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
            if (vfx_exp_depth && !vfx_lfx) p->grp = gb + 5 + j;
            if (vfx_lfx) { p->alpha = 230; p->astep = 230.0f / 120.0f; p->amin = 20; p->tick = i & 1; }     /* (tick: leaves no mark) */
        }
    }
}

/* The fountain of a boss's death demo (stages 1, 2, 5), with the numbers the demo's tail gives the effect (0x2A1200):
 * 16 squirts 640..1280 long, 128..256 half wide, 60..90 frames; 32 drops 256..640 across at 32..64 a frame for 50..60
 * frames; color (255, 0, 0, 255). The port had used the enemies' fountain at twice its size: the same sizes and
 * speeds, but half the pieces living half as long, so the cloud stayed near the boss (the original's fills the
 * picture: o13bk_80..160). Half the pieces in the light mode (the MiSTer's default). */
/* The game's numbers (VFXND_Death00 0x136B30 with the demo's work values, read): color (255, 0, 0, 255). A drop's
 * alpha falls from 255 to nothing over its life. A squirt does not fade in time: it is full at its near end and has
 * no alpha at its far end, and its half width shrinks to nothing over its life (vfx_draw, far0 2). (The port had
 * drawn a squirt with one alpha along its length, which made a flat red wall at 255, and had fitted 180.) */
#define DEMO_BLOOD_ALPHA 255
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
 * Counts: the game's are 32 glow sprites, 16 smoke sprites a burst and 640 debris triangles (16 Fragment effects
 * of 40, 0x13EC70, read: each effect one gray 64..127; a triangle with three corners 16..32 * S out in its own
 * plane, turning about three axes by up to 4 degrees a frame, flying 0.5..4 * S a frame from a place within
 * 512 * S of the middle, fading over 480..600 frames); the PC build draws all of it with the game's plain fade;
 * the MiSTer (light blast) 6 / 3 / 160 with its debris as before (flat pieces facing the camera, faster),
 * its few sprites held at full strength for most of their life to stand for the many (a stand-in, not measured on
 * the hardware): every glow and smoke sprite is a blended layer over a third of the picture. */
static void vfx_sparklines_dir(const float *at, int n, const float *base, float l0, float l1, float s0, float s1, float spread, float grav, float alpha, float life0, float life1, uint32_t rgb);
/* a layer's color when half as many layers stand for the blast: green and blue times esc_gain (red is full already),
   so that where the layers do not add up to white the ball keeps its lightness (AS_ESCGAIN=<times 100>, a test) */
static uint32_t esc_rgb(uint32_t c)
{
    static float gain = -1;
    uint32_t g, b;
    if (gain < 0) gain = getenv("AS_ESCGAIN") ? (float)atof(getenv("AS_ESCGAIN")) / 100.0f : 1.2f;
    g = (uint32_t)((float)(c >> 8 & 255) * gain); b = (uint32_t)((float)(c & 255) * gain);
    return (c & 0xFF0000) | (g > 255 ? 255 : g) << 8 | (b > 255 ? 255 : b);
}
/* and how much longer such a layer is held at full strength (its alpha above 255; AS_ESCHOLD=<times 100>, a test) */
static float esc_hold(void)
{
    static float hold = -1;
    if (hold < 0) hold = getenv("AS_ESCHOLD") ? (float)atof(getenv("AS_ESCHOLD")) / 100.0f : 2.0f;
    return hold;
}
static void vfx_explode(const float *at, float s)
{
    int i, k, g, nfrag = vfx_light_blast ? 160 : 0;
    /* Explode's spark lines (raw 0x12A63C..0x12A790, read in the ninth pass): 8 batches of 64 white lines one pixel
       wide, added, each batch around a chance direction (spread 1.0): length (16..48) S, speed (2..16) S, no
       gravity, 360..420 frames: they outlive the smoke. (PC path; the MiSTer's lighter blast has none.) */
    if (!vfx_light_blast)
        for (g = 0; g < 8; g++) {
            float D[3] = { rnd11(), rnd11(), rnd11() };
            norm(D);
            vfx_sparklines_dir(at, 64, D, 16 * s, 48 * s, 2 * s, 16 * s, 1.0f, 0, 255, 360, 420, 0xFFFFFF);
        }
    vfx_rays(at, vfx_light_blast ? 24 : 48, 1600 * s, 2400 * s, 32 * s, 30, 0xFFE0C0);
    /* (the lighter effects, vfx_light_fx: the MiSTer's default, AS_FULLFX=2 for the level before: 3 glow sprites for
       6 and 12 smoke sprites for 24, see vfx_explode_smoke) */
    if (vfx_light_blast) vp_scatter(VT_GLOW, 1, vfx_light_fx ? 3 : 6, at, vfx_any, 1.0f, 256 * s, 480 * s, 800 * s, 1 * s, 2 * s, 1 * s, 3 * s, 0, 0, 0.5f, 0, -1e9f, 240, 300,
        vfx_light_fx ? esc_rgb(0xFFC080) : 0xFFC080, vfx_light_fx ? 520 * esc_hold() : 520, 0);
    else {
        vfx_exp_base = vfx_bufs(10) - 1;
        vp_grp = vfx_exp_depth ? vfx_exp_base + 9 : 0;
        vp_scatter(VT_GLOW, 1, 32, at, vfx_any, 1.0f, 256 * s, 480 * s, 800 * s, 1 * s, 2 * s, 0.25f * s, 0.5f * s, 0, 0.1f * s, 0.5f, 0, -1e9f, 240, 300, 0xFFC080, 255, 0);
        vp_grp = 0;
    }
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
    if (!vfx_light_blast)
        for (g = 0; g < 16; g++) {
            uint32_t gray = (uint32_t)(64.0f + 64.0f * frand());
            for (i = 0; i < 40; i++) {
                VP *p = vp_new();
                float ra = rr(16, 32) * s, rb = rr(16, 32) * s, rc = rr(16, 32) * s, m[3];
                if (!p) return;
                p->tex = VT_GLOW; p->blend = 0; p->kind = VK_FRAG; p->far0 = 4; p->grp = vfx_exp_depth ? vfx_exp_base + 10 : 0;
                p->tri[0] = -ra * frand(); p->tri[1] = 0; p->tri[2] = ra * frand();
                p->tri[3] = rb * frand(); p->tri[4] = 0; p->tri[5] = rb * frand();
                p->tri[6] = rc * frand(); p->tri[7] = 0; p->tri[8] = -rc * frand();
                for (k = 0; k < 3; k++) m[k] = (p->tri[k] + p->tri[3 + k] + p->tri[6 + k]) / 3.0f;
                for (k = 0; k < 9; k++) p->tri[k] -= m[k % 3];
                for (k = 0; k < 3; k++) { p->eul[k] = RAD(360) * rnd11(); p->espin[k] = RAD(4) * rnd11(); p->d[k] = rnd11(); }
                norm(p->d);
                for (k = 0; k < 3; k++) p->pos[k] = at[k] + p->d[k] * 512 * s * frand();
                p->speed = rr(0.5f, 4) * s; p->alpha = 255; p->astep = 255.0f / rr(480, 600); p->rgb = gray << 16 | gray << 8 | gray; p->floor = -1e9f;
            }
        }
}

/* One blast of the time bomb (VFXND_TimeBomb 0x12ADB0, one every 5 to 10 frames for 300 frames; seen in the
 * original, pictures open1_c_1904..open1_c_2209): the explosion picture growing from 640..896 to twice that over
 * 30 to 60 frames, 8 puffs of black smoke (960..1280 across, 30..40 frames), 16 dark pieces of debris and a
 * scorch mark on the floor. On the MiSTer (light blast): 3 puffs and 6 pieces. */
static void vfx_timebomb_blast(const float *at)
{
    int i, k, fb, nfrag = vfx_light_blast ? 6 : 16;
    VP *p = vp_new();
    if (!p) return;
    p->tex = VT_EXP; p->blend = 1; p->kind = VK_SPRITE;
    memcpy(p->pos, at, 12);
    p->T = rr(30, 60); p->size = rr(640, 896); p->grow = p->size / p->T; p->rot = frand() * 2 * PI;
    p->alpha = 255; p->astep = 0; p->rgb = 0xFFFFFF;
    p->grp = vfx_bufs(1);                       /* (ninth pass: the blast's buffers by the game's depth rule, PC path) */
    vp_scatter(VT_SMOKE, 0, vfx_light_blast ? 3 : 8, at, vfx_any, 1.0f, 320, 960, 1280, 2, 4, 4, 8, 0, 0, 2, 0, -10000, 30, 40, 0x000000, 255, 0);
    fb = vfx_bufs(1);
    for (i = 0; i < nfrag; i++) {
        if (!(p = vp_new())) return;
        p->grp = fb;
        p->tex = VT_GLOW; p->blend = 0; p->kind = VK_FRAG;
        for (k = 0; k < 3; k++) { p->d[k] = rnd11(); p->pos[k] = at[k]; }
        p->d[1] = fabsf(p->d[1]) + 0.3f;
        norm(p->d);
        p->size = rr(16, 24) * 2; p->speed = rr(16, 96) * 0.25f; p->rot = frand() * 2 * PI; p->turn = RAD(16) * rnd11();
        p->grav = 0.05f; p->alpha = 255; p->astep = 255.0f / rr(30, 60); p->rgb = 0x202020; p->floor = -1e9f;
    }
    /* the scorch mark on the floor under the blast (0x1417A0 from the time bomb, read): a floor mark in black,
       alpha 255 falling by 1 a frame, its corners 960..1216 from its middle (the port's had been 280..420 at
       alpha 192, which the MiSTer keeps) */
    if (decal_max > 0) {
        decal_add(at[0], at[2], vfx_light_blast ? rr(280, 420) * 1.4142f : rr(960, 1216));
        decal[(decal_at + decal_max - 1) % decal_max].dark = 1;
        if (!vfx_light_blast) decal[(decal_at + decal_max - 1) % decal_max].alpha = 255;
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
        /* lighter again (vfx_light_fx): 2 sprites in the even bursts and 1 in the odd ones, 12 for 24 */
        vp_scatter(VT_SMOKE, 1, vfx_light_fx ? 2 - (k & 1) : 3, c, vfx_any, 1.0f, 256 * s, 480 * s, 800 * s, 0.75f * s, 1.5f * s, 1 * s, 4 * s, 1 * s, 1 * s, 0.5f, 0, -1e9f,
            300, 360, vfx_light_fx ? esc_rgb(col[k & 3]) : col[k & 3], ((k & 3) < 2 ? 400 : 560) * (vfx_light_fx ? esc_hold() : 1.0f), 0);
        return;
    }
    vp_grp = vfx_exp_depth ? vfx_exp_base + k + 1 : 0;
    vp_scatter(VT_SMOKE, k & 1, 16, c, vfx_any, 1.0f, 256 * s, 480 * s, 800 * s, 0.75f * s, 1.5f * s, 1 * s, 4 * s, 1 * s, 1 * s, 0.5f, 0, -1e9f,
        300, 360, col[k & 3], 255, 0);
    vp_grp = 0;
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

/* A bolt of the stage 4 boss's machine guns (HdAsBoss03SMGProc 0x170E70, read in the ninth pass): one quad of the
 * whole shot picture, added as light, 256 long and 32 half wide, full at its head and nothing at its tail, with no
 * trail effect behind it (the port had drawn it with the enemy shot's 15 glows, 720 long). */
static void vfx_dash(const float *head, const float *tail, float hw, uint32_t rgb)
{
    const float *r = vt_rect[VT_SHOT];
    float u0 = r[0] / 512.0f, u1 = (r[0] + r[2]) / 512.0f, v0 = r[1] / 256.0f, v1 = (r[1] + r[3]) / 256.0f, te[3], al[3], sd[3];
    int k;
    for (k = 0; k < 3; k++) { te[k] = head[k] - eye[k]; al[k] = tail[k] - head[k]; }
    cross(sd, te, al);
    norm(sd);
    glBindTexture(GL_TEXTURE_2D, fx_tex);
    glBegin(GL_QUADS);
    glColor4ub((uint8_t)(rgb >> 16), (uint8_t)(rgb >> 8), (uint8_t)rgb, 255);
    glTexCoord2f(u0, v0); glVertex3f(head[0] + sd[0] * hw, head[1] + sd[1] * hw, head[2] + sd[2] * hw);
    glTexCoord2f(u1, v0); glVertex3f(head[0] - sd[0] * hw, head[1] - sd[1] * hw, head[2] - sd[2] * hw);
    glColor4ub((uint8_t)(rgb >> 16), (uint8_t)(rgb >> 8), (uint8_t)rgb, 0);
    glTexCoord2f(u1, v1); glVertex3f(tail[0] - sd[0] * hw, tail[1] - sd[1] * hw, tail[2] - sd[2] * hw);
    glTexCoord2f(u0, v1); glVertex3f(tail[0] + sd[0] * hw, tail[1] + sd[1] * hw, tail[2] + sd[2] * hw);
    glEnd();
    glBindTexture(GL_TEXTURE_2D, glow_tex);
}

/* The game's SparkLine (VFXND_SparkLine 0x13FB70, read in the eighth pass): untextured lines one pixel wide, added
 * as light. A line has a head that flies along a direction bent by gravity and a tail a fixed length behind it;
 * one alpha for both ends, falling in a straight line over the life. Used for the splash where a blob of the stage
 * 6 boss's vomit lands (0x176E7C: 32 lines, direction up spread by 0.75, length 24..32, speed 16..32, gravity
 * 0.05, color (64, 255, 32), alpha 128, 30 frames, no floor). Drawn as quads a pixel wide at their distance. */
typedef struct { int on; float head[3], d[3], L, S, grav, a, astep; uint32_t rgb; } VLine;
#ifdef MISTER_PINEDRA
#define MAXVLINE 128
#else
#define MAXVLINE 512
#endif
static VLine vline[MAXVLINE];
static void vfx_sparklines_dir(const float *at, int n, const float *base, float l0, float l1, float s0, float s1, float spread, float grav, float alpha, float life0, float life1, uint32_t rgb)
{
    int i, k, j = 0;
    for (i = 0; i < n; i++) {
        VLine *l = NULL;
        for (; j < MAXVLINE; j++) if (!vline[j].on) { l = &vline[j++]; break; }
        if (!l) return;
        l->on = 1; l->d[0] = base[0] + spread * rnd11(); l->d[1] = base[1] + spread * rnd11(); l->d[2] = base[2] + spread * rnd11();
        norm(l->d);
        l->L = rr(l0, l1); l->S = rr(s0, s1); l->grav = grav; l->a = alpha; l->astep = alpha / rr(life0, life1); l->rgb = rgb;
        for (k = 0; k < 3; k++) l->head[k] = at[k] + l->d[k] * l->L;
    }
}
static void vfx_sparklines(const float *at, int n, float l0, float l1, float s0, float s1, float spread, float grav, float alpha, float life, uint32_t rgb)
{
    static const float upward[3] = { 0, 1, 0 };
    vfx_sparklines_dir(at, n, upward, l0, l1, s0, s1, spread, grav, alpha, life, life, rgb);
}
static void vline_update(void)
{
    int i, k;
    for (i = 0; i < MAXVLINE; i++) {
        VLine *l = &vline[i];
        if (!l->on) continue;
        if ((l->a -= l->astep) <= 0) { l->on = 0; continue; }
        for (k = 0; k < 3; k++) l->head[k] += l->d[k] * l->S;
        l->d[1] -= l->grav;
    }
}
static void vline_draw(void)
{
    int i, k, begun = 0;
    float kpix = tanf(RAD(fov_half_deg)) / 240.0f * 0.6f;
    for (i = 0; i < MAXVLINE; i++) {
        const VLine *l = &vline[i];
        float u[3], tail[3], toeye[3], along[3], side[3], hw;
        if (!l->on) continue;
        memcpy(u, l->d, sizeof u);
        norm(u);
        for (k = 0; k < 3; k++) { tail[k] = l->head[k] - u[k] * l->L; toeye[k] = l->head[k] - eye[k]; along[k] = tail[k] - l->head[k]; }
        hw = (toeye[0] * fwd[0] + toeye[1] * fwd[1] + toeye[2] * fwd[2]) * kpix;
        if (hw <= 0) continue;
        cross(side, toeye, along);
        norm(side);
        if (!begun) { glDisable(GL_TEXTURE_2D); glBlendFunc(GL_SRC_ALPHA, GL_ONE); glBegin(GL_QUADS); begun = 1; }
        glColor4ub((uint8_t)(l->rgb >> 16), (uint8_t)(l->rgb >> 8), (uint8_t)l->rgb, (uint8_t)(l->a > 255 ? 255 : l->a));
        glVertex3f(l->head[0] - side[0] * hw, l->head[1] - side[1] * hw, l->head[2] - side[2] * hw);
        glVertex3f(l->head[0] + side[0] * hw, l->head[1] + side[1] * hw, l->head[2] + side[2] * hw);
        glVertex3f(tail[0] + side[0] * hw, tail[1] + side[1] * hw, tail[2] + side[2] * hw);
        glVertex3f(tail[0] - side[0] * hw, tail[1] - side[1] * hw, tail[2] - side[2] * hw);
    }
    if (begun) { glEnd(); glEnable(GL_TEXTURE_2D); }
}

static void vfx_reset(void) { vp_grp_next = 1; memset(vline, 0, sizeof vline); memset(vp, 0, sizeof vp); memset(decal, 0, sizeof decal); memset(cure, 0, sizeof cure); vfx_decal_hold = 0; }

static void vfx_update(void)
{
    static const float upv[3] = { 0, 1, 0 };
    int i, k;
    if (!vfx_decal_hold) for (i = 0; i < MAXDECAL; i++) if (decal[i].alpha > 0) decal[i].alpha -= 1;
    cure_update();
    vline_update();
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
                        q->len = rr(640, 1280); q->hw = rr(128, 256); q->T = rr(60, 90); q->alpha = DEMO_BLOOD_ALPHA; q->rgb = 0xFF0000; q->far0 = 2;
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
                    q->len = rr(320, 640) * p->scale; q->hw = rr(64, 128) * p->scale; q->T = rr(30, 60); q->alpha = 192; q->rgb = 0xFF0000; q->far0 = 2;
                }
            }
            if (p->t >= p->T) p->on = 0;
            continue;
        case VK_SQUIRT:
            if (p->t >= p->T) p->on = 0;
            continue;
        case VK_RESCUE:                         /* the rescue's streaks: up to four new ones a frame into free slots, frames 16 to 106 */
            if (p->t >= 16 && p->t <= p->T) {
                int live = 0, n, most = vfx_light_blast ? 16 : 32;
                for (k = 0; k < vp_max; k++) if (vp[k].on && vp[k].kind == VK_STREAK && vp[k].owner == i + 1) live++;
                for (n = 0; n < 4 && live < most; n++, live++) {
                    VP *q = vp_new();
                    float a = frand() * 2 * PI;
                    if (!q) break;
                    q->tex = VT_SHOT; q->blend = 1; q->kind = VK_STREAK; q->owner = i + 1; q->far0 = 3;
                    q->pos[0] = p->pos[0] + cosf(a) * rr(48, 64); q->pos[1] = p->pos[1]; q->pos[2] = p->pos[2] + sinf(a) * rr(48, 64); q->d[1] = 1;
                    q->len = rr(128, 256); q->hw = rr(16, 32); q->speed = rr(32, 48); q->alpha = 255; q->astep = 255.0f / rr(10, 20); q->rgb = 0x4080FF;
                }
            }
            if (p->t >= p->T + 21) p->on = 0;
            continue;
        case VK_FLAT:                           /* the rescue's floor glow: up over 16 frames, 60 frames, shrinking over 30 */
            if (p->t <= 16) p->alpha = 255.0f * p->t / 16.0f;
            else if (p->t <= 76) p->alpha = 255;
            else { p->size = 256.0f * (1.0f - (p->t - 76) / 30.0f); if (p->t >= 106) p->on = 0; }
            continue;
        case VK_HEAL:
            p->on = 0;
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
        if (p->far0 == 4) for (k = 0; k < 3; k++) p->eul[k] += p->espin[k];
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
    int i, k, pass, begun, oi, nord, npass = 3;
    static short ord[MAXVP];
    static float ordz[MAXVP];
    if (!fx_tex) return;
    for (i = 0; i < vp_max; i++) if (vp[i].on && vp[i].grp) { npass = 4; break; }
    if (npass == 3) vp_grp_next = 1;            /* no numbered sprite lives: the numbers start again */
    glBindTexture(GL_TEXTURE_2D, fx_tex);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glBegin(GL_QUADS);
    for (i = 0; i < MAXDECAL; i++) {
        float cs, sn, c[4][3];
        if (decal[i].alpha <= 0) continue;
        /* the game's size word for a floor mark is its half DIAGONAL: the corners lie that far out on the mark's
           own axes (0x1417A0, corners at 0x141858..0x14188C); the port had taken it for the half side */
        cs = cosf(decal[i].rot) * decal[i].hs * 0.7071f; sn = sinf(decal[i].rot) * decal[i].hs * 0.7071f;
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
    for (pass = 0; pass < npass; pass++) {
        int add = pass == 1;
        nord = 0;
        if (pass < 3) { for (i = 0; i < vp_max; i++) if (vp[i].on && !vp[i].grp) ord[nord++] = (short)i; }
        else {                                  /* the numbered buffers in their order, each far to near, writing depth by the game's rule */
            for (i = 0; i < vp_max; i++)
                if (vp[i].on && vp[i].grp) {
                    float z = (vp[i].pos[0] - eye[0]) * fwd[0] + (vp[i].pos[1] - eye[1]) * fwd[1] + (vp[i].pos[2] - eye[2]) * fwd[2];
                    int j = nord++, g = vp[i].grp;
                    while (j > 0 && (vp[ord[j - 1]].grp > g || (vp[ord[j - 1]].grp == g && ordz[j - 1] < z))) { ord[j] = ord[j - 1]; ordz[j] = ordz[j - 1]; j--; }
                    ord[j] = (short)i; ordz[j] = z;
                }
            if (!nord) continue;
            add = vp[ord[0]].blend == 1;
            glEnable(GL_ALPHA_TEST);
        }
        glBlendFunc(GL_SRC_ALPHA, add ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
        begun = 0;
        for (oi = 0; oi < nord; oi++) {
            const VP *p = &vp[ord[oi]];
            float c[4][3], r[4], a = p->alpha > 255 ? 255 : p->alpha;
            if (!p->on || p->kind == VK_EMITTER || p->kind == VK_FOUNTAIN || p->kind == VK_RESCUE || p->kind == VK_HEAL) continue;
            int in_pass = p->grp ? 3 : p->kind == VK_FRAG ? 2 : p->blend;
            if (p->kind == VK_SPRITE && p->len > 0 && p->t < p->len) a *= p->t / p->len;       /* a sprite that fades in */
            /* A boss death's blood (decal 4): in the original the white smoke hides the blood behind it and the blood
               in front of it lies over the white (pictures o13fk_300..380: red pieces with hard white gaps; the game's
               sprites write depth). Here: blood farther from the camera than the burst's middle is drawn before the
               added smoke, nearer blood after it. */
            if (p->decal == 4 && p->kind == VK_SPRITE && !p->grp)
                in_pass = (p->pos[0] - vfx_b6c[0]) * fwd[0] + (p->pos[1] - vfx_b6c[1]) * fwd[1] + (p->pos[2] - vfx_b6c[2]) * fwd[2] > 0 ? 0 : 2;
            if (in_pass != pass || (a < 3 && !p->grp) || a < p->amin) continue;        /* (the game draws a sprite to its last alpha: kept for the buffers drawn by its depth rule) */
            memcpy(r, vt_rect[p->tex], sizeof r);
            if (p->tex == VT_EXP) { int fr = (int)(p->t * 16.0f / (p->T > 0 ? p->T : 1)); if (fr > 15) fr = 15; r[0] = (float)(fr % 8) * 64; r[1] = (float)(fr / 8) * 64; }
            if (p->kind == VK_STREAK || p->kind == VK_SQUIRT) {
                float len = p->kind == VK_SQUIRT ? p->len * rr(0.8f, 1.0f) : p->len, hw = p->kind == VK_SQUIRT ? p->hw * (1.0f - p->t / p->T) : p->clerp ? p->hw * a / 255.0f : p->hw;
                float p1[3] = { p->pos[0] + p->d[0] * len, p->pos[1] + p->d[1] * len, p->pos[2] + p->d[2] * len };
                float toeye[3] = { p->pos[0] - eye[0], p->pos[1] - eye[1], p->pos[2] - eye[2] }, along[3] = { p1[0] - p->pos[0], p1[1] - p->pos[1], p1[2] - p->pos[2] }, side[3];
                cross(side, toeye, along);
                norm(side);
                for (k = 0; k < 3; k++) {
                    c[0][k] = p->pos[k] - side[k] * hw; c[1][k] = p->pos[k] + side[k] * hw;
                    c[2][k] = p1[k] + side[k] * hw; c[3][k] = p1[k] - side[k] * hw;
                }
            } else if (p->kind == VK_FLAT) {    /* flat on the floor, corners out on the x and z axes */
                float h = p->size;
                for (k = 0; k < 4; k++) { c[k][0] = p->pos[0]; c[k][1] = p->pos[1]; c[k][2] = p->pos[2]; }
                c[0][0] -= h; c[1][2] -= h; c[2][0] += h; c[3][2] += h;
            } else if (p->kind == VK_FRAG && p->far0 == 4) {    /* a triangle turned about three axes */
                float cx = cosf(p->eul[0]), sx = sinf(p->eul[0]), cy = cosf(p->eul[1]), sy = sinf(p->eul[1]), cz = cosf(p->eul[2]), sz = sinf(p->eul[2]);
                int j;
                for (j = 0; j < 3; j++) {
                    float x = p->tri[j * 3], y = p->tri[j * 3 + 1], z = p->tri[j * 3 + 2], t;
                    t = y * cx - z * sx; z = y * sx + z * cx; y = t;
                    t = x * cy + z * sy; z = -x * sy + z * cy; x = t;
                    t = x * cz - y * sz; y = x * sz + y * cz; x = t;
                    c[j][0] = p->pos[0] + x; c[j][1] = p->pos[1] + y; c[j][2] = p->pos[2] + z;
                }
                memcpy(c[3], c[2], sizeof c[3]);
                r[0] += r[2] * 0.45f; r[1] += r[3] * 0.45f; r[2] *= 0.1f; r[3] *= 0.1f;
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
            if (vfx_fillstat) { int w = pass == 1 ? 2 : 1; float was = vfx_fill[w]; vfx_fill_add(w, c); ds_fxtex[p->tex < 10 ? p->tex : 0] += vfx_fill[w] - was; }
            if (pass >= 3) {                    /* the game's rule: under half alpha the picture only, from half alpha on depth too */
                int tw, ntw = p->kind == VK_FRAG ? 1 : 2;
                uint32_t pc = vp_color(p, a);
                if ((p->blend == 1) != add) { add = p->blend == 1; glBlendFunc(GL_SRC_ALPHA, add ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA); }
                for (tw = 0; tw < ntw; tw++) {
                    if (ntw == 2 && a < 127.5f) {       /* no pixel of it reaches half alpha: one draw, no depth */
                        if (tw) break;
                        glAlphaFunc(GL_ALWAYS, 0.0f); glDepthMask(GL_FALSE);
                    } else
                    if (ntw == 1) { glAlphaFunc(GL_ALWAYS, 0.0f); glDepthMask(GL_TRUE); }
                    else { glAlphaFunc(tw ? GL_GEQUAL : GL_LESS, 0.5f); glDepthMask(tw ? GL_TRUE : GL_FALSE); }
                    glBegin(GL_QUADS);
                    glColor4ub((uint8_t)(pc >> 16), (uint8_t)(pc >> 8), (uint8_t)pc, (uint8_t)(a < 0 ? 0 : a));
                    vfx_quad(c[0], c[1], c[2], c[3], r);
                    glEnd();
                }
                continue;
            }
            if (!begun) { glBegin(GL_QUADS); begun = 1; }
            if (p->clerp) { uint32_t cc = vp_color(p, a); glColor4ub((uint8_t)(cc >> 16), (uint8_t)(cc >> 8), (uint8_t)cc, (uint8_t)(a < 0 ? 0 : a)); }
            else
            glColor4ub((uint8_t)(p->rgb >> 16), (uint8_t)(p->rgb >> 8), (uint8_t)p->rgb, (uint8_t)(a < 0 ? 0 : a));
            if (p->far0 == 2 || p->far0 == 3) { /* a squirt (full at its near end, nothing at the far end) or a rescue's streak (the other way) */
                float u0 = r[0] / 512.0f, v0 = r[1] / 256.0f, u1 = (r[0] + r[2]) / 512.0f, v1 = (r[1] + r[3]) / 256.0f;
                uint8_t an = p->far0 == 2 ? (uint8_t)(a < 0 ? 0 : a) : 0, af = p->far0 == 2 ? 0 : (uint8_t)(a < 0 ? 0 : a);
                glColor4ub((uint8_t)(p->rgb >> 16), (uint8_t)(p->rgb >> 8), (uint8_t)p->rgb, an);
                glTexCoord2f(u0, v1); glVertex3fv(c[0]); glTexCoord2f(u1, v1); glVertex3fv(c[1]);
                glColor4ub((uint8_t)(p->rgb >> 16), (uint8_t)(p->rgb >> 8), (uint8_t)p->rgb, af);
                glTexCoord2f(u1, v0); glVertex3fv(c[2]); glTexCoord2f(u0, v0); glVertex3fv(c[3]);
                continue;
            }
            if (p->far0 == 1) {                 /* a ray: its far end in the second color with no alpha. The boss death's
                                                   Flash3D (0x129380) takes the picture flame00 (32 x 8 at 128, 192 of the
                                                   sheet), whole, its 32 texels ACROSS the ray: soft edges, mean alpha one
                                                   half. (Until the ninth pass: the solid middle of the shot picture, 1.43
                                                   times the light: the rays' first frames were too bright.) */
                float u0 = 128.5f / 512.0f, u1 = 159.5f / 512.0f, v0 = 193.0f / 256.0f, v1 = 199.0f / 256.0f;
                glTexCoord2f(u0, v1); glVertex3fv(c[0]); glTexCoord2f(u1, v1); glVertex3fv(c[1]);
                glColor4ub((uint8_t)(p->rgb2 >> 16), (uint8_t)(p->rgb2 >> 8), (uint8_t)p->rgb2, 0);
                glTexCoord2f(u1, v0); glVertex3fv(c[2]); glTexCoord2f(u0, v0); glVertex3fv(c[3]);
                continue;
            }
            vfx_quad(c[0], c[1], c[2], c[3], r);
        }
        if (begun) glEnd();
        if (pass >= 3) { glDepthMask(GL_FALSE); glDisable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.0f); }
    }
    vline_draw();
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glBindTexture(GL_TEXTURE_2D, glow_tex);
}

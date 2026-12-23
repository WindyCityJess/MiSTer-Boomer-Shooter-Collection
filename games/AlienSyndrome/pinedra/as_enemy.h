/* Alien Syndrome on the Pinedra GPU core: the regular enemies of the stages. Part of as_view.c (included there,
 * after the players' and the collision helpers).
 *
 * Stage 0, the slimes (docs/logic_enemies_stage0.md):
 *   Pink Slime    57, one per patrol path, 5 per frame along it; only the 10 nearest to the players are active
 *                 (the game has 10 models for them); never come back
 *   Purple Slime  chases the nearest player, bites within 405, sometimes splits in two
 *   Yellow Slime  keeps between 320 and 512 from its player and spits a ball
 *   Yellow Ball   flies straight at 10 per frame, 25 damage
 * Stage 1, the humans (docs/logic_enemies_stage1.md):
 *   Pink Human    64 path walkers, as the Pink Slimes
 *   Green Human   comes out of a nest; chases, lunges (30 damage) within 337.5, shoots from up to 960
 *   Blue Human    the same, a little faster; comes with the waves from outside the screen
 *   Nest          8 at fixed places, 60 hit points; lets a Green Human out now and then while on screen
 * Stage 2, the frogs (docs/logic_enemies_stage2.md): no path walkers
 *   Frog0         comes with the waves; hops at its player (14 per frame while in the air), hurts by touch
 *   Frog1         the same, hopping up to 45 degrees aside, and spits an eye from up to 800
 *   Frog2         10 of them under the pits, out of reach; now and then one leaps up out of its pit and spits an eye
 *   Eye           flies straight at 10 per frame, 25 damage; any shot ends it
 * Stage 3, the caterpillars (docs/logic_enemies_stage3.md): no waves, no path walkers
 *   Nest          19 at fixed places, 50 hit points; lets a caterpillar out when a player is within 1600
 *   Caterpillar   four segments (3 hit points each, 25 damage by touch); the first heads for the nearest player now
 *                 and then, curves, bounces off walls; the others follow its track 16 frames apart; at most 4 alive
 *
 * Stage 4, the spitters (docs/logic_enemies_stage4.md)
 *   SpitAA        21 path walkers at 12 per frame; only the 5 nearest are active
 *   SpitAB        comes out of the floor near the players (waves, and 13 unseen spots), aims once at the nearest
 *                 player and runs straight at 12 per frame; aims again when it runs into a wall; 34 damage by touch
 *   SpitB         21 hidden in fixed places, 20 hit points; wakes when a player is within 640 and lobs shells that
 *                 land where the player stood (32 damage within 167.5); only the 5 nearest are active
 *
 * Stage 5, the twists and the crows (docs/logic_enemies_stage5.md)
 *   Twist A       34 path walkers (the 10 nearest active), 1 hit point; now and then one stops, turns and spits a ball
 *   Twist B       32 at home points (the 8 nearest active): wanders on a circle of 128 around home, spits a ball
 *   Twist C       walks out of one of 17 spots that is on screen, chases, lunges (30) within 270, spits a ball
 *   Crow          comes with the waves, 17 hit points; chases and bites (40) within 202.5
 *   Ball          flies straight at 8 per frame, 25 damage; any shot ends it
 *
 * An enemy's yaw is atan2(dx, dz): 0 faces +z. Its position is the center of its sphere, 100 above the floor.
 */
enum { EM_NORMAL = 0, EM_BITE = 1, EM_DYING = 3, EM_SPLIT = 6, EM_NEWBORN = 7, EM_SPIT = 8, EM_SHOOT = 9, EM_LEAP = 0xC, EM_FADE = 0x11 };
enum { B_PATH, B_PURPLE, B_YELLOW, B_BALL, B_HUMAN, B_NEST, B_BOSS, B_FROG, B_FROG2, B_CTPL, B_CGEN, B_RUN, B_SPITB, B_TWB, B_TWC, B_CROW };
#define EM_AIM 0x21
#define EM_HIDDEN 0x20
enum { K_PINK, K_PURPLE, K_YELLOW, K_BALL, K_HPINK, K_HGREEN, K_HBLUE, K_NEST, K_FROG0, K_FROG1, K_FROG2, K_EYE,
       K_CTPL, K_CGEN, K_SPITA, K_SPITAB, K_SPITB, K_TWA, K_TWB, K_TWC, K_CROW, K_TBALL, K_STAGE_END,
       K_BOSS0 = K_STAGE_END, K_ASLIME, K_BSLIME, K_GSLIME, K_TSLIME,
       K_B1BASE, K_B1HEAD, K_B1PARA, K_B1CANNON, K_B1LID, K_B1EYE, K_B1ZAKO, K_B1FORMB,
       K_B2BODY, K_B2ARMOR, K_B2EYE, K_B2MAGGOT, K_B2EGG, K_B3BODY, K_B3SHELL,
       K_B4BODY, K_B4WORM,
       K_B5BODY, K_B5BACK, K_B5MOUTH, K_B5ZAKO,
       K_B6BODY, K_B6PATH0, K_B6PATH1, K_B6FACE, K_B6HEAD, NKIND };

typedef struct {
    int stage, behave, pool, walk_anim, die_anim, snd_kill;
    float radius, speed, hp, anim_step, scale[3];
    uint32_t color;
} Kind;

/* animation step: frames of the 24-per-second animations per game frame (1.5 for the slimes, 0.5 for the humans).
 * The kinds from K_BOSS0 on belong to the boss rooms (as_boss.h moves them). */
static const Kind kind[NKIND] = {
    { 0, B_PATH,   10, 0, 3, 0x37, 128, 5, 3.0f,  1.5f / 24, { 1, 1, 0.8f }, 0xFF1000 },
    { 0, B_PURPLE,  5, 0, 3, 0x37, 100, 4, 3.0f,  1.5f / 24, { 1, 1, 1 },    0xFF20A0 },
    { 0, B_YELLOW,  5, 0, 3, 0x37, 100, 4, 3.0f,  1.5f / 24, { 1, 1, 1 },    0x20FF20 },
    { 0, B_BALL,    3, 0, 0, 0x37,  32, 10, 0.01f, 1.5f / 24, { 1, 1, 1 },   0x20FF80 },
    { 1, B_PATH,   10, 1, 5, 0x38, 128, 5, 3.0f,  0.5f / 24, { 8, 8, 8 },    0x801040 },
    { 1, B_HUMAN,   5, 1, 5, 0x38, 128, 3, 3.0f,  0.5f / 24, { 8, 8, 8 },    0x104060 },
    { 1, B_HUMAN,   5, 1, 5, 0x38, 128, 4, 3.0f,  0.5f / 24, { 8, 8, 8 },    0x2080A0 },
    { 1, B_NEST,    8, 0, 0, 0x38, 128, 0, 60.0f, 0.5f / 24, { 10, 8, 10 },  0xB4A0A0 },
    { 2, B_FROG,    5, 0, 2, 0x38, 100, 14, 3.0f, 0.5f / 24, { 1, 1, 1 },    0x40C040 },
    { 2, B_FROG,    5, 0, 2, 0x38, 100, 14, 3.0f, 0.5f / 24, { 1, 1, 1 },    0xC0C040 },
    { 2, B_FROG2,  10, 0, 2, 0x38, 100, 14, 3.0f, 0.5f / 24, { 1, 1, 1 },    0x4040C0 },
    { 2, B_BALL,   10, 0, 0, 0x38,  64, 10, 0.01f, 0.5f / 24, { 10, 10, 10 }, 0xFF4040 },
    { 3, B_CTPL,   16, 0, 1, 0x3A, 128, 6, 3.0f,  1.0f / 24, { 15, 15, 15 }, 0xC08040 },
    { 3, B_CGEN,   19, 0, 0, 0x3A, 128, 0, 50.0f, 0.5f / 24, { 30, 30, 30 }, 0xA08060 },
    { 4, B_PATH,    5, 1, 2, 0x38,  64, 12, 2.0f, 0.5f / 24, { 20, 20, 20 }, 0x80C040 },
    { 4, B_RUN,     5, 1, 2, 0x38, 128, 12, 2.0f, 0.5f / 24, { 20, 20, 20 }, 0xC0A040 },
    { 4, B_SPITB,   5, 3, 1, 0x38, 128, 0, 20.0f, 0.5f / 24, { 1, 1, 1 },    0x60A0C0 },
    { 5, B_PATH,   10, 0, 3, 0x38, 100, 5, 1.0f,  0.5f / 24, { 1, 1, 1 },    0xC06040 },
    { 5, B_TWB,     8, 0, 3, 0x38, 100, 2, 3.0f,  0.5f / 24, { 1, 1, 1 },    0xC06040 },
    { 5, B_TWC,     5, 0, 3, 0x38, 100, 5, 3.0f,  0.5f / 24, { 1, 1, 1 },    0xA04080 },
    { 5, B_CROW,    3, 0, 2, 0x38, 128, 5, 17.0f, 0.5f / 24, { 1.55f, 1.55f, 1.55f }, 0x404040 },
    { 5, B_BALL,    5, 0, 0, 0x38,  32, 8, 0.01f, 0.5f / 24, { 1, 1, 1 },    0xFF8040 },
    { 100, B_BOSS,  1, 0, 0, 0x37, 300, 3, 100.0f, 0.5f / 24, { 1, 1, 1 },   0xFF4020 },
    { 100, B_BOSS,  8, 0, 0, 0x37,  80, 4, 3.0f,  0.5f / 24, { 1, 1, 1 },    0xFF4060 },
    { 100, B_BOSS,  3, 0, 0, 0x37, 160, 0, 5.0f,  0.5f / 24, { 1, 1, 1 },    0xFFA020 },
    { 100, B_BOSS, 24, 0, 0, 0x37, 100, 0, 10.0f, 0.5f / 24, { 1, 1, 1 },    0x40FF40 },
    { 100, B_BOSS,  8, 0, 0, 0x37,  80, 0, 3.0f,  0.5f / 24, { 1, 1, 1 },    0xFF4060 },
    /* stage 1's boss (as_boss1.h): base, head, parasite, cannon, eyelid, eye, Zako, form B */
    { 101, B_BOSS,  1, 0, 0, 0x37, 300, 0, 100.0f, 0.5f / 24, { 1, 1, 1 },   0xFF0000 },
    { 101, B_BOSS,  1, 0, 0, 0x37, 160, 0, 100.0f, 0.5f / 24, { 1, 1, 1 },   0xFF0000 },
    { 101, B_BOSS,  2, 0, 0, 0x37,  80, 4, 10.0f, 0.5f / 24, { 1, 1, 1 },    0xFF20FF },
    { 101, B_BOSS,  1, 0, 0, 0x37, 128, 0, 100.0f, 1.0f / 24, { 1, 1, 1 },   0xFF0000 },
    { 101, B_BOSS,  1, 0, 0, 0x37, 100, 0, 100.0f, 0.5f / 24, { 1, 1, 1 },   0xFF0000 },
    { 101, B_BOSS,  1, 0, 0, 0x37, 100, 0, 100.0f, 0.5f / 24, { 1, 1, 1 },   0xFF0000 },
    { 101, B_BOSS, 10, 0, 0, 0x37,  80, 4, 3.0f,  0.5f / 24, { 1, 1, 1 },    0x6010A0 },
    { 101, B_BOSS,  1, 0, 0, 0x37, 300, 0, 100.0f, 0.5f / 24, { 1, 1, 1 },   0x6020FF },
    /* stage 2's boss (as_boss2.h): body, leg armor sphere, eye, Maggot, egg */
    { 102, B_BOSS,  1, 0, 0, 0x37, 300, 2, 30.0f, 0.5f / 24, { 1, 1, 1 },    0xC0C0C0 },
    { 102, B_BOSS, 24, 0, 0, 0x37,  64, 0, 100.0f, 0.5f / 24, { 1, 1, 1 },   0xC0C0C0 },
    { 102, B_BOSS,  2, 0, 0, 0x37,  96, 0, 100.0f, 0.5f / 24, { 1, 1, 1 },   0x60FFC0 },
    { 102, B_BOSS, 20, 0, 0, 0x37,  48, 5, 0.1f,  1.0f / 24, { 1, 1, 1 },    0x8CA010 },
    { 102, B_BOSS, 80, 0, 0, 0x2F, 128, 0, 10.0f, 0.5f / 24, { 1, 1, 1 },    0x20E0E0 },
    /* stage 3's boss (as_boss3.h): the body; its shell is only a model */
    { 103, B_BOSS,  1, 0, 0, 0x37, 300, 0, 100.0f, 0.5f / 24, { 35, 35, 35 }, 0xFF8020 },
    { 103, B_BOSS,  1, 0, 0, 0x37, 300, 0, 100.0f, 0.5f / 24, { 35, 35, 35 }, 0xFF8020 },
    /* stage 4's boss (as_boss4.h): the boss, a worm */
    { 104, B_BOSS,  1, 0, 0, 0x37, 256, 0, 100.0f, 0.5f / 24, { 1, 1, 0.7f }, 0xFF8020 },
    { 104, B_BOSS, 10, 0, 0, 0x38,  64, 0, 30.0f, 0.5f / 24, { 1, 1, 1 },    0xC08060 },
    /* stage 5's boss (as_boss5.h): body, back and mouth weak points, helper */
    { 105, B_BOSS,  1, 0, 0, 0x37, 300, 5, 100.0f, 0.5f / 24, { 1, 1, 1 },   0x80C040 },
    { 105, B_BOSS,  1, 0, 0, 0x37, 192, 0, 100.0f, 0.5f / 24, { 1, 1, 1 },   0x80C040 },
    { 105, B_BOSS,  1, 0, 0, 0x37,  96, 0, 100.0f, 0.5f / 24, { 1, 1, 1 },   0x80C040 },
    { 105, B_BOSS, 15, 0, 0, 0x3A,  80, 6, 10.0f, 3.0f / 24, { 1, 1, 1 },    0xFF4040 },
    /* stage 6's boss (as_boss6.h): body, the two path models, the face, the head (its weak point) */
    { 106, B_BOSS,  1, 0, 0, 0x37, 300, 0, 100.0f, 0.5f / 24, { 1, 1, 1 },   0xFF6020 },
    { 106, B_BOSS,  1, 0, 0, 0x37,   1, 0, 1.0f,  0.5f / 24, { 1, 1, 1 },    0xFF6020 },
    { 106, B_BOSS,  1, 0, 0, 0x37,   1, 0, 1.0f,  0.5f / 24, { 1, 1, 1 },    0xFF6020 },
    { 106, B_BOSS,  1, 0, 0, 0x37,   1, 0, 1.0f,  0.5f / 24, { 1, 1, 1 },    0xFF6020 },
    { 106, B_BOSS,  1, 0, 0, 0x37,  64, 0, 100.0f, 0.5f / 24, { 1, 1, 1 },   0xFF6020 },
};
static Model *m_kind[NKIND];
static float wave_timer;

static int enemy_is_ball(const Enemy *e) { return kind[e->type].behave == B_BALL; }
static int enemy_is_part(const Enemy *e) { return kind[e->type].behave == B_BOSS && kind[e->type].pool > 1; }

/* a caterpillar: four segments; the first one's track is kept, the others replay it 16 frames apart */
typedef struct { int on, seg[4], head, clock, turn_dir; float hist[64][3], turn; } Cat;
#define MAXCAT 4
static Cat cat[MAXCAT];

/* stage 4: the unseen spots SpitABs come out of, and the SpitBs' lobbed shells */
typedef struct { float pos[3], timer; } GenPoint;
static GenPoint genp[32];
static int ngenp;
typedef struct { int on, n, i; float pos[3], vel[3], target[3]; } PShell;
#define MAXPSHELL 8
static PShell pshell[MAXPSHELL];

/* the enemies' own shots, which cannot be shot down: the humans' bullet (14 per frame, 32 damage) and the stage 1
 * boss's slow homing ones */
typedef struct { int on, target; float pos[3], dir[3], life, speed, dmg, hitr, homing; unsigned rgb; int alpha; int dash; } EShot;   /* rgb 0: the humans' purple; dash: a machine gun bolt (one quad, no trail) */
#define MAXESHOT 16
static EShot eshot[MAXESHOT];

static void enemies_load(void)
{
    int k, n = 0;
    char name[32];
    for (k = 0; k < K_STAGE_END; k++) {
        if (m_kind[k]) { free_model(m_kind[k]); m_kind[k] = NULL; }
        if (kind[k].stage != stage) continue;
        snprintf(name, sizeof name, "enm%d_%d.bin", stage, n++);
        m_kind[k] = load_model(name, 0);
    }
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
        n += enemy[i].gen > 0 && ((type == K_PURPLE && enemy[i].type == K_PURPLE) || (type == K_BALL && enemy[i].type == K_YELLOW)
            || (type == K_EYE && (enemy[i].type == K_FROG1 || enemy[i].type == K_FROG2)));
    }
    return n;
}

static Enemy *en_new(int type, const float *pos, float yaw)
{
    int i;
    for (i = 0; i < MAXENEMY; i++)
        if (enemy[i].state == EN_FREE) {
            Enemy *e = &enemy[i];
            const Kind *k = &kind[type];
            memset(e, 0, sizeof *e);
            e->state = EN_ALIVE; e->type = type; e->path = -1; e->target = -1;
            e->pos[0] = pos[0]; e->pos[1] = 100; e->pos[2] = pos[2];
            e->yaw = yaw; e->radius = k->radius; e->speed = k->speed;
            e->hp = (difficulty == 3 && k->behave != B_NEST && k->behave != B_CGEN && k->behave != B_BOSS) ? 0.001f : k->hp;
            e->score = 200;
            memcpy(e->scale, k->scale, sizeof e->scale);
            e->alpha = 255; e->anim = k->walk_anim;
            e->wob[0] = e->wob[1] = e->wob[2] = 1;
            if (k->behave == B_PATH || k->behave == B_BALL || k->behave == B_NEST || k->behave == B_CTPL || k->behave == B_CGEN || k->behave == B_SPITB) e->flags |= 1;
            if (type == K_TWA || type == K_TWB) e->shot_t = 900 + frand() * 300;      /* the first ball after 900..1200 frames */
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
    int i, k, walker = -1;
    memset(enemy, 0, sizeof enemy);
    memset(eshot, 0, sizeof eshot);
    memset(cat, 0, sizeof cat);
    memset(pshell, 0, sizeof pshell);
    ngenp = 0;
    wave_timer = 300;
    if (no_enemy || room != 0) return;
    for (k = 0; k < K_STAGE_END; k++) if (kind[k].stage == stage && kind[k].behave == B_PATH) walker = k;
    for (i = 0; i < npath && walker >= 0; i++) {       /* one walker per patrol path */
        float pos[3] = { path[i].p[0], 100, path[i].p[1] };
        Enemy *e = en_new(walker, pos, 0);
        if (!e) break;
        e->path = i;
    }
    for (i = 0; i < nplace; i++)
        if (place[i].id == 0xF) {                       /* a nest: its first try after 300..600 frames */
            Enemy *e = en_new(K_NEST, place[i].pos, frand() * 360);
            if (e) e->shot_t = (float)((5 + (int)(frand() * 5.99f)) * 60);
        } else if (place[i].id == 0x30) {               /* a Twist B at its home point */
            Enemy *e = en_new(K_TWB, place[i].pos, frand() * 360);
            if (e) { e->aim[0] = place[i].pos[0]; e->aim[1] = place[i].pos[2]; e->path_t = frand() * 360; }
        } else if (place[i].id == 0x34 && ngenp < 32) { /* a spot Twist Cs walk out of: the first after 600..900 frames */
            memcpy(genp[ngenp].pos, place[i].pos, 12); genp[ngenp].timer = 600 + frand() * 300; ngenp++;
        } else if (place[i].id == 0x2B) {               /* a SpitB, hidden until a player comes near */
            Enemy *e = en_new(K_SPITB, place[i].pos, frand() * 360);
            if (e) { e->mode = EM_HIDDEN; e->flags |= 4; }
        } else if (place[i].id == 0x2C && ngenp < 16) { /* a spot SpitABs come out of */
            memcpy(genp[ngenp].pos, place[i].pos, 12); genp[ngenp].timer = 120 + frand() * 120; ngenp++;
        } else if (place[i].id == 0x26) {               /* a caterpillar nest: its first try after 300 frames */
            Enemy *e = en_new(K_CGEN, place[i].pos, frand() * 360);
            if (e) e->shot_t = 300;
        } else if (place[i].id == 0x1A) {               /* a Frog2 under its pit: its first leap after 900..1200 frames */
            Enemy *e = en_new(K_FROG2, place[i].pos, 0);
            if (e) { e->pos[1] = -2000; e->flags |= 1 | 2 | 4; e->shot_t = (float)((15 + (int)(frand() * 5.99f)) * 60); }
        }
}

static void boss_child_killed(Enemy *e);

static void en_die(Enemy *e)
{
    if (kind[e->type].behave == B_NEST || kind[e->type].behave == B_CGEN) { e->mode = EM_FADE; return; }    /* no death animation */
    e->mode = EM_DYING; e->anim = kind[e->type].die_anim; e->anim_t = 0; e->gen = 0;
    /* these kinds' death animation comes through a blend of rate 1.0 in the game (0x186B20, 0x1839C8, 0x17FB04,
       0x18A868, 0x189BE8): it stands at its start for 3 frames; the other kinds' is set at once */
    if (e->type == K_PINK || e->type == K_HPINK || e->type == K_SPITA || e->type == K_TWA || e->type == K_TWB) e->anim_t = -3 * kind[e->type].anim_step;
}

static void enemy_killed(Enemy *e, Player *p)
{
    float c[3] = { e->pos[0], 110, e->pos[2] };
    int was_vp = 0, i, bh = kind[e->type].behave;
    for (i = 0; i < MAXVP; i++) was_vp += vp[i].kind == VK_CHUNK && vp[i].on && vp[i].t == 0;
    /* the death effect by the killing player's weapon (docs/logic_effects.md 2.2); bosses' parts keep the burst */
    if (fx_tex && bh != B_BOSS && e->onscreen) vfx_death(c, kind[e->type].color, p ? p->weapon : 0, kind[e->type].radius > 150 ? 1.3f : 1.0f);
    else burst(c, 14, 11, 20, kind[e->type].color);
    se_play(kind[e->type].snd_kill);
    if (bh == B_BOSS) boss_child_killed(e);
    else {
        int now_vp = 0;
        for (i = 0; i < MAXVP; i++) now_vp += vp[i].kind == VK_CHUNK && vp[i].on && vp[i].t == 0;
        en_die(e);
        /* burst into pieces: the body is gone at once (where the kind has a death animation to skip) */
        if (now_vp > was_vp && e->mode == EM_DYING) { e->mode = EM_FADE; e->alpha = 0; }
    }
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

/* the wave: one enemy just outside a screen edge, with floor under it and no wall between it and the players
 * (0x192570): a Purple or a Yellow Slime in stage 0, a Blue Human in stage 1. Returns 1 when the timer restarts. */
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
    if (stage == 4) { sx = frand() * 896 - 128; sy = frand() * 736 - 128; }     /* anywhere on the screen or just off it */
    edge = sx > -64 && sx < 704 && sy > -64 && sy < 544;                        /* seen: it comes out of the floor */
    sx = sx / 320.0f - 1.0f; sy = 1.0f - sy / 240.0f;
    for (i = 0; i < 3; i++) d[i] = fwd[i] + rgt[i] * sx * kx + up[i] * sy * ky;
    if (d[1] > -1e-4f) return 0;
    t = -eye[1] / d[1];
    pt[0] = eye[0] + d[0] * t; pt[1] = 0; pt[2] = eye[2] + d[2] * t;
    if (!over_floor(pt)) return 0;
    pt[1] = avg[1];
    if (seg_hits_walls(pt, avg, NULL) >= 0 || seg_hits_walls(avg, pt, NULL) >= 0) return 0;
    if (stage == 0) type = frand() < 0.5f ? K_PURPLE : K_YELLOW;
    else if (stage == 1) type = K_HBLUE;
    else if (stage == 2) type = frand() < 0.5f ? K_FROG0 : K_FROG1;
    else if (stage == 5) type = K_CROW;
    else if (stage == 4) {
        if (en_count(K_SPITAB) < kind[K_SPITAB].pool) {
            Enemy *e = en_new(K_SPITAB, pt, 0);
            if (e && edge) { e->mode = EM_NEWBORN; e->flags |= 4; e->anim = 0; }
            else if (e) e->aim[2] = 1;
        }
        return 1;
    }
    else return 1;
    if (en_count(type) < kind[type].pool) en_new(type, pt, 0);
    return 1;
}

static void en_walls(Enemy *e, float radius)
{
    float p[3] = { e->pos[0], 100.0f - radius, e->pos[2] };
    push_out_of_walls(p, radius);
    e->pos[0] = p[0]; e->pos[2] = p[2];
}

static int en_player_ok(const Player *p)
{
    return p->active && p->hp > 0 && !(p->flags & (PF_EXITED | PF_OUT | PF_DEAD | PF_FALL));
}

/* the cone hit of a bite or a lunge: every living player within range, any direction (0x18EC70) */
static void en_hit_near(const Enemy *e, float range, float dmg)
{
    int k;
    for (k = 0; k < 2; k++) {
        float c[3] = { pl[k].pos[0] - e->pos[0], 0, pl[k].pos[2] - e->pos[2] };
        if (en_player_ok(&pl[k]) && sqrtf(dot3(c, c)) <= range) player_hit(&pl[k], dmg);
    }
}

/* touching a player: damage at less than 0.1 * the player's radius + 0.9 * the enemy's (0x18F170) */
static void en_touch(const Enemy *e, float dmg)
{
    int k;
    for (k = 0; k < 2; k++) {
        Player *p = &pl[k];
        float c[3] = { p->pos[0] - e->pos[0], PRADIUS - e->pos[1], p->pos[2] - e->pos[2] };
        if (!en_player_ok(p) || p->inv > 0) continue;
        if (sqrtf(dot3(c, c)) < 0.1f * PRADIUS + 0.9f * e->radius) player_hit(p, dmg);
    }
}

static void eshots_update(void)
{
    int i, k;
    for (i = 0; i < MAXESHOT; i++) {
        EShot *s = &eshot[i];
        float old[3];
        int end = 0;
        if (!s->on) continue;
        if (bomb_owner >= 0) { s->on = 0; continue; }           /* the option attack clears enemy shots */
        memcpy(old, s->pos, 12);
        if (s->homing > 0 && s->target >= 0 && en_player_ok(&pl[s->target])) {     /* bends a little toward its player */
            float d[3] = { pl[s->target].pos[0] - s->pos[0], PRADIUS - s->pos[1], pl[s->target].pos[2] - s->pos[2] };
            norm(d);
            for (k = 0; k < 3; k++) s->dir[k] += d[k] * s->homing;
            norm(s->dir);
        }
        for (k = 0; k < 3; k++) s->pos[k] += s->dir[k] * s->speed;
        if (!s->dash) add_fx(1, s->pos, NULL, 15, 26, s->homing > 0 ? 0xC0FF40 : 0xC040FF);
        if (s->dash) {
            /* a machine gun bolt is a line 256 long, pos its tail: a player within hitr of the line is hit, and it ends
               when the way from its old tail to its new head meets a wall (HdAsBoss03SMGProc 0x170E70) */
            float head[3] = { s->pos[0] + s->dir[0] * 256, s->pos[1] + s->dir[1] * 256, s->pos[2] + s->dir[2] * 256 };
            if (seg_hits_walls(old, head, NULL) >= 0 || s->pos[1] <= 0) end = 1;
            for (k = 0; k < 2; k++) {
                float c[3] = { pl[k].pos[0], PRADIUS, pl[k].pos[2] };
                if (en_player_ok(&pl[k]) && pl[k].inv <= 0 && seg_point_dist(s->pos, head, c) < s->hitr) { player_hit(&pl[k], s->dmg); end = 1; }
            }
        } else {
        if (seg_hits_walls(old, s->pos, NULL) >= 0 || s->pos[1] <= 0) end = 1;
        for (k = 0; k < 2; k++) {
            float c[3] = { pl[k].pos[0] - s->pos[0], PRADIUS - s->pos[1], pl[k].pos[2] - s->pos[2] };
            if (en_player_ok(&pl[k]) && pl[k].inv <= 0 && sqrtf(dot3(c, c)) < s->hitr) { player_hit(&pl[k], s->dmg); end = 1; }
        }
        }
        if (end || (s->life -= 1) <= 0) { burst(s->pos, 8, 7, 12, s->dash ? 0xFF8020 : 0xC040FF); s->on = 0; }
    }
}

/* every living player within range and inside the cone ahead of the enemy (cosine above min_cos) is hit (0x18EC70) */
static void en_hit_cone(const Enemy *e, float range, float min_cos, float dmg)
{
    float f[3] = { sinf(RAD(e->yaw)), 0, cosf(RAD(e->yaw)) };
    int k;
    for (k = 0; k < 2; k++) {
        float c[3] = { pl[k].pos[0] - e->pos[0], 0, pl[k].pos[2] - e->pos[2] }, l = sqrtf(dot3(c, c));
        if (en_player_ok(&pl[k]) && l <= range && l > 0 && (c[0] * f[0] + c[2] * f[2]) / l > min_cos) player_hit(&pl[k], dmg);
    }
}

/* a Twist's ball: when its timer has run out (and, for B and C, it may: bit_done) it turns to where its player
 * stands, and 30 frames after it faces that way the ball appears 200 ahead. Returns 1 while it is busy with that. */
static int twist_spit(Enemy *e)
{
    float f[3], fr = e->anim_t * 24.0f;
    if (e->mode == EM_AIM) {
        float want = atan2f(e->vel[0] - e->pos[0], e->vel[2] - e->pos[2]) * 180.0f / PI, df;
        e->yaw = turn_toward(e->yaw, want, 0.2f);
        df = wrap360(want - e->yaw); if (df > 180) df -= 360;
        if (fabsf(df) < 1) { e->mode = EM_SHOOT; e->anim = 1; e->anim_t = -3 * 0.5f / 24.0f; e->gen = 30; }      /* (a blend of rate 1.0: 3 frames before the animation runs) */
        return 1;
    }
    if (e->mode == EM_SHOOT) {
        if (e->gen > 0 && (e->gen -= 1) <= 0 && en_count(K_TBALL) < kind[K_TBALL].pool) {
            float c[3];
            Enemy *ch;
            en_forward(e, f);
            c[0] = e->pos[0] + f[0] * 200; c[1] = 100; c[2] = e->pos[2] + f[2] * 200;
            if ((ch = en_new(K_TBALL, c, e->yaw))) { ch->flags |= 2; se_play(0x31); }
        }
        if (fr >= 40) { e->mode = EM_NORMAL; e->anim = 0; e->anim_t = 0; }
        return 1;
    }
    if (e->mode != EM_NORMAL) return 0;
    if ((e->shot_t -= 1) <= 0 && (e->type == K_TWA || e->bit_done)) {
        Player *tp = nearest_player(e->pos, 1);
        float a[3] = { e->pos[0], 100, e->pos[2] }, b[3];
        e->shot_t = 180 + frand() * 120; e->bit_done = 0;
        if (tp && e->onscreen) {
            b[0] = tp->pos[0]; b[1] = 100; b[2] = tp->pos[2];
            if (e->type != K_TWC || seg_hits_walls(a, b, NULL) < 0) { e->mode = EM_AIM; e->vel[0] = b[0]; e->vel[2] = b[2]; return 1; }
        }
    }
    return 0;
}

/* the caterpillars: the leader's cycle is 390 frames: head for the nearest player at 0 and at 90, curve from 180
 * to 300, straight to the end; walls turn it back like a mirror */
static void cats_update(const float *avg)
{
    int c, k;
    for (c = 0; c < MAXCAT; c++) {
        Cat *ct = &cat[c];
        Enemy *lead = NULL, *first;
        int nlive = 0, any = 0;
        float f[3], p[3], dx, dz;
        if (!ct->on) continue;
        first = &enemy[ct->seg[0]];
        for (k = 0; k < 4; k++) {
            Enemy *e = &enemy[ct->seg[k]];
            if (e->state == EN_FREE || e->type != K_CTPL) continue;
            any = 1;
            if (e->hp > 0 && e->mode == EM_NORMAL && !lead) lead = e;
        }
        dx = first->pos[0] - avg[0]; dz = first->pos[2] - avg[2];
        if (!any || sqrtf(dx * dx + dz * dz) > 2000) {                /* all gone, or too far from the players */
            for (k = 0; k < 4; k++) if (enemy[ct->seg[k]].type == K_CTPL) enemy[ct->seg[k]].state = EN_FREE;
            ct->on = 0;
            continue;
        }
        if (!lead) continue;
        if (lead->aim[2] != 1) {                                      /* a new leader, where it is: the track starts over */
            lead->aim[2] = 1;
            for (k = 0; k < 64; k++) { ct->hist[k][0] = lead->pos[0]; ct->hist[k][1] = lead->pos[2]; ct->hist[k][2] = lead->yaw; }
        }
        ct->clock = (ct->clock + 1) % 390;
        if (ct->clock == 1 || ct->clock == 90) {
            Player *tp = nearest_player(lead->pos, 1);
            if (tp) lead->yaw = atan2f(tp->pos[0] - lead->pos[0], tp->pos[2] - lead->pos[2]) * 180.0f / PI;
        }
        if (ct->clock == 180) ct->turn = (2 + frand() * 2) * (frand() < 0.5f ? -1.0f : 1.0f);
        if (ct->clock >= 180 && ct->clock < 300) lead->yaw += ct->turn;
        en_forward(lead, f);
        lead->pos[0] += f[0] * 6; lead->pos[2] += f[2] * 6;
        p[0] = lead->pos[0]; p[1] = 100 - 64; p[2] = lead->pos[2];
        if (push_out_of_walls(p, 64)) {
            float n[3] = { p[0] - lead->pos[0], 0, p[2] - lead->pos[2] }, d;
            norm(n);
            d = f[0] * n[0] + f[2] * n[2];
            if (d < 0) lead->yaw = atan2f(f[0] - 2 * d * n[0], f[2] - 2 * d * n[2]) * 180.0f / PI;
            lead->pos[0] = p[0]; lead->pos[2] = p[2];
        }
        ct->head = (ct->head + 1) & 63;
        ct->hist[ct->head][0] = lead->pos[0]; ct->hist[ct->head][1] = lead->pos[2]; ct->hist[ct->head][2] = lead->yaw;
        for (k = 0; k < 4; k++) {                                     /* the living ones close up behind the leader */
            Enemy *e = &enemy[ct->seg[k]];
            const float *h;
            if (e->state == EN_FREE || e->type != K_CTPL || e->hp <= 0 || e->mode != EM_NORMAL) continue;
            if (e != lead) {
                h = ct->hist[(ct->head - 16 * nlive) & 63];
                e->pos[0] = h[0]; e->pos[2] = h[1]; e->yaw = h[2];
            }
            nlive++;
        }
    }
}

/* The stage start fly-by: only the path walkers move, and the ones nearest to where the camera looks are the
 * active ones (in the original they are seen walking in those shots). */
static int en_demo;
static float en_demo_focus[3];

static void enemies_update(void)
{
    static const float reload[4] = { 60, 30, 15, 0 };
    float avg[3] = { 0, PRADIUS, 0 };
    int i, k, n = 0, order[MAXENEMY], npink = 0, walker_pool = 10;
    float dist[MAXENEMY];

    for (i = 0; i < 2; i++)
        if (pl[i].active && !(pl[i].flags & (PF_EXITED | PF_OUT))) { avg[0] += pl[i].pos[0]; avg[2] += pl[i].pos[2]; n++; }
    if (n) { avg[0] /= (float)n; avg[2] /= (float)n; } else memcpy(avg, cam_target, 12);
    if (en_demo) { avg[0] = en_demo_focus[0]; avg[2] = en_demo_focus[2]; goto walkers; }

    if (room == 0 && gstate == GS_PLAY && enemy_scale > 0 && (wave_timer -= 1) <= 0 && en_wave()) wave_timer = reload[difficulty];
    if (gstate == GS_PLAY) eshots_update();
    if (gstate == GS_PLAY && enemy_scale > 0) cats_update(avg);
    if (gstate == GS_PLAY && enemy_scale > 0 && room == 0) {
        for (i = 0; i < ngenp && stage == 5; i++)                /* a Twist C walks out of a spot that is on screen */
            if ((genp[i].timer -= 1) <= 0) {
                genp[i].timer = 180 + frand() * 120;
                if (on_screen(genp[i].pos, 0) && en_count(K_TWC) < kind[K_TWC].pool) {
                    Enemy *e = en_new(K_TWC, genp[i].pos, 0);
                    if (e) { e->mode = EM_NEWBORN; e->anim = 4; e->shot_t = 180 + frand() * 120; }
                }
            }
        for (i = 0; i < ngenp && stage == 4; i++)                /* a SpitAB comes out when a player is within 800 */
            if ((genp[i].timer -= 1) <= 0) {
                Player *np = nearest_player(genp[i].pos, 1);
                float c[3];
                genp[i].timer = 120 + frand() * 120;
                if (!np) continue;
                c[0] = np->pos[0] - genp[i].pos[0]; c[1] = 0; c[2] = np->pos[2] - genp[i].pos[2];
                if (sqrtf(dot3(c, c)) < 800 && en_count(K_SPITAB) < kind[K_SPITAB].pool) {
                    Enemy *e = en_new(K_SPITAB, genp[i].pos, 0);
                    if (e) { e->mode = EM_NEWBORN; e->flags |= 4; e->anim = 0; }
                }
            }
        for (i = 0; i < MAXPSHELL; i++) {                        /* the lobbed shells: 32 where they land */
            PShell *s = &pshell[i];
            if (!s->on) continue;
            if (bomb_owner >= 0) { s->on = 0; continue; }
            s->pos[0] += s->vel[0]; s->pos[1] += s->vel[1]; s->pos[2] += s->vel[2];
            s->vel[1] -= 0.5f;
            if (++s->i >= s->n) {
                s->on = 0;
                for (k = 0; k < 2; k++) {
                    float c[3] = { pl[k].pos[0] - s->target[0], PRADIUS - 100, pl[k].pos[2] - s->target[2] };
                    if (en_player_ok(&pl[k]) && pl[k].inv <= 0 && sqrtf(dot3(c, c)) < 0.5f * PRADIUS + 100) player_hit(&pl[k], 32);
                }
                burst(s->target, 20, 12, 26, 0xC0FF40);
                se_play(0x3D);
            }
        }
    }

    /* the path walkers (and stage 4's SpitBs) nearest to the players are the active ones: as many as the game has
     * models for (10, or 5 in stage 4) */
walkers:
    for (n = 0; n < 3; n++) {
        int cls = n == 0 ? B_PATH : n == 1 ? B_SPITB : B_TWB;
        npink = 0;
        for (i = 0; i < MAXENEMY; i++) {
            Enemy *e = &enemy[i];
            if (e->state == EN_FREE || kind[e->type].behave == B_BOSS) continue;
            if (n == 0) e->onscreen = on_screen(e->pos, 0.1f);
            if (kind[e->type].behave != cls) { if (n == 0 && kind[e->type].behave != B_SPITB && kind[e->type].behave != B_TWB) e->active = 1; continue; }
            e->active = 0;
            walker_pool = kind[e->type].pool;
            dist[npink] = (e->pos[0] - avg[0]) * (e->pos[0] - avg[0]) + (e->pos[2] - avg[2]) * (e->pos[2] - avg[2]);
            order[npink++] = i;
        }
        for (k = 0; k < walker_pool && k < npink; k++) {
            int best = k, j, t;
            float f;
            for (j = k + 1; j < npink; j++) if (dist[j] < dist[best]) best = j;
            t = order[k]; order[k] = order[best]; order[best] = t;
            f = dist[k]; dist[k] = dist[best]; dist[best] = f;
            enemy[order[k]].active = 1;
        }
    }

    for (i = 0; i < MAXENEMY; i++) {
        Enemy *e = &enemy[i];
        const Kind *kd = &kind[e->type];
        const Model *m = m_kind[e->type];
        Player *tp;
        float f[3], dx, dz, d, old[3], fr;
        if (e->state == EN_FREE) continue;
        for (k = 0; k < 2; k++) if (e->lock[k] > 0) e->lock[k] -= 1;
        if (e->flash > 0) e->flash -= 1;
        if (!e->active || kd->behave == B_BOSS) continue;       /* the boss room's kinds are moved by as_boss.h */
        if (en_demo && kd->behave != B_PATH) continue;

        if (e->mode == EM_DYING || e->mode == EM_FADE) {        /* the death animation, then fading away */
            const Anim *a = m && (uint32_t)kd->die_anim < m->na ? &m->anim[kd->die_anim] : NULL;
            if (kd->behave == B_PATH && !e->onscreen) { e->state = EN_FREE; continue; }
            if (e->mode == EM_DYING) {
                e->anim_t += kd->anim_step;
                if (!a || e->anim_t >= a->dur) e->mode = EM_FADE;
            } else if ((e->alpha -= 8) <= 0) e->state = EN_FREE;
            continue;
        }
        if (enemy_scale <= 0 || gstate != GS_PLAY) continue;    /* frozen by the option attack */
        e->anim_t += kd->anim_step;
        fr = e->anim_t * 24.0f;                                  /* the frame on the animation's own timeline */
        memcpy(old, e->pos, 12);

        switch (kd->behave) {
        case B_BALL: {
            float q[3] = { e->pos[0], 100 - 32, e->pos[2] };
            int hit = 0;
            en_forward(e, f);
            e->pos[0] += f[0] * e->speed; e->pos[2] += f[2] * e->speed;
            en_wobble(e, 0.5f, 0.5f);
            for (k = 0; k < 2; k++) {
                float c[3] = { pl[k].pos[0] - e->pos[0], PRADIUS - e->pos[1], pl[k].pos[2] - e->pos[2] };
                if (en_player_ok(&pl[k]) && pl[k].inv <= 0 && sqrtf(dot3(c, c)) < 0.5f * PRADIUS) { player_hit(&pl[k], 25); hit = 1; }
            }
            q[0] = e->pos[0]; q[1] = 100 - e->radius; q[2] = e->pos[2];
            if (hit || push_out_of_walls(q, e->radius) || !on_screen(e->pos, 1.5f)) {
                burst(e->pos, 8, 8, 12, 0xFF0000);
                e->state = EN_FREE;
            }
            continue;
        }
        case B_FROG2: {
            /* under the pits: hops about at random where there is no floor above; now and then leaps up and spits an eye */
            float hop = fmodf((float)frame_no * kd->anim_step * 24.0f, 25.0f);
            tp = e->target >= 0 ? &pl[e->target] : NULL;
            if (tp && !en_player_ok(tp)) { tp = NULL; e->target = -1; }
            e->shot_t -= 1;
            if (e->mode == EM_LEAP) {
                e->path_t += 0.050265484f;
                e->pos[1] = 2000.0f * sinf(e->path_t) - 2000.0f;
                if (e->gen > 0 && (e->gen -= 1) <= 0 && tp) {
                    float c[3] = { e->pos[0], 100, e->pos[2] };
                    Enemy *ch = en_new(K_EYE, c, atan2f(tp->pos[0] - e->pos[0], tp->pos[2] - e->pos[2]) * 180.0f / PI);
                    if (ch) { ch->flags |= 2; se_play(0x31); }
                }
                if (e->path_t >= PI) { e->mode = EM_NORMAL; e->pos[1] = -2000; e->anim = 0; }
            } else if (!tp) {
                tp = nearest_player(e->pos, 1); e->target = tp ? (int)(tp - pl) : -1;
            } else if (hop <= 10 || hop >= 18) {
                float c[3] = { tp->pos[0] - e->pos[0], PRADIUS - e->pos[1], tp->pos[2] - e->pos[2] };
                e->yaw = turn_toward(e->yaw, atan2f(c[0], c[2]) * 180.0f / PI, 0.15f);
                e->aim[0] = frand() * 360;
                if (sqrtf(dot3(c, c)) <= 2400 && e->shot_t <= 0 && hop < 4 && en_count(K_EYE) < kind[K_EYE].pool && (int)(frand() * 1000) > 900) {
                    e->mode = EM_LEAP; e->path_t = 0; e->shot_t = 180; e->anim = 1; e->anim_t = 0; e->gen = 25;
                }
            } else {
                e->pos[0] += sinf(RAD(e->aim[0])) * 14; e->pos[2] += cosf(RAD(e->aim[0])) * 14;
                if (over_floor(e->pos)) { e->pos[0] = old[0]; e->pos[2] = old[2]; }
            }
            continue;
        }
        case B_CTPL:                                             /* moved by cats_update */
            break;
        case B_TWB:                                               /* legs on a circle of 128 around its home point */
            if (twist_spit(e)) break;
            dx = e->aim[0] + sinf(RAD(e->path_t)) * 128 - e->pos[0]; dz = e->aim[1] + cosf(RAD(e->path_t)) * 128 - e->pos[2];
            d = sqrtf(dx * dx + dz * dz);
            if (d < 4) { e->path_t = frand() * 360; e->bit_done = 1; }      /* the end of a leg: it may spit now */
            else {
                e->yaw = turn_toward(e->yaw, atan2f(dx, dz) * 180.0f / PI, 0.1f);
                e->pos[0] += dx / d * 2; e->pos[2] += dz / d * 2;
            }
            en_wobble(e, 0.1f, 0.25f);
            break;
        case B_TWC:
        case B_CROW: {
            float l, c, range = kd->behave == B_CROW ? 202.5f : 270.0f, facing = kd->behave == B_CROW ? 0.99f : 0.95f;
            dx = e->pos[0] - avg[0]; dz = e->pos[2] - avg[2];
            if (sqrtf(dx * dx + dz * dz) > 2000) { e->state = EN_FREE; continue; }
            en_forward(e, f);
            if (e->mode == EM_NEWBORN) {                         /* a Twist C walks out along +z for 80 frames */
                e->pos[2] += 1.25f;
                if (fr >= 40) { e->mode = EM_NORMAL; e->anim = 0; e->anim_t = 0; }
                break;
            }
            if (kd->behave == B_TWC && twist_spit(e)) break;
            if (e->mode == EM_BITE) {
                if (kd->behave == B_CROW) {                      /* the bite lands at animation frame 14 */
                    if (fr >= 14 && !e->bit_done) { e->bit_done = 1; en_hit_cone(e, 200, 0.25f, 40); se_play(0x3C); }
                    if (fr >= 23) { e->mode = EM_NORMAL; e->anim = 0; e->anim_t = 0; }
                } else {                                         /* the lunge: 15 per frame in animation frames 20..25 */
                    if (fr >= 20 && fr <= 25) { e->pos[0] += f[0] * 15; e->pos[2] += f[2] * 15; en_hit_cone(e, 180, 0.25f, 30); }
                    if (fr >= 20 && !e->bit_done) { e->bit_done = 1; se_play(0x2F); }
                    if (fr >= 40) { e->mode = EM_NORMAL; e->anim = 0; e->anim_t = 0; }
                }
            } else {
                tp = e->target >= 0 ? &pl[e->target] : NULL;
                if (tp && !en_player_ok(tp)) { tp = NULL; e->target = -1; }
                if (!tp) { tp = nearest_player(e->pos, 1); e->target = tp ? (int)(tp - pl) : -1; }
                else {
                    dx = tp->pos[0] - e->pos[0]; dz = tp->pos[2] - e->pos[2];
                    e->yaw = turn_toward(e->yaw, atan2f(dx, dz) * 180.0f / PI, 0.1f);
                    en_forward(e, f);
                    e->pos[0] += f[0] * 5; e->pos[2] += f[2] * 5;
                    en_wobble(e, 0.1f, 0.25f);
                    l = sqrtf(dx * dx + dz * dz);
                    c = l > 0 ? (dx * f[0] + dz * f[2]) / l : 0;
                    if (l <= range && c > facing) { e->mode = EM_BITE; e->anim = kd->behave == B_CROW ? 1 : 2; e->anim_t = 0; e->bit_done = 0; }
                    else if (kd->behave == B_TWC) e->bit_done = 1;       /* may spit when its timer runs out */
                }
            }
            for (k = 0; k < MAXENEMY; k++) {                     /* pushed out of the other chasers */
                const Enemy *o = &enemy[k];
                float want;
                if (k == i || o->state != EN_ALIVE || o->hp <= 0 || (o->flags & 1) || o->mode == EM_DYING || o->mode == EM_FADE) continue;
                dx = e->pos[0] - o->pos[0]; dz = e->pos[2] - o->pos[2];
                d = sqrtf(dx * dx + dz * dz); want = 0.8f * (e->radius + o->radius);
                if (d < want && d > 0.01f) { e->pos[0] += dx / d * (want - d); e->pos[2] += dz / d * (want - d); }
            }
            en_walls(e, 1.2f * e->radius);
            if (!over_floor(e->pos)) memcpy(e->pos, old, 12);
            break;
        }
        case B_RUN: {
            /* a SpitAB: 60 frames coming out of the floor, then straight at where its player stood; a wall it runs
             * into head-on makes it aim again */
            float q[3];
            dx = e->pos[0] - avg[0]; dz = e->pos[2] - avg[2];
            if (sqrtf(dx * dx + dz * dz) > 2000) { e->state = EN_FREE; continue; }
            if (e->mode == EM_NEWBORN) {
                if (fr >= 30) { e->mode = EM_NORMAL; e->anim = 1; e->anim_t = 0; e->flags &= ~4; e->aim[2] = 1; }
                break;
            }
            if (e->aim[2] == 1 && (tp = nearest_player(e->pos, 1))) {
                e->yaw = atan2f(tp->pos[0] - e->pos[0], tp->pos[2] - e->pos[2]) * 180.0f / PI; e->aim[2] = 0;
            }
            en_forward(e, f);
            e->pos[0] += f[0] * 12; e->pos[2] += f[2] * 12;
            q[0] = e->pos[0]; q[1] = 100 - 64; q[2] = e->pos[2];
            if (push_out_of_walls(q, 64)) {
                float nn[3] = { q[0] - e->pos[0], 0, q[2] - e->pos[2] };
                norm(nn);
                if (f[0] * nn[0] + f[2] * nn[2] < -0.7f) e->aim[2] = 1;
                e->pos[0] = q[0]; e->pos[2] = q[2];
            }
            break;
        }
        case B_SPITB:
            /* hidden until a player is within 640; then it stays up and lobs a shell now and then */
            tp = nearest_player(e->pos, 1);
            d = 1e9f;
            if (tp) { dx = tp->pos[0] - e->pos[0]; dz = tp->pos[2] - e->pos[2]; d = sqrtf(dx * dx + dz * dz); }
            if (e->mode == EM_HIDDEN) {
                if (d <= 640) { e->mode = EM_NEWBORN; e->anim = 2; e->anim_t = 0; }
                continue;
            }
            if (e->mode == EM_NEWBORN) {
                if (fr >= 45) { e->mode = EM_NORMAL; e->anim = 3; e->anim_t = 0; e->flags &= ~4; e->shot_t = 120; }
                break;
            }
            if (e->mode == EM_SHOOT) { if (fr >= 30) { e->mode = EM_NORMAL; e->anim = 3; e->anim_t = 0; } break; }
            if (tp) e->yaw = turn_toward(e->yaw, atan2f(dx, dz) * 180.0f / PI, 0.1f);
            if ((e->shot_t -= 1) <= 0) {
                float a[3] = { e->pos[0], 100, e->pos[2] }, b[3];
                e->shot_t = 180 + frand() * 120;
                if (tp && d <= 960) {
                    b[0] = tp->pos[0]; b[1] = 100; b[2] = tp->pos[2];
                    if (seg_hits_walls(a, b, NULL) < 0)
                        for (k = 0; k < MAXPSHELL; k++)
                            if (!pshell[k].on) {
                                PShell *s = &pshell[k];
                                float y = 100, vy = 20;
                                memset(s, 0, sizeof *s);
                                memcpy(s->pos, a, 12); memcpy(s->target, b, 12);
                                for (s->n = 0; s->n < 400 && (vy > 0 || y > 100); s->n++) { y += vy; vy -= 0.5f; }
                                s->vel[0] = (b[0] - a[0]) / (float)s->n; s->vel[1] = 20; s->vel[2] = (b[2] - a[2]) / (float)s->n;
                                s->on = 1;
                                e->mode = EM_SHOOT; e->anim = 0; e->anim_t = 0;
                                se_play(0x31);
                                break;
                            }
                }
            }
            break;
        case B_CGEN:
            /* a caterpillar comes out when the nearest player is within 1600 and fewer than 4 are about */
            if ((e->shot_t -= 1) <= 0) {
                Player *np = nearest_player(e->pos, 1);
                float c[3];
                e->shot_t = 180 + frand() * 120;
                if (np) { c[0] = np->pos[0] - e->pos[0]; c[1] = PRADIUS - 100; c[2] = np->pos[2] - e->pos[2]; }
                if (np && sqrtf(dot3(c, c)) <= 1600 && en_count(K_CTPL) + 4 <= kind[K_CTPL].pool) {
                    for (k = 0; k < MAXCAT && cat[k].on; k++) ;
                    if (k < MAXCAT) {
                        Cat *ct = &cat[k];
                        int j, ok = 1;
                        memset(ct, 0, sizeof *ct);
                        for (j = 0; j < 4; j++) {
                            Enemy *sg = en_new(K_CTPL, e->pos, e->yaw);
                            if (!sg) { ok = 0; break; }
                            if (j == 0 && difficulty == 3) sg->hp = 3.0f;      /* the first segment keeps its 3 hit points */
                            ct->seg[j] = (int)(sg - enemy);
                        }
                        if (ok) { ct->on = 1; burst(e->pos, 32, 12, 24, kd->color); }
                        else for (j = 0; j < 4; j++) if (enemy[ct->seg[j]].type == K_CTPL && ct->seg[j]) enemy[ct->seg[j]].state = EN_FREE;
                    }
                }
            }
            break;
        case B_NEST:
            /* a Green Human comes out: a try every 240 frames, while on screen, one time in two */
            if ((e->shot_t -= 1) <= 0) {
                e->shot_t = 240;
                if (nearest_player(e->pos, 1) && e->onscreen && (int)(frand() * 1000) > 500 && en_count(K_HGREEN) < kind[K_HGREEN].pool) {
                    Enemy *ch = en_new(K_HGREEN, e->pos, e->yaw);
                    if (ch) {
                        ch->mode = EM_NEWBORN; ch->flags |= 1 | 4; ch->anim = 6; ch->shot_t = 120;
                        burst(e->pos, 16, 9, 18, kd->color);
                        se_play(0x32);
                    }
                }
            }
            break;
        case B_PATH: {
            const Path *p = &path[e->path];
            float a[3], b[3], seg, pt[3];
            if (e->type == K_TWA && twist_spit(e)) break;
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
            if (kd->stage == 0) en_wobble(e, 0.1f, 0.25f);
            break;
        }
        default:
            /* the chasers: gone when more than 2000 from the players */
            dx = e->pos[0] - avg[0]; dz = e->pos[2] - avg[2];
            if (sqrtf(dx * dx + dz * dz) > 2000) { e->state = EN_FREE; continue; }
            tp = e->target >= 0 ? &pl[e->target] : NULL;
            if (tp && !en_player_ok(tp)) { tp = NULL; e->target = -1; }
            en_forward(e, f);
            if (e->gen > 0 && (e->gen -= 1) <= 0) {              /* a birth: the split's child or the spit ball */
                float w = e->radius * (e->type == K_PURPLE ? 0.5f : 1.0f);
                float c[3] = { e->pos[0] + f[0] * w, 100, e->pos[2] + f[2] * w };
                Enemy *ch;
                if (e->type == K_FROG1) {                        /* the eye leaves from the frog, toward its player */
                    c[0] = e->pos[0]; c[2] = e->pos[2];
                    ch = tp ? en_new(K_EYE, c, atan2f(tp->pos[0] - e->pos[0], tp->pos[2] - e->pos[2]) * 180.0f / PI) : NULL;
                } else ch = en_new(e->type == K_PURPLE ? K_PURPLE : K_BALL, c, e->yaw);
                if (ch && e->type == K_PURPLE) {
                    ch->mode = EM_NEWBORN; ch->flags |= 1 | 4; ch->speed = 8; ch->radius = 0; ch->anim = 3;
                    ch->scale[0] = ch->scale[1] = 0.75f; ch->scale[2] = 0.25f;
                    burst(c, 8, 7, 14, kd->color);
                    se_play(0x2F);
                } else if (ch) {
                    ch->flags |= 2;
                    se_play(0x31);
                }
            }
            if (e->mode == EM_NORMAL && !tp) {
                tp = nearest_player(e->pos, 1); e->target = tp ? (int)(tp - pl) : -1;
            } else if (e->mode == EM_NORMAL) {
                float l, turn = kd->behave == B_PURPLE ? 0.1f : 0.15f;
                dx = tp->pos[0] - e->pos[0]; dz = tp->pos[2] - e->pos[2];
                e->yaw = turn_toward(e->yaw, atan2f(dx, dz) * 180.0f / PI, turn);
                en_forward(e, f);
                if (kd->behave == B_PURPLE) {
                    float ahead[3] = { e->pos[0] + f[0] * e->radius * 1.5f, 100, e->pos[2] + f[2] * e->radius * 1.5f };
                    d = sqrtf(dx * dx + dz * dz + (PRADIUS - 100) * (PRADIUS - 100));
                    l = sqrtf(dx * dx + dz * dz);
                    en_wobble(e, 0.1f, 0.25f);
                    e->pos[0] += f[0] * 4; e->pos[2] += f[2] * 4;
                    if ((int)(frand() * 1000) > 990 && d < 640 && en_count(K_PURPLE) < kind[K_PURPLE].pool && seg_hits_walls(e->pos, ahead, NULL) < 0) {
                        e->mode = EM_SPLIT; e->anim = 4; e->anim_t = 0; e->gen = 40;
                    } else if (d <= 3 * PRADIUS && l > 0 && (dx * f[0] + dz * f[2]) / l > 0.99f) {
                        e->mode = EM_BITE; e->anim = 1; e->anim_t = 0; e->bit_done = 0;
                    }
                } else if (kd->behave == B_YELLOW) {
                    d = sqrtf(dx * dx + dz * dz + (PRADIUS - 100) * (PRADIUS - 100));
                    en_wobble(e, 0.1f, 0.25f);
                    e->shot_t -= 1;
                    if (d < 320) { e->pos[0] -= f[0] * 4; e->pos[2] -= f[2] * 4; }
                    else if (d > 512) { e->pos[0] += f[0] * 4; e->pos[2] += f[2] * 4; }
                    else if (e->shot_t <= 0) {
                        float a[3] = { e->pos[0], 100, e->pos[2] }, b[3] = { tp->pos[0], 100, tp->pos[2] };
                        if (seg_hits_walls(a, b, NULL) < 0 && seg_hits_walls(b, a, NULL) < 0) {
                            e->shot_t = 180 + frand() * 120;
                            if (en_count(K_BALL) < kind[K_BALL].pool) { e->mode = EM_SPIT; e->anim = 2; e->anim_t = 0; e->gen = 35; }
                        }
                    }
                } else if (kd->behave == B_FROG) {
                    /* hops: turns on the ground, moves 14 per frame while the hop animation has it in the air */
                    float hop = fmodf((float)frame_no * kd->anim_step * 24.0f, 25.0f);
                    if (hop <= 10 || hop >= 18) e->aim[0] = e->type == K_FROG1 ? e->yaw + (frand() * 2 - 1) * 45 : e->yaw;
                    else {
                        e->yaw = e->aim[1];                       /* no turning in the air */
                        e->pos[0] += sinf(RAD(e->aim[0])) * 14; e->pos[2] += cosf(RAD(e->aim[0])) * 14;
                    }
                    e->aim[1] = e->yaw;
                    dx = tp->pos[0] - e->pos[0]; dz = tp->pos[2] - e->pos[2];
                    d = sqrtf(dx * dx + dz * dz + (PRADIUS - 100) * (PRADIUS - 100));
                    if (e->type == K_FROG1 && d <= 800 && e->shot_t <= 0 && hop < 4 && en_count(K_EYE) < kind[K_EYE].pool && (int)(frand() * 1000) > 900) {
                        e->shot_t = 180; e->mode = EM_SPIT; e->anim = 1; e->anim_t = 0; e->gen = 20;
                    }
                } else {                                         /* a human: lunge when near and facing, else maybe shoot */
                    float c;
                    e->pos[0] += f[0] * e->speed; e->pos[2] += f[2] * e->speed;
                    dx = tp->pos[0] - e->pos[0]; dz = tp->pos[2] - e->pos[2];
                    l = sqrtf(dx * dx + dz * dz);
                    d = sqrtf(dx * dx + dz * dz + (PRADIUS - 100) * (PRADIUS - 100));
                    c = l > 0 ? (dx * f[0] + dz * f[2]) / l : 0;
                    if (d <= 2.5f * PRADIUS) {
                        if (c > 0.99f) { e->mode = EM_BITE; e->anim = 3; e->anim_t = 0; e->bit_done = 0; }
                    } else if (e->shot_t <= 0) {
                        float a[3] = { e->pos[0], 100, e->pos[2] }, b[3] = { tp->pos[0], 100, tp->pos[2] };
                        e->shot_t = 120;
                        if (d <= 960 && (int)(frand() * 1000) > 500 && c > 0.99f && seg_hits_walls(a, b, NULL) < 0 && seg_hits_walls(b, a, NULL) < 0) {
                            e->mode = EM_SHOOT; e->anim = 4; e->anim_t = 0; e->bit_done = 0;
                            e->aim[0] = tp->pos[0]; e->aim[1] = PRADIUS; e->aim[2] = tp->pos[2];
                        }
                    }
                }
            } else if (e->mode == EM_BITE && kd->behave == B_PURPLE) {
                if (fr >= 50 && !e->bit_done) { e->bit_done = 1; en_hit_near(e, 160, 10); se_play(0x2F); }
                if (fr > 40) { e->pos[0] += f[0] * 8; e->pos[2] += f[2] * 8; }
                if (fr >= 96) { e->mode = EM_NORMAL; e->anim = 0; e->anim_t = 0; }
            } else if (e->mode == EM_BITE) {                     /* the humans' lunge: 30 damage in animation frames 10..30 */
                if (fr >= 10 && !e->bit_done) { e->bit_done = 1; se_play(0x32); }
                if (fr > 10 && fr < 30) {
                    en_hit_near(e, 160, 30);
                    e->pos[0] += f[0] * e->speed * 3; e->pos[2] += f[2] * e->speed * 3;
                }
                if (fr >= 41) { e->mode = EM_NORMAL; e->anim = 1; e->anim_t = 0; }
            } else if (e->mode == EM_SHOOT) {                    /* the shot leaves at animation frame 19 */
                if (fr >= 19 && !e->bit_done) {
                    e->bit_done = 1;
                    for (k = 0; k < MAXESHOT; k++)
                        if (!eshot[k].on) {
                            EShot *s = &eshot[k];
                            memset(s, 0, sizeof *s);
                            s->on = 1; s->life = 180; s->speed = 14; s->dmg = 32; s->hitr = 0.5f * PRADIUS + 16; s->target = -1;
                            s->pos[0] = e->pos[0] + f[0] * 90; s->pos[1] = e->aim[1]; s->pos[2] = e->pos[2] + f[2] * 90;
                            s->dir[0] = e->aim[0] - s->pos[0]; s->dir[1] = 0; s->dir[2] = e->aim[2] - s->pos[2];
                            norm(s->dir);
                            break;
                        }
                    se_play(0x31);
                }
                if (fr >= 28) { e->mode = EM_NORMAL; e->anim = 1; e->anim_t = 0; }
            } else if (e->mode == EM_SPLIT) {
                if (fr >= 64) { e->mode = EM_NORMAL; e->anim = 0; e->anim_t = 0; }
            } else if (e->mode == EM_SPIT) {
                if (fr >= (kd->behave == B_FROG ? 25 : 96)) { e->mode = EM_NORMAL; e->anim = 0; e->anim_t = 0; }
            } else if (e->mode == EM_NEWBORN && kd->behave == B_PURPLE) {
                for (k = 0; k < 3; k++) e->scale[k] += (1.0f - e->scale[k]) * 0.04f;
                e->pos[0] += f[0] * e->speed; e->pos[2] += f[2] * e->speed;
                e->radius = 100 * e->scale[0];
                if ((e->speed -= 0.15f) <= 0) {
                    e->scale[0] = e->scale[1] = e->scale[2] = 1; e->speed = 4; e->radius = 100;
                    e->mode = EM_NORMAL; e->anim = 0; e->anim_t = 0; e->flags &= ~(1 | 4);
                }
            } else if (e->mode == EM_NEWBORN) {                  /* a Green Human coming out of its nest */
                if (fr < 16) { e->pos[0] += f[0] * 6; e->pos[2] += f[2] * 6; }
                if (fr >= 28) { e->mode = EM_NORMAL; e->anim = 1; e->anim_t = 0; e->flags &= ~(1 | 4); }
            }
            if (kd->behave == B_HUMAN || kd->behave == B_FROG) e->shot_t -= 1;
            /* pushed out of the other enemies that can be pushed against, and out of walls and doors */
            for (k = 0; k < MAXENEMY; k++) {
                const Enemy *o = &enemy[k];
                float want;
                if (k == i || o->state != EN_ALIVE || o->hp <= 0 || (o->flags & 1) || o->mode == EM_DYING || o->mode == EM_FADE) continue;
                dx = e->pos[0] - o->pos[0]; dz = e->pos[2] - o->pos[2];
                d = sqrtf(dx * dx + dz * dz); want = 0.8f * (e->radius + o->radius);
                if (d < want && d > 0.01f) { e->pos[0] += dx / d * (want - d); e->pos[2] += dz / d * (want - d); }
            }
            en_walls(e, 1.2f * (e->radius > 10 ? e->radius : 10));
            /* the humans never step off the floor */
            if ((kd->behave == B_HUMAN || kd->behave == B_FROG) && !over_floor(e->pos)) memcpy(e->pos, old, 12);
            break;
        }

        /* touching a player: 10 damage (not the newborn slime) */
        if (!en_demo && e->hp > 0 && !(e->mode == EM_NEWBORN && kd->behave == B_PURPLE))
            en_touch(e, kd->behave == B_CTPL || kd->behave == B_CGEN ? 25 : kd->behave == B_RUN ? 34 : 10);
    }
}

/* poses and draws enemy e's model with animation a at time t, sunk into the floor by its fade */
/* Many instances of one model that each move on their own (the stage 5 boss's ten worms) cost a skinning each,
 * every frame; measured on the MiSTer that was 10 ms a frame in that room. Each such instance gets its own
 * vertex buffer and is skinned every other frame, in turns; in between it is drawn as it was, at its new place. */
#define MAXICACHE 16
static struct { Model *m; Vert *out; int ok; } icache[MAXICACHE];

static void icache_reset(void)
{
    int i;
    for (i = 0; i < MAXICACHE; i++) { free(icache[i].out); icache[i].out = NULL; icache[i].m = NULL; icache[i].ok = 0; }
}

static void en_draw_cached(Enemy *e, Model *m, const Anim *a, float t, float y, const float *sc, int slot)
{
    float root[12], cs = cosf(RAD(e->yaw)), sn = sinf(RAD(e->yaw));
    Vert *keep = m->out;
    root[0] = cs * sc[0]; root[1] = 0; root[2] = -sn * sc[0];
    root[3] = 0; root[4] = sc[1]; root[5] = 0;
    root[6] = sn * sc[2]; root[7] = 0; root[8] = cs * sc[2];
    root[9] = e->pos[0]; root[10] = y; root[11] = e->pos[2];
    if (icache[slot].m != m || !icache[slot].out) {
        free(icache[slot].out);
        icache[slot].out = malloc(m->nv * sizeof(Vert));
        memcpy(icache[slot].out, m->out, m->nv * sizeof(Vert));
        icache[slot].m = m; icache[slot].ok = 0;
    }
    m->out = icache[slot].out;
    if (!icache[slot].ok || ((frame_no + slot) & 1) == 0) { m->posed = 0; pose_model(m, root, a, t, NULL, 0); icache[slot].ok = 1; }
    else memcpy(m->root, root, sizeof m->root);
    draw_model(m);
    m->out = keep; m->posed = 0;
}

static void en_draw_one(Enemy *e, Model *m, const Anim *a, float t, float y, const float *sc)
{
    float root[12], cs = cosf(RAD(e->yaw)), sn = sinf(RAD(e->yaw));
    root[0] = cs * sc[0]; root[1] = 0; root[2] = -sn * sc[0];
    root[3] = 0; root[4] = sc[1]; root[5] = 0;
    root[6] = sn * sc[2]; root[7] = 0; root[8] = cs * sc[2];
    root[9] = e->pos[0]; root[10] = y; root[11] = e->pos[2];
    pose_model(m, root, a, t, NULL, 0);
    draw_model(m);
}

static void enemies_draw(void)
{
    int i;
    for (i = 0; i < MAXENEMY; i++) {
        Enemy *e = &enemy[i];
        const Kind *kd = &kind[e->type];
        Model *m;
        const Anim *a;
        float t, fade, sc[3];
        if (e->state == EN_FREE || !e->active || kd->behave == B_BOSS || !(m = m_kind[e->type]) || !on_screen(e->pos, 0.3f)) continue;
        if (kd->behave == B_FROG2 && e->pos[1] < -1200) continue;    /* deep under its pit: out of sight */
        if (e->mode == EM_HIDDEN) continue;
        if (e->flash > 0 && ((int)e->flash & 2) && e->mode != EM_DYING) continue;
        a = m->na ? &m->anim[(uint32_t)e->anim < m->na ? e->anim : 0] : NULL;
        /* the walk animation runs on one clock for all of a kind: they share a pose, which is skinned once */
        t = a ? ((e->anim == kd->walk_anim) ? fmodf((float)frame_no * kd->anim_step, a->dur > 0 ? a->dur : 1) : (e->anim_t < 0 ? 0 : e->anim_t < a->dur ? e->anim_t : a->dur)) : 0;
        if (e->mode == EM_FADE && a && kd->behave != B_NEST) t = a->dur;
        fade = e->mode == EM_FADE ? e->alpha / 255.0f : 1.0f;      /* the fade is shown as sinking into the floor */
        sc[0] = e->scale[0] * e->wob[0] * (0.4f + 0.6f * fade);
        sc[1] = e->scale[1] * e->wob[1] * fade;
        sc[2] = e->scale[2] * e->wob[2] * (0.4f + 0.6f * fade);
        if (m->nmd && !no_morph) {                                 /* the nest pulses: its morph animation, 2.5 s */
            model_morph(m, morph_at(m, fmodf((float)frame_no / 48.0f, morph_len(m) > 0 ? morph_len(m) : 1), 1));
        } else if (kd->behave == B_NEST) {
            float pulse = 1.0f + 0.06f * sinf((float)frame_no * (2 * PI / 150.0f) + (float)i);
            sc[0] *= pulse; sc[2] *= pulse; sc[1] *= 2.0f - pulse;
        }
        en_draw_one(e, m, a, t, kd->behave == B_BALL ? 100.0f : kd->behave == B_FROG2 ? e->pos[1] : kd->behave == B_CROW ? 136.0f * sc[1] : 0.0f, sc);
    }
}

/* the enemies' shots, drawn with the other lights */
static void eshots_draw(void)
{
    int i;
    for (i = 0; i < MAXESHOT; i++)
        if (eshot[i].on) {
            if (fx_tex && eshot[i].dash) {
                float hd[3] = { eshot[i].pos[0] + eshot[i].dir[0] * 256, eshot[i].pos[1] + eshot[i].dir[1] * 256, eshot[i].pos[2] + eshot[i].dir[2] * 256 };
                vfx_dash(hd, eshot[i].pos, 32, eshot[i].rgb);
            } else
            if (fx_tex) vfx_enemy_shot(eshot[i].pos, eshot[i].dir, eshot[i].speed, eshot[i].rgb ? eshot[i].rgb : 0xC040FF, eshot[i].rgb ? eshot[i].alpha : 255);
            else { spark(eshot[i].pos, 60, 0xC040FFC0); spark(eshot[i].pos, 26, 0xFFE0FFFF); }
        }
    for (i = 0; i < MAXPSHELL; i++)
        if (pshell[i].on) {
            float g[3] = { pshell[i].target[0], 0, pshell[i].target[2] };
            spark(pshell[i].pos, 60, 0xC0FF40C0); spark(pshell[i].pos, 26, 0xFFFFFFFF);
            disc(g, 4, 130, (frame_no & 4) ? 0xFF303050 : 0xFF303028);           /* where it will land */
        }
}

/* Alien Syndrome on the Pinedra GPU core: the demos (docs/logic_demos.md). Part of as_view.c.
 *
 * A demo is a row of camera shots (a base placement and one node of keys each, 1/48 s of animation per frame)
 * and, in the boss rooms, a model of the boss that performs at the room's middle:
 *   1  stage start: two of the four fixed shots by chance, then shots 4 and 5; cuts at 90, 180, 270
 *   2  the boss comes: shots 0-3 one after another, model 0
 *   3  the boss is beaten: shots 4-7, model 1, then 420 frames more (the model sinks in stages 1, 2 and 5)
 * Start skips a demo here (the game lets only the scenes between the stages be skipped).
 *
 * Not from the game: the dissolves between shots (hard cuts here), most of the scripts' effects (only bursts
 * while the boss dies), the players' own start animation, the bars' height.
 */
typedef struct { float base[12], dur; uint32_t nk; Key *k; } DCam;
typedef struct { uint32_t n; DCam *c; } DCams;
static DCams dc_stage, dc_boss;
static Model *dm_boss[2];
static int demo, demo_shot, demo_nshot, demo_list[4], demo3_played, no_demo, demo_dead_wait;
static float demo_t, demo_shot_t0, demo_cut[4], demo_end_t, demo_sink, demo_eye[3], demo_look[3];
static float view_up[3] = { 0, 1, 0 };
static void scene_step(void);
static void scene_view(float *cam, float *look_at);
static void scene_draw(void);
static void scene_hud(void);

static void cams_free(DCams *d)
{
    uint32_t i;
    for (i = 0; i < d->n; i++) free(d->c[i].k);
    free(d->c);
    d->c = NULL; d->n = 0;
}

static void cams_load(DCams *d, const char *fmt, int n)
{
    char name[48], magic[4];
    FILE *f;
    uint32_t i;
    cams_free(d);
    snprintf(name, sizeof name, fmt, n);
    if (!(f = data_open(name, 0))) return;
    if (fread(magic, 1, 4, f) == 4 && !memcmp(magic, "ASD1", 4) && fread(&d->n, 4, 1, f) == 1 && d->n <= 64) {
        d->c = calloc(d->n ? d->n : 1, sizeof(DCam));
        for (i = 0; i < d->n; i++) {
            DCam *c = &d->c[i];
            if (fread(c->base, 4, 12, f) != 12 || fread(&c->dur, 4, 1, f) != 1 || fread(&c->nk, 4, 1, f) != 1 || c->nk == 0 || c->nk > 100000) { d->n = i; break; }
            c->k = malloc(c->nk * sizeof(Key));
            if (fread(c->k, sizeof(Key), c->nk, f) != c->nk) { free(c->k); d->n = i; break; }
        }
    } else d->n = 0;
    fclose(f);
}

static void demo_load_stage(void) { cams_load(&dc_stage, "rdemo%d.bin", stage); }

static void demo_load_boss(void)
{
    char name[32];
    int k;
    cams_load(&dc_boss, "bdemo%d.bin", stage);
    for (k = 0; k < 2; k++) {
        if (dm_boss[k]) { free_model(dm_boss[k]); dm_boss[k] = NULL; }
        snprintf(name, sizeof name, "bdemo%d_%d.bin", stage, k);
        dm_boss[k] = load_model(name, 0);
    }
    demo3_played = 0; demo_dead_wait = 0;
}

static const DCam *demo_camera(void)
{
    const DCams *d = demo == 1 ? &dc_stage : &dc_boss;
    int n = demo_list[demo_shot];
    return (uint32_t)n < d->n ? &d->c[n] : NULL;
}

static void demo_end(void)
{
    int was = demo;
    demo = 0;
    fov_half_deg = 20.0f;
    view_up[0] = 0; view_up[1] = 1; view_up[2] = 0;
    if (was == 1) music_track(stage_track(0));
    else if (was == 2) music_track(stage_track(1));
    else if (was == 3) { gstate = GS_CLEAR; gstate_t = 0; music_track(103); }
    fade = 0.5f;
}

/* Starts demo 1, 2 or 3 if its data is there; returns whether it did. */
static int demo_start(int kind)
{
    const DCams *d = kind == 1 ? &dc_stage : &dc_boss;
    int i;
    if (no_demo) return 0;
    if (kind == 1) {
        if (d->n < 6) return 0;
        demo_list[0] = rand() & 3;
        demo_list[1] = (demo_list[0] + 1 + rand() % 3) & 3;
        demo_list[2] = 4; demo_list[3] = 5;
        for (i = 0; i < 4; i++) demo_cut[i] = (float)i * 90;
        demo_end_t = 270 + d->c[5].dur * 48;
        music_track(102);
    } else {
        int first = kind == 2 ? 0 : 4;
        float t = 0;
        if (d->n < 8 || !dm_boss[kind - 2]) return 0;
        for (i = 0; i < 4; i++) { demo_list[i] = first + i; demo_cut[i] = t; t += d->c[first + i].dur * 48; }
        demo_end_t = t + (kind == 3 ? 420 : 0);
        if (kind == 2) music_track(107);
    }
    demo = kind; demo_t = 0; demo_shot = 0; demo_nshot = 4; demo_shot_t0 = 0; demo_sink = 0;
    fov_half_deg = 20.56f;                      /* the game's view window 0.5 at 4:3 */
    memset(shot, 0, sizeof shot);
    return 1;
}

static void demo_step(void)
{
    static const float mid[3] = { 0, 200, 0 };
    int i;
    if (demo >= 4) { scene_step(); return; }
    demo_t += 1;
    if (demo_t > 30 && ((pad[0].start && !pad_prev[0].start) || (pad[1].start && !pad_prev[1].start))) { demo_end(); return; }
    while (demo_shot + 1 < demo_nshot && demo_t >= demo_cut[demo_shot + 1]) demo_shot++;
    if (fade > 0 && (fade -= 0.05f) < 0) fade = 0;
    if (demo == 3) {
        int every = 0;
        float last = demo_cut[3] + (dc_boss.n > 7 ? dc_boss.c[7].dur * 48 : 0);
        if (demo_t >= last) {                   /* the 420 frames after the shots */
            if (stage == 0 || stage == 1 || stage == 4) demo_sink += 1;
            if (demo_t == last) { se_play(0x3F); burst(mid, 40, 20, 50, 0xFF2020); shake = 30; }
        }
        if (stage == 0) every = demo_t >= 140 && demo_t <= 480;
        else if (stage == 1) every = demo_t <= 400;
        else if (stage == 4) every = demo_t >= 110 && demo_t <= 390;
        else every = demo_t >= last && demo_t < last + 200;
        if (every && ((int)demo_t % 20) == 0) {
            float p[3] = { mid[0] + (frand() - 0.5f) * 300, mid[1] + (frand() - 0.5f) * 200 - demo_sink, mid[2] + (frand() - 0.5f) * 300 };
            burst(p, 24, 14, 30, 0x800000);
            shake = 12;
            se_play(0x2C);
        }
    }
    for (i = 0; i < MAXFX; i++)
        if (fx[i].life > 0) {
            fx[i].life -= 1;
            fx[i].pos[0] += fx[i].vel[0]; fx[i].pos[1] += fx[i].vel[1]; fx[i].pos[2] += fx[i].vel[2];
            if (fx[i].kind == 0) fx[i].vel[1] -= 0.4f;
        }
    if (demo_t >= demo_end_t) demo_end();
}

/* a camera at time t (seconds): where it is and a point it looks at; sets the up direction for look() */
static void cam_eval(const DCam *c, float t, float *cam, float *look_at)
{
    Anim a;
    uint32_t nk = c->nk;
    Key *keys = c->k;
    float local[12], m[12];
    memset(&a, 0, sizeof a);
    a.n = 1; a.nkeys = &nk; a.keys = &keys; a.dur = c->dur;
    if (t > c->dur) t = c->dur;                 /* a shot holds its last frame */
    sample_key(&a, 0, t, local);
    mat_mul(m, local, c->base);
    cam[0] = m[9]; cam[1] = m[10]; cam[2] = m[11];
    look_at[0] = cam[0] + m[6] * 1000; look_at[1] = cam[1] + m[7] * 1000; look_at[2] = cam[2] + m[8] * 1000;
    view_up[0] = m[3]; view_up[1] = m[4]; view_up[2] = m[5];
}

/* the demo's camera for this frame */
static void demo_view(float *cam, float *look_at)
{
    const DCam *c;
    if (demo >= 4) { scene_view(cam, look_at); return; }
    if (!(c = demo_camera())) return;
    cam_eval(c, (demo_t - demo_cut[demo_shot]) / 48.0f, cam, look_at);
    if (shake > 0) { cam[1] += sinf(demo_t * 2.1f) * shake * 0.5f; shake -= 1; }
    memcpy(demo_eye, cam, 12); memcpy(demo_look, look_at, 12);
}

/* the boss's demo model, at the room's middle */
static void demo_draw(void)
{
    Model *m = demo >= 2 ? dm_boss[demo - 2] : NULL;
    float root[12] = { 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0 }, t = demo_t / 48.0f;
    const Anim *a;
    if (!m) return;
    root[10] = -demo_sink;
    a = m->na ? &m->anim[0] : NULL;
    model_morph_time(m, t, 0);
    pose_model(m, root, a, a ? (t < a->dur ? t : a->dur) : 0, NULL, 0);
    draw_model(m);
}

static void demo_bars(void)
{
    if (demo >= 4) { scene_hud(); return; }
    rect(0, 0, 640, 56, 0x000000FF);
    rect(0, 424, 640, 56, 0x000000FF);
}

static int boss_is_dead(void)
{
    switch (stage) {
    case 0: return b_dead;
    case 1: return b1_dead;
    case 2: return b2_dead;
    case 3: return b3_dead;
    case 4: return b4_dead;
    case 5: return b5_dead;
    default: return b6_dead;
    }
}

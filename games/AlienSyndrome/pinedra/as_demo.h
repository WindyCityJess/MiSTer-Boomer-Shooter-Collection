/* Alien Syndrome on the Pinedra GPU core: the demos (docs/logic_demos.md). Part of as_view.c.
 *
 * A demo is a row of camera shots (a base placement and one node of keys each, 1/48 s of animation per frame)
 * and, in the boss rooms, a model of the boss that performs at the room's middle:
 *   1  stage start: two of the four fixed shots by chance, then shots 4 and 5; cuts at 90, 180, 270
 *   2  the boss comes: shots 0-3 one after another, model 0
 *   3  the boss is beaten: shots 4-7, model 1, then 420 frames more (the model sinks in stages 1, 2 and 5)
 * As in the game these three cannot be skipped. The cuts of the stage start and the way back to the game are
 * dissolves: the last picture is kept as a texture and laid over the new ones while it fades (when the GL
 * library can copy the screen; hard cuts otherwise). The scripts' extra records are in devent[].
 *
 * The bursts, the blood jet and the boss death of stages 3, 4, 6 and 7 follow the game's effect code (as_vfx.h).
 * Not from the game: the players' own start animation; the boss's shadow is a plain disc; stage 6's slime
 * strands are rows of glow.
 */
typedef struct { float base[12], dur; uint32_t nk; Key *k; } DCam;
typedef struct { uint32_t n; DCam *c; } DCams;
static DCams dc_stage, dc_boss;
static Model *dm_boss[2];
static int demo, demo_shot, demo_nshot, demo_list[4], demo3_played, no_demo, demo_dead_wait;
static float demo_t, demo_shot_t0, demo_cut[4], demo_end_t, demo_sink, demo_eye[3], demo_look[3];
static float view_up[3] = { 0, 1, 0 };
static float demo_rate = 1, demo_blink, demo_blink_n = 1, demo3_last = 1e9f, demo_lead;
static int demo_hum, demo_hum_vol;      /* the death rumble's voice and its volume */
#define DEMO1_LEAD 70.0f                /* frames of black before the stage start's first shot */
#define DEMO3_RAYS 30.0f                /* boss death of stages 3, 4, 6, 7: frames of rays before the flash, the smoke and the blood (0x129380) */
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
        /* (the stage 6 boss's sac is dark in the entry demo: that model file carries no effect, see as_matfx.h) */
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
    fov_half_deg = game_fov;
    view_up[0] = 0; view_up[1] = 1; view_up[2] = 0;
    if (was == 1) {
        music_fade(30, 0);                          /* the jingle goes over 30 frames; the stage's music follows when the intro flag ends (logic_step) */
        intro_t = 1; intro_hud_t = 130 - DEMO1_LEAD;    /* the HUD comes 592 frames after the start, as before */
    }
    else if (was == 2) {
        /* the game camera starts the fight from its reset distance (it had run out to its limit while the
           demo's own cameras were on screen; the original stands at about 2,400 a second into the fight) */
        music_track_after(stage_track(1), 15, MUS_WAIT_BOSS);     /* the boss music comes up over 15 frames (hdAsSoundFade at 0x144DC8), after the drive's time */
        cam_dist = 1800; cam_timer = 0;
    }
    else if (was == 3) { se_stop(&demo_hum); gstate = GS_CLEAR; gstate_t = 0; music_track_in(103, 5); }     /* the result's jingle over 5 frames (0x144F1C) */
    fade = 0.5f;
}

/* Starts demo 1, 2 or 3 if its data is there; returns whether it did. */
static int demo_start(int kind)
{
    const DCams *d = kind == 1 ? &dc_stage : &dc_boss;
    int i;
    if (no_demo) return 0;
    for (i = 0; i < 2; i++) { if (flame_snd[i] > 0) se_stop(&flame_snd[i]); flame_snd[i] = 0; }     /* a flame stream's loop ends with the play */
    if (alarm_on) { se_stop(&alarm_snd); alarm_on = 0; }   /* and so does the clock's siren (msg_update starts it again) */
    /* a boss's death demo starts on a clean floor: the blood marks of the fight are gone (the original's stage 4,
       picture s4k_240; the port's pictures showed red splashes around the boss) */
    if (kind == 3) vfx_reset();                 /* (the blood in the air too: it would land as new marks) */
    if (kind == 1) {
        if (d->n < 6) return 0;
        demo_list[0] = rand() & 3;
        demo_list[1] = (demo_list[0] + 1 + rand() % 3) & 3;
        demo_list[2] = 4; demo_list[3] = 5;
        /* measured in the original (stage 2, by pictures at exact frames): the screen stays black for the first
           70 frames of the intro flag, then the shots run: cuts at 160, 250, 340, the last shot ends at 532 */
        for (i = 0; i < 4; i++) demo_cut[i] = DEMO1_LEAD + (float)i * 90;
        demo_end_t = DEMO1_LEAD + 270 + d->c[5].dur * 48;
        /* the jingle JGL02 starts 80 frames into the demo (demo_step): in a recording of the original's sound its
           first sample lies 0.33 s after the demo's frame 60 (the game asks for the stream at about frame 36 and
           brings it up at 66); silence until then */
        music_fade(0, 0);
        pl[0].legs = 40; pl[0].anim_t = 0;          /* kneeling at the time bomb */
    } else {
        int first = kind == 2 ? 0 : 4;
        float t = 0;
        if (d->n < 8 || !dm_boss[kind - 2]) return 0;
        /* the last stage starts in its boss room: the original shows black for about 40 frames and fades in
           before the entry demo's first shot (its cuts come 45 frames later than the shots' lengths give, and
           its flag stays up 569 frames against 512 of shots; pictures s7b_d0..d60) */
        demo_lead = (kind == 2 && boss_only) ? 45.0f : 0.0f;
        t = demo_lead;
        for (i = 0; i < 4; i++) { demo_list[i] = first + i; demo_cut[i] = t; t += d->c[first + i].dur * 48; }
        demo_end_t = t + (kind == 3 ? 420 : 0);
        if (kind == 2) music_track_in(107, 10);     /* the entry's jingle over 10 frames (0x2A1A9C) */
        if (kind == 3) music_fade(30, 0);           /* the boss music goes over 30 frames as the death demo starts (0x144EE4) */
    }
    if (kind == 1) demo_lead = DEMO1_LEAD;
    demo = kind; demo_t = 0; demo_shot = 0; demo_nshot = 4; demo_shot_t0 = 0; demo_sink = 0;
    demo_rate = 1; demo_blink = 0;
    fov_half_deg = 20.56f;                      /* the game's view window 0.5 at 4:3 */
    memset(shot, 0, sizeof shot);
    return 1;
}

/* The scripts' extra records (docs/logic_demos.md 4.6), as far as the port plays them: at frame t of demo d of a
 * stage: 1 the last picture laid over the new ones, from a/255 to nothing over b frames; 2 the camera shakes,
 * strength a/100, for b frames; 3 sound a; 4 a burst at the model, b sparks; 5 the screen goes black over a
 * frames and comes back; 6 half speed from here on; 7 the gray "big burst" at the model's node b, alpha a (its other
 * numbers by the stage: demo_step); 8 the blood burst at the model, size a / 10; 9 the same jet in gray (96, 96, 96,
 * 160), blended (stage 3's entry: the game makes its blood burst there and then overwrites its color and blend). */
/* A sound (kind 3) is given as the game asks for it: a = id + 256 * volume, b = pitch (docs/logic_demos.md 4.6;
 * stage 1's 0x32 at volume 0x1000 and pitch 0x8F8 is also in the original's sound log). The "big burst" (kind 7)
 * has its own sound, 0x2C at volume 0x1FFF and pitch 0x18C, and each "burst" of the death demos 0x2C at pitch 0xC4
 * (both in the log of the stage 1 boss's death): a deep rumble, not the plain explosion the port played. */
#define DSND(id, vol) ((id) + 256 * (vol))
typedef struct { int stage, d; float t; int kind, a, b; } DEvent;
static const DEvent devent[] = {
    { 0, 2, 158, 1, 220, 100 }, { 0, 2, 158, 3, DSND(0x32, 0x1000), 0x8F8 }, { 0, 2, 158, 2, 50, 120 },
    { 0, 3, 120, 7, 160, 0x1A }, { 0, 3, 120, 2, 70, 180 },
    { 1, 3, 1, 3, DSND(0x24, 0x1FFF), 0x80 },
    { 2, 2, 88, 9, 15, 0 }, { 2, 2, 88, 7, 160, 0 }, { 2, 2, 88, 1, 220, 120 }, { 2, 2, 88, 2, 70, 120 },
    { 2, 3, 70, 7, 160, 0 }, { 2, 3, 70, 2, 50, 120 },
    { 3, 2, 212, 5, 10, 0 },
    { 4, 2, 90, 8, 16, 90 }, { 4, 2, 90, 3, DSND(0x29, 0x1FFF), 0x63C }, { 4, 2, 90, 3, DSND(0x31, 0x1000), 0x800 },
    { 4, 2, 255, 1, 210, 100 }, { 4, 2, 255, 3, DSND(0x32, 0x1000), 0x8F8 }, { 4, 2, 255, 2, 50, 120 },
    { 4, 2, 420, 8, 16, 90 }, { 4, 2, 420, 3, DSND(0x29, 0x1FFF), 0x63C }, { 4, 2, 420, 3, DSND(0x31, 0x1000), 0x800 },
    { 4, 3, 90, 3, DSND(0x32, 0x1FFF), 0x200 }, { 4, 3, 480, 8, 16, 260 }, { 4, 3, 480, 3, DSND(0x29, 0x1FFF), 0x63C },
    { 4, 3, 480, 3, DSND(0x31, 0x1000), 0x800 }, { 4, 3, 480, 6, 0, 0 },
    { 5, 2, 87, 2, 200, 30 }, { 5, 2, 87, 3, DSND(0x1F, 0x1FFF), 0x400 }, { 5, 2, 87, 7, 128, 0 },
};

/* where a node of the running boss demo's model is (as it was last posed); the room's middle if there is none */
static void demo_node(int n, float *o)
{
    const Model *bm = (demo == 2 || demo == 3) ? dm_boss[demo - 2] : NULL;
    o[0] = 0; o[1] = 200; o[2] = 0;
    if (bm && n >= 0 && (uint32_t)n < bm->nb) { o[0] = bm->world[n][9]; o[1] = bm->world[n][10]; o[2] = bm->world[n][11]; }
}

static void demo_step(void)
{
    static const float mid[3] = { 0, 200, 0 };
    float prev = demo_t;
    int i;
    if (demo >= 4) { scene_step(); return; }
    vfx_lfx = vfx_light_fx && demo == 3;        /* a death demo's effects are made lighter on the MiSTer (as_vfx.h) */
    demo_t += demo_rate;
#define AT(x) (prev < (x) && demo_t >= (x))
    if (demo == 1 && AT(80)) music_track_in(102, 30);    /* the stage start's jingle (see demo_start), over 30 frames (0x29FE18) */
    while (demo_shot + 1 < demo_nshot && demo_t >= demo_cut[demo_shot + 1]) demo_shot++;
    if (demo_t < demo_lead - (demo == 2 ? 15 : 0)) fade = 1;    /* the black lead-in (stage start; the last stage's boss entry, which fades in before its first shot runs) */
    else if (fade > 0 && demo_blink <= 0 && (fade -= 0.1f) < 0) fade = 0;      /* the game's fade-ins are 10 frames (FadeIn 0x143370 with 10.0) */
    if (demo_blink > 0) {                       /* black over n frames, then back */
        demo_blink -= 1;
        fade = demo_blink > demo_blink_n ? 1.0f - (demo_blink - demo_blink_n) / demo_blink_n : demo_blink / demo_blink_n;
    }
    if (demo == 1)                              /* each cut of the stage start is a dissolve of 40 frames */
        for (i = 1; i < 4; i++) { if (AT(demo_cut[i] - 1)) grab_request = 1; if (AT(demo_cut[i])) dissolve(1.0f, 40); }
    for (i = 0; i < (int)(sizeof devent / sizeof devent[0]); i++) {
        const DEvent *e = &devent[i];
        if (e->stage != stage || e->d != demo) continue;
        /* the overlay is the picture before, laid over every new one while it lasts: a trail behind what moves
           (seen in the original; a single held picture gave a double image instead) */
        if (e->kind == 1 && AT(e->t - 1)) grab_request = 1;
        if (e->kind == 1 && demo_t >= e->t && demo_t < e->t + (float)e->b) grab_late = 1;
        if (!AT(e->t)) continue;
        switch (e->kind) {
        case 1: dissolve((float)e->a / 255.0f, (float)e->b); break;
        case 2: shake = (float)e->a * 0.01f * (float)e->b * 0.5f; rumble(e->a * 2, (float)e->b); break;
        case 3: se_play_ex(e->a & 255, e->a >> 8, e->b); break;
        case 4: if (fx_tex) vfx_demo_burst(mid); else burst(mid, e->b, 22, 50, 0x802020); break;
        case 9: { float bp[3]; demo_node(0, bp); if (fx_tex) vfx_demo_jet(bp, (float)e->a * 0.1f, 0x606060, 160, 0); break; }
        case 5: demo_blink = 2.0f * (float)e->a; demo_blink_n = (float)e->a; break;
        case 7: {                               /* the gray "big burst" at the model's node b, alpha a, with its rumble */
            float bp[3];
            demo_node(e->b, bp);
            if (!fx_tex) burst(bp, 48, 22, 50, 0x606060);
            else if (stage == 5) vfx_demo_bigburst2(bp, e->a, 32, 320, 110, 120, 3, 2.0f);
            else vfx_demo_bigburst2(bp, e->a, 64, 256, 150, 180, 2, stage == 2 && demo == 2 ? 1.5f : 1.0f);
            se_play_ex(0x2C, 0x1FFF, 0x18C);
            break;
        }
        case 8: {                               /* the blood burst, size a / 10: at the demo model's node 1 (0x2A28A0) */
            const Model *bm = dm_boss[demo - 2];
            float bp[3] = { mid[0], mid[1], mid[2] };
            if (bm && bm->nb > 1) { bp[0] = bm->world[1][9]; bp[2] = bm->world[1][11]; }
            if (fx_tex) vfx_demo_blood(bp, (float)e->a * 0.1f); else burst(bp, 32, 22, 50, 0xFF2020);
            break;
        }
        default:
            /* half speed from here on; the demo still ends after the same number of real frames (the original's
               stage 5 death demo holds its flag for 771 frames: 320 of shots + 420 + the usual few; with the
               hold stretched by the slow motion the port's ran 1000) */
            demo_rate = 0.5f;
            demo_end_t = demo_t + (demo_end_t - demo_t) * 0.5f;
            break;
        }
    }
    if (demo == 3) {
        int every = 0;
        float last = demo_cut[3] + (dc_boss.n > 7 ? dc_boss.c[7].dur * 48 : 0);
        const float b6d[3] = { 0, stage == 2 ? 160.0f : 256.0f, 0 };       /* the boss death effect's point: 256 over the model's place (160 in stage 3) */
        demo3_last = last;
        /* stages 1, 2 and 5: the blood fountain on the boss and its sound run from the demo's first frame (the
           game starts VFXND_Death00 there and tells it to finish when the shots are over; in the original's
           stage 2 the red cloud fills the pictures from frame 60 on, thins from about 360 and is gone by 480;
           the port used to start it only after the shots) */
        if (AT(1) && (stage == 0 || stage == 1 || stage == 4)) {
            /* the death rumble: sound 0x3F at volume 0x717 and pitch 0x13E8, a looping sample whose handle the game
               keeps; while the model sinks the volume falls by 8 a frame and at 0 it is stopped (the original's
               stage 1 log: started at the demo's first frame, stopped 419 frames in = 192 of shots + 0x717 / 8) */
            demo_hum = se_loop_ex(0x3F, 0x717, 0x13E8); demo_hum_vol = 0x717;
            if (fx_tex) vfx_fountain_boss(mid, last); else burst(mid, 40, 20, 50, 0xFF2020);     /* (no new pieces after the shots: the game tells the effect to finish there) */
        }
        if (demo_t >= last) {                   /* the 420 frames after the shots */
            if (stage == 0 || stage == 1 || stage == 4) {
                demo_sink += demo_rate;
                if (demo_hum_vol > 0 && (demo_hum_vol -= 8) <= 0) se_stop(&demo_hum); else se_volume(demo_hum, demo_hum_vol);
            }
            if (AT(last)) {
                /* the other stages: the rays of the game's boss death and a short white flash; its sounds (the
                   original's stage 7 log): 0x23 at volume 0x1FFF and pitch 0x200 with the rays, 30 frames later
                   0x29 and 0x2B at pitch 0x400, and none with the smoke bursts. The effect shakes no camera
                   (0x129380 only asks for 60 frames of pad vibration at the burst). */
                if (stage == 0 || stage == 1 || stage == 4) shake = 30;
                else {
                    if (fx_tex) vfx_boss_death(b6d, 2.0f); else burst(mid, 40, 20, 50, 0xFF2020);
                    se_play_ex(0x23, 0x1FFF, 0x200);
                }
            }
            if (AT(last + 30) && !(stage == 0 || stage == 1 || stage == 4)) { se_play_ex(0x29, 0x1FFF, 0x400); se_play_ex(0x2B, 0x1FFF, 0x400); }
            /* In the original's stage 4 the boss still stands among the rays 16 frames after the shots (picture
               s4k_240) and the picture is white by 96 (stage 3, s3k_240): the flash, the model's going and the
               smoke come DEMO3_RAYS frames after the rays begin (their life) */
            if (AT(last + DEMO3_RAYS) && !(stage == 0 || stage == 1 || stage == 4)) {
                flash_white(1.0f, 4);
                if (fx_tex) vfx_boss_death_burst(b6d, 2.0f);        /* the four smoke bursts and the sixteen blood jets, once */
                rumble(254, 60);
            }
        }
        if (stage == 0) every = demo_t >= 140 && demo_t <= 480;
        else if (stage == 1) every = demo_t <= 400;
        else if (stage == 4) every = demo_t >= 110 && demo_t <= 390;
        if (every && (int)(demo_t / 20) != (int)(prev / 20)) {         /* the "burst" at the model's node 1 (0x2A0EA0) */
            float p[3];
            demo_node(1, p);
            if (!fx_tex) burst(p, 24, 14, 30, 0x800000); else vfx_demo_burst(p);
            shake = 12; rumble(140, 10);
            se_play_ex(0x2C, 0x1FFF, 0xC4);     /* each "burst": a deep rumble */
        }
    }
    for (i = 0; i < MAXFX; i++)
        if (fx[i].life > 0) {
            fx[i].life -= 1;
            fx[i].pos[0] += fx[i].vel[0]; fx[i].pos[1] += fx[i].vel[1]; fx[i].pos[2] += fx[i].vel[2];
            if (fx[i].kind == 0) fx[i].vel[1] -= 0.4f;
        }
    /* (in a demo's slow motion the game's effects run at half speed too: they are stepped every other frame) */
    if (demo_rate >= 1 || (frame_no & 1)) vfx_update();
    if (white_a > 0 && (white_a -= white_step) < 0) white_a = 0;     /* a flash fades here too: the game stands still */
    if (AT(demo_end_t - 1)) grab_request = 1;   /* the way out is a dissolve too */
    if (demo_t >= demo_end_t) { demo_end(); dissolve(1.0f, 30); }
    vfx_lfx = 0;
#undef AT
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
    float root[12] = { 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0 }, t = (demo == 2 && demo_t > demo_lead ? demo_t - demo_lead : demo == 2 ? 0 : demo_t) / 48.0f;
    const Anim *a;
    if (!m) return;
    /* stages 3, 4, 6, 7: the game's boss death effect hides the model when the shots are over (the original's
       stage 3 room is empty at frame 480 of the demo, picture s3k_480; the port kept the boss standing) */
    if (demo == 3 && !(stage == 0 || stage == 1 || stage == 4) && demo_t >= demo3_last + DEMO3_RAYS) return;
    root[10] = -demo_sink;
    a = m->na ? &m->anim[0] : NULL;
    model_morph_time(m, t, 0);
    pose_model(m, root, a, a ? (t < a->dur ? t : a->dur) : 0, NULL, 0);
    matfx_time = t;                             /* its UV animation on the demo's clock (as_matfx.h) */
    draw_model(m);
    matfx_time = -1.0f;
}

/* The effect strands of two boss scenes, drawn with the other lights: the stage 3 boss's two trails (on the
 * nodes 100 and 200, until frame 230) and the stage 6 boss's three threads of slime, which hang from node 0x2F
 * from frame 150 on. Their look here is the port's: rows of the game's glow. */
static void demo_strands(void)
{
    static const float off[3][3] = { { 20, 0, 10 }, { 10, 0, 0 }, { 20, 0, -10 } };
    Model *m = dm_boss[0];
    int k, j, b;
    if (!m) return;
    if (stage == 2 && demo == 2) {
        /* The game's pair on each eye (nodes 100 and 200; the demo's set-up 0x2A22F0), seen in the original as cyan
           flames over the eyes and a pale streak behind them (pictures s3b_d222..240): a ribbon of 32 points, 64
           half wide at the eye and nothing at its end, from (96, 255, 192, 255) to (32, 128, 255, 0), and a stream
           of blood-picture sprites added as light, one a frame, 320..512 across and shrinking 24..32 a frame, rising
           at 24..32, 15 frames each. The port had two round glows. On the MiSTer a sprite every other frame. */
        static float hist[2][32][3];
        static int hn, hframe = -1;
        static const float upv[3] = { 0, 1, 0 };
        int e2;
        if (demo_t < 2) hn = 0;
        if (frame_no != hframe) {
            hframe = frame_no;
            for (e2 = 0; e2 < 2; e2++) {
                if ((b = bone_by_id(m, e2 ? 200 : 100)) < 0) continue;
                for (j = 31; j > 0; j--) memcpy(hist[e2][j], hist[e2][j - 1], 12);
                memcpy(hist[e2][0], &m->world[b][9], 12);
#ifdef MISTER_PINEDRA
                if (frame_no & 1)
#endif
                if (demo_t < 230) vp_scatter(VT_BLOOD0, 1, 1, hist[e2][0], upv, 0, 0, 320, 512, -32, -24, 24, 32, 0, 0, 2, 0, -10000, 15, 15, 0x60FFC0, 170, 0);
            }
            if (hn < 32) hn++;
        }
        glBegin(GL_QUADS);
        for (e2 = 0; e2 < 2; e2++)
            for (j = 0; j + 1 < hn; j++) {
                const float *p0 = hist[e2][j], *p1 = hist[e2][j + 1];
                float f0 = (float)j / 31.0f, f1 = (float)(j + 1) / 31.0f, h0 = 64.0f * (1 - f0), h1 = 64.0f * (1 - f1);
                float toeye[3] = { p0[0] - eye[0], p0[1] - eye[1], p0[2] - eye[2] }, along[3] = { p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2] }, side[3];
                if (dot3(along, along) < 1e-6f) continue;
                cross(side, toeye, along);
                norm(side);
                glColor4ub((uint8_t)(96 - 64 * f0), (uint8_t)(255 - 127 * f0), (uint8_t)(192 + 63 * f0), (uint8_t)(255 * (1 - f0)));
                glTexCoord2f(0, 0.5f); glVertex3f(p0[0] - side[0] * h0, p0[1] - side[1] * h0, p0[2] - side[2] * h0);
                glTexCoord2f(1, 0.5f); glVertex3f(p0[0] + side[0] * h0, p0[1] + side[1] * h0, p0[2] + side[2] * h0);
                glColor4ub((uint8_t)(96 - 64 * f1), (uint8_t)(255 - 127 * f1), (uint8_t)(192 + 63 * f1), (uint8_t)(255 * (1 - f1)));
                glTexCoord2f(1, 0.5f); glVertex3f(p1[0] + side[0] * h1, p1[1] + side[1] * h1, p1[2] + side[2] * h1);
                glTexCoord2f(0, 0.5f); glVertex3f(p1[0] - side[0] * h1, p1[1] - side[1] * h1, p1[2] - side[2] * h1);
            }
        glEnd();
    }
    if (stage == 5 && demo_t >= 150 && m->nb > 0x2F)
        for (k = 0; k < 3; k++) {
            const float *w = m->world[0x2F];
            float top[3] = { w[9] + off[k][0], w[10], w[11] + off[k][2] }, len = top[1] < 60 ? top[1] : 60 + 40 * sinf(demo_t * 0.05f + (float)k);
            for (j = 0; j < 8; j++) {
                float p[3] = { top[0], top[1] - len * (float)j / 8.0f, top[2] };
                spark(p, 10 - (float)j * 0.7f, 0x40FF20B0);
            }
        }
}

static void demo_bars(void)
{
    if (demo >= 4) { scene_hud(); return; }
    rect(0, 0, 640, 68.6f, 0x000000FF);         /* the letterbox bars: 64 of the game's 448 lines each (the port had 56 of 480) */
    rect(0, 480 - 68.6f, 640, 68.6f, 0x000000FF);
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

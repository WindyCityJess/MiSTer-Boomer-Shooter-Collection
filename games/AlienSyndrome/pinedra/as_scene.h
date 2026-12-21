/* Alien Syndrome on the Pinedra GPU core: the scenes between the stages and the ending (docs/logic_demos.md).
 * Part of as_view.c, after as_demo.h; a scene runs as demo kind 4 to 8 with nothing of the stage shown:
 *   4  the approach to a stage: space, the players' ship and the stage's ship, two shots (one for the last stage),
 *      the stage's title from frame 60 and its message from frame 200 to 840; 1000 frames
 *   5  the escape after a stage: the stage's ship blows up at frame 120 in a white flash; 664 frames
 *   6  ending, scene 1: the players meet the freed crew; two shots, then a fade to black
 *   7  ending, scene 2: the two at the window, a wide view; then a fade to white
 *   8  the staff roll: the game's lines over its two pictures, then the title
 *   9  behind the title: the game's opening scene (space and a ship, its camera, played round and round)
 * Start skips an approach, an escape (with the approach after it) and the staff roll, as in the game.
 *
 * Not from the game: the engines' glow and the blast are plain lights here; no shadows;
 * the staff roll's exact layout and timing (the lines scroll at the game's speed, one line in 70 frames; A
 * makes it five times as fast); the score lines at its end.
 */
#define SC_MAXM 10
static DCams sc_cams;
static Model *sc_m[SC_MAXM];
static GLuint sc_pic[2];
static int sc_pw[2], sc_ph[2], sc_stage, sc_keep, sc_two, sc_skip, scene_dirty, nstaff;
static float sc_end_t, sc_cam1_t, sc_roll, sc_blast[3];
static char (*staff)[72];

static void load_stage(int n);
static void stage_reset(int keep_players);

static void scene_free(void)
{
    int k;
    for (k = 0; k < SC_MAXM; k++) if (sc_m[k]) { free_model(sc_m[k]); sc_m[k] = NULL; }
    for (k = 0; k < 2; k++) if (sc_pic[k]) { glDeleteTextures(1, &sc_pic[k]); sc_pic[k] = 0; }
    cams_free(&sc_cams);
    free(staff); staff = NULL; nstaff = 0;
}

static void scene_models(const char *fmt, int n, int count)
{
    char name[48];
    int k;
    for (k = 0; k < count && k < SC_MAXM; k++) {
        snprintf(name, sizeof name, fmt, n, k);
        sc_m[k] = load_model(name, 0);
    }
}

static void scene_world(const char *name)
{
    free_scene();
    scene_split = strncmp(name, "end", 3) == 0;  /* the ending's rooms: drawn in parts, only those in view */
    scene_cull = scene_split ? (getenv("AS_SCULL") ? atoi(getenv("AS_SCULL")) : 1) : 0;
    load_scene(name);
    scene_split = 0;
    scene_dirty = 1;
}

/* Starts scene `kind` (for stage st) if its data is there; returns whether it did. */
static int scene_begin(int kind, int st)
{
    char name[48];
    FILE *f;
    int k;
    if (no_demo) return 0;
    scene_free();
    switch (kind) {
    case 4: case 5:
        cams_load(&sc_cams, kind == 4 ? "inst%d.bin" : "outst%d.bin", st);
        if (sc_cams.n < 1 || !data_exists("space.bin", 0)) return 0;
        scene_world("space.bin");
        scene_models(kind == 4 ? "inst%d_%d.bin" : "outst%d_%d.bin", st, 2);
        sc_cam1_t = (sc_cams.c[0].dur - 0.5f) * 48;
        if (kind == 4) {
            for (k = 0; k < 2; k++) { snprintf(name, sizeof name, "inst%d_t%d.bin", st, k); sc_pic[k] = load_image(name, &sc_pw[k], &sc_ph[k]); }
            sc_end_t = sc_cam1_t + (sc_cams.n > 1 ? sc_cams.c[1].dur * 48 : 0);
            music_track(11);
        } else sc_end_t = sc_cam1_t + 480;
        zfar = 2000000.0f;
        break;
    case 6:
        cams_load(&sc_cams, "end%d.bin", 1);
        if (sc_cams.n < 2 || !data_exists("end1_w.bin", 0)) return 0;
        scene_world("end1_w.bin");
        scene_models("end%d_%d.bin", 1, 10);
        sc_cam1_t = sc_cams.c[0].dur * 48;
        sc_end_t = sc_cam1_t + sc_cams.c[1].dur * 48 + 60;
        music_track(12);
        break;
    case 7:
        cams_load(&sc_cams, "end%d.bin", 2);
        if (sc_cams.n < 1 || !data_exists("end2_w.bin", 0)) return 0;
        scene_world("end2_w.bin");
        scene_models("end%d_%d.bin", 2, 2);
        sc_cam1_t = 1e9f;
        sc_end_t = sc_cams.c[0].dur * 48 + 120;
        music_track(15);
        break;
    case 9:
        cams_load(&sc_cams, "op.bin", 0);
        if (sc_cams.n < 1 || !data_exists("op_w.bin", 0)) return 0;
        scene_world("op_w.bin");
        sc_m[0] = load_model("op_0.bin", 0);
        sc_cam1_t = 1e9f; sc_end_t = 1e9f;
        zfar = 2000000.0f;
        demo = 9; demo_t = 0;
        fov_half_deg = 20.56f;
        fade = 0;
        return 1;
    default:
        if (!(f = data_open("staff.txt", 0))) return 0;
        staff = calloc(160, sizeof *staff);
        while (nstaff < 150 && fgets(staff[nstaff], sizeof staff[0], f)) { staff[nstaff][strcspn(staff[nstaff], "\r\n")] = 0; nstaff++; }
        fclose(f);
        nstaff += 2;
        for (k = 0; k < 2; k++) if (pl[k].active) snprintf(staff[nstaff++], sizeof staff[0], "                  %dP SCORE  %d", k + 1, pl[k].score);
        snprintf(staff[nstaff++], sizeof staff[0], "                  HI-SCORE  %d", hiscore);
        sc_pic[0] = load_image("staff_bg1.bin", &sc_pw[0], &sc_ph[0]);
        sc_pic[1] = load_image("staff_bg2.bin", &sc_pw[1], &sc_ph[1]);
        sc_roll = 0; sc_end_t = 1e9f;
        break;
    }
    demo = kind; demo_t = 0; gstate = GS_PLAY; gstate_t = 0;
    fov_half_deg = kind == 7 ? 34.0f : 20.56f;  /* view window 0.5, in the last scene 0.9 */
    fade = kind >= 7 ? 0 : 1; white_a = kind == 8 ? 1 : 0;
    memset(shot, 0, sizeof shot); memset(fx, 0, sizeof fx); memset(popup, 0, sizeof popup);
    return 1;
}

/* the stage sc_stage begins: with the players as they are (sc_keep) or new ones */
static void scene_start_stage(void)
{
    if (sc_stage != stage || scene_dirty) load_stage(sc_stage);
    scene_dirty = 0;
    stage_reset(sc_keep);
    if (!sc_keep && sc_two) {
        float p1[3] = { pl[0].pos[0] + 135, 0, pl[0].pos[2] };
        player_spawn(&pl[1], p1);
    }
    demo_start(boss_only ? 2 : 1);
}

static void scene_finish(void)
{
    int k = demo;
    demo = 0;
    if (k >= 6) {                               /* the game has been finished: the menu's extras open (as_menu.h reads this file) */
        char path[1200];
        FILE *f;
        snprintf(path, sizeof path, "%s/unlock.txt", datadir);
        if ((f = fopen(path, "w"))) { fputs("1\n", f); fclose(f); }
    }
    fov_half_deg = 20.0f; zfar = 30000.0f;
    view_up[0] = 0; view_up[1] = 1; view_up[2] = 0;
    fade = 0; white_a = 0; shake = 0;
    scene_cull = 0;
    switch (k) {
    case 5:
        if (!sc_skip && scene_begin(4, sc_stage)) return;
        /* fall through */
    case 4:
        scene_free();
        scene_start_stage();
        fade = 1;
        break;
    case 6:
        if (scene_begin(7, 0)) return;
        /* fall through */
    case 7:
        if (scene_begin(8, 0)) return;
        /* fall through */
    default:                                    /* after the staff roll: the title */
        scene_free();
        scene_dirty = 1;
        menu_to_title();
        break;
    }
}

static void scene_step(void)
{
    float t;
    int start = (pad[0].start && !pad_prev[0].start) || (pad[1].start && !pad_prev[1].start);
    demo_t += 1;
    t = demo_t;
    if (demo == 8) {
        float last;
        if (t == 360) music_track(13);
        if (t > 360) sc_roll += 0.342857f * ((pad[0].a || pad[1].a) ? 5.0f : 1.0f);
        white_a = t < 120 ? 1.0f - t / 120.0f : 0;
        last = 470 + 24.0f * (float)(nstaff - 1) - sc_roll;
        if (sc_end_t > 1e8f && (last < 230 || t > 12000 || (start && t > 120))) sc_end_t = t + 120;
        if (sc_end_t < 1e8f) { fade = 1.0f - (sc_end_t - t) / 120.0f; if (t >= sc_end_t) scene_finish(); }
        return;
    }
    if ((demo == 4 || demo == 5) && start && t > 30) { if (demo == 5) sc_skip = 1; scene_finish(); return; }
    if (demo != 7) fade = t < 10 ? 1.0f - t / 10.0f : 0;
    if (demo == 5) {                            /* the stage's ship blows up: a white flash that goes slowly */
        white_a = t < 120 ? 0 : t < 150 ? (t - 120) / 30.0f * 0.86f : t < 240 ? 0.86f : t < 480 ? 0.86f * (1.0f - (t - 240) / 240.0f) : 0;
        if (t == 120) { se_play(0x2C); shake = 120; rumble(255, 120); if (fx_tex) vfx_explode_rays(sc_blast, 17.0f); }
        vfx_update();
        if (t > 240 && t < 480 && ((int)t % 24) == 0) rumble(200 - (int)(t - 240) / 2, 6);     /* pulses that die away */
    }
    if (demo == 4 || demo == 5) { if (t > sc_end_t - 10) fade = 1.0f - (sc_end_t - t) / 10.0f; if (t >= sc_end_t) scene_finish(); }
    else if (demo == 6) { if (t > sc_end_t) fade = (t - sc_end_t) / 60.0f; if (t >= sc_end_t + 60) scene_finish(); }
    else if (demo == 7) { if (t > sc_end_t) white_a = (t - sc_end_t) / 180.0f; if (t >= sc_end_t + 180) scene_finish(); }
}

static void scene_view(float *cam, float *look_at)
{
    int n = (sc_cams.n > 1 && demo != 5 && demo_t >= sc_cam1_t) ? 1 : 0;
    float t = n ? (demo_t - sc_cam1_t) / 48.0f : (demo <= 5 ? 0.5f : 0.0f) + demo_t / 48.0f;
    if (demo == 8 || sc_cams.n < 1) return;
    if (demo == 9) t = fmodf(t, sc_cams.c[0].dur > 0 ? sc_cams.c[0].dur : 1);
    cam_eval(&sc_cams.c[n], t, cam, look_at);
    if (shake > 0) { cam[0] += sinf(demo_t * 1.7f) * 0.02f * shake; cam[1] += sinf(demo_t * 2.3f) * 0.02f * shake; shake -= 1; }
}

/* whether a figure of the ending is in the picture: by its first nodes (the hips are node 1 in one model and
 * node 2 in another) */
static int scene_fig_seen(const Model *m)
{
    return on_screen(&m->world[1][9], 1.2f) || on_screen(&m->world[2][9], 1.2f);
}

static void scene_draw(void)
{
    static const float ident[12] = { 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0 };
    float t = (demo <= 5 ? 0.5f : 0.0f) + demo_t / 48.0f;
    int k, b;
    static int skip = -1;                       /* AS_SKIP: a test - 1 leaves the figures out, 2 the room, 4 blending of the figures */
    if (skip < 0) skip = getenv("AS_SKIP") ? atoi(getenv("AS_SKIP")) : 0;
    if (demo == 8) return;
    if (!(skip & 2)) draw_scene();
    for (k = 0; k < SC_MAXM; k++) {
        Model *m = sc_m[k];
        const Anim *a;
        if (skip & 1) break;
        if (!m || (demo == 5 && k == 1 && demo_t >= 120)) continue;
        a = m->na ? &m->anim[0] : NULL;
        model_morph_time(m, t, 0);
        /* (behind the title the ship's animation plays once and holds, the camera goes round: 0x1BB200) */
        /* The ending's first scene has nine skinned figures, too many to pose every frame at full speed on the
         * MiSTer: a figure that was well outside the picture is posed only now and then and not drawn (the first
         * shot shows only the two players), and each figure is posed every other frame, in turns. */
        if (demo == 6 && m->posed && m->nb > 2) {
            int out = !scene_fig_seen(m);
            if (out && ((frame_no + k) & 7)) continue;
            if (!out && ((frame_no + k) & 1)) { draw_model(m); continue; }
        }
        pose_model(m, ident, a, a ? (t < a->dur ? t : a->dur) : 0, NULL, 0);
        if (demo == 6 && m->nb > 2 && !scene_fig_seen(m)) continue;
        draw_model(m);
        if (demo == 5 && k == 1 && (b = bone_by_id(m, 1000)) >= 0) memcpy(sc_blast, &m->world[b][9], 12);
    }
    if (demo == 4 || demo == 5 || demo == 9) {  /* the engines' glow; the blast */
        Model *m = sc_m[0];
        glBindTexture(GL_TEXTURE_2D, glow_tex);
        glEnable(GL_BLEND);
        glDepthMask(GL_FALSE);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        for (k = 10; m && k <= 20; k += 10)
            if ((b = bone_by_id(m, k)) >= 0) { spark(&m->world[b][9], 90, 0x80FFFFC0); spark(&m->world[b][9], 40, 0xFFFFFFFF); }
        if (demo == 5 && demo_t >= 120 && demo_t < 200) {
            float g = (demo_t - 120) / 80.0f;
            spark(sc_blast, 400 + 3000 * g, 0xFFE0A000 | (uint32_t)(255.0f * (1.0f - g)));
        }
        if (demo == 5) vfx_draw();
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        glColor4ub(255, 255, 255, 255);
    }
}

static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

static void scene_hud(void)
{
    int i;
    if (demo == 9) return;
    if (demo == 8) {
        rect(0, 0, 640, 480, 0x000000FF);
        if (sc_pic[0]) {                        /* the first picture, later the second over it */
            float a2 = clamp01((demo_t - 2700) / 180.0f);
            blit(sc_pic[0], sc_pw[0], sc_ph[0], 0, 0, (float)sc_pw[0], (float)sc_ph[0], 64, 112, 512, 256, 0xFFFFFF00 | (uint32_t)(150.0f * (1.0f - a2)));
            if (sc_pic[1] && a2 > 0)
                blit(sc_pic[1], sc_pw[1], sc_ph[1], 0, 0, (float)sc_pw[1], (float)sc_ph[1], 192, 112, 256, 256, 0xFFFFFF00 | (uint32_t)(150.0f * a2));
        }
        for (i = 0; i < nstaff; i++) {
            float y = 470 + 24.0f * (float)i - sc_roll;
            const char *s = staff[i];
            if (y < 30 || y > 470 || !s[0]) continue;
            text(20, y, 2, 0, s[0] == '^' || s[0] == '-' ? 0xFFE040 : 0xFFFFFF, s[0] == '^' ? s + 1 : s);
        }
        return;
    }
    rect(0, 0, 640, 56, 0x000000FF);
    rect(0, 424, 640, 56, 0x000000FF);
    if (demo == 4) {                            /* the stage's title, then its message */
        float a0 = clamp01((demo_t - 60) / 60.0f), a1 = clamp01((demo_t - 200) / 60.0f) * (1.0f - clamp01((demo_t - 840) / 60.0f));
        if (sc_pic[0] && a0 > 0) blit(sc_pic[0], sc_pw[0], sc_ph[0], 0, 0, (float)sc_pw[0], (float)sc_ph[0], 40, 411, 560, 54, 0xFFFFFF00 | (uint32_t)(255.0f * a0));
        if (sc_pic[1] && a1 > 0) blit(sc_pic[1], sc_pw[1], sc_ph[1], 0, 0, (float)sc_pw[1], (float)sc_ph[1], 40, 197, 520, 214, 0xFFFFFF00 | (uint32_t)(255.0f * a1));
    }
}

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
 * Compared with the original running (as-compare, 2026-12-21; pictures e1y_*, en1_*):
 *   - the escape: no white-out. The ship bursts into a ball of fire (the game's Explode effect: rays for 30
 *     frames, glow, smoke, debris; sound 0x45 an octave down), the picture smears (the game's blur overlay is the
 *     last picture laid over the new one: alpha 0 -> 220 over 30 frames, back to 0 over 240 from frame 240) and a
 *     white flash of 4 frames; the fire is gone by about frame 470. No music.
 *   - the players' ship leaves two long cyan trails (TraceVEC3 on the nodes 10 and 20) in the approach, the
 *     escape and behind the title.
 *   - the staff roll: 120 frames of white, 120 frames out of the white, the dedication typed out at mid-screen
 *     from counter 366, then at counter 720 the music, the picture fading over 180 frames and the roll; the
 *     picture is 640 wide (y 64 to 384 of 448); from 2700 a faint field of stars; white text; the last two lines
 *     stop at mid-screen until 10800; no score lines.
 * Not from the game: the engines' glow; no shadows; the exhaust trail's and the fire's sprite counts (see
 * as_vfx.h). Start skips an approach and an escape and ends the staff roll (from counter 720); the two ending
 * scenes cannot be skipped (Start, Circle and Cross tried in the original: the staff roll began on the same frame).
 */
#define SC_MAXM 10
#define SC_TRAIL 32
static DCams sc_cams;
static Model *sc_m[SC_MAXM];
static GLuint sc_pic[2];
static int sc_pw[2], sc_ph[2], sc_stage, sc_keep, sc_two, sc_skip, scene_dirty, nstaff;
static float sc_end_t, sc_cam1_t, sc_roll, sc_blast[3];
static float sc_trail[2][SC_TRAIL][3];
static int sc_trail_n, sc_trail_frame;
static char (*staff)[72];

static void load_stage(int n);
static void stage_reset(int keep_players);

static GLuint op_txt[3];                     /* the opening's story text (scene 9) */

static void scene_free(void)
{
    int k;
    for (k = 0; k < 3; k++) if (op_txt[k]) { glDeleteTextures(1, &op_txt[k]); op_txt[k] = 0; }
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
    loading_screen();                           /* NOW LOADING while the scene's files are read */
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
    sc_trail_n = 0;
    se_stop_loops();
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
            music_track_in(11, 10);                 /* BGM11 comes up over 10 frames; it goes over 30 after the scene */
        } else {
            sc_end_t = sc_cam1_t + 480;
            music_fade(20, 0);                      /* the escape has no music: the result's jingle is faded out over 20 frames (0x1455A0) */
        }
        zfar = 2000000.0f;
        break;
    case 6:
        cams_load(&sc_cams, "end%d.bin", 1);
        if (sc_cams.n < 2 || !data_exists("end1_w.bin", 0)) return 0;
        scene_world("end1_w.bin");
        scene_models("end%d_%d.bin", 1, 10);
        sc_cam1_t = sc_cams.c[0].dur * 48;
        sc_end_t = sc_cam1_t + sc_cams.c[1].dur * 48 + 60;
        music_track_in(12, 15);
        break;
    case 7:
        cams_load(&sc_cams, "end%d.bin", 2);
        if (sc_cams.n < 1 || !data_exists("end2_w.bin", 0)) return 0;
        scene_world("end2_w.bin");
        scene_models("end%d_%d.bin", 2, 2);
        sc_cam1_t = 1e9f;
        sc_end_t = sc_cams.c[0].dur * 48 + 120;
        music_track_in(15, 15);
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
        fade = 1;
        /* the story's three text pictures and the scene's music (the original: track 0x0E = BGM11) */
        for (k = 0; k < 3; k++) { snprintf(name, sizeof name, "op_txt%d.bin", k + 1); if (!op_txt[k]) op_txt[k] = load_image(name, NULL, NULL); }
        music_track_in(11, 0);                      /* at full level from its start (the UI's BgmPlay) */
        return 1;
    default:
        if (!(f = data_open("staff.txt", 0))) return 0;
        staff = calloc(160, sizeof *staff);
        while (nstaff < 150 && fgets(staff[nstaff], sizeof staff[0], f)) { staff[nstaff][strcspn(staff[nstaff], "\r\n")] = 0; nstaff++; }
        fclose(f);
        while (nstaff > 1 && !staff[nstaff - 1][0]) nstaff--;      /* the roll stops on its last line */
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
    if (k >= 6 && (!sv_unlock || !(sv_cleared[difficulty & 3] & 0x40))) {      /* the game has been finished: the menu's extras open; kept in the save (as_save.h) */
        sv_unlock = 1;
        sv_cleared[difficulty & 3] |= 0x40;
        save_changed();
    }
    fov_half_deg = game_fov; zfar = 30000.0f;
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

static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

static void scene_step(void)
{
    float t;
    int start = (pad[0].start && !pad_prev[0].start) || (pad[1].start && !pad_prev[1].start);
    demo_t += 1;
    t = demo_t;
    if (demo == 8) {
        /* The original (pictures en1_3380..en1_14580, mode 4 from its frame 3393): 120 frames of white, then the
           widget's counter w: the picture comes out of the white over 120 frames; the dedication is typed out at
           mid-screen from about 366, a letter every 3 frames; at 720 the music (BGM13), the picture fades over 180
           frames and the roll starts; it stops with the last line at mid-screen; at 10800 a fade to black over
           120 frames. Start between 720 and 10800 goes to that fade. */
        float w = t - 120, last;
        if (w == 720) music_track(13);
        last = 200 + 24.0f * (float)(nstaff - 1) - sc_roll;
        if (w > 720 && last > 224) {
            /* one speed: in the original Circle, Cross, Triangle, Square and R1 held for 300 frames each left the roll
               exactly where the untouched run had it (the port's "A makes it five times as fast" was its own) */
            sc_roll += 0.342857f;
            if (200 + 24.0f * (float)(nstaff - 1) - sc_roll < 224) sc_roll = 200 + 24.0f * (float)(nstaff - 1) - 224;
        }
        white_a = w < 0 ? 1.0f : w < 120 ? 1.0f - w / 120.0f : 0;
        if (sc_end_t > 1e8f && (w >= 10800 || (start && w > 720))) sc_end_t = t + 120;
        /* the music plays on at full level through the 120-frame fade and is cut after it (the original's log:
           BgmStop 122 frames after Start; no fade request) */
        if (sc_end_t < 1e8f) { fade = 1.0f - (sc_end_t - t) / 120.0f; if (t >= sc_end_t) { music_fade(0, 0); scene_finish(); } }
        return;
    }
    if ((demo == 4 || demo == 5) && start && t > 30) { if (demo == 5) sc_skip = 1; dissolve_a = 0; white_a = 0; scene_finish(); return; }
    if (demo != 7) fade = t < 10 ? 1.0f - t / 10.0f : 0;
    /* the first ending scene's clock runs 24 frames before its picture comes up (seen in the original): black till then */
    if (demo == 6) fade = t < 24 ? 1.0f : t < 34 ? 1.0f - (t - 24) / 10.0f : 0;
    if (demo == 5) {
        /* The stage's ship blows up at frame 120 (the original, pictures e1y_380..e1y_730 with the scene's frame 0 at
           its +260): rays and a white flash, then a ball of fire that stands until about 400 and is gone by 470,
           while the picture smears: the last picture is laid over the new one (220 of 255 from 150 to 240, then
           less and less until 480). The port had a white screen here for 360 frames. */
        float a = t < 120 ? 0 : t < 150 ? (t - 120) / 30.0f * 0.86f : t < 240 ? 0.86f : t < 480 ? 0.86f * (1.0f - (t - 240) / 240.0f) : 0;
        if (t == 119) grab_request = 1;
        if (a > 0 && grab_ok == 1) { dissolve_a = a; dissolve_step = 0; grab_late = 1; }
        else if (t >= 480) dissolve_a = 0;
        vfx_update();                               /* before the blast is made: the game draws a new sprite once with its first values (ninth pass) */
        if (t == 120) {
            se_play_ex(0x45, 0xAFF, 0x800);         /* the Explode effect's own sound, as the game asks for it */
            shake = 120; rumble(255, 120);
            if (fx_tex) {                           /* the effect makes its eight smoke bursts in this same frame */
                int kb;
                vfx_explode(sc_blast, 17.0f);
                for (kb = 0; kb < 8; kb++) vfx_explode_smoke(sc_blast, 17.0f, kb);
            }
            flash_white(1.0f, 4);
        }
        if (white_a > 0 && (white_a -= white_step) < 0) white_a = 0;
        if (t > 240 && t < 480 && ((int)t % 24) == 0) rumble(200 - (int)(t - 240) / 2, 6);     /* pulses that die away */
    }
    if (demo == 4 || demo == 5) {
        if (t > sc_end_t - 10) { fade = 1.0f - (sc_end_t - t) / 10.0f; if (fade > 1) fade = 1; }
        /* after the approach its music goes over 30 frames, which the game waits for on black before it reads the
           stage (hdAsSoundFade 30.0 at 0x143DA0); the escape has no music */
        if (demo == 4 && t >= sc_end_t && t - 1 < sc_end_t) music_fade(30, 0);
        if (t >= sc_end_t + (demo == 4 ? 30 : 0)) { dissolve_a = 0; scene_finish(); }
    }
    else if (demo == 6) {
        if (t > sc_end_t && t - 1 <= sc_end_t) music_fade(60, 0);
        if (t > sc_end_t) fade = (t - sc_end_t) / 60.0f;
        if (t >= sc_end_t + 60) scene_finish();
    } else if (demo == 7) {
        /* the fade to white takes 180 frames; the original then stays white for about 330 frames more before the
           staff roll's own 120 (its frames +3060 to +3393: waits and loading that cannot be told apart) */
        if (t > sc_end_t && t - 1 <= sc_end_t) music_fade(180, 0);
        if (t > sc_end_t) white_a = clamp01((t - sc_end_t) / 180.0f);
        if (t >= sc_end_t + 180 + 330) scene_finish();
    }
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
    /* the opening's world has a see-through sheet with light streaks beside the ship's path (texture Space04): it
       is drawn after the ship and writes no depth (the scene file used to lack the texture's alpha, and the sheet,
       opaque black, hid the whole star field) */
    if (!(skip & 2)) { if (demo == 9) scene_pass = 0; draw_scene(); scene_pass = -1; }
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
        /* (only the figures: the door, three nodes, was taken for one and vanished when its leaves' nodes left the
           picture, instead of being seen sliding apart at the picture's edges as in the original, end2_d1798..1822) */
        if (demo == 6 && m->posed && m->nb > 8) {
            int out = !scene_fig_seen(m);
            if (out && ((frame_no + k) & 7)) continue;
            if (!out && ((frame_no + k) & 1)) { draw_model(m); continue; }
        }
        pose_model(m, ident, a, a ? (t < a->dur ? t : a->dur) : 0, NULL, 0);
        if (demo == 6 && m->nb > 8 && !scene_fig_seen(m)) continue;
        draw_model(m);
        if (demo == 5 && k == 1 && (b = bone_by_id(m, 1000)) >= 0) memcpy(sc_blast, &m->world[b][9], 12);
        if (k == 0 && (demo == 4 || demo == 5 || demo == 9) && frame_no != sc_trail_frame) {
            /* the exhaust trails: where the two engine nodes were in each of the last 32 frames */
            int e, j;
            sc_trail_frame = frame_no;
            for (e = 0; e < 2; e++) {
                if ((b = bone_by_id(m, e ? 20 : 10)) < 0) continue;
                for (j = SC_TRAIL - 1; j > 0; j--) memcpy(sc_trail[e][j], sc_trail[e][j - 1], 12);
                memcpy(sc_trail[e][0], &m->world[b][9], 12);
            }
            if (sc_trail_n < SC_TRAIL) sc_trail_n++;
        }
    }
    if (demo == 9 && !(skip & 2)) { glDepthMask(GL_FALSE); scene_pass = 1; draw_scene(); scene_pass = -1; glDepthMask(GL_TRUE); }
    if (demo == 4 || demo == 5 || demo == 9) {  /* the engines' glow and trails; the blast */
        Model *m = sc_m[0];
        int e, j;
        glBindTexture(GL_TEXTURE_2D, glow_tex);
        glEnable(GL_BLEND);
        glDepthMask(GL_FALSE);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        /* The engines' glow is the game's sprite stream (0x29FE40: VFXND_DischargeSprite, pool 8): one sprite a
           frame at the engine, 250..350 across, shrinking 31..44 a frame, its color
           running from (128, 255, 255, 255) to (32, 128, 255, 0) over its 7 frames, added as light. Seven sprites
           an engine at any time, each drawn 0.4 of the way back to where the engine was at its birth (fitted to the
           original's picture op4_1200: a ball just behind the nozzle, about 37 pixels long; standing where they
           were born the sprites made a cone twice as long, all at the engine a ball half hidden in the nozzle;
           the port had one large dim and one small bright sprite: a much weaker glow);
           the MiSTer build draws every other one, twice as strong. */
        for (e = 0; m && e < 2; e++) {
#ifdef MISTER_PINEDRA
            const int step = 2;
#else
            const int step = 1;
#endif
            if ((b = bone_by_id(m, e ? 20 : 10)) < 0) continue;
            for (j = 0; j < 7 && j + 2 < sc_trail_n; j += step) {
                float q[3];
                const float *o = sc_trail[e][j + 2];    /* (two steps back: the ball stands clear of the nozzle) */
                float f = (float)j / 7.0f, a = (1.0f - f) * (float)step;
                uint32_t h = ((uint32_t)(frame_no - j) * 2654435761u + (uint32_t)e * 40503u) >> 16 & 255;      /* each sprite keeps its size */
                float size = 250.0f + 100.0f * (float)h / 255.0f - (31.25f + 12.5f * (float)(h & 15) / 15.0f) * (float)j;
                if (size < 8) continue;
                q[0] = m->world[b][9] + (o[0] - m->world[b][9]) * 0.4f;
                q[1] = m->world[b][10] + (o[1] - m->world[b][10]) * 0.4f;
                q[2] = m->world[b][11] + (o[2] - m->world[b][11]) * 0.4f;
                spark(q, size * 0.5f, (uint32_t)(128 - 96 * f) << 24 | (uint32_t)(255 - 127 * f) << 16 | 255u << 8 | (uint32_t)(255.0f * (a > 1 ? 1 : a)));
            }
        }
        /* The game's trail (VFXND_TraceVEC3: 32 points, 54 wide, from (128, 255, 255, 255) at the engine to
           (32, 128, 255, 0) at its end), a ribbon turned to the camera: 62 small quads, added as light. */
        glBegin(GL_QUADS);
        for (e = 0; m && e < 2; e++)
            for (j = 0; j + 1 < sc_trail_n; j++) {
                const float *p0 = sc_trail[e][j], *p1 = sc_trail[e][j + 1];
                float f0 = (float)j / (SC_TRAIL - 1), f1 = (float)(j + 1) / (SC_TRAIL - 1), hw = 80.0f;   /* (as wide as the original's pictures show it, e1y_1840; the game's 54 as a half width was a thin line) */
                float toeye[3] = { p0[0] - eye[0], p0[1] - eye[1], p0[2] - eye[2] }, along[3] = { p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2] }, side[3];
                if (dot3(along, along) < 1e-6f) continue;
                cross(side, toeye, along);
                norm(side);
                glColor4ub((uint8_t)(128 - 96 * f0), (uint8_t)(255 - 127 * f0), 255, (uint8_t)(255 * (1 - f0)));
                glTexCoord2f(0, 0.5f); glVertex3f(p0[0] - side[0] * hw, p0[1] - side[1] * hw, p0[2] - side[2] * hw);
                glTexCoord2f(1, 0.5f); glVertex3f(p0[0] + side[0] * hw, p0[1] + side[1] * hw, p0[2] + side[2] * hw);
                glColor4ub((uint8_t)(128 - 96 * f1), (uint8_t)(255 - 127 * f1), 255, (uint8_t)(255 * (1 - f1)));
                glTexCoord2f(1, 0.5f); glVertex3f(p1[0] + side[0] * hw, p1[1] + side[1] * hw, p1[2] + side[2] * hw);
                glTexCoord2f(0, 0.5f); glVertex3f(p1[0] - side[0] * hw, p1[1] - side[1] * hw, p1[2] - side[2] * hw);
            }
        glEnd();
        if (demo == 5 && !fx_tex && demo_t >= 120 && demo_t < 200) {
            float g = (demo_t - 120) / 80.0f;
            spark(sc_blast, 400 + 3000 * g, 0xFFE0A000 | (uint32_t)(255.0f * (1.0f - g)));
        }
        if (demo == 5) { vfx_draw(); fill_report(); }
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        glColor4ub(255, 255, 255, 255);
    }
}

/* A staff roll line in the game's staff roll font: font id 1 of the game's table (0x2D9980) is the UI sheet
 * UI_001A's top left corner: 16 columns of 10 x 16 cells, advance 10; a character's cell is its place in the game's
 * character list (0x2D9380): the ASCII order from the space on, but '.' in cell 13 and '-' in cell 14, and the
 * copyright sign in the cell of '^' (62: the staff text writes it as '^'); the cursor is '_' (63). (The port had
 * drawn the roll with the other font, FONT.TXD's, and the hyphen and the copyright sign by hand.) */
static void staff_line(float x, float y, const char *s, int nchar)
{
    int i, n = (int)strlen(s);
    const float ys = 480.0f / 448.0f;
    if (n > nchar) n = nchar;
    for (i = 0; i < n; i++) {
        int c = (unsigned char)s[i], g = c == '.' ? 13 : c == '-' ? 14 : c - 32;
        if (g <= 0 || g >= 96) continue;
        blit(ui_tex, ui_w, ui_h, 10.0f * (float)(g % 16), 16.0f * (float)(g / 16), 10, 16, x + 10.0f * (float)i, y + 0.6f, 10, 16 * ys, 0xFFFFFFFF);       /* (two rows lower than before: the original's last lines rest at rows 217 to 256, the port's had at 215 to 253; ninth pass) */
    }
}

static void scene_hud(void)
{
    int i;
    if (demo == 9) return;
    if (demo == 8) {
        /* placed from the original's pictures (en1_3700, en1_4100, en1_5300, en1_14000): the first picture 640 wide
           from line 64 to 384 of the game's 448 (512 x 256 at 1.25); the lines at x 20, 24 of the 448 lines apart,
           white; from counter 2700 the second picture (a faint field of stars) twice across the same band,
           moving one picture width in 5120 frames and coming up slowly */
        const float ys = 480.0f / 448.0f;
        float w = demo_t - 120;
        rect(0, 0, 640, 480, 0x000000FF);
        if (sc_pic[0] && w < 900) {
            float a1 = 1.0f - clamp01((w - 720) / 180.0f);
            blit(sc_pic[0], sc_pw[0], sc_ph[0], 0, 0, (float)sc_pw[0], (float)sc_ph[0], 0, 64 * ys, 640, 320 * ys, 0xFFFFFF00 | (uint32_t)(255.0f * a1));
        }
        if (sc_pic[1] && w >= 2700) {
            float a2 = clamp01((w - 2700) / 9240.0f), u0 = (w - 2700) / 5120.0f;
            glBindTexture(GL_TEXTURE_2D, sc_pic[1]);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
            glColor4f(1, 1, 1, a2);
            glBegin(GL_QUADS);
            glTexCoord2f(u0, 0); glVertex2f(0, 64 * ys); glTexCoord2f(u0 + 2, 0); glVertex2f(640, 64 * ys);
            glTexCoord2f(u0 + 2, 1); glVertex2f(640, 384 * ys); glTexCoord2f(u0, 1); glVertex2f(0, 384 * ys);
            glEnd();
        }
        /* the lines show only inside the pictures' band (lines 64 to 384 of 448: the original's text pictures
           have nothing outside it, and a line first shows at about y 375) */
        glEnable(GL_SCISSOR_TEST);
        glScissor(0, (int)((float)H * (448.0f - 384.0f) / 448.0f), W, (int)((float)H * 320.0f / 448.0f));
        for (i = 0; i < nstaff && w >= 240; i++) {
            float y = 200 + 24.0f * (float)i - sc_roll;
            const char *s = staff[i];
            int n = 1000;
            if (y <= 40 || y > 400 || !s[0]) continue;
            if (i == 0 && w < 720) {                /* the dedication is typed out, a cursor after it */
                n = w < 366 ? 0 : (int)((w - 366) / 3.0f);
                if (w >= 366 && n < (int)strlen(s) + 1) staff_line(20 + 10.0f * (float)(n < (int)strlen(s) ? n : (int)strlen(s)), y * ys, "_", 1);
                else if (w >= 366) staff_line(20 + 10.0f * (float)strlen(s), y * ys, "_", 1);
            }
            staff_line(20, y * ys, s, n);
        }
        glDisable(GL_SCISSOR_TEST);
        return;
    }
    rect(0, 0, 640, 68.6f, 0x000000FF);         /* the letterbox bars: 64 of the game's 448 lines each (the port had 56 of 480) */
    rect(0, 480 - 68.6f, 640, 68.6f, 0x000000FF);
    if (demo == 4) {                            /* the stage's title, then its message */
        float a0 = clamp01((demo_t - 60) / 60.0f), a1 = clamp01((demo_t - 200) / 60.0f) * (1.0f - clamp01((demo_t - 840) / 60.0f));
        if (sc_pic[0] && a0 > 0) blit(sc_pic[0], sc_pw[0], sc_ph[0], 0, 0, (float)sc_pw[0], (float)sc_ph[0], 40, 411, 560, 54, 0xFFFFFF00 | (uint32_t)(255.0f * a0));
        if (sc_pic[1] && a1 > 0) blit(sc_pic[1], sc_pw[1], sc_ph[1], 0, 0, (float)sc_pw[1], (float)sc_ph[1], 40, 197, 520, 214, 0xFFFFFF00 | (uint32_t)(255.0f * a1));
    }
}

/* Alien Syndrome on the Pinedra GPU core: the title, the menus, the pause and the continue screen, rebuilt from
 * pictures of the PlayStation 2 game running (ATTRIBUTION.md) with the pieces and words of its UI sheets.
 * Part of as_view.c, before draw_hud.
 *
 *   PRESS START BUTTON  ->  MAIN MENU: 1PLAYER, 2PLAYERS, OPTIONS, RANKING
 *   1PLAYER / 2PLAYERS  ->  EASY, NORMAL, HARD  ->  PLAYER SELECT: RICKY or MARIE (player 2 is the other)  ->  the game
 *   OPTIONS: SOUND stereo / mono, VIBRATION on / off, BGM TEST, EXIT
 *   RANKING: the eight best scores of each difficulty (kept in hiscore.txt)
 *   in the game, Start: PAUSE with RETURN TO GAME / RETURN TO TITLE
 *   out of lives: CONTINUE? with ten seconds to answer
 *   a stage cleared: the result panel, with the name entry when the score enters the ranking (at the end of this file)
 * A, R or Start is OK, B is back (the hint bars show the original's circle and cross). Left alone for 20 seconds
 * the title plays the opening scene.
 *
 * Locked like the original's until the game has been cleared: the RETRO difficulty and the STORY / STAGE ATTACK
 * choice after the difficulty. They show with AS_UNLOCK=1 in the environment or a file unlock.txt in the data folder.
 *
 * How the screens are put together. Every position below is in the game's own 640 x 448 frame (the port's 640 x 480
 * picture is that frame stretched, so y and heights are multiplied by 480/448 in one place, mq). The panels are made
 * of a few pieces of the UI sheet (UI_001A), stretched in the middle and kept as they are at the ends:
 *   P_HEXB  the large hexagon: every header            P_HEX   the hexagon of the hint bars
 *   P_HEXL  the bright hexagon: menu items             P_ROW   the bright bar with two cut corners: option rows
 *   P_C1    the left bracket (down, then right)        P_C2    the right bracket (right, then down)
 *   P_RUNL / P_RUNR  the slanted bars that continue a bracket      P_SQ  the box of the ranking rows
 * The places were measured in the reference pictures by fitting these pieces to them.
 *
 * Not from the game: the place of the unlocked extras; the name entry's controls.
 */
#include <stdarg.h>
enum { M_PRESS, M_MAIN, M_DIFF, M_MODE, M_PSEL, M_OPTIONS, M_RANKING, M_BARE, M_STAGE };    /* M_BARE: the dark title picture alone (behind a save panel) */
/* the save data and the original's save screens (as_save.h, which follows this file) */
enum { SVK_BOOT, SVK_OPTIONS, SVK_END };
static int sv_on, sv_kind, sv_have, sv_unlock, sv_intro, sv_fadein;
static void sv_begin(int kind);
static void sv_update(void);
static void sv_draw(void);
static int save_read(void);
static void save_changed(void);
static int msub, mrow, mdiff = 1, mmode, mchar, mopt, mplayers = 1, m_idle, bgm_n, paused, pause_row;
/* BGM TEST: the game's table at 0x2E01C0 gives the music track for each number 00..11 (tracks 0, 0x11, 0x0E, 1..8,
 * 0x0D of its music table): as BGM files 01, 14, 11, 02, 03, 04, 05, 06, 07, 09, 08, 10. The number wraps both ways
 * (seen in the original: left from 00 gives 11). */
static const int bgm_file[12] = { 1, 14, 11, 2, 3, 4, 5, 6, 7, 9, 8, 10 };
/* The menus open as the original's do (pictures open10_* every 4 frames):
 *   m_tr 1, the main menu after Start: the header comes in over frames 4..16, the items over 28..44, the cursor
 *        lights at 84 and input is taken from about 96 (a press 50 frames in is ignored);
 *   m_tr 2, OPTIONS chosen: the main menu's panel fades out in 44 frames, the picture goes white from 60 to 156,
 *        the options panel comes out of the white from 164 to about 204; the title's music is faded out and
 *        input is taken from 180;
 *   m_tr 3, EXIT in the options: white from 28 to 80, the main menu out of the white by 104 (the original shows its
 *        memory card notice there first; the port has none), the title's music again.
 * Scripted tests skip the waits unless AS_MENUWAIT=1 is set. */
static int m_tr, m_tr_t, m_nowait = -1;
static float m_ga = 1.0f;                       /* all menu pieces are drawn with this strength (the transitions' fades) */
static int m_logo_t;                            /* the logo on black after the opening scene: its frame, 0 = not running */
static int m_cur0, m_sub0;                      /* the cursor and the menu before this frame's input (the cursor's sound) */
/* A list of the main menu (MODE, the difficulties, the stages) opening or closing, as the game's list widget does it
 * (open 0x1A6170, close 0x1A5E10, back 0x1A4B20; seen in the original every 8 frames: o8menu_01_circle_*, _11_circle_*,
 * _15_cross_*): on OK the parent's item goes dim at once, the new list's outlines are traced in thin white lines over
 * 24 frames, the list fades in over 12 frames from frame 19 and takes input (and lights its cursor) from frame 31. On
 * Cross the list stands for 24 frames, fades over 12, and the parent's cursor lights again when it has gone. Scripted
 * tests skip it (m_nowait). m_lt: 1 opening, 2 closing; m_lt_from: the menu before. */
static int m_lt, m_lt_t, m_lt_from;
#define M_ISLIST(s) ((s) == M_MAIN || (s) == M_MODE || (s) == M_DIFF || (s) == M_STAGE)
#define M_DEPTH(s) ((s) == M_MAIN ? 0 : (s) == M_MODE ? 1 : (s) == M_DIFF ? 2 : 3)
/* The logo's build-up, from the game's title task 0x1A6BD0 and its element table 0x2DA390 (frames u from the
 * start; the original's log has the piece sounds at +2457, +2468, ... +2589 after its mode 2, so u = frame - 2446):
 *   13 white letter pieces (cells of title_animation_1, a sheet of 584 x 248), one every 11 frames: each comes in
 *   over 9 frames from three times its size, starting at twice (x) and four times (y) its distance from the
 *   screen's middle, and lands with the shot sound 0x1F;
 *   u 143: a red pattern (title_animation_3, 64 x 64, tiled, scrolling one tile in 120 frames) comes up over 120
 *   frames behind a black stencil with the letters cut out (title_animation_4, 512 x 256 at 64, 102), while the white
 *   pieces fade over 130; the music BGM01 starts;
 *   u 483 (210 frames after the pieces are gone): the bevel (title_animation_2, 528 x 208 at 56, 122) comes up over 120;
 *   u 604: the picture goes white over 90 frames and stays white 150 more; then the title.
 * Every tween is a straight line (the tween engine 0x153F80 with kind 0 at every call of the title task). Read
 * besides: the pieces are added as light (blend source alpha / one) and fade with their group's color, so by
 * the square of the fade; the red pattern's tiles are 65.016 apart (64 * 64 / 63) and the pattern waves sideways
 * (the element's vertex effect 0x159F70: every row of 2.5 lines is moved by 12 * cos of a phase that runs 255 in
 * 50 lines and 0.53125 a frame: a wave of 50 lines that takes 480 frames); a gleam runs down the bevel (effect
 * 0x15A8B0: the bevel's picture added again in a band of 64 lines whose middle goes from line 90 down by
 * 1.0666667 a frame and starts again after 336, strongest in the band's middle); the white-out is a layer whose
 * color rises with its alpha.
 * Places are in the game's 640 x 448 frame. Pictures of the original: open12_<frame> (every 2 to 3 frames). */
#define LG_DY (-16.0f)          /* the logo sequence's place against the element table's numbers (ninth pass, from pictures) */
static float LG_PH, LG_WY, LG_SC;       /* tests (AS_LGPH, AS_LGWY, AS_LGSC): the pattern's wave phase, the wave's line offset, the scroll's offset in tiles */
static GLuint lg_tex[4];                        /* logo_a1.bin .. logo_a4.bin (make_port_data.py); without them the logo fades in as before */
static const float lg_piece[13][4] = {          /* x, y, width on the screen, x of the cell in the sheet (cells are 124 high; the second row's are at y 124) */
    { 66, 125, 128, 0 }, { 194, 125, 78, 128 }, { 272, 125, 34, 206 }, { 306, 125, 76, 240 }, { 382, 125, 176, 316 },
    { 89, 198, 106, 0 }, { 127, 198, 106, 106 }, { 233, 198, 52, 212 }, { 285, 198, 50, 264 }, { 335, 198, 50, 314 },
    { 385, 198, 56, 364 }, { 429, 198, 80, 420 }, { 497, 198, 78, 500 } };
static int mrank, m_unlock, m_go, m_fx, m_fx_to;
static GLuint titlebg_tex, titlebg2_tex, ages_tex;
static Model *m_psel[2];                        /* PLAYER SELECT's own two models (psel1.bin, psel2.bin), loaded while it shows */
static float psel_t[2];                         /* how far each has come forward: 0 at the back, 1 in front */

/* ---------------------------------------------------------------- the ranking */
/* Eight places for each difficulty (EASY, NORMAL, HARD and the port's RETRO), each starting with the game's table.
 * hiscore.txt: first five plain numbers, the top five of NORMAL (all that older builds of the port wrote and read),
 * then a line "R <difficulty> <place> <score> <name>" for every place. A file with only the five numbers is taken
 * as NORMAL scores by "AAA". */
typedef struct { int score; char name[4]; } RankEnt;
static RankEnt rank_tab[4][8];
static const RankEnt rank_default[8] = { { 5000000, "MSR" }, { 4000000, "MNM" }, { 3000000, "YKT" }, { 2000000, "MIN" },
                                         { 1000000, "TKP" }, { 750000, "HUG" }, { 500000, "ASF" }, { 250000, "A/S" } };
static void save_changed(void);

/* The STAGE records (the game's save block 0x3E01D0 from +0x180: four difficulties, four kinds, six stages, eight
 * places of 12 bytes: value, rank word, name; init 0x2A68A0, place search 0x1B1BF0, insert 0x1B1960; filled by the
 * result task 0x1AE9D0 for every player after a result's count-up, in STORY as in STAGE ATTACK, for stages 1 to 6):
 *   kind 0 STAGE SCORE: the score earned in the stage with its bonuses; 1 CLEAR TIME in frames (less is better);
 *   2 the kills; 3 the highest combo.
 * When any of the four makes its table the result's name entry opens; when the name is done all four are put in
 * with the stage's rank letter. Defaults (every difficulty and stage): 1,000,000 down to 300,000; 210 to 280
 * seconds; 150 down to 80 (kills and combo); ranks S S A A B B C C; names as the TOTAL table's.
 * sv_top: the HUD's TOP is one value for all difficulties and modes in the game (0x3E2768, 5,000,000 at first),
 * raised whenever a score passes it, and kept in the save. */
typedef struct { int v, rank; char name[4]; } SaEnt;
static SaEnt sa_tab[4][4][6][8];
static int sv_top = 5000000;
static int mkind, mstage;                       /* the ranking screen: 0 TOTAL SCORE, 1..4 the stage kinds; the stage 0..5 */
static int rk_t = 1000, rk_dir;                 /* frames since the ranking's last change (its rows slide in again); the kind's direction */

static void sa_defaults(void)
{
    int d, k, s, i;
    for (d = 0; d < 4; d++) for (k = 0; k < 4; k++) for (s = 0; s < 6; s++) for (i = 0; i < 8; i++) {
        SaEnt *e = &sa_tab[d][k][s][i];
        e->v = k == 0 ? 1000000 - 100000 * i : k == 1 ? (210 + 10 * i) * 60 : 150 - 10 * i;
        e->rank = 1 + i / 2;
        memcpy(e->name, rank_default[i].name, 4);
    }
}

/* the place a value would take, or -1 (a tie goes below; for the time: the first place that is empty or slower) */
static int sa_place(int d, int k, int s, int v)
{
    const SaEnt *t;
    int i;
    if (s < 0 || s >= 6) return -1;
    t = sa_tab[d & 3][k][s];
    for (i = 0; i < 8; i++) if (k == 1 ? (t[i].v <= 0 || v < t[i].v) : t[i].v < v) return i;
    return -1;
}

static void sa_insert(int d, int k, int s, int v, int rank, const char *name)
{
    SaEnt *t;
    int i = sa_place(d, k, s, v), j;
    if (i < 0) return;
    t = sa_tab[d & 3][k][s];
    for (j = 7; j > i; j--) t[j] = t[j - 1];
    t[i].v = v; t[i].rank = rank;
    snprintf(t[i].name, sizeof t[i].name, "%s", name);
}

/* a player's four values of the stage just cleared */
static void sa_values(int n, int *v)
{
    v[0] = sa_gain[n]; v[1] = (int)result[n].clear_frames; v[2] = result[n].kill / 100; v[3] = result[n].combo / 100;
}

static int sa_due(int n)
{
    int v[4], k;
    if (boss_only || stage >= 6) return 0;      /* the last stage keeps no records (the game's place search) */
    sa_values(n, v);
    for (k = 0; k < 4; k++) if (sa_place(difficulty, k, stage, v[k]) >= 0) return 1;
    return 0;
}

static void sa_record(int n, const char *name)
{
    int v[4], k;
    if (boss_only || stage >= 6) return;
    sa_values(n, v);
    for (k = 0; k < 4; k++) sa_insert(difficulty, k, stage, v[k], result[n].rank, name);
    save_changed();
}

/* (The ranking is part of the save file now, as_save.txt: as_save.h. hiscore.txt is only read, once, when there is
 * no save yet.) */
static void rank_save(void) { save_changed(); }

/* puts a score into a difficulty's table; returns the place or -1 */
static int rank_insert(int d, int score, const char *name)
{
    int i, k;
    RankEnt *t = rank_tab[d & 3];
    if (score <= 0) return -1;
    for (i = 0; i < 8; i++) if (t[i].score == score && !strcmp(t[i].name, name)) return -1;    /* noted already */
    for (i = 0; i < 8; i++)
        if (score > t[i].score) {
            for (k = 7; k > i; k--) t[k] = t[k - 1];
            t[i].score = score;
            snprintf(t[i].name, sizeof t[i].name, "%s", name);
            return i;
        }
    return -1;
}

static void rank_load(void)
{
    FILE *f;
    int d, i, old[5], nold = 0, lines = 0;
    for (d = 0; d < 4; d++) memcpy(rank_tab[d], rank_default, sizeof rank_default);
    sa_defaults();
    if (save_read()) { hiscore = sv_top; return; }      /* the save file (as_save.h) */
    if ((f = data_open("hiscore.txt", 0))) {        /* no save yet: the older builds' file, carried into the save when it is made */
        char line[96], name[4];
        while (fgets(line, sizeof line, f)) {
            int sc;
            if (line[0] == 'R') {
                if (sscanf(line + 1, "%d %d %d %3s", &d, &i, &sc, name) == 4 && d >= 0 && d < 4 && i >= 0 && i < 8) {
                    rank_tab[d][i].score = sc;
                    memcpy(rank_tab[d][i].name, name, 4);
                    lines++;
                }
            } else if (nold < 5 && sscanf(line, "%d", &sc) == 1) old[nold++] = sc;
        }
        fclose(f);
        if (!lines) for (i = 0; i < nold; i++) rank_insert(1, old[i], "AAA");
    }
    for (d = 0; d < 4; d++) if (rank_tab[d][0].score > sv_top) sv_top = rank_tab[d][0].score;
    hiscore = sv_top;
}

/* One game keeps one entry in the table (the result screen's name entry, further down): */
static int run_named[2], run_last[2];          /* this game's entry: named already, its last score */
static char run_name[2][4];
static void rank_note_player(int n, int score);
static void run_reset(void) { memset(run_named, 0, sizeof run_named); memset(run_last, 0, sizeof run_last); }

/* a score of the running game (as_view.c's hiscore_note): whose it is follows from the score */
static void rank_note(int score)
{
    rank_note_player(pl[1].active && pl[1].score == score && !(pl[0].active && pl[0].score == score), score);
}

/* the extras the original keeps locked until the game is cleared */
/* The game's rule (its save block's cleared word per difficulty, bit n = stage n + 1, bit 6 = the game; menu
 * rules 0x1A7DD0): the MODE menu shows once any difficulty has bit 6; the fourth difficulty once NORMAL or HARD has
 * it (EASY alone does not open it); in STAGE ATTACK a difficulty with no cleared stage is gray and stepped over and
 * only the cleared stages are listed. The port's older mark (unlock 1 with no cleared words: a save made before the
 * eighth pass, or unlock.txt) counts as NORMAL cleared in full; AS_UNLOCK=1 as every difficulty cleared. */
static int menu_unlocked(void)
{
    const char *e = getenv("AS_UNLOCK");
    FILE *f;
    int d;
    if (e && atoi(e) == 1) { for (d = 0; d < 4; d++) sv_cleared[d] = 0x7F; return 1; }
    if ((e = getenv("AS_CLEARED"))) {               /* a test: the four cleared words, e.g. AS_CLEARED=5,127,0,0 */
        int c[4] = { 0, 0, 0, 0 };
        sscanf(e, "%d,%d,%d,%d", &c[0], &c[1], &c[2], &c[3]);
        for (d = 0; d < 4; d++) sv_cleared[d] = c[d] & 0x7F;
    }
    if (!sv_unlock && (f = data_open("unlock.txt", 0))) { fclose(f); sv_unlock = 1; }      /* the older builds' mark: goes into the save */
    if (sv_unlock && !((sv_cleared[0] | sv_cleared[1] | sv_cleared[2] | sv_cleared[3]) & 0x40)) sv_cleared[1] = 0x7F;
    return ((sv_cleared[0] | sv_cleared[1] | sv_cleared[2] | sv_cleared[3]) & 0x40) != 0;
}
static int menu_ndiff(void) { return ((sv_cleared[1] | sv_cleared[2]) & 0x40) ? 4 : 3; }

/* at the start of the program: the ranking and the title's pictures */
static void menu_load(void)
{
    if (getenv("AS_LGPH")) LG_PH = (float)atof(getenv("AS_LGPH"));
    if (getenv("AS_LGWY")) LG_WY = (float)atof(getenv("AS_LGWY"));
    if (getenv("AS_LGSC")) LG_SC = (float)atof(getenv("AS_LGSC"));
    rank_load();
    titlebg_tex = load_image("title_bg.bin", NULL, NULL);
    titlebg2_tex = load_image("title_bg2.bin", NULL, NULL);
    ages_tex = load_image("title_ages.bin", NULL, NULL);
    for (int k = 0; k < 2; k++) {                   /* the two patterns repeat */
        GLuint t = k ? titlebg2_tex : titlebg_tex;
        if (!t) continue;
        glBindTexture(GL_TEXTURE_2D, t);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    }
    m_unlock = menu_unlocked();
}

static void menu_enter(void)
{
    msub = M_PRESS; mrow = 0; m_idle = 0; paused = 0; m_go = 0; m_fx = 0; m_logo_t = 0; m_tr = 0; m_lt = 0;
    m_unlock = menu_unlocked();
    if (!m_unlock) mmode = 0;
    if (mdiff >= menu_ndiff()) mdiff = 1;
}

static void menu_to_title(void)
{
    int i;
    for (i = 0; i < 2; i++) if (pl[i].active) rank_note_player(i, pl[i].score);
    run_reset();
    if (stage != 0 || scene_dirty) load_stage(0);
    scene_dirty = 0;
    stage_reset(0); gstate = GS_TITLE; gstate_t = 0; menu_stage = 0;
    se_stop_loops();
    menu_enter();
    /* a game has ended: the save panel on black (the original's main loop, state 5), then the title and its music,
       BGM14 (the original's log: track 0x11 when the title comes) */
    sv_begin(SVK_END);
}

/* a change of screen through white, as the original's: the picture goes white in MFX_T frames, then to is done
 * (1 = PLAYER SELECT, 2 = the game) and the white fades */
#define MFX_T 10
static int m_fx_len = MFX_T;
static void menu_fx(int to)
{
    /* into the game the picture goes white after the pose (the player select's end callback, 0x161DA0 -> 0x153C00,
       read as 120 frames). Measured in the original (pictures every 6 frames from the OK): the pose stands 120 frames,
       then the picture's mean rises in a straight line from 20 to white in 105 frames and the game's loading cuts in
       (224 frames from the OK to the mode change). Scripted tests keep the short one. */
    m_fx_len = to == 2 && !(getenv("AS_SCRIPT") && !getenv("AS_MENUWAIT")) ? 105 : MFX_T;
    m_fx = m_fx_len; m_fx_to = to;
}

static void psel_free(void)
{
    int k;
    for (k = 0; k < 2; k++) if (m_psel[k]) { free_model(m_psel[k]); m_psel[k] = NULL; }
}

static void menu_start_game(void)
{
    psel_free();
    run_reset();
    p1_char = mchar;
    sc_stage = mmode ? menu_stage : 0; sc_keep = 0; sc_two = mplayers == 2; sc_skip = 0;
    /* (STAGE ATTACK has no approach scene before its stage: hdAsCtlProc) */
    if (mmode || !scene_begin(4, sc_stage)) { scene_start_stage(); flash_white(1.0f, 20); }
}

/* one frame of the title and its menus */
static void menu_update(void)
{
    int up = 0, down = 0, left = 0, right = 0, ok = 0, back = 0, stop = 0, i, any, nd = menu_ndiff(), sl = 0, sr = 0;
    for (i = 0; i < 2; i++) {
        up |= pad[i].mz < -0.5f && !(pad_prev[i].mz < -0.5f); down |= pad[i].mz > 0.5f && !(pad_prev[i].mz > 0.5f);
        left |= pad[i].mx < -0.5f && !(pad_prev[i].mx < -0.5f); right |= pad[i].mx > 0.5f && !(pad_prev[i].mx > 0.5f);
        ok |= (pad[i].a && !pad_prev[i].a) || (pad[i].start && !pad_prev[i].start) || (pad[i].r && !pad_prev[i].r);
        back |= pad[i].b && !pad_prev[i].b;
        stop |= pad[i].select && !pad_prev[i].select;
        sl |= pad[i].l && !pad_prev[i].l; sr |= pad[i].r && !pad_prev[i].r;
    }
    any = up | down | left | right | ok | back;
    if (rk_t < 1000) rk_t++;
    if (sv_on) { sv_update(); return; }             /* a save panel (as_save.h): nothing else runs */
    if (sv_fadein > 0) sv_fadein--;
    if (gstate_t < 20) return;
    if (m_fx > 0) {                                 /* going white: nothing else happens */
        white_step = 0; white_a = 1.0f - (float)(m_fx - 1) / (float)m_fx_len;
        if (--m_fx == 0) {
            if (m_fx_to == 1) {
                msub = M_PSEL; m_go = 0; flash_white(1.0f, 20);
                for (i = 0; i < 2; i++) {
                    if (!m_psel[i]) m_psel[i] = load_model(i ? "psel2.bin" : "psel1.bin", 0);
                    psel_t[i] = i == mchar ? 1.0f : 0.0f;
                }
            }
            else menu_start_game();
        }
        return;
    }
    if (m_go > 0) {                                 /* PLAYER SELECT, chosen: the pose, then the game */
        /* the game waits for the pose animation's end (an end callback, no counter): 2.0 s = 120 frames (the port had
           80, which scripted tests keep) */
        if (++m_go > (m_nowait > 0 ? 80 : 120)) { m_go = 0; menu_fx(2); }
        return;
    }
    if (m_nowait < 0) m_nowait = getenv("AS_SCRIPT") && !getenv("AS_MENUWAIT");
    if (m_tr) {                                     /* a menu opening (see m_tr above): no input until it is open */
        if (m_nowait) m_tr_t = m_tr == 2 && m_tr_t < 159 ? 159 : m_tr == 3 && m_tr_t < 81 ? 81 : 1000;
        m_tr_t++;
        if (m_tr == 1) { if (m_tr_t >= 96) m_tr = 0; }
        else if (m_tr == 2) {
            white_step = 0;
            white_a = m_nowait || m_tr_t < 60 ? 0 : m_tr_t < 156 ? (float)(m_tr_t - 60) / 96.0f : m_tr_t < 164 ? 1.0f : 1.0f - (float)(m_tr_t - 164) / 40.0f;
            if (m_tr_t == 160) { msub = M_OPTIONS; mopt = 0; }
            if (m_tr_t == 180 || (m_nowait && m_tr_t == 160)) music_fade(0, 0);     /* the options screen is silent but for its BGM TEST: the game cuts the music (BgmStop 0x154710) */
            if (m_tr_t >= 204 || (m_nowait && m_tr_t >= 160)) { m_tr = 0; white_a = 0; }
            else if (m_tr_t >= 180) goto take_input;
        } else {
            white_step = 0;
            white_a = m_nowait || m_tr_t < 28 ? 0 : m_tr_t < 80 ? (float)(m_tr_t - 28) / 52.0f : m_tr_t < 84 ? 1.0f : 1.0f - (float)(m_tr_t - 84) / 20.0f;
            if (m_tr_t == 82) msub = M_BARE;        /* out of the white onto the bare title picture */
            /* then the save panel; after it the main menu opens again with the title's music (as_save.h; the
               original: its save task starts 156 frames after EXIT, track 0x11 is asked for when the panel has gone) */
            if (m_tr_t >= 104 || (m_nowait && m_tr_t >= 82)) { m_tr = 0; white_a = 0; sv_begin(SVK_OPTIONS); }
        }
        return;
    }
    if (m_lt) {                                     /* a list opening or closing: no input until it is done */
        if (!M_ISLIST(msub) || ++m_lt_t >= (m_lt == 1 ? 31 : 36)) m_lt = 0;
        else return;
    }
take_input:
    /* The menus' sounds as the original asks for them (its log): the cursor 0x46, OK 0x47 (also Start at the title),
       back 0x48, and the start jingle 0x4F when the player is chosen. (The port had the voice 0x1E for all of it.) */
    /* In the options (the original's log open8 / open10): 0x46 for up and down and for left and right on SOUND and
       VIBRATION, nothing for left and right on BGM TEST, Circle only answers on EXIT (0x47). */
    /* (in the main menu and its lists 0x46 sounds only when the cursor really moves, and not with an OK or a back on
       the same frame (list input 0x1B4970: OK, then Cross, then up, then down): tested after the switch below) */
    m_cur0 = msub == M_MAIN ? mrow : msub == M_MODE ? mmode : msub == M_DIFF ? mdiff : msub == M_STAGE ? menu_stage : -1; m_sub0 = msub;
    if (m_cur0 >= 0 && (ok || back)) up = down = 0;
    if (m_cur0 < 0 && msub != M_PRESS && msub != M_RANKING && (up || down || ((left || right) && (msub == M_PSEL || (msub == M_OPTIONS && mopt < 2))))) se_play(0x46);
    if (demo != 9) {
        if (ok && msub == M_PSEL) { se_play(0x4F); music_fade(0, 0); }     /* the game cuts the music here (BgmStop) */
        else if (ok && msub != M_RANKING && (msub != M_OPTIONS || mopt == 3)) se_play(0x47);
        else if (back && msub != M_PRESS && msub != M_MAIN && msub != M_PSEL && msub != M_RANKING) se_play(0x48);
    }
    if (msub == M_PSEL)                             /* the chosen one steps forward, the other back */
        for (i = 0; i < 2; i++) {
            psel_t[i] += i == mchar ? 1.0f / 20.0f : -1.0f / 20.0f;
            psel_t[i] = psel_t[i] < 0 ? 0 : psel_t[i] > 1 ? 1 : psel_t[i];
        }
    switch (msub) {
    case M_PRESS:
        /* The attract sequence as the original runs it (seen from its logos on, pictures op4_*, frames from its
           mode 2): the opening scene from 870 to 2440 between black bars (BGM11; the story in three text pictures
           that come in at about 1060, 1480 and 1900 and go at 2110..2200; the music fades from 2232), then the
           logo on black from 2480 (BGM01 at 2590), the picture white from 3160 to 3300, then the title, which
           goes back to the logos after 180 seconds alone. The port leaves the two company logos out, starts with
           the opening (not in scripted tests) and shows it again after 180 idle seconds; any button ends it.
           (The port used to run the scene behind the title's logo and PRESS START after 20 idle seconds, without
           text, bars or music, for good.) */
        if (demo == 9) {
            fade = demo_t < 120 ? 1.0f - demo_t / 120.0f : demo_t > 1530 ? (demo_t - 1530) / 60.0f : 0;
            if (demo_t == 1380) music_fade(120, 0);
            if (any || demo_t >= 1595) {
                demo = 0; fov_half_deg = game_fov; zfar = 30000.0f; view_up[0] = 0; view_up[1] = 1; view_up[2] = 0; m_idle = 0; fade = 0;
                if (any) { flash_white(1.0f, 30); music_track(14); }
                else m_logo_t = 1;
            }
            break;
        }
        if (m_logo_t > 0) {                         /* the logo on black, then white, then the title */
            m_logo_t += 1;
            if (m_logo_t == 2 && !lg_tex[0]) {
                char nm[24];
                for (i = 0; i < 4; i++) { snprintf(nm, sizeof nm, "logo_a%d.bin", i + 1); lg_tex[i] = load_image(nm, NULL, NULL); }
                if (lg_tex[2]) {                    /* the red pattern repeats */
                    glBindTexture(GL_TEXTURE_2D, lg_tex[2]);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
                }
            }
            if (lg_tex[0] && m_logo_t >= 11 && m_logo_t <= 143 && m_logo_t % 11 == 0) se_play(0x1F);       /* a piece lands */
            if (m_logo_t == 145) music_track(1);
            if (any || m_logo_t >= 850) { m_logo_t = 0; flash_white(1.0f, 40); music_track(14); m_idle = 0; }
            break;
        }
        if (ok) { msub = M_MAIN; mrow = 0; m_tr = 1; m_tr_t = 0; }
        else if (++m_idle > 10800) scene_begin(9, 0);       /* 180 seconds alone: the opening again */
        break;
    case M_MAIN:
        mrow = (mrow + down + 3 * up) & 3;
        /* without a second pad 2PLAYERS is gray and the cursor steps over it (the original: down from 1PLAYER
           lands on OPTIONS, up from OPTIONS on 1PLAYER) */
        if (mrow == 1 && !pad2_present()) mrow = up ? 0 : 2;
        if (mrow != m_cur0) se_play(0x46);
        /* (Cross does nothing in the game's main menu) */
        if (ok) {
            /* the game's order (menu tree 0x3A37E0): 1PLAYER -> MODE (when it is open) -> difficulty -> stage (STAGE
               ATTACK) -> PLAYER SELECT; 2PLAYERS goes to the difficulty at once: STAGE ATTACK is for one player. The
               difficulty's cursor stands on NORMAL every time it opens. (The port had the mode after the difficulty.) */
            if (mrow < 2) { mplayers = mrow + 1; mmode = 0; mdiff = 1; msub = mrow == 0 && m_unlock ? M_MODE : M_DIFF; }
            else if (mrow == 2) { m_tr = 2; m_tr_t = 0; }       /* through the white (m_tr above) */
            else { msub = M_RANKING; mrank = 0; rk_t = 1000; }
        }
        break;
    case M_MODE:                                    /* only when open */
        if (up || down) { mmode ^= 1; se_play(0x46); }
        if (back) msub = M_MAIN;                    /* (mmode is set again when the list opens) */
        else if (ok) {
            msub = M_DIFF; mdiff = 1;
            if (mmode) for (mdiff = 0; mdiff < nd - 1 && !(sv_cleared[mdiff] & 0x3F); mdiff++) ;     /* STAGE ATTACK: the first difficulty with a cleared stage */
        }
        break;
    case M_DIFF:
        for (i = 0; i < nd && (up || down); i++) {  /* in STAGE ATTACK a difficulty with no cleared stage is stepped over */
            mdiff = (mdiff + down + (nd - 1) * up) % nd;
            if (!mmode || (sv_cleared[mdiff] & 0x3F)) break;
        }
        if (back) msub = mplayers == 1 && m_unlock ? M_MODE : M_MAIN;
        else if (ok && (!mmode || (sv_cleared[mdiff] & 0x3F))) {
            difficulty = mdiff;
            hiscore = sv_top;
            if (mmode) { msub = M_STAGE; for (menu_stage = 0; menu_stage < 5 && !(sv_cleared[mdiff] >> menu_stage & 1); menu_stage++) ; if (menu_stage >= menu_nstage) menu_stage = 0; }
            else menu_fx(1);
        }
        if (msub == M_DIFF && m_sub0 == M_DIFF && mdiff != m_cur0) se_play(0x46);
        break;
    case M_STAGE:                                   /* STAGE ATTACK: the cleared stages of the difficulty */
        for (i = 0; i < 6 && (up || down); i++) {
            menu_stage = (menu_stage + down + 5 * up) % 6;
            if ((sv_cleared[mdiff] >> menu_stage & 1) && menu_stage < menu_nstage) break;
        }
        if (back) msub = M_DIFF; else if (ok) menu_fx(1);
        if (msub == M_STAGE && menu_stage != m_cur0) se_play(0x46);
        break;
    case M_PSEL:
        if (left || right) mchar ^= 1;
        /* (Cross does not go back from PLAYER SELECT in the game: seen in the original and read, 0x160670) */
        if (ok) m_go = 1;
        break;
    case M_OPTIONS:
        i = mopt;
        mopt = (mopt + down + 3 * up) & 3;
        if (mopt != i && mopt != 2) music_fade(0, 0);       /* leaving BGM TEST ends its music at once (the game's 0x154710) */
        if (mopt == 0 && (left || right)) opt_mono ^= 1;
        if (mopt == 1 && (left || right)) { opt_vib ^= 1; if (opt_vib) rumble(160, 12); }
        if (mopt == 2) {
            bgm_n = (bgm_n + right + 11 * left) % 12;
            if (ok) music_track(bgm_file[bgm_n]);
            if (stop) music_fade(0, 0);
        }
        if (back || (mopt == 3 && ok)) { m_tr = 3; m_tr_t = 0; }       /* out through the white, back to the title's music */
        break;
    case M_BARE:
        break;
    default: {                                      /* the ranking: a difficulty's table of one of five kinds */
        /* the game: L1 / R1 step through the five kinds (they wrap), left / right through the six stages of the
           four stage kinds, each with the cursor sound. The port's pad has no L1 / R1 of its own here: the fire
           stick left / right (or Select for the next) changes the kind. */
        /* Eighth pass: the pad's L and R shoulders are the game's L1 and R1 here (the fire stick and Select stay as
           other ways). Every change makes the rows slide in again (list class 0x33, 0x1B20F0: row i from 48 to the
           right and from no alpha, over 6 frames, starting 3 i frames after the change; on a change of kind the two
           title words come in the same way, from the left with R1 and from the right with L1); changes are taken
           while the rows slide; only Cross (the port's B) leaves, and not before the last row stands (28 frames);
           Circle and Start do nothing. No sound for leaving. */
        int kl = sl, kr = stop | sr;
        for (i = 0; i < 2; i++) { kl |= pad[i].fx < -0.5f && !(pad_prev[i].fx < -0.5f); kr |= pad[i].fx > 0.5f && !(pad_prev[i].fx > 0.5f); }
        if (kl || kr) { mkind = (mkind + kr + 4 * kl) % 5; se_play(0x46); rk_t = 0; rk_dir = kr ? -1 : 1; }
        if (mkind && (left || right)) { mstage = (mstage + right + 5 * left) % 6; se_play(0x46); rk_t = 0; rk_dir = 0; }
        if (up || down) { mrank = (mrank + down + (nd - 1) * up) % nd; se_play(0x46); rk_t = 0; rk_dir = 0; }
        if (back && rk_t >= 28) msub = M_MAIN;
        break; }
    }
    /* a list of the main menu opened or left: its transition (m_lt above) */
    if (msub != m_sub0 && M_ISLIST(msub) && M_ISLIST(m_sub0) && !m_nowait) {
        m_lt = M_DEPTH(msub) > M_DEPTH(m_sub0) ? 1 : 2; m_lt_t = 0; m_lt_from = m_sub0;
    }
}

static int menu_stage_attack(void) { return mmode != 0; }

static int pause_leave;         /* frames since RETURN TO TITLE was chosen (0: not) */

/* Start in the game: the pause menu. Returns 1 while the game stands still. */
static int pause_update(void)
{
    int i, up = 0, down = 0, ok = 0, start = 0;
    for (i = 0; i < 2; i++) {
        up |= pad[i].mz < -0.5f && !(pad_prev[i].mz < -0.5f); down |= pad[i].mz > 0.5f && !(pad_prev[i].mz > 0.5f);
        ok |= (pad[i].a && !pad_prev[i].a) || (pad[i].r && !pad_prev[i].r);
        /* only a player who is in play can pause (the game's 0x145210: a pad whose player's active word is set; a
           player who is out of lives or already in the exit cannot) */
        start |= pl[i].active && !(pl[i].flags & (PF_OUT | PF_EXITED)) && pad[i].start && !pad_prev[i].start;
    }
    if (pause_leave) {
        /* RETURN TO TITLE was chosen. The game (hdAsCtlProc on game flag 2; run in the original with a memory card):
           the music goes over 20 frames, the picture goes black over 10 (the pause UI's state 10; closed about 14
           frames after the choice), NOW LOADING while it reads (the main loop's save state came 320 frames after the
           choice in the emulator), then the save panel as after a game over, then the title. */
        pause_leave++;
        fade = (float)(pause_leave - 1) / 10.0f; if (fade > 1) fade = 1;
        if (pause_leave > 15) { pause_leave = 0; menu_to_title(); }
        return 1;
    }
    if (!paused) {
        if (start && gstate == GS_PLAY) { paused = 1; pause_row = 0; return 1; }       /* (the original's pause makes no sound: its log) */
        return 0;
    }
    if (up || down) pause_row ^= 1;
    if (start || (ok && pause_row == 0)) paused = 0;
    else if (ok) { if (m_nowait) menu_to_title(); else { pause_leave = 1; music_fade(20, 0); } }
    return 1;
}

/* ---------------------------------------------------------------- drawing: the pieces */
#define MS (480.0f / 448.0f)
#define MA(a) (0xFFFFFF00u | (uint32_t)((a) * 255.0f))
#define MT(a) (0xDDDDDD00u | (uint32_t)((a) * 255.0f))   /* the letters are a light gray in the original */
#define MPULSE (0.5f - 0.5f * cosf((float)frame_no * 0.105f))
static const float P_HEXB[4] = { 244, 196, 74, 42 }, P_HEX[4] = { 364, 4, 50, 34 }, P_HEXL[4] = { 380, 132, 50, 34 },
                   P_C1[4] = { 260, 60, 32, 66 }, P_C2[4] = { 292, 60, 34, 66 }, P_RUNL[4] = { 304, 4, 30, 18 },
                   P_RUNR[4] = { 284, 4, 30, 18 }, P_SQ[4] = { 492, 4, 18, 18 }, P_CUR[4] = { 418, 2, 68, 20 };

/* a piece of the UI sheet at x, y in the size w, h of the 640 x 448 frame */
static void mq(float px, float py, float pw, float ph, float x, float y, float w, float h, uint32_t rgba)
{
    if (m_ga < 1.0f) rgba = (rgba & 0xFFFFFF00u) | (uint32_t)((float)(rgba & 255) * (m_ga < 0 ? 0 : m_ga));
    blit(ui_tex, ui_w, ui_h, px, py, pw, ph, x, y * MS, w, h * MS, rgba);
}

/* piece s as wide as w: its ends (cl and cr texels) as they are, the middle stretched */
static void mh3(const float *s, float cl, float cr, float x, float y, float w, uint32_t rgba)
{
    if (cl > 0) mq(s[0], s[1], cl, s[3], x, y, cl, s[3], rgba);
    mq(s[0] + cl, s[1], s[2] - cl - cr, s[3], x + cl, y, w - cl - cr, s[3], rgba);
    if (cr > 0) mq(s[0] + s[2] - cr, s[1], cr, s[3], x + w - cr, y, cr, s[3], rgba);
}

/* piece s as tall as h: its top ct and bottom cb texels as they are, the middle stretched */
static void mv3(const float *s, float ct, float cb, float x, float y, float h, uint32_t rgba)
{
    mq(s[0], s[1], s[2], ct, x, y, s[2], ct, rgba);
    mq(s[0], s[1] + ct, s[2], s[3] - ct - cb, x, y + ct, s[2], h - ct - cb, rgba);
    mq(s[0], s[1] + s[3] - cb, s[2], cb, x, y + h - cb, s[2], cb, rgba);
}

/* piece s as a box w by h: corners of c texels as they are, edges and middle stretched */
static void mbox(const float *s, float c, float x, float y, float w, float h, uint32_t rgba)
{
    int i;
    for (i = 0; i < 3; i++) {
        float sy = i == 0 ? s[1] : i == 1 ? s[1] + c : s[1] + s[3] - c, sh = i == 1 ? s[3] - 2 * c : c;
        float dy = i == 0 ? y : i == 1 ? y + c : y + h - c, dh = i == 1 ? h - 2 * c : c;
        mq(s[0], sy, c, sh, x, dy, c, dh, rgba);
        mq(s[0] + c, sy, s[2] - 2 * c, sh, x + c, dy, w - 2 * c, dh, rgba);
        mq(s[0] + s[2] - c, sy, c, sh, x + w - c, dy, c, dh, rgba);
    }
}

/* words in the sheet's letters, 10 x 16 a letter, from x, y */
static void mtext(float x, float y, const char *s, uint32_t rgba)
{
    for (; *s; s++, x += 10) {
        int g = (*s >= 'a' && *s <= 'z' ? *s - 32 : *s) - 32;
        if (g > 0 && g < 64) mq((float)(g % 16) * 10, (float)(g / 16) * 16, 10, 16, x, y, 10, 16, rgba);
    }
}

/* the same letters enlarged by sc (the ranking's lines); small letters, which the sheet lacks, come from the
 * game's font. Returns the x after the last letter. */
static float mtext_big(float x, float y, float sc, const char *s, uint32_t rgba)
{
    char one[2] = { 0, 0 };
    for (; *s; s++, x += 10 * sc) {
        int g = *s - 32;
        if (*s >= 'a' && *s <= 'z') { one[0] = *s; text(x + 1.0f * sc, (y + 3.0f * sc) * MS, 3.0f, 0, rgba >> 8, one); }
        else if (g > 0 && g < 64) mq((float)(g % 16) * 10, (float)(g / 16) * 16, 10, 16, x, y, 10 * sc, 16 * sc, rgba);
    }
    return x;
}

/* the same with its middle at cx */
static float mtextc(float cx, float y, const char *s, uint32_t rgba)
{
    float x = floorf(cx - (float)strlen(s) * 5);
    mtext(x, y, s, rgba);
    return x;
}

/* the frame around the choice, w wide and 20 high from x, y; it glows and fades */
static void mcursor(float x, float y, float w)
{
    mh3(P_CUR, 8, 8, x, y, w, MA(0.35f + 0.65f * MPULSE));
}

/* a hint bar's line: fmt is words and one-letter button pictures (t s o x for the triangle, square, circle and
 * cross, u d l r for the arrows), separated by blanks; each one's x follows as an int */
static void mhint(float y, const char *fmt, ...)
{
    static const char icons[] = "tsoxudlr";
    va_list ap;
    char tok[24];
    va_start(ap, fmt);
    while (*fmt) {
        int n = 0, x;
        const char *q;
        while (*fmt == ' ') fmt++;
        while (*fmt && *fmt != ' ' && n < 23) tok[n++] = *fmt++;
        tok[n] = 0;
        if (!n) break;
        x = va_arg(ap, int);
        if (n == 1 && (q = strchr(icons, tok[0]))) mq((float)(q - icons) * 16, 96, 16, 16, (float)x, y, 16, 16, 0xFFFFFFFF);
        else mtext((float)x, y, tok, MT(1));
    }
    va_end(ap);
}

/* a header: the large hexagon and a green word of the sheet tex at wx, wy */
static uint32_t m_pc = 0xFFFFFFFF;              /* the color of the panel pieces that follow (the options panel is see-through) */
static void mhead(float x, float y, float w) { mh3(P_HEXB, 24, 24, x, y, w, m_pc); }
static void mword(GLuint tex, int tw, int th, float px, float py, float pw, float ph, float x, float y)
{
    blit(tex, tw, th, px, py, pw, ph, x, y * MS, pw, ph * MS, m_ga < 1.0f ? (m_pc & 0xFFFFFF00u) | (uint32_t)((float)(m_pc & 255) * (m_ga < 0 ? 0 : m_ga)) : m_pc);
}

/* a menu item: the bright hexagon. state 0 out of reach, 1 to choose from, 2 under the cursor, 3 chosen before */
static void mitem(float x, float y, float w, const char *label, int state)
{
    static const float hex_a[4] = { 0.16f, 0.45f, 1.0f, 0.62f }, txt_a[4] = { 0.55f, 1.0f, 1.0f, 1.0f };
    float cx = floorf(x + w / 2) - 1;
    mh3(P_HEXL, 18, 18, x, y, w, MA(state == 2 ? 0.9f + 0.1f * MPULSE : hex_a[state]));
    mtextc(cx, y + 7, label, MT(txt_a[state]));
    if (state >= 2) mcursor(x + 23, y + 6, w - 46);
}

/* an option row: the bright bar, with or without its cut corners */
static void mrowbar(float x, float y, float w, int cutl, int cutr, float a)
{
    mq(cutl ? 284 : 260, 28, 14, 26, x, y, 14, 26, MA(a));
    mq(298, 28, 22, 26, x + 14, y, w - 28, 26, MA(a));
    mq(cutr ? 320 : 344, 28, 14, 26, x + w - 14, y, 14, 26, MA(a));
}

/* the brackets of a panel: a left one from x, y, h tall, with its bar going on to the right for run; a right one
 * ending at x, y, h tall, with its bar coming from x0 */
static void mbracket_l(float x, float y, float h, float run)
{
    mv3(P_C1, 16, 40, x, y, h, m_pc);
    mh3(P_RUNL, 0, 18, x + 32, y + h - 18, run, m_pc);
}

static void mbracket_r(float x, float y, float h, float x0)
{
    mh3(P_RUNR, 18, 0, x0, y, x - x0, m_pc);
    mv3(P_C2, 40, 16, x, y, h, m_pc);
}

/* ---------------------------------------------------------------- drawing: the screens */
/* The title's picture: two drifting patterns, the logo, the SEGA AGES line (without the collection's "Press the
 * SELECT button" line above it). Behind the menus all of it is dark. Places measured in the reference (480 lines):
 * logo 528 x 210 at 56, 87; SEGA AGES picture 369 x 74 at 136, 375; PRESS START BUTTON 302 x 27 at 168, 318. */
static void menu_backdrop(void)
{
    int dim = msub != M_PRESS;
    uint32_t bgc = dim ? 0x3C3C3CFF : 0xFFFFFFFF, fg = dim ? 0x555555FF : 0xFFFFFFFF, ag = dim ? 0x444444FF : 0xFFFFFFFF;
    if (demo != 9 && titlebg_tex) {
        float off = (float)frame_no * 0.25f / 256.0f;
        glBindTexture(GL_TEXTURE_2D, titlebg_tex);
        glColor4ub((uint8_t)(bgc >> 24), (uint8_t)(bgc >> 16), (uint8_t)(bgc >> 8), 255);
        glBegin(GL_QUADS);
        glTexCoord2f(-off, -off); glVertex2f(0, 0);
        glTexCoord2f(2.5f - off, -off); glVertex2f(640, 0);
        glTexCoord2f(2.5f - off, 1.75f - off); glVertex2f(640, 480);
        glTexCoord2f(-off, 1.75f - off); glVertex2f(0, 480);
        glEnd();
        if (titlebg2_tex) {
            glBindTexture(GL_TEXTURE_2D, titlebg2_tex);
            glColor4ub((uint8_t)(bgc >> 24), (uint8_t)(bgc >> 16), (uint8_t)(bgc >> 8), 102);
            glBegin(GL_QUADS);
            glTexCoord2f(off, 0.3f + off * 0.5f); glVertex2f(0, 0);
            glTexCoord2f(2.5f + off, 0.3f + off * 0.5f); glVertex2f(640, 0);
            glTexCoord2f(2.5f + off, 2.05f + off * 0.5f); glVertex2f(640, 480);
            glTexCoord2f(off, 2.05f + off * 0.5f); glVertex2f(0, 480);
            glEnd();
        }
    } else if (demo != 9) rect(0, 0, 640, 480, 0x101018FF);
    if (logo_tex) blit(logo_tex, logo_w, logo_h, 0, 0, (float)logo_w, (float)logo_h, 56, 86.0f, 530, 213, fg);
    if (ages_tex) blit(ages_tex, 256, 64, 0, 16, 256, 48, 136, 395.0f, 369, 55.5f, ag);
}

static void menu_draw(void)
{
    static const char *const main_item[4] = { "1PLAYER", "2PLAYERS", "OPTIONS", "RANKING" }, *const diff_item[4] = { "EASY", "NORMAL", "HARD", "RETRO" };
    char s[64];
    int i, nd = m_unlock ? 4 : 3;
    if (sv_on && sv_kind != SVK_OPTIONS) {          /* a save panel at the program's start or after a game: on black */
        rect(0, 0, 640, 480, 0x000000FF);
        sv_draw();
        return;
    }
    if (demo == 9) {                                /* the opening: black bars and the story's text (places and times from op4_*) */
        /* the three pictures are layers of one text block: all at the same place, 539 x 219 at (40, 132) (measured: lines
           26.3 apart from 138 down, the first line from x 46 to 555) */
        static const float top[3] = { 132, 132, 132 }, in0[3] = { 200, 620, 1040 }, in1[3] = { 280, 660, 1080 };
        float out = demo_t > 1260 ? 1.0f - (demo_t - 1260) / 90.0f : 1.0f;
        rect(0, 0, 640, 68.6f, 0x000000FF);         /* the letterbox bars (demo_bars draws none for the scenes) */
        rect(0, 480 - 68.6f, 640, 68.6f, 0x000000FF);
        for (i = 0; i < 3; i++) {
            float a = (demo_t - in0[i]) / (in1[i] - in0[i]);
            a = (a < 0 ? 0 : a > 1 ? 1 : a) * (out < 0 ? 0 : out);
            if (a > 0 && op_txt[i]) blit(op_txt[i], 512, 128, 0, 0, 512, 128, 40, top[i], 539, 219, 0xFFFFFF00 | (uint32_t)(a * 255));
        }
        return;
    }
    if (m_logo_t > 0) {
        float u = (float)m_logo_t, b = (u - 35) / 565.0f, w = (u - 604) / 90.0f;
        uint32_t c;
        b = b < 0 ? 0 : b > 1 ? 1 : b; w = w < 0 ? 0 : w > 1 ? 1 : w;
        c = (uint32_t)(b * 255);
        rect(0, 0, 640, 480, 0x000000FF);
        if (lg_tex[0] && lg_tex[1] && lg_tex[2] && lg_tex[3]) {         /* the game's build-up (see lg_tex above) */
            float red = (u - 143) / 120.0f, pa = 1.0f - (u - 143) / 130.0f, bev = (u - 483) / 120.0f;
            red = red < 0 ? 0 : red > 1 ? 1 : red; pa = pa < 0 ? 0 : pa > 1 ? 1 : pa; bev = bev < 0 ? 0 : bev > 1 ? 1 : bev;
            if (red > 0) {
                /* the red pattern only where the stencil lies (the game draws it 640 x 320 and covers the rest with
                   black boxes: the same picture with less to fill) */
                /* Ninth pass: the whole sequence stands LG_DY = -16 lines from the places read in the element table (the
                   title task's elements hang under a parent 16 lines up, as the save panel's do): in the original's
                   pictures (o8logo_*, every 5 frames; also the third pass's open12_*) the logo's lit rows are 119 to
                   327 of 480, the port's were 136 to 344. The pattern's strips now stop one strip short of the
                   stencil's top and bottom rows (a thin line of the pattern had shown along both edges). */
                {
                    float ph = fmodf(0.53125f * u + LG_PH, 255.0f), yy;
                    for (yy = 104.5f; yy < 355.5f; yy += 2.5f) {
                        float d = 12.0f * cosf((float)((int)(255.0f * (yy + LG_WY) / 50.0f + ph) % 255) * PI / 128.0f);
                        float hh = yy + 2.5f > 355.5f ? 355.5f - yy : 2.5f;
                        blit(lg_tex[2], 64, 64, (64.0f - d) * 64.0f / 65.016f, ((yy - 102) / 65.016f + (u - 143) / 120.0f + LG_SC) * 64.0f, 512 * 64.0f / 65.016f, hh * 64.0f / 65.016f,
                            64, (yy + LG_DY) * MS, 512, hh * MS, 0xFFFFFF00 | (uint32_t)(red * 255));
                    }
                }
                blit(lg_tex[3], 512, 256, 0, 0, 512, 256, 64, (102 + LG_DY) * MS, 512, 256 * MS, 0xFFFFFFFF);
            }
            glBlendFunc(GL_SRC_ALPHA, GL_ONE);      /* the pieces are added as light, color and alpha both by the fade */
            for (i = 0; i < 13 && pa > 0; i++) {
                const float *p = lg_piece[i];
                float t = (u - 11.0f * (float)i) / 9.0f, sc, cx = p[0] + p[2] * 0.5f, cy = p[1] + 62.0f;
                if (t < 0) break;
                if (t > 1) t = 1;
                sc = 3.0f - 2.0f * t;
                /* (about the piece's middle: the original's lower row comes up from below, the S from the left, the
                   last E from the right: open12_2506, _2590) */
                cx += (1.0f - t) * (cx - 320.0f); cy += (1.0f - t) * 3.0f * (cy - 224.0f);
                blit(lg_tex[0], 584, 248, p[3], i < 5 ? 0.0f : 124.0f, p[2], 124, cx - p[2] * sc * 0.5f, (cy - 62.0f * sc + LG_DY) * MS, p[2] * sc, 124 * sc * MS, (uint32_t)(pa * 255) * 0x01010101u);
            }
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            if (bev > 0) blit(lg_tex[1], 528, 208, 0, 0, 528, 208, 56, (122 + LG_DY) * MS, 528, 208 * MS, 0xFFFFFF00 | (uint32_t)(bev * 255));
            if (u >= 483) {                         /* the gleam: the bevel added again in a band that runs down */
                float yc = 90.0f + fmodf(1.0666667f * (u - 483), 336.0f);
                int half;
                glBlendFunc(GL_SRC_ALPHA, GL_ONE);
                glBindTexture(GL_TEXTURE_2D, lg_tex[1]);
                glBegin(GL_QUADS);
                for (half = 0; half < 2; half++) {
                    float y0 = half ? yc : yc - 32, y1 = half ? yc + 32 : yc, g0 = half ? 1.0f : 0.0f, g1 = half ? 0.0f : 1.0f;
                    if (y0 < 122) { g0 += (g1 - g0) * (122 - y0) / (y1 - y0); y0 = 122; }
                    if (y1 > 330) { g1 += (g0 - g1) * (y1 - 330) / (y1 - y0); y1 = 330; }
                    if (y1 <= y0) continue;
                    glColor4f(g0, g0, g0, bev * g0);
                    glTexCoord2f(0, (y0 - 122) / 208.0f); glVertex2f(56, (y0 + LG_DY) * MS);
                    glTexCoord2f(1, (y0 - 122) / 208.0f); glVertex2f(584, (y0 + LG_DY) * MS);
                    glColor4f(g1, g1, g1, bev * g1);
                    glTexCoord2f(1, (y1 - 122) / 208.0f); glVertex2f(584, (y1 + LG_DY) * MS);
                    glTexCoord2f(0, (y1 - 122) / 208.0f); glVertex2f(56, (y1 + LG_DY) * MS);
                }
                glEnd();
                glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            }
        }
        else if (logo_tex) blit(logo_tex, logo_w, logo_h, 0, 0, (float)logo_w, (float)logo_h, 56, 86.0f, 530, 213, c << 24 | c << 16 | c << 8 | 0xFF);
        /* the fade layer's color rises with its alpha, and it is ADDED to the picture as the pieces are (ninth pass:
           the black around the logo goes white by the square of the time in both, but the original's logo turns pink
           and white under it where the port's, blended, went dull: mean of the logo's box at the ramp's middle 174,
           161, 152 against the port's 147, 142, 139) */
        if (w > 0) { glBlendFunc(GL_SRC_ALPHA, GL_ONE); rect(0, 0, 640, 480, (uint32_t)(w * 255) * 0x01010101u); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); }
        return;
    }
    if (msub != M_PSEL) menu_backdrop();
    switch (msub) {
    case M_PRESS:
        if (uib_tex) blit(uib_tex, 512, 64, 0, 0, 302, 24, 168, 318, 302, 27.4f, MA(0.55f + 0.45f * cosf((float)frame_no * 0.07f)));
        else text(320, 320, 3, 1, 0x60FF60, "PRESS START BUTTON");
        break;
    case M_MAIN: case M_DIFF: case M_MODE: case M_STAGE: {
        /* opening (m_tr 1): the header and bars over frames 4..16, the items over 28..44, the cursor from 84;
           leaving for the options (m_tr 2): the items gone by 28, the rest by 44 */
        float t = (float)m_tr_t, ga_head = m_tr == 1 ? (t - 4) / 12.0f : m_tr == 2 ? 1.0f - (t - 28) / 16.0f : 1.0f;
        float ga_item = m_tr == 1 ? (t - 28) / 16.0f : m_tr == 2 ? 1.0f - t / 28.0f : 1.0f;
        int lit = !(m_tr == 1 && m_tr_t < 84) && m_tr != 2;
        ga_head = ga_head < 0 ? 0 : ga_head > 1 ? 1 : ga_head; ga_item = ga_item < 0 ? 0 : ga_item > 1 ? 1 : ga_item;
        m_ga = ga_head;
        mhead(68, 35, 224);
        mword(ui_tex, ui_w, ui_h, 205, 303, 170, 25, 91, 41);
        mh3(P_RUNR, 18, 0, 282, 59, 271, 0xFFFFFFFF);                  /* the long bar right of the header */
        mq(336, 4, 22, 18, 553, 59, 22, 18, 0xFFFFFFFF);
        m_ga = ga_item;
        /* ds: the deepest list shown (while a list closes, still the one that is going); la: its strength; on: the
           state of its cursor's item (not lit while it opens) */
        int ds = m_lt == 2 ? m_lt_from : msub, on = m_lt == 1 ? 1 : 2;
        float la = m_lt == 1 ? ((float)m_lt_t - 19) / 12.0f : m_lt == 2 ? 1.0f - ((float)m_lt_t - 24) / 12.0f : 1.0f;
        float tr = m_lt == 1 ? (float)m_lt_t / 24.0f : 0;       /* the outlines' tracing */
        la = la < 0 ? 0 : la > 1 ? 1 : la; tr = tr > 1 ? 1 : tr;
#define M_TRACE(x, y, w) if (tr > 0 && la < 1) { rect((x) + 10, ((y) + 3) * MS, ((w) - 20) * tr, 1, MA(0.7f * (1 - la))); rect((x) + 10, ((y) + 27) * MS, ((w) - 20) * tr, 1, MA(0.7f * (1 - la))); }
        for (i = 0; i < 4; i++)
            mitem(74, 83 + (float)i * 40, 131, main_item[i], ds == M_MAIN ? (i == mrow && lit ? 2 : i == 1 && !pad2_present() ? 0 : 1) : i == mplayers - 1 ? 3 : 0);
        m_ga = ga_head;
        {
            /* the game's places (menu lists 0x14..0x17, read): MODE at (190, 114 / 154) width 176; the difficulty at
               (350, 134 + 40 i) width 116 after a mode menu, else one column left (20 higher for 1PLAYER, 20 lower for
               2PLAYERS); the stages at (450, 114 + 40 i) width 120, only the cleared ones */
            int withmode = mplayers == 1 && m_unlock && ds != M_MAIN;
            float dx = withmode ? 354 : 194, dy = withmode ? 123 : mplayers == 2 ? 143 : 103;
            if (withmode) {
                if (ds == M_MODE) { m_ga = ga_head * la; M_TRACE(194, 103, 171) M_TRACE(194, 143, 171) }
                mitem(194, 103, 171, "STORY", ds == M_MODE ? (mmode == 0 ? on : 1) : mmode == 0 ? 3 : 0);
                mitem(194, 143, 171, "STAGE ATTACK", ds == M_MODE ? (mmode == 1 ? on : 1) : mmode == 1 ? 3 : 0);
                m_ga = ga_head;
            }
            if (ds == M_DIFF || ds == M_STAGE)
                for (i = 0; i < menu_ndiff(); i++) {
                    if (ds == M_DIFF) { m_ga = ga_head * la; M_TRACE(dx, dy + (float)i * 40, 111) }
                    mitem(dx, dy + (float)i * 40, 111, diff_item[i], mmode && !(sv_cleared[i] & 0x3F) ? 0 : ds == M_DIFF ? (i == mdiff ? on : 1) : i == mdiff ? 3 : 0);
                    m_ga = ga_head;
                }
            if (ds == M_STAGE) {
                m_ga = ga_head * la;
                /* each stage in its own row; a stage not cleared is hidden and its row stays empty (the original with
                   stages 1 and 3 cleared: STAGE 3 in the third row, o8menu_17; the port had packed the rows); the
                   word and the digit 4 apart (the game's item: word at +28, digit at +82) */
                for (i = 0; i < 6; i++) {
                    float yy = 103 + (float)i * 40, cx = floorf(454 + 115 / 2.0f) - 1;
                    if (!(sv_cleared[mdiff] >> i & 1)) continue;
                    snprintf(s, sizeof s, "%d", i + 1);
                    M_TRACE(454, yy, 115)
                    mitem(454, yy, 115, "", i == menu_stage ? on : 1);
                    mtext(cx - 32, yy + 7, "STAGE", MT(1));
                    mtext(cx + 22, yy + 7, s, MT(1));
                }
                m_ga = ga_head;
            }
        }
        mq(260, 4, 20, 18, 67, 384, 20, 18, 0xFFFFFFFF);               /* the bar left of the hints */
        mh3(P_RUNL, 0, 18, 86, 384, 212, 0xFFFFFFFF);
        mh3(P_HEX, 18, 18, 296, 384, 281, 0xFFFFFFFF);
        if (msub == M_MAIN) mhint(391, "u d :SELECT o :OK", 310, 325, 343, 421, 440);
        else mhint(391, "u d :SELECT o :OK x :BACK", 310, 325, 343, 421, 440, 478, 495);
        m_ga = 1.0f;
        break; }
    case M_PSEL:
        mhead(157, 37, 330);
        mword(ui_tex, ui_w, ui_h, 9, 399, 114, 25, 195, 44);            /* PLAYER */
        mword(ui_tex, ui_w, ui_h, 96, 375, 112, 25, 330, 44);           /* SELECT */
        mh3(P_HEXL, 18, 18, 85, 362, 145, MA(mchar == 0 ? 0.9f + 0.1f * MPULSE : 0.3f));
        mh3(P_HEXL, 18, 18, 410, 362, 145, MA(mchar == 1 ? 0.9f + 0.1f * MPULSE : 0.3f));
        mtextc(156, 369, "RICKY", MT(mchar == 0 ? 1.0f : 0.6f));
        mtextc(482, 369, "MARIE", MT(mchar == 1 ? 1.0f : 0.6f));
        mcursor(mchar ? 410 + 23 : 85 + 23, 368, 145 - 46);
        mh3(P_HEX, 18, 18, 221, 382, 202, 0xFFFFFFFF);
        mhint(390, "l r :SELECT o :OK", 240, 256, 273, 354, 371);
        break;
    case M_OPTIONS: {
        static const float lb[3][2] = { { 129, 98 }, { 215, 68 }, { 269, 71 } }, rb[3][3] = { { 121, 100, 242 }, { 209, 68, 173 }, { 265, 71, 172 } };
        static const float row_y[4] = { 145, 177, 233, 290 };
        m_pc = MA(0.55f);                           /* this panel lets the title show through more than the others */
        mhead(91, 97, 161);
        mword(ui_tex, ui_w, ui_h, 90, 254, 114, 27, 113, 104);
        for (i = 0; i < 3; i++) {
            mbracket_l(89, lb[i][0], lb[i][1], 57);
            mbracket_r(521, rb[i][0], rb[i][1], rb[i][2]);
        }
        for (i = 0; i < 4; i++) mrowbar(111, row_y[i], 420, i != 0, i != 1, mopt == i ? 0.9f + 0.1f * MPULSE : 0.42f);
        mtext(136, row_y[0] + 3.5f, "SOUND", MT(1));
        mtextc(326, row_y[0] + 3.5f, "STEREO", MT(1)); mtextc(422, row_y[0] + 3.5f, "MONO", MT(1));
        mcursor((opt_mono ? 422 : 326) - 34, row_y[0] + 3, 68);
        mtext(136, row_y[1] + 3.5f, "VIBRATION", MT(1));
        mtextc(326, row_y[1] + 3.5f, "ON", MT(1)); mtextc(422, row_y[1] + 3.5f, "OFF", MT(1));
        mcursor((opt_vib ? 326 : 422) - 34, row_y[1] + 3, 68);
        mtext(136, row_y[2] + 3.5f, "BGM TEST", MT(1));
        mq(0, 112, 16, 16, 288, row_y[2] + 4, 16, 16, 0xFFFFFFFF);    /* the two small arrows around the number */
        mq(16, 112, 16, 16, 349, row_y[2] + 4, 16, 16, 0xFFFFFFFF);
        s[0] = (char)('0' + bgm_n / 10); s[1] = 0; mtext(316, row_y[2] + 3.5f, s, MT(1));      /* 00 to 11, as the original counts */
        s[0] = (char)('0' + bgm_n % 10); mtext(330, row_y[2] + 3.5f, s, MT(1));
        mtext(136, row_y[3] + 3.5f, "EXIT", MT(1));
        mh3(P_HEX, 18, 18, 176, 322, 372, m_pc);
        m_pc = 0xFFFFFFFF;
        if (mopt == 2) mhint(330, "l r :SELECT o :PLAY t :STOP x :BACK", 193, 209, 225, 306, 323, 384, 401, 463, 479);
        else if (mopt == 3) mhint(330, "o :OK x :BACK", 306, 323, 384, 401);
        else mhint(330, "l r :SELECT x :BACK", 193, 209, 225, 384, 401);
        break; }
    case M_BARE:
        sv_draw();                                  /* the save panel after the options screen, over the dark title picture */
        break;
    default: {                                      /* the ranking */
        static const char *const place[8] = { "1st", "2nd", "3rd", "4th", "5th", "6th", "7th", "8th" };
        float ext = menu_ndiff() > 3 ? 32.0f : 0.0f, rk_dx = 0;
        mhead(71, 45, 165);
        if (uic_tex) mword(uic_tex, 256, 256, 109, 134, 134, 26, 83, 50);
        mbracket_l(65, 72, 79, 131);
        mq(280, 244, 14, 26, 88, 92, 14, 36, 0xFFFFFFFF);              /* the empty box under the header */
        mq(294, 244, 34, 26, 102, 92, 101, 36, 0xFFFFFFFF);
        mq(328, 244, 14, 26, 203, 92, 14, 36, 0xFFFFFFFF);
        mbracket_l(65, 143, 129 + ext, 128);
        for (i = 0; i < nd; i++) {
            mrowbar(88, 157 + (float)i * 32, 129, 1, 1, mrank == i ? 0.9f + 0.1f * MPULSE : 0.42f);
            mtextc(152, 160.5f + (float)i * 32, diff_item[i], MT(1));
        }
        mhead(230, 29, 343);
        if (uic_tex) { mword(uic_tex, 256, 256, 108, 115, 24, 22, 258, 38); mword(uic_tex, 256, 256, 132, 115, 25, 22, 519, 38); }
        mq(0, 112, 16, 16, 242, 42, 16, 16, 0xFFFFFFFF);
        mq(16, 112, 16, 16, 546, 42, 16, 16, 0xFFFFFFFF);
        {   /* a change of kind: the title words slide in over 6 frames */
            float u = rk_dir && rk_t < 6 ? (float)rk_t / 6.0f : 1.0f;
            rk_dx = 48.0f * (float)rk_dir * (1.0f - u); m_ga = u;
        }
        if (mkind == 0) {
            mword(ui_tex, ui_w, ui_h, 180, 447, 94, 26, 292 + rk_dx, 34);       /* TOTAL */
            mword(ui_tex, ui_w, ui_h, 96, 351, 97, 25, 402 + rk_dx, 35);        /* SCORE */
            m_ga = 1.0f;
        } else {
            /* the four stage kinds' titles: two words each, the game's sprites 0x13F..0x145 at the places of its
               table 0x2E38A0 (STAGE SCORE, CLEAR TIME, the kills, the highest combo); the stage's word (0x146) and
               number (0x148 + stage) in the box with the two arrows */
            static const float tw[4][8] = { { 90, 304, 112, 285, 90, 352, 112, 401 }, { 90, 328, 112, 304, 202, 352, 74, 420 },
                                            { 212, 400, 74, 304, 90, 352, 112, 382 }, { 224, 376, 72, 305, 168, 424, 112, 381 } };
            const float *q = tw[mkind - 1];
            mword(ui_tex, ui_w, ui_h, q[0], q[1], q[2], 24, q[3] + rk_dx, 34.5f);
            mword(ui_tex, ui_w, ui_h, q[4], q[5], q[6], 24, q[7] + rk_dx, 34.5f);
            m_ga = 1.0f;
            mword(ui_tex, ui_w, ui_h, 420, 488, 88, 24, 98, 98);
            mword(ui_tex, ui_w, ui_h, 18 + 18 * (float)mstage, 448, 18, 24, 188, 98);
            mq(0, 112, 16, 16, 84, 103, 16, 16, 0xFFFFFFFF);
            mq(16, 112, 16, 16, 212, 103, 16, 16, 0xFFFFFFFF);
        }
        mbracket_l(225, 76, 332, 58);
        mq(260, 60, 16, 16, 558 + 16, 62, -16, 16, 0xFFFFFFFF);         /* the right edge: a bar with slanted ends */
        mq(310, 84, 16, 26, 558, 78, 16, 304, 0xFFFFFFFF);
        mq(310, 110, 16, 16, 558, 382, 16, 16, 0xFFFFFFFF);
        mbox(P_SQ, 6, 249, 77, 305, 17, 0xFFFFFFFF);
        mtext(355, 78, "SCORE", MT(1));
        if (mkind && uic_tex) mword(uic_tex, 256, 256, 0, 240, 40, 16, 450, 77);     /* the rank column's word (sprite 0x157) */
        mtext(503, 78, "NAME", MT(1));
        for (i = 0; i < 8; i++) {
            const RankEnt *e = &rank_tab[mrank & 3][i];
            const SaEnt *se = mkind ? &sa_tab[mrank & 3][mkind - 1][mstage][i] : NULL;
            static const float sal[6][2] = { { 0, 0 }, { 192, 64 }, { 0, 0 }, { 64, 0 }, { 128, 0 }, { 192, 0 } };      /* S A B C D on UI_002 (sprites 0xEE..0xF2) */
            float y = 101 + (float)i * 36, sx = 0;
            {   /* the row's slide-in after a change: from 48 to the right and no alpha, 6 frames, 3 frames a row apart */
                float su = ((float)rk_t - 3.0f * (float)i) / 6.0f;
                if (su <= 0) continue;
                if (su < 1) { sx = 48.0f * (1.0f - su); m_ga = su; } else m_ga = 1.0f;
            }
            mbox(P_SQ, 6, 249 + sx, y, 305, 30, 0xFFFFFFFF);
            mtext_big(258 + sx, y + 1.5f, 1.37f, place[i], MT(1));
            if (se && mkind == 2) snprintf(s, sizeof s, "%02d'%02d\"%02d", se->v / 3600, se->v / 60 % 60, se->v % 60 * 100 / 60);
            else snprintf(s, sizeof s, "%d", se ? se->v : e->score);
            mtext_big(429.5f - 13.7f * (float)strlen(s) + sx, y + 1.5f, 1.37f, s, MT(1));
            if (se && se->rank >= 1 && se->rank <= 5 && uic_tex)
                blit(uic_tex, 256, 256, sal[se->rank][0], sal[se->rank][1], 64, 64, 461 + sx, (y + 3) * MS, 24, 24 * MS, MA(m_ga));
            mtext_big(496 + sx, y + 1.5f, 1.37f, se ? se->name : e->name, MT(1));
        }
        m_ga = 1.0f;
        mh3(P_HEX, 18, 18, 317, 390, 256, 0xFFFFFFFF);
        mhint(398, "u d l r :SELECT x :EXIT", 331, 346, 364, 380, 397, 478, 495);
        break; }
    }
    if (sv_fadein > 0) rect(0, 0, 640, 480, (uint32_t)((float)sv_fadein * 255.0f / 60.0f));     /* out of the black after a game's save panel */
}

/* PLAYER SELECT shows the two in 3D: called in place of the world */
static void psel_draw3d(void)
{
    /* Ricky left, Marie right; the one under the cursor stands in front, the other farther back and turned away.
     * Each: x, z and the turn in front, then at the back (placed after the reference pictures) */
    static const float eyep[3] = { 0, 94, 520 }, at[3] = { 0, 102, 0 };
    static const float spot[2][6] = { { -48, -20, -35, -57, -183, 150 }, { 55, -10, -20, 48, -183, -160 } };
    int k;
    /* first the backdrop, flat, then the two figures in front of it */
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, 640, 480, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    menu_backdrop();
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glColor4ub(255, 255, 255, 255);
    fov_half_deg = 20.0f;                       /* (this screen's figures were placed from the reference pictures with this angle) */
    projection();
    view_up[0] = 0; view_up[1] = 1; view_up[2] = 0;
    look(eyep, at);
    for (k = 0; k < 2; k++) {
        Model *m = m_psel[k] ? m_psel[k] : m_player[k], *w = m_weapon[0];
        float root[12], pos[3] = { 0, 0, 0 }, yaw = 0, t = 0, u = psel_t[k];
        const Anim *a;
        int bone;
        if (!m) continue;
        if (m_psel[k]) {                            /* the title's animations: standing with the gun, then raising it */
            int go = k == mchar && m_go > 0;
            a = find_anim(m, go ? "_select" : "_pose");
            if (a) t = go ? ((float)m_go / 60.0f < a->dur ? (float)m_go / 60.0f : a->dur) : fmodf((float)frame_no / 60.0f, a->dur > 0 ? a->dur : 1);
            u = u * u * (3 - 2 * u);
            pos[0] = spot[k][3] + (spot[k][0] - spot[k][3]) * u; pos[2] = spot[k][4] + (spot[k][1] - spot[k][4]) * u;
            yaw = spot[k][5] + (spot[k][2] - spot[k][5]) * u;
        } else {
            a = find_anim(m, "_00");
            if (!a && m->na) a = &m->anim[0];
            pos[0] = k ? 75.0f : -75.0f; pos[2] = k == mchar ? 60.0f : 0.0f; yaw = k ? -20.0f : 20.0f;
            t = a ? fmodf((float)frame_no / 60.0f, a->dur > 0 ? a->dur : 1) : 0;
        }
        root_at(root, yaw, pos, 1.0f);
        pose_model(m, root, a, t, NULL, 0);
        draw_model(m);
        bone = bone_by_id(m, 2000);                 /* the gun hangs on the same body node as in the game */
        if (w && bone >= 0) { pose_model(w, m->world[bone], w->na ? &w->anim[0] : NULL, 0, NULL, 0); draw_model(w); }
    }
}

/* the pause panel over the game, which shows through nearly as it is */
static void pause_draw(void)
{
    rect(0, 0, 640, 480, 0x00000030);
    mhead(186, 153, 163);
    mword(ui_tex, ui_w, ui_h, 102, 280, 95, 24, 218, 162);
    mbracket_l(185, 187, 96, 56);
    mbracket_r(425, 177, 101, 342);
    mrowbar(209, 201, 226, 1, 1, pause_row == 0 ? 0.9f + 0.1f * MPULSE : 0.42f);
    mrowbar(209, 233, 226, 1, 1, pause_row == 1 ? 0.9f + 0.1f * MPULSE : 0.42f);
    mtext(244, 204.5f, "RETURN TO GAME", MT(1));
    mtext(244, 236.5f, "RETURN TO TITLE", MT(1));
    mh3(P_HEX, 18, 18, 272, 266, 180, 0xFFFFFFFF);
    mhint(274, "o :OK x :EXIT", 288, 307, 367, 384);
}

/* out of lives, t frames into the prompt. Placed from pictures of the original: the view darkened, CONTINUE?
 * (315 x 55 at 163, 150), under it the count 9..0 in the timer's digits, large and pale blue, and PRESS START
 * BUTTON (300 x 25 at 170, 290); after the count GAME OVER (320 x 54 at 160, 213) on black. */
static void continue_draw(float t)
{
    if (t < 0) return;
    if (t <= 570) {                                 /* (CONT_T in as_view.c: the count steps with its voices, from frame 6) */
        int left = t < 6 ? 9 : 9 - (int)((t - 6) / 60);
        float a = t < 20 ? t / 20 : 1;
        uint32_t al = (uint32_t)(a * 255);
        if (left < 0) left = 0;
        rect(0, 0, 640, 480, 0x00000000 | (uint32_t)(a * 0xA0));
        blit(ui_tex, ui_w, ui_h, 258, 488, 168, 24, 163, 150, 315, 55, 0xFFFFFF00 | al);
        blit(ui_tex, ui_w, ui_h, (float)left * 24, 488, 24, 24, 320 - 30, 215, 60, 60, 0xB0F0F000 | al);
        if (uib_tex) blit(uib_tex, 512, 64, 0, 0, 302, 24, 170, 290, 300, 25, 0xFFFFFF00 | al);
        else text(320, 295, 3, 1, 0x60FF60, "PRESS START BUTTON");
    } else {
        float u = t - 570, a = u < 20 ? u / 20 : u > 320 ? (380 - u) / 60 : 1;
        if (a < 0) a = 0;
        if (menu_stage_attack() && !over_time) {
            /* STAGE ATTACK (0x1B7830, 0x1A9750; ninth pass): GAME OVER slides in from 16 above over 30 frames while
               its alpha rises, and from the next frame the picture is shaded to black over 30 frames (the port had
               both at once); v counts from the game over's first frame */
            float v = u - 64, k = v / 30.0f, kb = (v - 1) / 30.0f;
            k = k < 0 ? 0 : k > 1 ? 1 : k; kb = kb < 0 ? 0 : kb > 1 ? 1 : kb;
            rect(0, 0, 640, 480, 0x00000000 | (uint32_t)(kb * 255));
            if (uib_tex) blit(uib_tex, 512, 64, 304, 24, 152, 24, 160, 213 - 16 * (1 - k), 320, 54, 0xFFFFFF00 | (uint32_t)(k * 255));
            else text(320, 230, 5, 1, 0xFF5040, "GAME OVER");
            return;
        }
        rect(0, 0, 640, 480, 0x000000FF);
        if (uib_tex) blit(uib_tex, 512, 64, 304, 24, 152, 24, 160, 213, 320, 54, 0xFFFFFF00 | (uint32_t)(a * 255));
        else text(320, 230, 5, 1, 0xFF5040, "GAME OVER");
    }
}

/* ---------------------------------------------------------------- the TOTAL SCORE table's name entry
 * The game's widget (class 0x39, run 0x1B3950, read in the eighth pass and seen in the original: m_o7_go_o,
 * m_o7_go2_o): under the player's score the yellow HI-SCORE! and the letters. It starts with ONE letter, A; the
 * letter being chosen is red, the ones before it white; every 50 frames without a key the letter and a '_' take
 * turns. Up gives the letter before, down the next (again after 30 frames, then every 8): the game's 47 characters,
 * then BACK and END (a fourth place has only those two). The port's A (the game's Circle) takes the letter and
 * opens the next place with A; on END it finishes, on BACK it steps back; B (Cross) steps back. 600 frames without
 * a key finish it. Finished with no letter taken the name is SEG, else the letters taken. No sounds.
 * It opens at a game over when the score makes the difficulty's table (not in STAGE ATTACK), before CONTINUE?,
 * each player his own on his own pad; the score goes in under the name (a later CONTINUE cuts the score, the entry
 * stays). BACK (a return arrow) and END (a small slanted "END") are the game's own font cells (ninth pass). A space
 * is kept as '_' in the name (the save file's names have no spaces). */
static const char hne_chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 ?!#$%.()/&";      /* then BACK (47) and END (48) */
/* Ninth pass: the same widget (class 0x39) is the entry of the last stage's score screen (UI 0xD: the HUD's two
 * player panels again, seen in the original: o8s7n_*) and of a stage's result panel (child 7 of the result panel's
 * tables 0x2DF5E0 / 0x2DFAE0, at panel + (316, 28); the original's two-player result picture two2_name1 shows it:
 * "AAA" and the END sign in the fourth place for player 1, the blinking '_' for player 2): `where` says which
 * (0 a game over or the last stage: the TOTAL SCORE table; 1 a stage's result: the stage records), lx / ly where
 * HI-SCORE! stands. BACK and END are the game's own signs: font cells 65 and 66 of the UI sheet, (10, 64) and
 * (20, 64), 10 x 16 (character codes 8 and 4 of the list 0x3A3B20). */
static struct { int on, pos, idx[4], t, hold, where; float lx, ly; } hne[2];
static int goentry_open(int i) { return hne[i].on; }
static void result_entry_done(int i, const char *name);
static void goentry_begin(void)
{
    int i;
    for (i = 0; i < 2; i++) {
        memset(&hne[i], 0, sizeof hne[i]);
        hne[i].lx = 54 + (i ? 406.0f : 0.0f); hne[i].ly = 41;
        if (pl[i].active && !menu_stage_attack() && pl[i].score > rank_tab[difficulty & 3][7].score) hne[i].on = 1;
    }
}
static void hne_finish(int i)
{
    char name[4] = "SEG";
    int k;
    if (hne[i].pos > 0) {
        for (k = 0; k < hne[i].pos && k < 3; k++) { name[k] = hne_chars[hne[i].idx[k]]; if (name[k] == ' ') name[k] = '_'; }
        name[k] = 0;
    }
    hne[i].on = 0;
    if (hne[i].where == 1) { result_entry_done(i, name); return; }
    if (pl[i].score > sv_top) sv_top = pl[i].score;
    if (rank_insert(difficulty, pl[i].score, name) >= 0) rank_save();
    if (hne[i].where == 2) result_entry_done(i, name);
}
static int goentry_update(void)
{
    int i;
    for (i = 0; i < 2; i++) {
        int up, down, ok, back, lo, step = 0, *ix;
        if (!hne[i].on) continue;
        up = pad[i].mz < -0.5f; down = pad[i].mz > 0.5f;
        ok = pad[i].a && !pad_prev[i].a; back = pad[i].b && !pad_prev[i].b;
        lo = hne[i].pos == 3 ? 47 : 0;
        ix = &hne[i].idx[hne[i].pos];
        hne[i].t++;
        if (up || down) { if (hne[i].hold == 0 || (hne[i].hold >= 30 && (hne[i].hold - 30) % 8 == 0)) step = down ? 1 : -1; hne[i].hold++; }
        else hne[i].hold = 0;
        if (step || ok || back) hne[i].t = 0;
        if (step < 0) *ix = *ix > lo ? *ix - 1 : 48;
        if (step > 0) *ix = *ix < 48 ? *ix + 1 : lo;
        if (ok && *ix == 48) { hne_finish(i); continue; }
        if (ok && *ix != 47) { hne[i].pos++; hne[i].idx[hne[i].pos] = hne[i].pos == 3 ? 48 : 0; }
        else if (ok || back) { *ix = 0; if (hne[i].pos > 0) { hne[i].pos--; if (hne[i].pos > 0) hne[i].idx[hne[i].pos] = 47; } }
        if (hne[i].t >= 600) hne_finish(i);
    }
    return hne[0].on || hne[1].on;
}
static void goentry_draw(void)
{
    int i, n;
    for (i = 0; i < 2; i++) {
        float lx = hne[i].lx, ly = hne[i].ly;
        if (!hne[i].on) continue;
        mq(88, 222, 90, 20, lx, ly, 90, 20, MT(1));                    /* HI-SCORE! */
        for (n = 0; n <= hne[i].pos; n++) {
            int cur = n == hne[i].pos, ix = hne[i].idx[n];
            uint32_t col = cur ? 0xE01818FF : MT(1);
            float x = lx + 102 + 10 * (float)n;
            char one[2] = { ix < 47 ? hne_chars[ix] : ' ', 0 };
            if (cur && ((hne[i].t / 50) & 1)) { mtext(x, ly + 3, "_", col); continue; }
            if (ix >= 47) mq(ix == 47 ? 10 : 20, 64, 10, 16, x, ly + 3, 10, 16, col);   /* BACK, END: the game's own font cells */
            else mtext(x, ly + 3, one, col);
        }
    }
}

/* ---------------------------------------------------------------- the stage result */
/* Rebuilt from pictures of the original taken every 60 frames after the first boss. The panel stands over the room,
 * which is not darkened: a slanted bar on top (81, 113, 333 wide) and the left bracket (77, 126, 205 tall); four
 * rows 298 x 26 from 100, 137 every 28 (CLEAR TIME, RESCUE, KILL SCORE, MAX COMBO), the longer CLEAR RANK BONUS row
 * (318 wide, y 249) that reaches into the rank panel's notch, the bright TOTAL BONUS row (y 281); right of them the
 * 1UP box (404, 137, 166 x 46: the score, under it HI-SCORE! and the name) and the rank panel (405, 188, 133 x 118)
 * with the rank letter of UI_002; under it all "STAGE n CLEAR ! NORMAL" in the green words.
 *
 * The pace (frames after the result starts), from the pictures: the panel with its labels and counts at 40; the
 * time bonus counts up from 55 at 1,000 a frame and the score with it; 10 frames after a line is done the next
 * (rescue, kills, combo); 60 after the combo the rank letter and its bonus (10,000 a frame); 40 later the total;
 * 60 later, when the score enters the ranking, HI-SCORE! and the name entry.
 *
 * The name: three letters, up / down changes the letter, OK takes it, B steps back (the original's controls are
 * not known). Once the name is done - or at once when none is due - Start or OK leaves the screen; left alone it
 * stays, as the original does, for 3,600 frames and then takes the name as it stands. One game keeps one entry
 * in the table: later stages and the end of the game raise that entry's score under the same name.
 *
 * Two players (from the original with two pads, pictures two2_750..two2_name1): player 1's panel moves up, player
 * 2's is its mirror image below, STAGE n CLEAR ! between them; player 1's lines are counted first, then player
 * 2's, then both names open (AAA to start with; down gives the next letter). The name entry makes no sound. */
static const char name_chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-/!";
static struct { int due, pos, done, hold; char name[4]; } res_ne[2];
static int res_done_t;          /* the frame of the result at which the last name entry was finished */
typedef struct { int t0[5], t1[5], t_total, t_name; } ResTimes;

static int res_t0(int i);

static void res_times_at(const Result *r, ResTimes *q, int t)
{
    int v[5] = { r->time, r->rescue, r->kill, r->combo, r->rank_bonus }, k;
    for (k = 0; k < 5; k++) {
        int rate = k == 4 ? 10000 : 1000;
        if (k == 4) t += 48;
        q->t0[k] = t; t += (v[k] + rate - 1) / rate; q->t1[k] = t; t += 10;
    }
    q->t_total = q->t1[4] + 40; q->t_name = q->t_total + 60;
}

/* With two players the lines are counted one player after the other (seen in the original, pictures two2_750 to
 * two2_name1: player 1's panel is complete about 370 frames into the result, player 2's time bonus starts at
 * about 380, and HI-SCORE! with the names comes when both are done). */
static void res_times(const Result *r, ResTimes *q)
{
    int i = (int)(r - result);
    res_times_at(r, q, res_t0(i));
    if (pl[0].active && pl[1].active) {             /* the names open together, after the second panel */
        ResTimes q1;
        res_times_at(&result[1], &q1, res_t0(1));
        q->t_name = q1.t_total + 60;
    }
}

static int res_t0(int i)
{
    ResTimes q0;
    if (i == 0 || !(pl[0].active && pl[1].active)) return 56;
    res_times_at(&result[0], &q0, 56);
    return q0.t_total + 60;
}

/* a player's score into the current difficulty's table under this game's name ("AAA" before one is entered);
 * the game's earlier entry goes */
static void rank_note_player(int n, int score)
{
    RankEnt *t = rank_tab[difficulty & 3];
    /* Eighth pass: the game puts a score into the TOTAL SCORE table at two places only, each with its own name
       entry: a game over (goentry_* above) and the last stage's score screen (result_name_done). Everything else
       (a stage's result, RETURN TO TITLE, a continue) only raises the HUD's TOP. The port's "AAA" entries are gone. */
    if (score > sv_top) sv_top = score;
    hiscore = sv_top;
    if (n >= -1) return;
    const char *name = run_named[n] ? run_name[n] : "AAA";
    int i, k;
    if (score > sv_top) sv_top = score;
    if (score <= 0 || score == run_last[n]) { hiscore = sv_top; return; }
    if (run_last[n] > 0)
        for (i = 0; i < 8; i++)
            if (t[i].score == run_last[n] && (!strcmp(t[i].name, name) || !strcmp(t[i].name, "AAA"))) {
                for (k = i; k < 7; k++) t[k] = t[k + 1];
                t[7].score = 0; memcpy(t[7].name, "---", 4);
                break;
            }
    if (rank_insert(difficulty, score, name) >= 0) { run_last[n] = score; rank_save(); }
    hiscore = sv_top;
}

static void result_begin(void)
{
    int i;
    printf("as_view: result at frame %d\n", frame_no);
    if (boss_only) vfx_reset();                     /* the last stage's score screen shows a clean floor (the original, o8s7n_*: no blood marks left) */
    /* the stage is cleared on this difficulty (the save block's cleared word: STAGE ATTACK lists it from now on) */
    if (stage >= 0 && stage < 6 && !(sv_cleared[difficulty & 3] >> stage & 1)) { sv_cleared[difficulty & 3] |= 1 << stage; rank_save(); }
    if (getenv("AS_RES2P")) {                       /* a test: a made-up second player, to see the two-player layout */
        pl[1].active = 1; pl[1].score = pl[0].score / 2 + 300000; result[1] = result[0]; result[1].rank = 4;
    }
    res_done_t = 0;
    for (i = 0; i < 2; i++) {
        memset(&res_ne[i], 0, sizeof res_ne[i]);
        res_ne[i].name[0] = 'A';
        if (!pl[i].active) continue;
        if (run_named[i]) rank_note_player(i, pl[i].score);
        /* the name entry opens when one of the stage's four records is made (the game's result task, state 7); the
           port also asks once a game for the TOTAL SCORE table's name */
        res_ne[i].due = boss_only ? pl[i].score > rank_tab[difficulty & 3][7].score : sa_due(i);
    }
}

/* the result's (or the last stage's) name entry is finished (hne_finish): the stage records take the name; the last
   stage's score went into the TOTAL SCORE table there */
static void result_entry_done(int i, const char *name)
{
    res_ne[i].done = 1;
    memcpy(res_ne[i].name, name, 4);
    memcpy(run_name[i], res_ne[i].name, 4);
    run_named[i] = 1;
    res_done_t = (int)gstate_t;
    if (boss_only) return;
    sa_record(i, res_ne[i].name);
    if (run_last[i] > 0) {                          /* an "AAA" entry of this game takes the name */
        RankEnt *t = rank_tab[difficulty & 3];
        int k;
        for (k = 0; k < 8; k++) if (t[k].score == run_last[i] && !strcmp(t[k].name, "AAA")) { memcpy(t[k].name, run_name[i], 4); break; }
    }
    rank_note_player(i, pl[i].score);
}

/* one frame of the result screen; returns 1 when it is time to go on */
static int result_update(void)
{
    int i, t = (int)gstate_t, t_total = 0, t_name = 0, waiting = 0, go = 0;
    for (i = 0; i < 2; i++) if (pl[i].active) {
        ResTimes q;
        res_times(&result[i], &q);
        if (q.t_total > t_total) t_total = q.t_total;
        if (q.t_name > t_name) t_name = q.t_name;
        /* the rank letter lands with a bang: the only sound of the count (the original's log: 0x2C about 275 frames
           into the result, from the result screen's code; with two players a second one for player 2's letter) */
        if (t == q.t0[4] + 14 && !boss_only) se_play(0x2C);
    }
    /* the last stage: no lines to count (see result_draw); seen in the original (o8s7n_*): the score comes up about
       75 frames into the screen and the entry 100 frames in */
    if (boss_only) { t_total = 40; t_name = 140; }
    for (i = 0; i < 2; i++) {
        int ok = (pad[i].a && !pad_prev[i].a) || (pad[i].r && !pad_prev[i].r) || (pad[i].start && !pad_prev[i].start);
        if (!pl[i].active || !res_ne[i].due || res_ne[i].done) { if (pl[i].active || !i) go |= ok; continue; }
        waiting = 1;
        if (t < t_name) continue;
        /* The entry is the game's one name entry widget (class 0x39: goentry_* above), opened here: one red A, the
           47 characters with BACK and END, 600 frames without a key finish it (SEG with no letter taken). (Until
           the ninth pass the port had three letters "AAA" here: the original's picture two2_name1 had been read
           that way; it shows this widget with three letters taken.) Silent, as in the original's log. */
        if (!res_ne[i].pos) {
            int two = pl[0].active && pl[1].active;
            res_ne[i].pos = 1;
            memset(&hne[i], 0, sizeof hne[i]);
            hne[i].on = 1; hne[i].where = boss_only ? 2 : 1;
            if (boss_only) { hne[i].lx = 54 + (i ? 406.0f : 0.0f); hne[i].ly = 41; }
            else { hne[i].lx = 410 + (i ? -334.0f : 0.0f); hne[i].ly = 158.5f + (two ? (i ? 107.0f : -101.0f) : 0.0f); }
        }
    }
    goentry_update();
    /* The result stays until a button: the original was still there 5,290 frames into its result. Test runs (a
       script or the autopilot) go on after 3,600 frames. */
    if (!boss_only && t > 3600 && (auto_on || getenv("AS_SCRIPT"))) {
        for (i = 0; i < 2; i++) if (pl[i].active && res_ne[i].due && !res_ne[i].done) { if (hne[i].on) hne_finish(i); else result_entry_done(i, "SEG"); }
        return 1;
    }
    /* The last stage's score screen (the game's UI 0xD): it closes when no name entry is open: after about 130 frames
       when no score makes the table; with an entry 37 frames after it is finished (measured in the ninth pass: END
       taken at frame 1,001 of the death demo's count, the screen's end flag at 1,037; the field reads GAME OVER in
       between, as after a game over's entry). */
    if (boss_only) return !waiting && t > 130 && t > res_done_t + 37;
    return !waiting && go && t > t_total;
}

static int rs_mir;                              /* drawing player 2's panel: mirrored */
static float rs_dy;
static void rq(float px, float py, float pw, float ph, float x, float y, float w, float h, uint32_t rgba)
{
    if (rs_mir) mq(px + pw, py, -pw, ph, 640 - x - w, y + rs_dy, w, h, rgba);
    else mq(px, py, pw, ph, x, y + rs_dy, w, h, rgba);
}

/* piece s from x, y as wide as w, its ends cl and cr as they are (rq: mirrored for player 2) */
static void rh3(const float *s, float cl, float cr, float x, float y, float w, uint32_t rgba)
{
    if (cl > 0) rq(s[0], s[1], cl, s[3], x, y, cl, s[3], rgba);
    rq(s[0] + cl, s[1], s[2] - cl - cr, s[3], x + cl, y, w - cl - cr, s[3], rgba);
    if (cr > 0) rq(s[0] + s[2] - cr, s[1], cr, s[3], x + w - cr, y, cr, s[3], rgba);
}

static void result_panel(int i, int t)
{
    static const float letter[6][2] = { { 0, 0 }, { 192, 64 }, { 0, 0 }, { 64, 0 }, { 128, 0 }, { 192, 0 } };   /* -, S, A, B, C, D on UI_002 */
    static const float P_BOX[4] = { 220, 276, 50, 26 }, P_RANK[4] = { 448, 308, 62, 118 };
    static const char *const lab[6] = { "CLEAR TIME", "RESCUE", "KILL SCORE", "MAX COMBO", "CLEAR RANK BONUS", "TOTAL BONUS" };
    const Result *r = &result[i];
    ResTimes q;
    char s[32];
    int cf = (int)r->clear_frames, v[5] = { r->time, r->rescue, r->kill, r->combo, r->rank_bonus }, k, n, left = 0;
    float tx = rs_mir ? 142.0f : 0.0f, bx = rs_mir ? -334.0f : 0.0f, lx = rs_mir ? -303.0f : 0.0f, dy = rs_dy;
    res_times(r, &q);
    /* the frame: the slanted bar on top (the sheet's bar the other way round), the left bracket and its end */
    rq(334, 4, -16, 18, 81, 113, 16, 18, 0xFFFFFFFF);
    rq(316, 4, -16, 18, 97, 113, 301, 18, 0xFFFFFFFF);
    rq(300, 4, -16, 18, 398, 113, 16, 18, 0xFFFFFFFF);
    rq(260, 60, 32, 16, 77, 126, 32, 16, 0xFFFFFFFF);
    rq(260, 76, 32, 10, 77, 142, 32, 149, 0xFFFFFFFF);
    rq(260, 86, 32, 40, 77, 291, 32, 40, 0xFFFFFFFF);
    rh3(P_RUNL, 0, 18, 109, 313, 28, 0xFFFFFFFF);
    /* the rank panel and the score box, then the rows over the panel's notch */
    rh3(P_RANK, 28, 28, 405, 188, 133, 0xFFFFFFFF);
    rq(304, 132, 6, 46, 404, 137, 6, 46, 0xFFFFFFFF);              /* the score box: the sheet's narrow box, widened */
    rq(310, 132, 2, 46, 410, 137, 154, 46, 0xFFFFFFFF);
    rq(312, 132, 6, 46, 564, 137, 6, 46, 0xFFFFFFFF);
    for (k = 0; k < 5; k++) {
        float y = 137 + (float)k * 28, w = k == 4 ? 318.0f : 298.0f;
        rq(270, 276, -8, 26, 100, y, 8, 26, 0xFFFFFFFF);
        rq(P_BOX[0] + 8, 276, 34, 26, 108, y, w - 16, 26, 0xFFFFFFFF);
        rq(262, 276, 8, 26, 100 + w - 8, y, 8, 26, 0xFFFFFFFF);
    }
    rq(284, 28, 14, 26, 100, 281, 14, 26, 0xFFFFFFFF);
    rq(298, 28, 22, 26, 114, 281, 270, 26, 0xFFFFFFFF);
    rq(320, 28, 14, 26, 384, 281, 14, 26, 0xFFFFFFFF);
    for (k = 0; k < 6; k++) {
        float y = (k < 5 ? 140.5f + (float)k * 28 : 284.5f) + dy;
        int shown = k < 5 ? (t < q.t0[k] ? -1 : (t - q.t0[k] + 1) * (k == 4 ? 10000 : 1000)) : t >= q.t_total ? r->total : -1;
        mtext(108 + tx, y, lab[k], MT(1));
        if (k == 0) snprintf(s, sizeof s, "%02d'%02d\"%02d", cf / 3600, cf / 60 % 60, cf % 60 * 100 / 60);
        else if (k == 1) snprintf(s, sizeof s, "%d", pl[i].prisoners);
        else if (k == 2) snprintf(s, sizeof s, "%d", pl[i].kills);
        else if (k == 3) snprintf(s, sizeof s, "%d", pl[i].best_combo);
        else s[0] = 0;
        if (s[0]) mtext(296 + tx - 10 * (float)strlen(s), y, s, MT(1));
        if (k < 5) { if (shown > v[k]) shown = v[k]; if (shown >= 0) left += v[k] - shown; else left += v[k]; }
        if (shown >= 0) { snprintf(s, sizeof s, "%d", shown); mtext(366 + tx - 10 * (float)strlen(s), y, s, MT(1)); }
    }
    /* 1UP and the score counting up with the lines; HI-SCORE! and the name when the score enters the ranking */
    mq(i ? 64 : 33, 113, 30, 15, 414 + bx, 141.5f + dy, 30, 15, MT(1));
    snprintf(s, sizeof s, "%d", pl[i].score - left);
    mtext(532 + bx - 10 * (float)strlen(s), 140.5f + dy, s, MT(1));
    /* (HI-SCORE! and the name entry: the game's entry widget, drawn by goentry_draw from result_draw while it is open) */
    (void)n;
    if (uic_tex && r->rank >= 1 && r->rank <= 5 && t >= q.t0[4])
        blit(uic_tex, 256, 256, letter[r->rank][0], letter[r->rank][1], 64, 64, 440 + lx, (214.5f + dy) * MS, 64, 64 * MS, 0xFFFFFFFF);
}

static void result_draw(void)
{
    static const float dword[4][4] = { { 7, 64, 85, 25 }, { 3, 88, 102, 25 }, { 12, 112, 81, 25 }, { 1, 136, 98, 25 } };
    int t = (int)gstate_t, two = pl[0].active && pl[1].active, i, n = stage + 1;
    float y = two ? 214.0f : 313.0f;             /* with two players the line stands between the two panels (the original, two2_name1) */
    if (t < 40) return;
    if (boss_only) {
        /* The last stage has no result panel and no bonuses in the original (after the last boss the score stays
           at its 1,500,000 more): the empty room from above, 1UP and the score where the game's HUD has them and,
           when the score enters the ranking, HI-SCORE! with the name under it, for about 730 frames; then the
           ending. Placed from the original's pictures (s7k_780..s7k_1200); player 2 the same on the right. */
        /* Ninth pass (pictures o8s7n_*, every 10 frames): only a player whose score makes the table gets his panel:
           1UP and the score fade in from about 75 frames into the screen, the entry (the game over's) opens 100 frames
           in; when it is finished the field reads GAME OVER for about 20 frames and goes. */
        for (i = 0; i < 2; i++) if (pl[i].active && res_ne[i].due) {
            char s[16];
            float x0 = i ? 406.0f : 0.0f, a = ((float)t - 115) / 15.0f;
            if (a <= 0 || (res_ne[i].done && t > res_done_t + 24)) continue;
            m_ga = a > 1 ? 1 : a;
            mq(i ? 64 : 33, 113, 30, 15, 57 + x0, 25, 30, 15, MT(1));
            snprintf(s, sizeof s, "%08d", pl[i].score);
            mtext(96 + x0, 24.5f, res_ne[i].done ? "GAME OVER" : s, MT(1));
            m_ga = 1.0f;
        }
        goentry_draw();
        return;
    }
    for (i = 0; i < 2; i++) if (pl[i].active) {
        rs_mir = i == 1; rs_dy = two ? (i ? 107.0f : -101.0f) : 0.0f;       /* from the original's two-player result (two2_name1) */
        result_panel(i, t);
    }
    rs_mir = 0; rs_dy = 0;
    /* STAGE n CLEAR ! and the difficulty, in the sheets' green words */
    mword(ui_tex, ui_w, ui_h, 96, 303, 96, 25, 137, y - 1);
    if (n >= 1 && n <= 7) mword(ui_tex, ui_w, ui_h, (float)(n - 1) * 24, 423, 24, 25, 243, y - 1);
    mword(ui_tex, ui_w, ui_h, 95, 327, 96, 25, 271, y - 1);
    mword(ui_tex, ui_w, ui_h, 279, 351, 15, 24, 376, y - 1);
    if (uic_tex) mword(uic_tex, 256, 256, dword[difficulty & 3][0], dword[difficulty & 3][1], dword[difficulty & 3][2], dword[difficulty & 3][3], 400, y - 2);
    goentry_draw();                                 /* an open name entry (HI-SCORE! and the letters) in its player's score box */
}

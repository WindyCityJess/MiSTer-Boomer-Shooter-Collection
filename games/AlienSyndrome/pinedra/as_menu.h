/* Alien Syndrome on the Pinedra GPU core: the title, the menus, the pause and the continue screen, laid out after
 * screenshots and a video of the PlayStation 2 game (ATTRIBUTION.md) with the pieces and words of its UI sheets.
 * Part of as_view.c, before draw_hud.
 *
 *   PRESS START BUTTON  ->  MAIN MENU: 1PLAYER, 2PLAYERS, OPTIONS, RANKING
 *   1PLAYER / 2PLAYERS  ->  EASY, NORMAL, HARD, RETRO  ->  STORY or STAGE ATTACK (a stage of one's choice)
 *                       ->  PLAYER SELECT: RICKY or MARIE (player 2 is the other)  ->  the game
 *   OPTIONS: SOUND stereo / mono, VIBRATION on / off, BGM TEST, SE TEST, EXIT
 *   RANKING: the five best scores (kept in hiscore.txt)
 *   in the game, Start: PAUSE with RETURN TO GAME / RETURN TO TITLE
 *   out of lives: CONTINUE? YES / NO with ten seconds to answer
 * A, R or Start is OK, B is back. Left alone for 20 seconds the title plays the opening scene.
 *
 * Not from the game: the exact places and the bars' art (plain pieces of the sheet here), when STAGE ATTACK and
 * RETRO become available (always, here), a name entry for the ranking (every entry is "AAA").
 */
enum { M_PRESS, M_MAIN, M_DIFF, M_MODE, M_PSEL, M_OPTIONS, M_RANKING };
static int msub, mrow, mdiff = 1, mmode, mchar, mopt, mplayers = 1, m_idle, bgm_n = 2, se_n = 0x1F, paused, pause_row, cont_row;
static int rank_score[5];
static GLuint titlebg_tex;

static void rank_save(void)
{
    char path[1200];
    FILE *f;
    int i;
    snprintf(path, sizeof path, "%s/hiscore.txt", datadir);
    if ((f = fopen(path, "w"))) { for (i = 0; i < 5; i++) fprintf(f, "%d\n", rank_score[i]); fclose(f); }
}

static void rank_note(int score)
{
    int i, k;
    for (i = 0; i < 5; i++)
        if (score > rank_score[i]) {
            for (k = 4; k > i; k--) rank_score[k] = rank_score[k - 1];
            rank_score[i] = score;
            rank_save();
            break;
        }
    if (rank_score[0] > hiscore) hiscore = rank_score[0];
}

static void menu_enter(void) { msub = M_PRESS; mrow = 0; m_idle = 0; paused = 0; }

static void menu_to_title(void)
{
    int i;
    for (i = 0; i < 2; i++) if (pl[i].active) rank_note(pl[i].score);
    if (stage != 0 || scene_dirty) load_stage(0);
    scene_dirty = 0;
    stage_reset(0); gstate = GS_TITLE; gstate_t = 0; menu_stage = 0;
    music_track(0);
    menu_enter();
}

/* one frame of the title and its menus */
static void menu_update(void)
{
    int up = 0, down = 0, left = 0, right = 0, ok = 0, back = 0, i, any;
    for (i = 0; i < 2; i++) {
        up |= pad[i].mz < -0.5f && !(pad_prev[i].mz < -0.5f); down |= pad[i].mz > 0.5f && !(pad_prev[i].mz > 0.5f);
        left |= pad[i].mx < -0.5f && !(pad_prev[i].mx < -0.5f); right |= pad[i].mx > 0.5f && !(pad_prev[i].mx > 0.5f);
        ok |= (pad[i].a && !pad_prev[i].a) || (pad[i].start && !pad_prev[i].start) || (pad[i].r && !pad_prev[i].r);
        back |= pad[i].b && !pad_prev[i].b;
    }
    any = up | down | left | right | ok | back;
    if (gstate_t < 20) return;
    if (up || down || left || right) se_play(0x1E);
    switch (msub) {
    case M_PRESS:
        if (demo == 9) { if (any) { demo = 0; fov_half_deg = 20.0f; zfar = 30000.0f; view_up[0] = 0; view_up[1] = 1; view_up[2] = 0; m_idle = 0; } break; }
        if (ok) { msub = M_MAIN; mrow = 0; }
        else if (++m_idle > 1200) scene_begin(9, 0);        /* the opening scene, until a button */
        break;
    case M_MAIN:
        mrow = (mrow + down + 3 * up) & 3;
        if (back) msub = M_PRESS, m_idle = 0;
        else if (ok) {
            if (mrow < 2) { mplayers = mrow + 1; msub = M_DIFF; }
            else if (mrow == 2) { msub = M_OPTIONS; mopt = 0; }
            else msub = M_RANKING;
        }
        break;
    case M_DIFF:
        mdiff = (mdiff + down + 3 * up) & 3;
        if (back) msub = M_MAIN; else if (ok) { difficulty = mdiff; msub = M_MODE; }
        break;
    case M_MODE:
        if (up || down) mmode ^= 1;
        if (mmode) menu_stage = (menu_stage + right + (menu_nstage - 1) * left) % menu_nstage;
        if (back) msub = M_DIFF; else if (ok) msub = M_PSEL;
        break;
    case M_PSEL:
        if (left || right) mchar ^= 1;
        if (back) msub = M_MODE;
        else if (ok) {
            p1_char = mchar;
            sc_stage = mmode ? menu_stage : 0; sc_keep = 0; sc_two = mplayers == 2; sc_skip = 0;
            if (!scene_begin(4, sc_stage)) scene_start_stage();
        }
        break;
    case M_OPTIONS:
        mopt = (mopt + down + 4 * up) % 5;
        if (mopt == 0 && (left || right)) opt_mono ^= 1;
        if (mopt == 1 && (left || right)) { opt_vib ^= 1; if (opt_vib) rumble(160, 12); }
        if (mopt == 2) { bgm_n += right - left; if (bgm_n < 2) bgm_n = 15; if (bgm_n > 15) bgm_n = 2; if (ok) music_track(bgm_n); }
        if (mopt == 3) { se_n += right - left; if (se_n < 0) se_n = NSOUND - 1; if (se_n >= NSOUND) se_n = 0; if (ok) se_play(se_n); }
        if (back || (mopt == 4 && ok)) { msub = M_MAIN; music_track(0); }
        break;
    default:
        if (ok || back) msub = M_MAIN;
        break;
    }
}

/* Start in the game: the pause menu. Returns 1 while the game stands still. */
static int pause_update(void)
{
    int i, up = 0, down = 0, ok = 0, start = 0;
    for (i = 0; i < 2; i++) {
        up |= pad[i].mz < -0.5f && !(pad_prev[i].mz < -0.5f); down |= pad[i].mz > 0.5f && !(pad_prev[i].mz > 0.5f);
        ok |= (pad[i].a && !pad_prev[i].a) || (pad[i].r && !pad_prev[i].r);
        start |= pl[i].active && !(pl[i].flags & PF_OUT) && pad[i].start && !pad_prev[i].start;
    }
    if (!paused) {
        if (start && gstate == GS_PLAY) { paused = 1; pause_row = 0; se_play(0x1E); return 1; }
        return 0;
    }
    if (up || down) { pause_row ^= 1; se_play(0x1E); }
    if (start || (ok && pause_row == 0)) paused = 0;
    else if (ok) menu_to_title();
    return 1;
}

/* ---------------------------------------------------------------- drawing */
/* a menu bar with pointed ends: the sheet's bright piece when chosen, its dark one otherwise */
static void mbar(float x, float y, float w, const char *label, int sel)
{
    if (sel) ui_bar(284, 28, 50, 26, 14, x, y, w);
    else ui_bar(364, 44, 50, 26, 14, x, y, w);
    text(x + w / 2, y + 6, 2, 1, sel ? 0xFFFFFF : 0x90A898, label);
}

static void mhead(float x, float w, const char *label)
{
    ui_bar(364, 4, 50, 34, 18, x, 40, w);
    text(x + w / 2, 47, 3, 1, 0x30E050, label);
}

static void mfoot(const char *label)
{
    ui_bar(364, 44, 50, 26, 14, 293, 426, 280);
    text(433, 432, 2, 1, 0xFFFFFF, label);
}

/* the title's pattern, drifting (dark behind the menus), and the logo over it */
static void menu_backdrop(void)
{
    int dim = msub != M_PRESS;
    if (demo != 9 && titlebg_tex) {
        float off = fmodf((float)frame_no * 0.25f, 256.0f);
        int x, y;
        for (y = -1; y < 2; y++)
            for (x = -1; x < 3; x++)
                blit(titlebg_tex, 256, 256, 0, 0, 256, 256, (float)x * 256 + off, (float)y * 256 + off, 256, 256, dim ? 0x404040FF : 0xFFFFFFFF);
    } else if (demo != 9) rect(0, 0, 640, 480, 0x101018FF);
    if (logo_tex) {
        float w = 470, h = w * (float)logo_h / (float)logo_w;
        blit(logo_tex, logo_w, logo_h, 0, 0, (float)logo_w, (float)logo_h, 320 - w / 2, 90, w, h, dim ? 0xFFFFFF50 : 0xFFFFFFFF);
    }
}

static void menu_draw(void)
{
    static const char *const main_item[4] = { "1PLAYER", "2PLAYERS", "OPTIONS", "RANKING" }, *const diff_item[4] = { "EASY", "NORMAL", "HARD", "RETRO" };
    char s[64];
    int i;
    if (msub != M_PSEL) menu_backdrop();
    switch (msub) {
    case M_PRESS:
        if (uib_tex) { if ((frame_no / 30) & 1 || demo == 9) blit(uib_tex, 512, 64, 0, 0, 302, 24, 320 - 151, 300, 302, 24, 0xFFFFFFFF); }
        else text(320, 300, 3, 1, 0x60FF60, "PRESS START BUTTON");
        if (hiscore > 0) { snprintf(s, sizeof s, "HI-SCORE %d", hiscore); text(320, 400, 2, 1, 0xFFE040, s); }
        break;
    case M_MAIN: case M_DIFF: case M_MODE:
        mhead(67, 220, "MAIN MENU");
        for (i = 0; i < 4; i++) mbar(73, 103 + (float)i * 43, 130, main_item[i], msub == M_MAIN ? i == mrow : i == mplayers - 1);
        if (msub == M_DIFF || msub == M_MODE)
            for (i = 0; i < 4; i++) mbar(206, 126 + (float)i * 43, 110, diff_item[i], i == mdiff);
        if (msub == M_MODE) {
            mbar(326, 169, 150, "STORY", mmode == 0);
            snprintf(s, sizeof s, "STAGE ATTACK %d", menu_stage + 1);
            mbar(326, 212, 190, s, mmode == 1);
        }
        mfoot(":SELECT  :OK  :BACK");
        break;
    case M_PSEL:
        mhead(160, 320, "PLAYER SELECT");
        mbar(87, 388, 140, "RICKY", mchar == 0);
        mbar(413, 388, 140, "MARIE", mchar == 1);
        ui_bar(364, 44, 50, 26, 14, 230, 426, 180);
        text(320, 432, 2, 1, 0xFFFFFF, ":SELECT  :OK");
        break;
    case M_OPTIONS:
        mhead(67, 220, "OPTIONS");
        snprintf(s, sizeof s, "SOUND   %s", opt_mono ? "MONO" : "STEREO"); mbar(73, 110, 260, s, mopt == 0);
        snprintf(s, sizeof s, "VIBRATION   %s", opt_vib ? "ON" : "OFF"); mbar(73, 153, 260, s, mopt == 1);
        snprintf(s, sizeof s, "BGM TEST   %02d", bgm_n); mbar(73, 196, 260, s, mopt == 2);
        snprintf(s, sizeof s, "SE TEST   %02X", se_n); mbar(73, 239, 260, s, mopt == 3);
        mbar(73, 282, 260, "EXIT", mopt == 4);
        mfoot(":SELECT  :PLAY  :EXIT");
        break;
    default:
        mhead(67, 220, "RANKING");
        for (i = 0; i < 5; i++) {
            snprintf(s, sizeof s, "%d   %8d   AAA", i + 1, rank_score[i]);
            mbar(140, 120 + (float)i * 43, 360, s, i == 0);
        }
        mfoot(":BACK");
        break;
    }
}

/* PLAYER SELECT shows the two in 3D: called in place of the world */
static void psel_draw3d(void)
{
    static const float eyep[3] = { 0, 150, 520 }, at[3] = { 0, 120, 0 };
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
    fov_half_deg = 20.0f;
    projection();
    view_up[0] = 0; view_up[1] = 1; view_up[2] = 0;
    look(eyep, at);
    for (k = 0; k < 2; k++) {
        Model *m = m_player[k];
        float root[12], pos[3] = { k ? 75.0f : -75.0f, 0, k == mchar ? 60.0f : 0.0f };
        const Anim *a;
        if (!m) continue;
        a = find_anim(m, "_00");
        if (!a && m->na) a = &m->anim[0];
        root_at(root, k ? -20.0f : 20.0f, pos, 1.0f);
        pose_model(m, root, a, a ? fmodf((float)frame_no / 60.0f, a->dur > 0 ? a->dur : 1) : 0, NULL, 0);
        draw_model(m);
    }
}

static void pause_draw(void)
{
    rect(0, 0, 640, 480, 0x00000090);
    mhead(210, 220, "PAUSE");
    mbar(210, 200, 220, "RETURN TO GAME", pause_row == 0);
    mbar(210, 243, 220, "RETURN TO TITLE", pause_row == 1);
}

/* out of lives: the sheet's CONTINUE? with its YES and NO boxes, and the seconds left */
static void continue_draw(float t)
{
    char s[16];
    int left = t < 630 ? (int)((630 - t) / 60) : 0;
    blit(ui_tex, ui_w, ui_h, 258, 488, 168, 24, 320 - 126, 190, 252, 36, 0xFFFFFFFF);
    blit(ui_tex, ui_w, ui_h, 306, 394, 60, 20, 220, 260, 90, 30, cont_row == 0 ? 0xFFFFFFFF : 0xFFFFFF60);
    blit(ui_tex, ui_w, ui_h, 306, 418, 60, 20, 330, 260, 90, 30, cont_row == 1 ? 0xFFFFFFFF : 0xFFFFFF60);
    snprintf(s, sizeof s, "%d", left);
    text(320, 320, 4, 1, 0xFFFFFF, s);
}

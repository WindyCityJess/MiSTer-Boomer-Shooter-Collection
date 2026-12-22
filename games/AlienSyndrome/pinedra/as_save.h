/* Alien Syndrome on the Pinedra GPU core: the save data and the original's save screens. Part of as_view.c, after
 * as_menu.h (it draws with the menu's pieces).
 *
 * The PlayStation 2 game keeps one save on its memory card (options, the ranking tables, the cleared-game extras,
 * the top score) and shows a CAUTION panel whenever it touches the card: a task (0x2A3560, state table 0x39CF30)
 * started when the program starts (it checks the card and loads), after the OPTIONS screen and when a game ends
 * (its main loop's state 5: after a game over and after the staff roll; RETURN TO TITLE is taken to go the same
 * way, it was not followed in the code), each time with one of fourteen message
 * pictures (system_message_01..14 of UI.TXD, 256 x 128 drawn 376 x 176).
 *
 * Here "the card" is one file, as_save.txt, in the data folder (where hiscore.txt used to be written). No file is
 * the original's blank card:
 *   program start, a save is there   "Now loading from the memory card ..."                       (message 13)
 *   program start, no save           "... is unformatted. Format memory card ...?"  YES / NO      (message 2)
 *        YES                         "NOW formatting ..." (11), then "Now creating a save file ..." (12): the file is made
 *        NO                          "Format cancelled. ... press the O button." (14); nothing is written, and the
 *                                    question comes again at the next save point (as the original's does)
 *   after OPTIONS, at a game's end   "Now saving to the memory card ..." (6), or the question when there is no save
 * The panels make no sound and take left / right and OK only (measured: no sound request in the original's log).
 *
 * Times, in frames, as the original runs in PCSX2 (logs_o5_*.txt of the comparison; a console's card is slower:
 * the lengths of the busy panels are the emulator's): a panel fades in over 7 frames and out over 8;
 * start, save there: the panel comes 69 frames after the first frame and stands 17; no save: the question at 43;
 * after an answer the next panel comes 12 frames later (26 after YES: the card is looked at again); formatting
 * stands 92 frames, 29 later creating stands 128; after OPTIONS the task starts 156 frames after EXIT, the saving
 * panel 26 later, standing 38, the question 11 later; after a game (GAME OVER, black, NOW LOADING, black) the
 * saving panel comes 32 frames after the main loop's state changes and stands 37, then the title comes out of
 * the black.
 *
 * AS_NOSAVESCREENS=1 leaves the panels out (the file is still read and written, and made when it is not there);
 * scripted tests and the autopilot leave them out too unless AS_MENUWAIT=1.
 *
 * as_save.txt (text):  "ALIEN SYNDROME SAVE 1", "sound <0 stereo, 1 mono>", "vibration <0, 1>", "unlock <0, 1>",
 * "top <score>", 32 lines "R <difficulty> <place> <score> <name>", and last "crc <8 hex digits>": the game's own
 * checksum (0x2A67F0: CRC-32, polynomial 0x04C11DB7, bit by bit from the top, start and end inverted) of everything
 * before that line. A file whose checksum is wrong is still read (a note is printed). Without the file the older
 * hiscore.txt and unlock.txt are read once more (and carried into the save when it is made); they are no longer written.
 */
/* (SVK_BOOT, SVK_OPTIONS, SVK_END and the functions' declarations are at the top of as_menu.h) */
enum { SVM_ASK, SVM_SAVE, SVM_FORMAT, SVM_CREATE, SVM_LOAD, SVM_CANCEL };
enum { SVP_WAIT, SVP_ASK, SVP_BUSY, SVP_CANCEL, SVP_DONE };
static const char *const sv_file[6] = { "sysmsg02.bin", "sysmsg06.bin", "sysmsg11.bin", "sysmsg12.bin", "sysmsg13.bin", "sysmsg14.bin" };
static GLuint sv_tex[6];
static int sv_on, sv_kind, sv_phase, sv_wait, sv_dlg, sv_dt, sv_msg, sv_cur, sv_stand, sv_next, sv_have, sv_skip = -1, sv_unlock;
static int sv_intro;                            /* the opening is due after the start's panel */
static int sv_fadein;                           /* after a game's end: the title's frames out of the black still to come */

static uint32_t save_crc(const char *s, size_t n)
{
    uint32_t c = 0xFFFFFFFFu;
    size_t i;
    int k;
    for (i = 0; i < n; i++) {
        uint32_t b = (uint32_t)(uint8_t)s[i] << 24;
        for (k = 0; k < 8; k++) {
            c = (c & 0x80000000u) ? (c << 1) ^ 0x04C11DB7u : c << 1;
            if (b & 0x80000000u) c ^= 1;
            b <<= 1;
        }
    }
    return ~c;
}

/* where the save file is: as_save.txt in the data folder (AS_SAVEFILE=<path> puts it elsewhere: the PC tests) */
static void save_path(char *path, size_t n)
{
    const char *e = getenv("AS_SAVEFILE");
    if (e && *e) snprintf(path, n, "%s", e);
    else snprintf(path, n, "%s/as_save.txt", datadir);
}

/* the save file made again from what the program holds; returns 1 when it is written */
static int save_write(void)
{
    static char buf[32768];
    char path[1200], tmp[1208];
    FILE *f;
    int d, i, k, s, n = 0, top = sv_top;
    if (hiscore > top) top = hiscore;
    n += snprintf(buf + n, sizeof buf - (size_t)n, "ALIEN SYNDROME SAVE 1\nsound %d\nvibration %d\nunlock %d\ntop %d\ncleared %d %d %d %d\n", opt_mono, opt_vib, sv_unlock, top,
        sv_cleared[0], sv_cleared[1], sv_cleared[2], sv_cleared[3]);
    for (d = 0; d < 4; d++)
        for (i = 0; i < 8; i++) n += snprintf(buf + n, sizeof buf - (size_t)n, "R %d %d %d %s\n", d, i, rank_tab[d][i].score, rank_tab[d][i].name);
    /* the stage records: S <difficulty> <kind> <stage> <place> <value> <rank> <name> */
    for (d = 0; d < 4; d++) for (k = 0; k < 4; k++) for (s = 0; s < 6; s++) for (i = 0; i < 8; i++) {
        const SaEnt *e = &sa_tab[d][k][s][i];
        if (n < (int)sizeof buf - 64) n += snprintf(buf + n, sizeof buf - (size_t)n, "S %d %d %d %d %d %d %s\n", d, k, s, i, e->v, e->rank, e->name);
    }
    save_path(path, sizeof path);
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    if (!(f = fopen(tmp, "w"))) return 0;
    i = fwrite(buf, 1, (size_t)n, f) == (size_t)n && fprintf(f, "crc %08X\n", (unsigned)save_crc(buf, (size_t)n)) > 0;
    if (fclose(f) != 0) i = 0;
    if (!i || rename(tmp, path) != 0) {             /* (the old file stays when the new one cannot be written) */
        if (i) { remove(path); i = rename(tmp, path) == 0; }
        if (!i) { remove(tmp); return 0; }
    }
    sv_have = 1;
    return 1;
}

/* reads the save file into the ranking, the options and the extras; 0 when there is none */
static int save_read(void)
{
    static char buf[32768];
    char path[1200];
    FILE *f;
    char *line, *end;
    size_t n;
    int seen = 0;
    save_path(path, sizeof path);
    if (!(f = fopen(path, "r"))) return 0;
    n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[n] = 0;
    if (strncmp(buf, "ALIEN SYNDROME SAVE", 19)) return 0;
    for (line = buf; *line; line = end) {
        int a, b, c, s4, v, rk;
        unsigned crc;
        char name[4];
        end = strchr(line, '\n');
        end = end ? end + 1 : line + strlen(line);
        if (sscanf(line, "sound %d", &a) == 1) opt_mono = a != 0;
        else if (sscanf(line, "vibration %d", &a) == 1) opt_vib = a != 0;
        else if (sscanf(line, "unlock %d", &a) == 1) sv_unlock = a != 0;
        else if (sscanf(line, "top %d", &a) == 1) { if (a > sv_top) sv_top = a; }
        else if (sscanf(line, "cleared %d %d %d %d", &a, &b, &c, &s4) == 4) { sv_cleared[0] = a & 0x7F; sv_cleared[1] = b & 0x7F; sv_cleared[2] = c & 0x7F; sv_cleared[3] = s4 & 0x7F; }
        else if (line[0] == 'S' && sscanf(line + 1, "%d %d %d %d %d %d %3s", &a, &b, &c, &s4, &v, &rk, name) == 7
                 && a >= 0 && a < 4 && b >= 0 && b < 4 && c >= 0 && c < 6 && s4 >= 0 && s4 < 8) {
            sa_tab[a][b][c][s4].v = v; sa_tab[a][b][c][s4].rank = rk;
            memcpy(sa_tab[a][b][c][s4].name, name, 4);
        }
        else if (line[0] == 'R' && sscanf(line + 1, "%d %d %d %3s", &a, &b, &c, name) == 4 && a >= 0 && a < 4 && b >= 0 && b < 8) {
            rank_tab[a][b].score = c;
            memcpy(rank_tab[a][b].name, name, 4);
        } else if (sscanf(line, "crc %x", &crc) == 1) {
            seen = 1;
            if (crc != save_crc(buf, (size_t)(line - buf))) printf("as_view: as_save.txt: the checksum does not fit (read anyway)\n");
        }
    }
    if (!seen) printf("as_view: as_save.txt: no checksum line (read anyway)\n");
    sv_have = 1;
    return 1;
}

static int sv_skipping(void)
{
    if (sv_skip < 0) sv_skip = getenv("AS_NOSAVESCREENS") != NULL || ((getenv("AS_SCRIPT") || auto_on) && !getenv("AS_MENUWAIT"));
    return sv_skip;
}

/* something worth keeping changed (a score entered the ranking, the game was cleared): written at once when there is
 * a save (or the panels are left out); with no save and the question declined nothing is kept, as on the console */
static void save_changed(void)
{
    if (sv_have || sv_skipping()) save_write();
}

static void sv_panel(int msg, int stand)
{
    if (!sv_tex[msg]) sv_tex[msg] = load_image(sv_file[msg], NULL, NULL);
    sv_msg = msg; sv_dlg = 1; sv_dt = 0; sv_stand = stand; sv_cur = 1;
}

static void sv_finish(void)
{
    sv_on = 0; sv_dlg = 0;
    if (sv_kind == SVK_OPTIONS) { msub = M_MAIN; m_tr = 1; m_tr_t = 0; music_track(14); }  /* the main menu opens again, the title's music with it */
    else {
        music_track(14);
        if (sv_kind == SVK_BOOT && sv_intro) scene_begin(9, 0);
        if (sv_kind == SVK_END && !sv_skipping()) sv_fadein = 60;       /* the title comes out of the black (the original: over about 60 frames) */
    }
}

/* a save point: SVK_BOOT at the program's start, SVK_OPTIONS when the options screen is left, SVK_END when a game ends */
static void sv_begin(int kind)
{
    sv_kind = kind;
    if (sv_skipping()) {
        if (kind != SVK_BOOT || !sv_have) save_write();
        sv_finish();
        return;
    }
    sv_on = 1; sv_phase = SVP_WAIT; sv_dlg = 0; sv_next = 0;
    if (kind == SVK_END) music_fade(20, 0);          /* no music behind the panel after a game */
    sv_wait = kind == SVK_BOOT ? (sv_have ? 69 : 43) : kind == SVK_OPTIONS ? (sv_have ? 78 : 63) : (sv_have ? 32 : 17);
}

/* one frame of a save point (in place of the menus) */
static void sv_update(void)
{
    int i, left = 0, right = 0, ok = 0;
    for (i = 0; i < 2; i++) {
        left |= pad[i].mx < -0.5f && !(pad_prev[i].mx < -0.5f); right |= pad[i].mx > 0.5f && !(pad_prev[i].mx > 0.5f);
        ok |= (pad[i].a && !pad_prev[i].a) || (pad[i].start && !pad_prev[i].start) || (pad[i].r && !pad_prev[i].r);
    }
    if (sv_dlg == 1) { if (++sv_dt >= 7) { sv_dlg = 2; sv_dt = 7; } }
    else if (sv_dlg == 2) sv_dt++;
    else if (sv_dlg == 3) { if (++sv_dt >= 8) sv_dlg = 0; }
    switch (sv_phase) {
    case SVP_WAIT:
        if (--sv_wait > 0) break;
        if (sv_next == SVM_CREATE || sv_next == SVM_FORMAT) {       /* after YES: formatting, then creating (the file is made here) */
            sv_panel(sv_next, sv_next == SVM_FORMAT ? 92 : 128);
            if (sv_next == SVM_CREATE) save_write();
            sv_next = sv_next == SVM_FORMAT ? SVM_CREATE : 0;
            sv_phase = SVP_BUSY;
        } else if (sv_next == SVM_CANCEL) { sv_panel(SVM_CANCEL, 0); sv_next = 0; sv_phase = SVP_CANCEL; }
        else if (!sv_have) { sv_panel(SVM_ASK, 0); sv_phase = SVP_ASK; }
        else if (sv_kind == SVK_BOOT) { sv_panel(SVM_LOAD, 17); sv_phase = SVP_BUSY; }      /* (the file was read when the program started) */
        else { sv_panel(SVM_SAVE, 38); save_write(); sv_phase = SVP_BUSY; }
        break;
    case SVP_ASK:
        if (sv_dlg != 2) break;
        if (left) sv_cur = 0;
        if (right) sv_cur = 1;
        if (ok) {
            sv_dlg = 3; sv_dt = 0; sv_phase = SVP_WAIT;
            sv_next = sv_cur == 0 ? SVM_FORMAT : SVM_CANCEL;
            sv_wait = sv_cur == 0 ? 26 : 12;
        }
        break;
    case SVP_BUSY:
        if (sv_dlg == 2 && sv_dt >= sv_stand) { sv_dlg = 3; sv_dt = 0; }
        if (sv_dlg == 0) {
            if (sv_next) { sv_phase = SVP_WAIT; sv_wait = 14; }
            else sv_phase = SVP_DONE, sv_wait = 4;
        }
        break;
    case SVP_CANCEL:
        if (sv_dlg == 2 && ok) { sv_dlg = 3; sv_dt = 0; }
        if (sv_dlg == 0) { sv_phase = SVP_DONE; sv_wait = 4; }
        break;
    default:
        if (--sv_wait <= 0) sv_finish();
        break;
    }
}

/* The panel, placed from pictures of the original (o5a_*, o5e_* of the comparison) by fitting the sheet's pieces
 * to them, in the game's 640 x 448 frame: the header hexagon at (110, 88) 178 wide with the word CAUTION at
 * (133, 91); the left bracket from (109, 118) with its bar along the bottom to x 526, the right bracket's bar from
 * x 280 at y 112 down the right edge to x 532; the box (the sheet's box piece with one cut corner, its other half
 * the same piece turned round) and the message picture on it, both 376 x 176 at (132, 137); YES / NO at y 283: the
 * chosen one in its yellow box (60 x 20 at x 245 or 335), the other in white letters, a slash between them. The
 * sheet's own alpha gives the panel's see-through green (0.6 over the picture behind). */
static void sv_draw(void)
{
    /* the box piece: sheet (280, 244) 60 x 24 (and a shadow to its right and below, not used): outline rows 244 and 267 */
    static const float bx[3][2] = { { 280, 12 }, { 292, 36 }, { 292, -12 } }, by[3][2] = { { 244, 10 }, { 254, 4 }, { 258, 10 } };
    float a = sv_dlg == 1 ? (float)sv_dt / 7.0f : sv_dlg == 2 ? 1.0f : sv_dlg == 3 ? 1.0f - (float)sv_dt / 8.0f : 0.0f;
    float keep = m_ga, dx[3] = { 133, 145, 496 }, dw[3] = { 12, 351, 12 }, dy[3] = { 137, 147, 303 }, dh[3] = { 10, 156, 10 };
    int i, k;
    if (!sv_on || a <= 0) return;
    m_ga = a < 0.999f ? a : 1.0f;
    mhead(110, 89, 178);
    mword(ui_tex, ui_w, ui_h, 204, 327, 146, 23, 132.5f, 95.4f);
    mbracket_l(109, 119, 220, 387);
    mbracket_r(500, 112.5f, 219, 282);
    for (i = 0; i < 3; i++)
        for (k = 0; k < 3; k++) {
            /* the right column is the left one turned round (so the cut corner comes top right) */
            float sy = k < 2 ? by[i][0] : by[2 - i][0] + by[2 - i][1], sh = k < 2 ? by[i][1] : -by[2 - i][1];
            mq(bx[k][0], sy, bx[k][1], sh, dx[k], dy[i], dw[k], dh[i], 0xFFFFFFFF);
        }
    if (sv_tex[sv_msg]) blit(sv_tex[sv_msg], 256, 128, 0, 0, 256, 128, 132.5f, 136.5f * MS, 376, 176 * MS, 0xFFFFFF00u | (uint32_t)(a * 255.0f));
    if (sv_msg == SVM_ASK) {
        if (sv_cur == 0) { mq(306, 394, 60, 20, 245, 283, 60, 20, 0xFFFFFFFF); mq(324, 468, 22, 16, 354, 285, 22, 16, 0xFFFFFFFF); }
        else { mq(320, 444, 30, 16, 260, 285, 30, 16, 0xFFFFFFFF); mq(306, 418, 60, 20, 335, 283, 60, 20, 0xFFFFFFFF); }
        mq(284, 467, 18, 17, 312, 284, 18, 17, 0xFFFFFFFF);
    }
    m_ga = keep;
}

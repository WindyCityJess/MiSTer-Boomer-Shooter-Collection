// Fate on the MiSTer: the menus and the intro. run_menu_loop (0x3963b) with draw_menu_frame,
// draw_menu_entries, draw_menu_text and update_menu_selection; the main menu (dispatch_main_menu
// 0x3a127: two sets of entries, before a game and in one), the options (run_options_menu), the
// difficulty (run_difficulty_menu), the sound options (run_audio_menu), the general options
// (run_control_limits_menu), the help pages (run_help_menu and its page menus), the save and load
// menus with the slots' pictures (run_save_game_menu, run_load_game_menu), the yes/no question
// (confirm_menu_action), the loading screen and the intro (dispatch_menu: the title zooming in,
// then fifteen pictures). The demo's art throughout: the backgrounds 0x81f/0x820/0x821, the title
// strips, the menu fonts (0x816 + the letter, 0x7c4/0x7c9 + the letter or digit), the slider.
// The pad: the d-pad (or the left stick) moves, Menu OK picks, Menu Back and Start go back; on the
// PC Enter or Space, Esc or Backspace. The key-binding and mouse menus are not here (not
// meaningful on a pad). (WindyCityJess, written with AI assistance, 2026-12-07)

#include "fate.h"
#include <ctype.h>
#include <unistd.h>

void fate_frame_begin(void);   // fate.c: the frame's events, its pace and the scripted keys
void fate_frame_end(void);     // fate.c: the frame captured (the host's tests), shown
void fate_new_game(short level, short divisor);
int fate_load_and_play(int slot);
extern int done;

// the three fonts of draw_menu_text: 0 the large menu letters, 1 the small tile letters, 2 the
// engine's text (unused here); their zoom (0x12de8), advance (0x12df4), line of a slider, toggle
// or slot (0x12e00) and line of a plain entry (0x12e0c)
static const int kFontZoom[3] = { 0x10000, 0x10000, 0x8000 };
static const int kFontAdvance[3] = { 8, 13, 8 };
static const int kFontLine[3] = { 12, 16, 8 };
static const int kFontLineText[3] = { 10, 16, 8 };

// the 21-byte menu record: enabled, type (0 text, 1 on/off, 2 slider, 3 and 4 centered, 5 left,
// 6 right: the slots), caption, value, the slider's steps, x, y, font
typedef struct {
    unsigned char enabled;
    short type;
    const char *caption;
    int value, max;
    short x, y, font;
} menuentry_t;

// which record set: the title strip of 0x820 and where the entries start
enum { MS_MAIN, MS_MAIN_GAME, MS_OPTIONS, MS_DIFFICULTY, MS_HELP, MS_CONFIRM, MS_AUDIO, MS_LIMITS, MS_HELP_PAGE, MS_SLOTS };

// the demo's menus draw with stat 2 over the whole screen: the coordinates of a 320x200 screen. With 8
// as well the MiSTer engine keeps the 200 lines in the middle of a screen of 240 (without, they would
// sit at its bottom, as the weapon does)
#define MS 8
static void draw_tile(int x, int y, int zoom, short tile, int shade, int stat)
{
    rotatesprite(x << 16, y << 16, zoom, 0, tile, (signed char)shade, 0, stat | MS, 0, 0, xdim - 1, ydim - 1);
}

// menu_glyph_tile: the large letters
static short glyph_tile(unsigned char c)
{
    if (c == '[') return 0x871;
    if (c == '\\') return 0x872;
    if (c == ']') return 0x873;
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) return (short)(0x816 + c);
    if (c >= 0x27 && c <= 0x3e) return (short)(0x818 + c);
    if (c >= 0x5b) return (short)(0x815 + c);
    return 0;
}

// draw_menu_text: a letter (by the C library's character types) is 0x7c4 + the character, a digit
// 0x7c9 + it, in the small font; the rest are spaces
static void draw_text(int x, int y, int shade, const char *s, int font)
{
    for (; *s; s++, x += kFontAdvance[font]) {
        unsigned char c = (unsigned char)*s;
        int t = 0;
        if (font == 0) t = glyph_tile(c);
        else if (isalpha(c)) t = 0x7c4 + c;
        else if (isdigit(c)) t = 0x7c9 + c;
        if (t > 0 && t < MAXTILES) draw_tile(x, y, kFontZoom[font], (short)t, shade, 0x12);
    }
}
static int text_width(const char *s, int font) { return (int)strlen(s) * kFontAdvance[font]; }

// draw_menu_frame + draw_menu_entries
static void draw_menu(int set, short title, menuentry_t *e, int count, int sel)
{
    int i, y, top = (title == 0x820 || title == 0x874 || title == 0x875) ? 0x4b : 0;

    clearview(0);
    if (top) draw_tile(0, 0, 65536, 0x81f, 0, 0x12);
    else if ((title >= 0x834 && title <= 0x837) || title == 0x83e) draw_tile(0, 0, 65536, 0x821, 0, 0x12);
    if (title) draw_tile(0, top, 65536, title, 0, 0x12);
    if (title == 0x820) {
        short strip = 0x822;
        if (set == MS_OPTIONS) strip = 0x823;
        else if (set == MS_DIFFICULTY) strip = 0x82f;
        else if (set == MS_HELP) strip = 0x830;
        else if (set == MS_CONFIRM) strip = 0x832;
        draw_tile(0, 0x4b, 65536, strip, 0, 0x12);
    }
    if (e[0].font == 0) y = 0;
    else if (set == MS_AUDIO || set == MS_LIMITS) y = 0x10;
    else if (set == MS_HELP_PAGE) y = 200 - 3 * kFontLine[1] - 4;
    else y = 100;
    for (i = 0; i < count; i++) {
        menuentry_t *m = &e[i];
        int shade = i == sel ? -1 : 8, f = m->font, x;
        if (!m->enabled) continue;
        if (f) m->y = (short)y;
        switch (m->type) {
        case 0:
            if (!f) { draw_text(m->x, m->y, shade, m->caption, 0); break; }
            draw_text(160 - text_width(m->caption, f) / 2, y, shade, m->caption, f);
            y += kFontLineText[f];
            if (set == MS_MAIN_GAME) y -= kFontLineText[f] >> 3;
            break;
        case 1:
            m->x = (short)(kFontAdvance[f] + 0x20);
            draw_text(m->x, y, shade, m->caption, f);
            {
                const char *v = m->value ? "ON " : "OFF";
                draw_text(0x80 + 0xa0 - text_width(v, f) - kFontAdvance[f], y, shade, v, f);
            }
            y += kFontLine[f];
            break;
        case 2:
            m->x = (short)(160 - text_width(m->caption, f) / 2);
            draw_text(m->x, y, shade, m->caption, f);
            y += kFontLine[f];
            x = 160 - (tilesizx[0x876] >> 1);
            draw_tile(x, y, 65536, 0x876, 0, 0x12);
            if (m->max) x += (tilesizx[0x876] - 8) / m->max * m->value;
            draw_tile(x + 3, y + 1, 65536, 0x877, 0, 0x12);
            y += kFontLine[f];
            break;
        case 3: case 4:
            m->x = (short)(160 - text_width(m->caption, f) / 2);
            draw_text(m->x, y, shade, m->caption, f);
            y += kFontLine[f];
            break;
        case 5:
            m->x = (short)(kFontAdvance[f] + 0x20);
            draw_text(m->x, y, shade, m->caption, f);
            y += kFontLine[f];
            break;
        case 6:
            m->x = (short)(320 - text_width(m->caption, f) - kFontAdvance[f]);
            m->y = (short)y;
            draw_text(m->x, y, shade, m->caption, f);
            y += kFontLine[f];
            break;
        }
    }
    // draw_menu_selection_marker: tiles 0x824..0x826 at both sides of the entry, but the demo's art
    // has them empty: the entry chosen is the brighter one (shade -1 against 8)
}

// ---- the pad and the keys of the menus ----
enum { MK_UP = 1, MK_DOWN = 2, MK_LEFT = 4, MK_RIGHT = 8, MK_OK = 16, MK_BACK = 32 };
static int menuPrev, menuRepeat;

static int menu_state(void)
{
    int b = 0;
    if (keystatus[0xc8] || keystatus[0x48]) b |= MK_UP;
    if (keystatus[0xd0] || keystatus[0x50]) b |= MK_DOWN;
    if (keystatus[0xcb] || keystatus[0x4b]) b |= MK_LEFT;
    if (keystatus[0xcd] || keystatus[0x4d]) b |= MK_RIGHT;
    if (keystatus[0x1c] || keystatus[0x9c]) b |= MK_OK;
    if (keystatus[0x01] || keystatus[0x0e]) b |= MK_BACK;   // Esc is the pad's Start
#ifdef MISTER_HYBRID
    // the MiSTer menu's OK and Back (joyb bits 0 and 1); Space is the pad's B, on most pads the
    // button Back is, so it does not pick here
    if (joyb & 1) b |= MK_OK;
    if (joyb & 2) b |= MK_BACK;
#else
    if (keystatus[0x39]) b |= MK_OK;
#endif
    return b;
}
static void menu_input_reset(void) { menuPrev = menu_state(); menuRepeat = totalclock + 48; }
// the buttons pressed since the last frame; the d-pad held repeats after 0.4 s, eight times a second
static int menu_keys(void)
{
    int b = menu_state(), k = b & ~menuPrev, dirs = b & 15;
    if (k & 15) menuRepeat = totalclock + 48;
    else if (dirs && totalclock >= menuRepeat) { k |= dirs; menuRepeat = totalclock + 15; }
    menuPrev = b;
    return k;
}

static void menu_enter(void)
{
#ifdef MISTER_HYBRID
    { extern void setjoystickdpad(int); setjoystickdpad(1); }   // MiSTer: the left stick moves through the menus as the d-pad does
#endif
}

// run_menu_loop: 1 with *sel picked, 0 for Back; `extra` draws over the menu (the slot pictures)
static int run_menu(int set, short title, menuentry_t *e, int count, int *sel, void (*extra)(int sel))
{
    int i, any = 0;
    for (i = 0; i < count; i++) any |= e[i].enabled;
    if (!any) return 0;
    if (*sel < 0 || *sel >= count) *sel = 0;
    while (!e[*sel].enabled) *sel = (*sel + 1) % count;
    menu_enter();
    menu_input_reset();
    while (!done) {
        int k;
        fate_frame_begin();
        if (done) break;
        draw_menu(set, title, e, count, *sel);
        if (extra) extra(*sel);
        fate_frame_end();
        k = menu_keys();
        if (k & MK_UP) { do { if (--*sel < 0) *sel = count - 1; } while (!e[*sel].enabled); play_sound(2, 0, 0, 0); }
        if (k & MK_DOWN) { do { if (++*sel >= count) *sel = 0; } while (!e[*sel].enabled); play_sound(2, 0, 0, 0); }
        if (k & (MK_LEFT | MK_RIGHT)) {
            menuentry_t *m = &e[*sel];
            if (m->type == 1) return 1;
            if (m->type == 2) {
                if ((k & MK_RIGHT) && m->value < m->max - 1) { m->value++; play_sound(0x9c, 0, 0, 0); }
                if ((k & MK_LEFT) && m->value > 0) { m->value--; play_sound(0x9c, 0, 0, 0); }
            }
        }
        if (k & MK_OK) { play_sound(4, 0, 0, 0); return 1; }
        if (k & MK_BACK) { play_sound(3, 0, 0, 0); return 0; }
    }
    return 0;
}

#define ENTRY(en, ty, cap) { en, ty, cap, 0, 0, 0, 0, 1 }

// ---- the settings, kept in fate.cfg of the game's folder (the demo's CONFIG.DAT holds keys) ----
static int gGorefest = 1;
static void save_settings(void)
{
    FILE *f = fopen("fate.cfg", "w");
    int limit, step;
    if (!f) return;
    get_strafe_limits(&limit, &step);
    fprintf(f, "fxlevel %d\nfxon %d\ngorefest %d\nstrafelimit %d\nstrafestep %d\n", sound_fx_level(), sound_fx_on(), gGorefest, limit, step);
    fclose(f);
}
void fate_load_settings(void)
{
    FILE *f = fopen("fate.cfg", "r");
    char key[32];
    int v, level = sound_fx_level(), on = sound_fx_on(), limit, step;
    get_strafe_limits(&limit, &step);
    if (!f) return;
    while (fscanf(f, "%31s %d", key, &v) == 2) {
        if (!strcmp(key, "fxlevel")) level = v;
        else if (!strcmp(key, "fxon")) on = v;
        else if (!strcmp(key, "gorefest")) gGorefest = v != 0;
        else if (!strcmp(key, "strafelimit") && v >= 0x2f && v <= 0xff) limit = v;
        else if (!strcmp(key, "strafestep") && v >= 3 && v <= 15) step = v;
    }
    fclose(f);
    sound_set_fx(on, level);
    set_strafe_limits(limit, step);
}

// ---- the yes/no question (confirm_menu_action: YES INDEED, NO ACTUALLY) ----
static int confirm(void)
{
    menuentry_t e[2] = { ENTRY(1, 0, "YES INDEED"), ENTRY(1, 0, "NO ACTUALLY") };
    int sel = 1;   // the port starts on NO: one press too many on the pad does not quit
    return run_menu(MS_CONFIRM, 0x820, e, 2, &sel, NULL) && sel == 0;
}

// ---- the difficulty (EASY, MEDIUM, HARD: the damage the player takes is divided by 4, 2, 1) ----
static int difficulty_menu(void)
{
    static int sel;
    menuentry_t e[4] = { ENTRY(1, 0, "EASY"), ENTRY(1, 0, "MEDIUM"), ENTRY(1, 0, "HARD"), ENTRY(1, 0, "PREVIOUS MENU") };
    static const int divisor[3] = { 4, 2, 1 };
    while (run_menu(MS_DIFFICULTY, 0x820, e, 4, &sel, NULL)) {
        if (sel < 3) return divisor[sel];
        break;
    }
    return 0;
}

// ---- the sound options (the ambient entries are off in the demo, and here) ----
static void audio_menu(void)
{
    static int sel;
    menuentry_t e[5] = { ENTRY(1, 2, "SOUND FX VOLUME"), ENTRY(0, 2, "AMBIENT VOLUME"), ENTRY(1, 1, "SOUND FX"),
                         ENTRY(0, 1, "AMBIENT"), ENTRY(1, 0, "PREVIOUS MENU") };
    int r;
    e[0].value = sound_fx_level(); e[0].max = 0x10;
    e[1].value = 8; e[1].max = 0x10;
    e[2].value = sound_fx_on(); e[3].value = 1;
    for (;;) {
        r = run_menu(MS_AUDIO, 0x821, e, 5, &sel, NULL);
        // the demo keeps a slider's level only when an entry is picked; Back keeps it too here
        sound_set_fx(e[2].value, e[0].value);
        if (!r || sel == 4) break;
        if (sel == 2) { e[2].value ^= 1; sound_set_fx(e[2].value, e[0].value); }
    }
    save_settings();
}

// ---- the general options (strafe speed and acceleration: the keyboard's, and the left stick's range) ----
static void limits_menu(void)
{
    static int sel;
    menuentry_t e[3] = { ENTRY(1, 2, "STRAFE SPEED"), ENTRY(1, 2, "STRAFE ACCEL"), ENTRY(1, 0, "PREVIOUS MENU") };
    int r, limit, step;
    get_strafe_limits(&limit, &step);
    e[0].value = (limit + 1) / 16; e[0].max = 0x10;
    e[1].value = step; e[1].max = 0x10;
    for (;;) {
        r = run_menu(MS_LIMITS, 0x821, e, 3, &sel, NULL);
        if (e[0].value < 3) e[0].value = 3;
        if (e[1].value < 3) e[1].value = 3;
        set_strafe_limits(e[0].value * 16 - 1, e[1].value);
        if (!r || sel == 2) break;
    }
    save_settings();
}

// ---- the options (GOREFEST or WUSSY JAMBOREE, which the demo only names; the graphics options are
// off in the demo; the controller options are the keyboard and mouse settings, left out here) ----
static void options_menu(void)
{
    menuentry_t e[6] = { ENTRY(1, 0, "GOREFEST"), ENTRY(0, 0, "GRAPHICS OPTIONS"), ENTRY(1, 0, "SOUND OPTIONS"),
                         ENTRY(0, 0, "CONTROLLER OPTIONS"), ENTRY(1, 0, "GENERAL OPTIONS"), ENTRY(1, 0, "PREVIOUS MENU") };
    int sel = 5;
    for (;;) {
        e[0].caption = gGorefest ? "GOREFEST" : "WUSSY JAMBOREE";
        if (!run_menu(MS_OPTIONS, 0x820, e, 6, &sel, NULL) || sel == 5) break;
        if (sel == 0) { gGorefest ^= 1; save_settings(); }
        else if (sel == 2) audio_menu();
        else if (sel == 4) limits_menu();
    }
}

// ---- the help ----
// the RTCM Knowledge Base pages (rtcmsite.neocities.org, credited on every page; made by
// MiSTer_Tools/tools/rtcm_help/make_help_pages.py fate; Jess 2026-12-04), help/rtcm_NN.pg of the
// game's folder or of the SD card's set folder: "MHPG", u16 width, u16 height, the palette indices
// column by column, loaded into spare tiles. The demo's ABOUT entry (off in the demo) shows them.
#define FATEHELPTILE (MAXTILES - 3 - 64)
static int helpcount = -1;

static FILE *help_open(int i)
{
    char path[256];
    FILE *f;
    snprintf(path, sizeof(path), "help/rtcm_%02d.pg", i);
    f = fopen(path, "rb");
#ifdef MISTER_HYBRID
    if (!f) {
        char cwd[256];
        const char *set = getcwd(cwd, sizeof(cwd)) ? strrchr(cwd, '/') : NULL;
        if (set && !strcmp(set, "/jfSW_FATE")) {
            snprintf(path, sizeof(path), "/media/fat/games/dnk/jfSW_FATE/help/rtcm_%02d.pg", i);
            f = fopen(path, "rb");
        }
    }
#endif
    return f;
}

static int help_pages(void)
{
    int i;
    if (helpcount >= 0) return helpcount;
    helpcount = 0;
    for (i = 0; i < 64; i++) {
        unsigned char h[8] = { 0 };
        FILE *f = help_open(i);
        int ok, w, ht;
        intptr_t p = 0;
        if (!f) break;
        ok = fread(h, 1, 8, f) == 8 && !memcmp(h, "MHPG", 4);
        w = h[4] | (h[5] << 8); ht = h[6] | (h[7] << 8);
        ok = ok && w > 0 && w <= 640 && ht > 0 && ht <= 480;
        if (ok) p = allocatepermanenttile(FATEHELPTILE + i, w, ht);
        ok = p && fread((void *)p, 1, w * ht, f) == (size_t)(w * ht);
        fclose(f);
        if (!ok) break;
        helpcount = i + 1;
    }
    return helpcount;
}

// the RTCM pages: left / right (or OK) turn them, Back leaves
static void rtcm_pages(void)
{
    int n = help_pages(), page = 0;
    if (n <= 0) return;
    menu_enter();
    menu_input_reset();
    while (!done) {
        int k;
        fate_frame_begin();
        if (done) break;
        clearview(0);
        rotatesprite(160 << 16, 100 << 16, 65536, 0, FATEHELPTILE + page, 0, 0, 2 + 8 + 64, 0, 0, xdim - 1, ydim - 1);
        fate_frame_end();
        k = menu_keys();
        if (k & (MK_RIGHT | MK_OK | MK_DOWN)) { page = (page + 1) % n; play_sound(2, 0, 0, 0); }
        if (k & (MK_LEFT | MK_UP)) { page = (page + n - 1) % n; play_sound(2, 0, 0, 0); }
        if (k & MK_BACK) { play_sound(3, 0, 0, 0); break; }
    }
}

// run_help_page_menu: the pages first..last (tiles 0x834..0x837) with PG FOREWARD, PG BACKWARD and
// PREVIOUS MENU at the bottom
static void help_page_menu(short first, short last)
{
    menuentry_t e[3] = { ENTRY(1, 0, "PG FOREWARD"), ENTRY(1, 0, "PG BACKWARD"), ENTRY(1, 0, "PREVIOUS MENU") };
    short page = first;
    int sel = 0;
    for (;;) {
        e[0].enabled = page < last;
        e[1].enabled = page > first;
        if (page == first) sel = 0;
        if (page == last && page != first) sel = 1;
        if (page == last && page == first) sel = 2;
        if (!run_menu(MS_HELP_PAGE, page, e, 3, &sel, NULL)) return;
        if (sel == 0 && page < last) page++;
        else if (sel == 1 && page > first) page--;
        else if (sel == 2) return;
    }
}

static void help_menu(void)
{
    static int sel;
    menuentry_t e[4] = { ENTRY(1, 0, "INVENTORY"), ENTRY(1, 0, "KEY DEFAULTS"), ENTRY(0, 0, "ABOUT"), ENTRY(1, 0, "PREVIOUS MENU") };
    e[2].enabled = help_pages() > 0;
    while (run_menu(MS_HELP, 0x820, e, 4, &sel, NULL)) {
        if (sel == 0) help_page_menu(0x835, 0x837);
        else if (sel == 1) help_page_menu(0x834, 0x834);
        else if (sel == 2) rtcm_pages();
        else break;
    }
}

// ---- the save and load menus ----
#define PREVIEWTILE (MAXTILES - 2)
static char slotNames[10][17];
static int slotSel, previewSlot = -1;

static void read_slot_names(void)
{
    FILE *f = fopen("svgmnms.sav", "rb");
    int i;
    for (i = 0; i < 10; i++) snprintf(slotNames[i], 17, "%s", "     EMPTY      ");
    if (f) {
        char buf[170];
        if (fread(buf, 1, 170, f) == 170)
            for (i = 0; i < 10; i++) { memcpy(slotNames[i], buf + i * 17, 16); slotNames[i][16] = 0; }
        fclose(f);
    }
}
static void write_slot_names(void)
{
    FILE *f = fopen("svgmnms.sav", "wb");
    int i;
    if (!f) return;
    for (i = 0; i < 10; i++) fwrite(slotNames[i], 1, 17, f);
    fclose(f);
}

// the slot's picture: 320x200 row by row, as the demo's sss.gNN files hold it (gPreview), and as a
// tile, column by column, to draw (PREVIEWTILE)
static unsigned char gPreview[64000];
static int gPreviewValid;
const unsigned char *fate_preview_pixels(void) { return gPreviewValid ? gPreview : NULL; }

static void preview_to_tile(void)
{
    unsigned char *t;
    int x, y;
    if (!waloff[PREVIEWTILE]) allocatepermanenttile(PREVIEWTILE, 320, 200);
    t = (unsigned char *)waloff[PREVIEWTILE];
    if (!t) return;
    for (x = 0; x < 320; x++)
        for (y = 0; y < 200; y++) t[x * 200 + y] = gPreview[y * 320 + x];
}

// render_save_slot_preview: the view as it is (no weapon, no panels), drawn on the screen the menu
// then covers and taken from it at 320x200
static void render_preview(void)
{
    fateplayer_t *pl = &gPlayer[gListener];
    const unsigned char *fb;
    int x, y;
    gPreviewValid = 0;
    if (pl->sect < 0) return;
    drawrooms(pl->x, pl->y, pl->z, pl->ang, pl->horiz, pl->sect);
    drawmasks();
    fb = (const unsigned char *)frameplace;
    if (fb) {
        for (y = 0; y < 200; y++) {
            const unsigned char *row = fb + (intptr_t)(y * ydim / 200) * bytesperline;
            for (x = 0; x < 320; x++) gPreview[y * 320 + x] = row[x * xdim / 320];
        }
        gPreviewValid = 1;
    }
    if (!gPreviewValid) return;
    preview_to_tile();
}

// draw_save_slot_preview: the picture in the left panel of 0x83d, at 0.43 of its size
static void draw_preview(int sel)
{
    (void)sel;
    if (!waloff[PREVIEWTILE] || !gPreviewValid) return;
    rotatesprite(82 << 16, 67 << 16, 0x6d60, 0, PREVIEWTILE, 0, 0, 2 + MS + 64, 0, 0, xdim - 1, ydim - 1);
}
// read_save_slot_preview: in the load menu, the picture of the slot chosen (none without one)
static void draw_load_preview(int sel)
{
    if (sel != previewSlot) {
        previewSlot = sel;
        gPreviewValid = fate_read_preview(sel, gPreview);
        if (gPreviewValid) preview_to_tile();
    }
    draw_preview(sel);
}

static void slot_entries(menuentry_t *e)
{
    int i;
    read_slot_names();
    for (i = 0; i < 10; i++) {
        e[i].enabled = 1; e[i].type = 6; e[i].caption = slotNames[i];
        e[i].value = e[i].max = 0; e[i].x = e[i].y = 0; e[i].font = 0;
    }
}

// a slot's name without a keyboard: the board and the minutes and seconds on it, "POWER2      3.25"
static void default_slot_name(char *out)
{
    char level[16], tm[8];
    int secs = gActorClock / FATE_TICRATE, i;
    snprintf(level, sizeof level, "%s", kLevelNames[gCurrentLevel]);
    for (i = 0; level[i]; i++) level[i] = (char)toupper((unsigned char)level[i]);
    snprintf(tm, sizeof tm, "%d.%02d", (secs / 60) % 100, secs % 60);   // the font's colon is a bar
    snprintf(out, 17, "%-10.10s%6s", level, tm);
}

static void save_menu(void)
{
    menuentry_t e[10];
    char name[17];
    slot_entries(e);
    render_preview();
    previewSlot = -1;
    if (!run_menu(MS_SLOTS, 0x83d, e, 10, &slotSel, draw_preview)) return;
    default_slot_name(name);
    if (fate_save_game(slotSel, name)) {
        memcpy(slotNames[slotSel], name, 17);
        write_slot_names();
    }
}

static int load_menu(void)
{
    menuentry_t e[10];
    slot_entries(e);
    previewSlot = -1;
    if (!run_menu(MS_SLOTS, 0x83d, e, 10, &slotSel, draw_load_preview)) return -1;
    return fate_save_exists(slotSel) ? slotSel : -1;
}

// the loading screen of dispatch_main_menu: 0x9a1 in the middle, LOADING over it
static void loading_screen(void)
{
    fate_frame_begin();
    clearview(0);
    rotatesprite(160 << 16, 100 << 16, 65536, 0, 0x9a1, 0, 0, 2 + MS, 0, 0, xdim - 1, ydim - 1);
    draw_text(160 - text_width("LOADING", 1) / 2, 0x4e, -1, "LOADING", 1);
    fate_frame_end();
}

// ---- the intro (dispatch_menu): the title 0x83c zooming in for four seconds, then the pictures 200
// to 214 for their seconds each, round again until a button; a button skips a picture, Back (Esc,
// Start) ends it ----
static unsigned char introKeys[256];
static int introJoy;
static int intro_input(void)
{
    int i, r = 0, j = 0;
    for (i = 1; i < 256; i++) {
        if (keystatus[i] && !introKeys[i] && i != 0xaa) r = i == 1 || i == 0x0e ? 1 : (r ? r : 28);
        introKeys[i] = keystatus[i];
    }
#ifdef MISTER_HYBRID
    j = joyb & 3;
    if ((j & 2) && !(introJoy & 2)) r = 1;
    else if ((j & 1) && !(introJoy & 1) && !r) r = 28;
#endif
    introJoy = j;
    return r;
}

void fate_intro(void)
{
    static const short kSeconds[15] = { 14, 10, 8, 7, 7, 8, 5, 2, 2, 6, 4, 6, 6, 8, 4 };
    int i, input = 0;
    menu_enter();
    memcpy(introKeys, keystatus, sizeof introKeys);
#ifdef MISTER_HYBRID
    introJoy = joyb & 3;
#endif
    music_play_track(1);
    while (!done) {
        int zoom = 256, last = totalclock, until = totalclock + 4 * FATE_TICRATE, ch = play_sound(0, 0, 0, 0);
        while (!done && !(input = intro_input()) && until > totalclock) {
            fate_frame_begin();
            if (zoom < 65536) {
                zoom += (totalclock - last) << 8;
                last = totalclock;
                if (zoom > 65536) zoom = 65536;
            }
            clearview(0);
            rotatesprite(160 << 16, 100 << 16, zoom, 0, 0x83c, 0, 0, 2 + MS, 0, 0, xdim - 1, ydim - 1);
            fate_frame_end();
        }
        if (input && ch >= 0) stop_sound(ch);
        for (i = 0; i < 15 && !done; i++) {
            until = totalclock + kSeconds[i] * FATE_TICRATE;
            play_sound(1, 0, 0, 0);
            input = 0;
            while (!done && !(input = intro_input()) && until > totalclock) {
                fate_frame_begin();
                clearview(0);
                rotatesprite(160 << 16, 100 << 16, 65536, 0, (short)(200 + i), 0, 0, 2 + MS, 0, 0, xdim - 1, ydim - 1);
                fate_frame_end();
            }
            if (input == 1) return;
        }
        if (input) return;
    }
}

// ---- the main menu (dispatch_main_menu): 1 to play (back to the game, a new one, a loaded one), 0 to
// quit. Before a game: NEW GAME, OPTIONS, LOAD GAME, HELP, VIEW INTRO, QUIT; in a game: NEW GAME,
// OPTIONS, LOAD GAME, SAVE GAME, HELP, BACK TO GAME, QUIT (the demo has LOAD, SAVE and VIEW INTRO
// off, and NEW GAME off in a game) ----
int fate_main_menu(int ingame)
{
    menuentry_t e[8] = { ENTRY(1, 0, "NEW GAME"), ENTRY(1, 0, "OPTIONS"), ENTRY(1, 0, "LOAD GAME"), ENTRY(0, 0, "SAVE GAME"),
                         ENTRY(1, 0, "HELP"), ENTRY(1, 0, "VIEW INTRO"), ENTRY(0, 0, "BACK TO GAME"), ENTRY(1, 0, "QUIT") };
    int sel = ingame ? 1 : 0, clock = totalclock, d, slot;

    e[3].enabled = (unsigned char)ingame;
    e[5].enabled = (unsigned char)!ingame;
    e[6].enabled = (unsigned char)ingame;
    buildprintf("fate: menu (%s)\n", ingame ? "in a game" : "before a game");
    for (;;) {
        if (!run_menu(ingame ? MS_MAIN_GAME : MS_MAIN, 0x820, e, 8, &sel, NULL)) {
            if (done) return 0;
            if (ingame) break;
            fate_intro();   // the demo: Back before a game shows the intro again
            continue;
        }
        switch (sel) {
        case 0:
            if (ingame && !confirm()) break;
            if (!(d = difficulty_menu())) break;
            loading_screen();
            fate_new_game(7, (short)d);
            return 1;
        case 1: options_menu(); break;
        case 2:
            if (ingame && !confirm()) break;
            if ((slot = load_menu()) < 0) break;
            loading_screen();
            if (fate_load_and_play(slot)) return 1;
            break;
        case 3: save_menu(); break;
        case 4: help_menu(); break;
        case 5: fate_intro(); break;
        case 6: totalclock = clock; return 1;
        case 7: if (confirm()) return 0; break;
        }
        if (done) return 0;
    }
    totalclock = clock;   // the game's clock stood still while the menu was up
    return 1;
}

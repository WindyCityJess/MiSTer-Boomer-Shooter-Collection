// Rock'n Shaolin: Legend of the Seven Paladins 3D on the MiSTer (2026-12): the host program, after
// the Java port's Main and screens (intro, the hub map, the levels, the statistics, the movies).
// (WindyCityJess, written with AI assistance)
//
// "Build Engine & Tools" Copyright (c) 1993-1997 Ken Silverman
// Ken Silverman's official web site: "http://www.advsys.net/ken"
// See the included license file "BUILDLIC.TXT" for license info.
#include "lsp.h"
#include "mister_port.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// the 8-bit frame of the SDL layer stays where setgamemode() put it
#define begindrawing() ((void)0)
#define enddrawing() ((void)0)

int lsp_screen = SCREEN_INTRO;
int lsp_quit;
int lspdebug;
static int resx = 320, resy = 200, resf = 0;
static int startmap = -1, nointro;
static int framecount;
static int capture_frame = -1;
static const char *capture_path;
static int nextscreen_after_movie, movieframe, moviestartclock;
static int statsclock;
static int introclock;

// the engine calls this while it waits (loads); nothing to do here
void faketimerhandler(void) {}

void lsp_setscreen(int screen)
{
    lsp_screen = screen;
    switch (screen) {
    case SCREEN_STATS:
        statsclock = totalclock;
        break;
    case SCREEN_INTRO:
        introclock = totalclock;
        stopallsounds();
        lsp_tilebase(HUBBASE);
        startmusic(14);
        break;
    }
}

void lsp_playmovie(const char *name, int nextscreen)
{
    if (lsp_movie_open(name)) { lsp_setscreen(nextscreen); return; }
    nextscreen_after_movie = nextscreen;
    movieframe = 0;
    moviestartclock = totalclock;
    if (lsp_movie_palette()) setbrightness(0, (unsigned char *)lsp_movie_palette(), 0);
    lsp_screen = SCREEN_MOVIE;
}

static int anykey(void)
{
    int i;
    for (i = 1; i < 256; i++) if (lsp_keypressed(i)) return 1;
    for (i = 0; i < 8; i++) if (lsp_padpressed(i)) return 1;
    return 0;
}

// The intro (Screens/IntroScreen.java, shortened): the backdrop, the Accend logo turning in, the
// title; a key or a button goes to the hub map where the game is chosen.
static void introframe(void)
{
    int t = totalclock - introclock, xscreen = xdim - 1;
    clearview(0);
    rotatesprite(0, 0, 65536, 0, (short)T0(1102), 0, 0, 2 | 8 | 16, 0, 0, xscreen, ydim - 1);
    rotatesprite(0, 10 << 16, 65536, 0, (short)T0(1100), 0, 0, 2 | 8 | 16, 0, 0, xscreen, ydim - 1);
    if (t < 762) {
        int angle = 8 * t, sc = angle << 5;
        if (t >= 256) {
            if (t >= 514) { angle = 8 * (t + 1286); sc = (762 - t) << 8; }
            else { sc = 65536; angle = 0; }
        }
        rotatesprite(160 << 16, 100 << 16, sc, (short)angle, (short)T0(610), 0, 0, 2 | 8, 0, 0, xscreen, ydim - 1);   // Accend Inc
    } else {
        int count = t - 762, sc = count << 9;
        if (sc > 65536) sc = 65536;
        rotatesprite(160 << 16, 100 << 16, sc, 0, (short)T0(770), 0, 0, 2 | 8, 0, 0, xscreen, ydim - 1);              // the title
        if (count > 200 && ((totalclock >> 5) & 1)) lsp_textcenter(180, "Press a button", 4, 1);
    }
    if (anykey() && t > 30) lsp_newgame(0);
}

// the end of a level: what was killed
static void statsframe(void)
{
    static const short dudes[5] = { BLUEDUDE, REDDUDE, GREENDUDE, PURPLEDUDE, YELLOWDUDE };
    char buf[48];
    int i, y = 10;
    clearview(0);
    rotatesprite(160 << 16, 100 << 16, 65536, 0, 611, 0, 0, 2 | 8, 0, 0, xdim - 1, ydim - 1);
    for (i = 0; i < 5; i++) {
        rotatesprite(100 << 16, y << 16, 32768, 0, dudes[i], 0, 0, 2 | 8 | 16, 0, 0, xdim - 1, ydim - 1);
        sprintf(buf, "left: %d", nTotalKills[i + 1] - nKills[i + 1]);
        lsp_text(140, y + 10, buf, 4, 0, 1);
        sprintf(buf, "total: %d", nTotalKills[i + 1]);
        lsp_text(140, y + 20, buf, 4, 0, 1);
        y += 35;
    }
    if ((anykey() && totalclock - statsclock > 60) || totalclock - statsclock > 120 * 8) {
        lsp_setvisibility(15);
        if (lsp_nextmap()) lsp_playmovie("LFART000.DAT", SCREEN_INTRO);   // the game is over: the ending
    }
}

static void movieframe_(void)
{
    const unsigned char *pix;
    int frames = lsp_movie_frames(), due;

    due = (totalclock - moviestartclock) * 70 / (120 * lsp_movie_rate());
    if (due >= frames || (anykey() && totalclock - moviestartclock > 30)) {
        lsp_movie_close();
        setbrightness(0, palette, 0);
        lsp_setscreen(nextscreen_after_movie);
        return;
    }
    while (movieframe <= due) {
        pix = lsp_movie_frame(movieframe);
        movieframe++;
        if (pix && movieframe > due) {
            int x, y;
            unsigned char *dst;
            if (lsp_movie_palette()) setbrightness(0, (unsigned char *)lsp_movie_palette(), 0);
            begindrawing();
            dst = (unsigned char *)frameplace;
            if (xdim == 320 && ydim == 200) {
                for (y = 0; y < 200; y++) memcpy(dst + y * bytesperline, pix + y * 320, 320);
            } else {
                for (y = 0; y < ydim; y++) {
                    const unsigned char *src = pix + (y * 200 / ydim) * 320;
                    unsigned char *row = dst + y * bytesperline;
                    for (x = 0; x < xdim; x++) row[x] = src[x * 320 / xdim];
                }
            }
            enddrawing();
        }
    }
}

static void capture(void)
{
    FILE *f;
    int x, y;
    unsigned char *src;

    if (!capture_path) return;
    f = fopen(capture_path, "wb");
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", xdim, ydim);
    begindrawing();
    src = (unsigned char *)frameplace;
    for (y = 0; y < ydim; y++)
        for (x = 0; x < xdim; x++) {
            unsigned char c = src[y * bytesperline + x], rgb[3];
            rgb[0] = curpalettefaded[c].r; rgb[1] = curpalettefaded[c].g; rgb[2] = curpalettefaded[c].b;
            fwrite(rgb, 1, 3, f);
        }
    enddrawing();
    fclose(f);
    buildprintf("lsp: frame %d captured to %s\n", framecount, capture_path);
}

static void usage(void)
{
    fprintf(stderr, "usage: jfshaolin [-map N] [-nointro] [-w width -h height] [-f]\n");
}

int app_main(int argc, char const * const argv[])
{
    int i;
    const char *e;

    MiSTer_Init();
    pathsearchmode = 1;
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-map") && i + 1 < argc) startmap = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-nointro")) nointro = 1;
        else if (!strcmp(argv[i], "-w") && i + 1 < argc) resx = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-h") && i + 1 < argc) resy = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-f")) resf = 1;
        else if (!strcmp(argv[i], "-debug")) lspdebug = 1;
        else { usage(); return 1; }
    }
    if ((e = getenv("LSP_CAPTURE_FRAME")) != NULL) capture_frame = atoi(e);
    capture_path = getenv("LSP_CAPTURE_PATH");
    if (getenv("MISTER_HYBRID_NOINTRO")) nointro = 1;
    if ((e = getenv("LSP_START_MAP")) != NULL && *e) startmap = atoi(e);   /* -map for the launcher's env file (tests) */

    MiSTer_Loading();
    MiSTer_PickGame();
    if (MiSTer_ScreenWidth() > 0) {
        resx = MiSTer_ScreenWidth();
        resy = MiSTer_ScreenHeight();
        resf = 0;
    }
    if (initengine()) {
        wm_msgbox(NULL, "There was a problem initialising the engine: %s.\n", engineerrstr);
        return -1;
    }
    initinput();
    initmouse();
    inittimer(120, NULL);
    initsingleplayers();
    if (lsp_data_init()) {
        MiSTer_ShowError("Rock'n Shaolin's files could not be read: L0ART000.DAT, L1ART000.DAT, LVART000.DAT, LMART000.DAT and PALETTE.DAT must be in the game's folder.");
        return -1;
    }
    if (setgamemode((char)resf, resx, resy, 8) < 0) {
        fprintf(stderr, "Error setting video mode.\n");
        return 2;
    }
    setview(0, 0, xdim - 1, ydim - 1);
    lsp_sound_init();
    lsp_input_init();
    initanimations();
    for (i = 0; i < MAXPLAYERS; i++) gPlayer[i].nSprite = -1;
    buildprintf("lsp: %dx%d\n", xdim, ydim);

    if (startmap >= 0) lsp_newgame(startmap);
    else if (nointro) lsp_newgame(0);
    else lsp_setscreen(SCREEN_INTRO);

    while (!lsp_quit) {
        handleevents();
        if (quitevent) break;
#ifdef MISTER_HYBRID
        { extern void setjoystickdpad(int); setjoystickdpad(lsp_menu_isopen() || lsp_screen != SCREEN_GAME); }   // MiSTer: the left stick strafes, it is the d-pad only in the menus (patch_stickdpad.py)
        // Start + L3 saves, Start + R3 loads (slot 0, as the menu does; patch_padquicksave.py sets misterquicksave)
        { extern int misterquicksave;
          if (misterquicksave && lsp_screen == SCREEN_GAME && !lsp_menu_isopen()) {
              if (misterquicksave == 1) viewSetMessage(lsp_savegame(0) == 0 ? "Game saved" : "Could not save");
              else viewSetMessage(lsp_loadgame(0) == 0 ? "Game loaded" : "No saved game");
          }
          misterquicksave = 0; }
#endif
        if (lsp_menu_isopen()) lsp_menu_frame();
        else if (lsp_keypressed(0x01) || lsp_padpressed(7)) {   // Esc, the pad's Menu
            if (lsp_screen == SCREEN_GAME) lsp_menu_open();
        }
        switch (lsp_screen) {
        case SCREEN_INTRO:
            introframe();
            break;
        case SCREEN_GAME: {
            int moves = 0;
            while (totalclock - gameclock >= TICSPERFRAME && moves < 8) {
                lsp_getinput(&gPlayer[myconnectindex].in);
                lsp_processframe();
                gameclock += TICSPERFRAME;
                moves++;
            }
            if (totalclock - gameclock >= TICSPERFRAME) gameclock = totalclock;   // too slow: drop the rest
            if (lsp_screen == SCREEN_GAME) lsp_gameframe();
            break;
        }
        case SCREEN_STATS:
            statsframe();
            break;
        case SCREEN_MOVIE:
            movieframe_();
            break;
        case SCREEN_QUIT:
            lsp_quit = 1;
            break;
        }
        if (lsp_menu_isopen()) lsp_menu_frame();
        lsp_input_endframe();
        framecount++;
        if (capture_frame >= 0 && framecount == capture_frame) { capture(); lsp_quit = 1; }
        nextpage();
    }
    lsp_sound_shutdown();
    uninitengine();
    return 0;
}

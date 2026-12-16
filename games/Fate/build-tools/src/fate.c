// Fate on the MiSTer: the program. The demo's main (0x1002c), its game loop (0x3b496: a
// 60 Hz frame loop over the 120 Hz timer, the 40 Hz input records of faketimerhandler
// consumed one by one) and render_gameplay_frame (0x2c43d: the view interpolated between
// two movement steps, the weapon, the panels, the messages); the dispatcher (main_step_d: the
// intro, the main menu, the game; Esc, the pad's Start, brings up the menu, 2026-12-07).
// (WindyCityJess, written with AI assistance)

#include "fate.h"
#include "mmulti.h"
#include "mister_port.h"

#include <unistd.h>

int gWindowLeft, gWindowTop, gWindowRight, gWindowBottom;
int done;
static int inMenu;               // a menu is up: the movement clock does not sample
static int lastFrameTick, frameNo;
static int lastInputTick;        // last_tick: the movement clock's last sample
static int stepClock;            // main_state_b: the tick of the last consumed step
static int resx = 320, resy = 200, resbpp = 8, resf = 0;

// the input records queued by the movement clock (loop_queue_read/write)
static fateinput_t inputQueue[64];
static int queueRead, queueWrite;

void simulation_step_game(void);
void dointerpolations(int smoothratio);
void restoreinterpolations(void);

// the engine calls this while it waits (loads): the movement clock keeps sampling
void faketimerhandler(void)
{
    if (inMenu || totalclock < lastInputTick + FATE_MOVETICS) return;
    lastInputTick += FATE_MOVETICS;
    collect_input();
    if (((queueWrite + 1) & 63) != queueRead) {
        inputQueue[queueWrite] = gInput[gLocalPlayer];
        queueWrite = (queueWrite + 1) & 63;
    }
}
// the engine of the MiSTer branch has no voxels; it still refers to this
int nextvoxid = 0;

void fate_report_error(const char *msg)
{
    buildprintf("fate: %s\n", msg);
    MiSTer_ShowError(msg);
    exit(1);
}

// A frame to a PPM file: FATE_CAPTURE_FRAME=n FATE_CAPTURE_PATH=file (the host build's eyes)
static void capture_frame(void)
{
    static int frame = -1, want = -2;
    const char *path;
    FILE *f;
    int x, y;

    if (want == -2) { const char *w = getenv("FATE_CAPTURE_FRAME"); want = w ? atoi(w) : -1; }
    if (want < 0 || ++frame != want) return;
    path = getenv("FATE_CAPTURE_PATH");
    if (!path) path = "fate_capture.ppm";
    f = fopen(path, "wb");
    if (f) {
        fprintf(f, "P6\n%d %d\n255\n", xdim, ydim);
        for (y = 0; y < ydim; y++) {
            const unsigned char *row = (const unsigned char *)frameplace + (intptr_t)y * bytesperline;
            for (x = 0; x < xdim; x++) {
                const palette_t *c = &curpalettefaded[row[x]];
                fputc(c->r, f); fputc(c->g, f); fputc(c->b, f);
            }
        }
        fclose(f);
        buildprintf("fate: frame %d captured to %s\n", frame, path);
    }
    if (getenv("FATE_CAPTURE_EXIT")) done = 1;
}

// Scripted keys for the host build: FATE_KEYS="frame:scancode:state,..." (state 1 down, 0 up)
static void scripted_keys(int frame)
{
    static const char *script;
    static int loaded;
    const char *p;
    if (!loaded) { loaded = 1; script = getenv("FATE_KEYS"); }
    if (!script) return;
    for (p = script; *p;) {
        int f, k, s;
        if (sscanf(p, "%d:%i:%d", &f, &k, &s) == 3 && f == frame) { keystatus[k & 255] = (char)s; if (getenv("FATE_DEBUG_KEYS")) buildprintf("fate: frame %d key 0x%02x %d\n", frame, k & 255, s); }
        while (*p && *p != ',') p++;
        if (*p == ',') p++;
    }
}

// render_gameplay_frame: the view between the last two steps
static void render_frame(int smooth)
{
    fateplayer_t *pl = &gPlayer[gListener];
    int cx, cy, cz, choriz;
    short cang;

    if (smooth > 65536) smooth = 65536;
    if (smooth < 0) smooth = 0;
    cx = pl->ox + mulscale16(pl->x - pl->ox, smooth);
    cy = pl->oy + mulscale16(pl->y - pl->oy, smooth);
    cz = pl->oz + mulscale16(pl->z - pl->oz, smooth);
    choriz = pl->ohoriz + mulscale16(pl->horiz - pl->ohoriz, smooth);
    cang = (short)(pl->oang + mulscale16(((pl->ang + 1024 - pl->oang) & 2047) - 1024, smooth));

    dointerpolations(smooth);
    if (pl->mode != 2) {
        drawrooms(cx, cy, cz, cang, choriz, pl->sect);
        drawmasks();
    }
    // the camera of this frame, for the projected crosshair (draw_hud; WindyCityJess, 2026-12-04)
    gCamX = cx; gCamY = cy; gCamZ = cz; gCamAng = cang; gCamHoriz = choriz; gCamSect = pl->sect;
    if (pl->mode >= 2) {
        int zoom = pl->ozoom + mulscale16(pl->zoom - pl->ozoom, smooth);
        if (pl->mode == 2) clearview(0);
        drawmapview(cx, cy, zoom, cang);
    }
    restoreinterpolations();
    draw_hud();
}

// the game's loop starts over: no records queued, the clocks from now (after a menu, a new
// game, a loaded one, whose clock is the saved one)
void fate_reset_loop(void)
{
    queueRead = queueWrite = 0;
    lastFrameTick = totalclock;
    lastInputTick = totalclock;
    stepClock = totalclock;
#ifdef MISTER_HYBRID
    { extern void setjoystickdpad(int); setjoystickdpad(0); }   // MiSTer: the left stick strafes, it is the d-pad only in the menus (patch_stickdpad.py)
#endif
}

// a frame of the menus and the intro (fmenu.c): the events, 60 frames a second, the scripted keys;
// then the frame captured and shown
void fate_frame_begin(void)
{
    inMenu = 1;
    for (;;) {
        if (handleevents() && quitevent) { done = 1; quitevent = 0; }
        if (done || totalclock - lastFrameTick >= 2 || totalclock < lastFrameTick) break;
        usleep(500);
    }
    lastFrameTick = totalclock;
    frameNo++;
    scripted_keys(frameNo);
}
void fate_frame_end(void)
{
    capture_frame();
    nextpage();
}

// NEW GAME (dispatch_main_menu after the difficulty): the game's state as it was before the first
// board, the player's start (health, fists and the first gun's place, the status meters), the board
void fate_new_game(short level, short divisor)
{
    sound_stop_all();
    fate_restore_defaults();
    inventory_reset();
    reset_player_input();
    hud_reset();
    gPlayer[0].health = 1000;
    gItemEnabled[0] = 1; gItemStock[0] = gItemStock[1] = 1; gItemAltStock[0] = gItemAltStock[1] = 1;
    gToggledMode = 1;
    gWeaponAnimState = 2;   // the fists rise into view
    gDifficultyDivisor = divisor;
    load_level(level, 0, 0, 0, 0, 0);
    inventory_debug_give();
    music_play_track(3);
    fate_reset_loop();
}

// LOAD GAME: the slot's game, from where it was saved
int fate_load_and_play(int slot)
{
    sound_stop_all();
    if (!fate_load_game(slot)) return 0;
    inventory_reset();
    reset_player_input();
    hud_reset();
    music_play_track(3);
    fate_reset_loop();
    return 1;
}

int app_main(int argc, char const * const argv[])
{
    const char *level = NULL;
    int i;
    short levelnum = 7;

    MiSTer_Init();
    pathsearchmode = 1;
    for (i = 1; i < argc; i++) {
        if (argv[i][0] == '-') continue;
        level = argv[i];
    }
    for (i = 0; level && i < FATE_MAXBOARDS; i++)
        if (!Bstrcasecmp(level, kLevelNames[i])) levelnum = (short)i;
    MiSTer_Loading();
    MiSTer_PickGame();
    if (MiSTer_ScreenWidth() > 0) {
        resx = MiSTer_ScreenWidth();
        resy = MiSTer_ScreenHeight();
    }

    if (initengine()) {
        char msg[256];
        snprintf(msg, sizeof msg, "There was a problem initialising the engine: %s.", engineerrstr);
        fate_report_error(msg);
    }
    initinput();
    initmouse();
    inittimer(FATE_TICRATE, NULL);
    initsingleplayers();
    buildprintf("fate: loading TILES000.ART\n");
    if (loadpics("TILES000.ART", 32 << 20) == -1)
        fate_report_error("Could not load TILES000.ART");
    if (setgamemode(resf, resx, resy, resbpp) < 0)
        fate_report_error("Could not set the video mode");
    grabmouse(1);
    setview(0, 0, xdim - 1, ydim - 1);
    gWindowLeft = 0; gWindowTop = 0; gWindowRight = xdim - 1; gWindowBottom = ydim - 1;

    hud_init();
    sound_init();
    fate_load_settings();
#ifdef MISTER_HYBRID
    { extern int misterjoytriggerlkey; misterjoytriggerlkey = 0x0f; }   // MiSTer: L2 is the map (Tab; patch_padtriggerl.py)
#endif
    fate_snapshot_defaults();
    lastFrameTick = totalclock;
    // a board on the command line, or FATE_NOMENU (the host's scripted tests), starts it at once,
    // the demo's difficulty divisor 1; otherwise the intro and the main menu
    if (level || getenv("FATE_NOMENU"))
        fate_new_game(levelnum, 1);
    else {
        if (!getenv("FATE_NOINTRO")) fate_intro();   // FATE_NOINTRO: the host's scripted tests, whose frames the intro's seconds would shift
        if (!done && !fate_main_menu(0)) done = 1;
        inMenu = 0;
    }

    while (!done) {
        if (handleevents() && quitevent) { done = 1; quitevent = 0; }
        faketimerhandler();
        // the 60 Hz frame loop
        if (totalclock - lastFrameTick < 2 && totalclock >= lastFrameTick) { usleep(500); continue; }
        lastFrameTick = totalclock;
        frameNo++;
        scripted_keys(frameNo);
        // Esc (the pad's Start): the main menu of a game (the demo leaves its game loop for it; on the
        // MiSTer Start paused the game until 2026-12-07)
        if (keystatus[1]) {
            keystatus[1] = 0;
            if (!fate_main_menu(1)) { done = 1; break; }
            inMenu = 0;
            memset(keystatus, 0, sizeof keystatus);
            fate_reset_loop();
            continue;
        }
        // L4 = quick save, R4 = quick load: slot 10 of the menu's ten (sss.g09), on the press (QOL.txt quick save;
        // WindyCityJess, 2026-12-16)
        {
            extern void MiSTer_Paddles(int *l4, int *r4);
            static int lastl4, lastr4;
            int l4, r4;
            MiSTer_Paddles(&l4, &r4);
            if (l4 && !lastl4 && gPlayer[0].health > 0)
                fate_save_game(9, "QUICK SAVE");
            if (r4 && !lastr4 && fate_save_exists(9)) {
                lastl4 = l4; lastr4 = r4;
                if (fate_load_and_play(9)) { memset(keystatus, 0, sizeof keystatus); continue; }
            }
            lastl4 = l4; lastr4 = r4;
        }
        inventory_input();
        // FATE_TEST_DIE=<frame>: the player dies at that frame (the scripted tests of the death sequence)
        { static int dieAt = -2; if (dieAt == -2) { const char *e = getenv("FATE_TEST_DIE"); dieAt = e ? atoi(e) : -1; }
          if (dieAt >= 0 && frameNo == dieAt && gPlayer[0].health > 0) adjust_player_status(0, -100000); }
        // ticks_per_step is the demo's loop_updates: the count of the records consumed this frame so far
        // (1 for the first, usually the only one), not a fixed 3: at 3 the actors, the projectiles and the
        // pushed things ran three times too fast (Jess, 2026-12-04: "enemies move too quick")
        gTicksPerStep = 0;
        while (queueRead != queueWrite) {
            gInput[gLocalPlayer] = inputQueue[queueRead];
            queueRead = (queueRead + 1) & 63;
            gTicksPerStep++;
            simulation_step_game();
            stepClock = lastInputTick - FATE_MOVETICS * ((queueWrite - queueRead) & 63);
        }
        if (gRestartRequest) {   // the death sequence's button: the board again
            restart_level();
            reset_player_input();
            memset(keystatus, 0, sizeof keystatus);
            fate_reset_loop();
            continue;
        }
        render_frame((totalclock - stepClock) * 21845);
        capture_frame();
        nextpage();
    }
    sound_shutdown();
    uninitengine();
    return 0;
}

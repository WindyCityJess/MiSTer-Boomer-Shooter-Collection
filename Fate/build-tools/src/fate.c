// Fate on the MiSTer: the program. The demo's main (0x1002c), its game loop (0x3b496: a
// 60 Hz frame loop over the 120 Hz timer, the 40 Hz input records of faketimerhandler
// consumed one by one) and render_gameplay_frame (0x2c43d: the view interpolated between
// two movement steps, the weapon, the panels, the messages). (WindyCityJess, written with AI
// assistance)

#include "fate.h"
#include "mmulti.h"
#include "mister_port.h"

#include <unistd.h>

short gCurrentLevel;
char gBoardFilename[80];
static const char *const kLevelNames[] = { "START", "POWER", "POWER2", "BASMENT", NULL };

int done;
static int lastInputTick;        // last_tick: the movement clock's last sample
static int stepClock;            // main_state_b: the tick of the last consumed step
static int resx = 320, resy = 200, resbpp = 8, resf = 0;

// the input records queued by the movement clock (loop_queue_read/write)
static fateinput_t inputQueue[64];
static int queueRead, queueWrite;

// the engine calls this while it waits (loads): the movement clock keeps sampling
void faketimerhandler(void)
{
    if (totalclock < lastInputTick + FATE_MOVETICS) return;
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

// initialize_destination (0x26a2a), the part a first build needs: the board, the player at
// its start, the player's sprite
static void load_level(const char *name)
{
    fateplayer_t *pl = &gPlayer[0];
    int i;

    snprintf(gBoardFilename, sizeof gBoardFilename, "%s.MAP", name);
    if (loadboard(gBoardFilename, 0, &pl->x, &pl->y, &pl->z, &pl->ang, &pl->sect) == -1) {
        char msg[128];
        snprintf(msg, sizeof msg, "Could not load %s", gBoardFilename);
        fate_report_error(msg);
    }
    for (i = 0; i < MAXSPRITES; i++) sprite[i].extra = 0;
    updatesector(pl->x, pl->y, &pl->sect);
    pl->z = sector[pl->sect].floorz - 0x2000;   // the initial eye: the floor minus 8192
    pl->horiz = 100;
    pl->zoom = 768;
    pl->mode = 1;
    pl->health = 1000;
    pl->usedwall = -1;
    // initialize_board_entry (0x2e133): the player's sprite, statnum 8, tile 0x78, owner
    // 0x1000 + the player; hidden from its own view (the original kept a visibility mask)
    pl->spr = (short)insertsprite(pl->sect, 8);
    sprite[pl->spr].x = pl->x; sprite[pl->spr].y = pl->y; sprite[pl->spr].z = pl->z + 0x2000;
    sprite[pl->spr].cstat = 0x101 | 0x8000;
    sprite[pl->spr].picnum = 0x78;
    sprite[pl->spr].shade = 0;
    sprite[pl->spr].pal = 0;
    sprite[pl->spr].clipdist = 0x20;
    sprite[pl->spr].xrepeat = sprite[pl->spr].yrepeat = 0x40;
    sprite[pl->spr].xoffset = sprite[pl->spr].yoffset = 0;
    sprite[pl->spr].ang = pl->ang;
    sprite[pl->spr].owner = 0x1000;
    sprite[pl->spr].xvel = sprite[pl->spr].yvel = sprite[pl->spr].zvel = 0;
    sprite[pl->spr].lotag = sprite[pl->spr].hitag = sprite[pl->spr].extra = 0;
    pl->ox = pl->x; pl->oy = pl->y; pl->oz = pl->z; pl->oang = pl->ang; pl->ohoriz = pl->horiz; pl->ozoom = pl->zoom;
    for (i = 0; i < (int)sizeof show2dsector; i++) show2dsector[i] = 0;
    gActorClock = 0;
}

// one movement step: the queued input record applied
static void simulation_step(const fateinput_t *in)
{
    fateplayer_t *pl = &gPlayer[gLocalPlayer];

    pl->ox = pl->x; pl->oy = pl->y; pl->oz = pl->z; pl->oang = pl->ang; pl->ohoriz = pl->horiz; pl->ozoom = pl->zoom;
    gInput[gLocalPlayer] = *in;
    gActorClock += FATE_MOVETICS;
    update_player_motion(gLocalPlayer);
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

    if (pl->mode != 2) {
        drawrooms(cx, cy, cz, cang, choriz, pl->sect);
        drawmasks();
    }
    if (pl->mode >= 2) {
        int zoom = pl->ozoom + mulscale16(pl->zoom - pl->ozoom, smooth);
        if (pl->mode == 2) clearview(0);
        drawmapview(cx, cy, zoom, cang);
    }
}

int app_main(int argc, char const * const argv[])
{
    const char *level = "START";
    int i, lastFrameTick = 0;

    MiSTer_Init();
    pathsearchmode = 1;
    for (i = 1; i < argc; i++) {
        if (argv[i][0] == '-') continue;
        level = argv[i];
    }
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

    load_level(level);
    lastInputTick = totalclock;
    stepClock = totalclock;

    while (!done) {
        if (handleevents() && quitevent) { done = 1; quitevent = 0; }
        faketimerhandler();
        // the 60 Hz frame loop
        if (totalclock - lastFrameTick < 2) { usleep(500); continue; }
        lastFrameTick = totalclock;
        if (keystatus[1]) done = 1;   // Esc

        while (queueRead != queueWrite) {
            simulation_step(&inputQueue[queueRead]);
            queueRead = (queueRead + 1) & 63;
            stepClock = lastInputTick - FATE_MOVETICS * ((queueWrite - queueRead) & 63);
        }
        render_frame((totalclock - stepClock) * 21845);
        capture_frame();
        nextpage();
    }
    uninitengine();
    return 0;
}

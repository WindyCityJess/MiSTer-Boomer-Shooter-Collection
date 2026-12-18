// Fate on the MiSTer: the boards. load_level after initialize_destination (0x26a2a) and
// prepare_loaded_board (0x27a8c): the map, the players, the per-board lists of tagged
// sectors, walls and sprites, the actors of the board; update_gameplay (0x14133): the
// movement step's work after the players moved; the level transitions
// (save_level_and_load_board 0x13eed). (WindyCityJess, written with AI assistance)

#include "fate.h"

short gCurrentLevel = 7, gLoadedLevel = 7;
unsigned char gModifiedLevels[FATE_MAXBOARDS];
char gBoardFilename[80];
int gTicksPerStep = 1;   // the demo's loop_updates: the records consumed this frame so far (fate.c)
short gAdvanceClock;
const char *const kLevelNames[FATE_MAXBOARDS + 1] = { "nukeland", "v15", "security", "alter", "power", "power2", "basment", "start",
    "tst08", "tst09", "tst10", "tst11", "tst12", "tst13", "tst14", "tst15", "tst16", "tst17", "tst18", "tst19", "tst20", "tst21",
    "tst22", "tst23", "tst24", "doors" };
static int gLastStepClock, gLastSequenceClock;
static int gGodMode;
int mistercheatbits(int *god, int *clip);
extern short gSpecialSector;
extern short gPulseSectors[32], gPulseCount, gScrollSectors[32], gScrollCount, gFloorScrollSectors[32], gFloorScrollCount;
extern short gScrollWalls[64], gScrollWallCount, gSpinSprites[64], gSpinCount, gDriftSectors[16], gDriftCount;
extern short gDriftDx[16], gDriftDy[16];
extern int gDriftMinX[16], gDriftMinY[16], gDriftMaxX[16], gDriftMaxY[16], gDriftBaseZ[16];
extern short gRotateSectors[16], gRotateCount, gRotateAng[16];
extern int gRotateCX[16], gRotateCY[16], gRotateWallX[16][16], gRotateWallY[16][16];
void reset_board_environment(void);
void update_board_environment(void);
void updateinterpolations(void);

static void register_door_sector(short s, int modified)
{
    short lvl = gCurrentLevel;
    int n, w, x = 0, y = 0, count;
    if (modified) return;
    n = ++gLevelSectorCount[lvl];
    if (n > 31) { fate_report_error("Too many door sectors"); return; }
    gLevelSectorIds[lvl][n] = s;
    gLevelSectorActive[lvl][n] = 0;
    for (w = sector[s].wallptr; w < sector[s].wallptr + sector[s].wallnum; w++) { x += wall[w].x; y += wall[w].y; }
    count = sector[s].wallnum;
    gLevelSectorX[lvl][n] = count ? x / count : 0;
    gLevelSectorY[lvl][n] = count ? y / count : 0;
}

// the sector, wall and sprite scans of the loaders
static void scan_board(int modified)
{
    int s, w, i;
    for (s = 0; s < numsectors; s++) {
        int lt = sector[s].lotag;
        if (lt == 4) { if (gFloorScrollCount < 32) gFloorScrollSectors[gFloorScrollCount++] = (short)s; }
        else if (lt >= 6 && lt <= 8) register_door_sector((short)s, modified);
        else if (lt == 10) { if (gPulseCount < 32) gPulseSectors[gPulseCount++] = (short)s; }
        else if (lt == 11) { if (gScrollCount < 32) gScrollSectors[gScrollCount++] = (short)s; }
        else if (lt == 12 && gDriftCount < 16) {
            int minx = 0x7fffffff, miny = 0x7fffffff, maxx = -0x7fffffff, maxy = -0x7fffffff, first = sector[s].wallptr, k = gDriftCount;
            for (w = first; w < first + sector[s].wallnum; w++) {
                if (wall[w].x < minx) minx = wall[w].x;
                if (wall[w].y < miny) miny = wall[w].y;
                if (wall[w].x > maxx) maxx = wall[w].x;
                if (wall[w].y > maxy) maxy = wall[w].y;
            }
            // the bounds are those of the neighbouring sector it drifts in, widened by the
            // sector's own extent (the original walked the wall of lotag 3's nextsector)
            gDriftMinX[k] = 0x7fffffff; gDriftMinY[k] = 0x7fffffff; gDriftMaxX[k] = -0x7fffffff; gDriftMaxY[k] = -0x7fffffff;
            for (w = first; w < first + sector[s].wallnum; w++)
                if (wall[w].nextsector >= 0) {
                    int ns = wall[w].nextsector, nw;
                    for (nw = sector[ns].wallptr; nw < sector[ns].wallptr + sector[ns].wallnum; nw++) {
                        if (wall[nw].x < gDriftMinX[k]) gDriftMinX[k] = wall[nw].x;
                        if (wall[nw].y < gDriftMinY[k]) gDriftMinY[k] = wall[nw].y;
                        if (wall[nw].x > gDriftMaxX[k]) gDriftMaxX[k] = wall[nw].x;
                        if (wall[nw].y > gDriftMaxY[k]) gDriftMaxY[k] = wall[nw].y;
                    }
                }
            if (gDriftMinX[k] == 0x7fffffff) { gDriftMinX[k] = minx; gDriftMinY[k] = miny; gDriftMaxX[k] = maxx; gDriftMaxY[k] = maxy; }
            gDriftMinX[k] += wall[first].x - minx; gDriftMinY[k] += wall[first].y - miny;
            gDriftMaxX[k] -= maxx - wall[first].x; gDriftMaxY[k] -= maxy - wall[first].y;
            gDriftBaseZ[k] = sector[s].floorz;
            gDriftDx[k] = gDriftDy[k] = 0;
            gDriftSectors[gDriftCount++] = (short)s;
        }
        else if (lt == 14 && gRotateCount < 16) {
            int x = 0, y = 0, n = sector[s].wallnum, k = gRotateCount, first = sector[s].wallptr;
            for (w = first; w < first + n; w++) { x += wall[w].x; y += wall[w].y; }
            gRotateCX[k] = n ? x / n : 0; gRotateCY[k] = n ? y / n : 0;
            for (w = first; w < first + n && w - first < 16; w++) { gRotateWallX[k][w - first] = wall[w].x; gRotateWallY[k][w - first] = wall[w].y; }
            gRotateAng[k] = 0;
            gRotateSectors[gRotateCount++] = (short)s;
        }
        else if (lt == 16 || (lt >= 0x3d && lt <= 0x3f) || (lt >= 0x47 && lt <= 0x49) || (lt >= 0x51 && lt <= 0x53) || (lt >= 0xa1 && lt <= 0xa3))
            register_door_sector((short)s, modified);
        if (lt >= 18 && lt <= 29) register_pan_sector((short)s);
    }
    init_crush_bank(gCurrentLevel);
    activate_initial_crushers(gCurrentLevel);
    for (w = 0; w < numwalls; w++)
        if (wall[w].lotag == 1 && gScrollWallCount < 64) gScrollWalls[gScrollWallCount++] = (short)w;
    if (!modified)
        for (i = 0; i < MAXSPRITES; i++)
            if (sprite[i].statnum < MAXSTATUS && (sprite[i].lotag & 255) == 100) {
                sprite[i].z -= tilesizy[sprite[i].picnum] * sprite[i].yrepeat * 2;
                sprite[i].cstat |= 0x181;
            }
    gActivationCount = 0;
    for (i = 0; i < MAXSPRITES; i++) {
        int h;
        if (sprite[i].statnum >= MAXSTATUS) continue;
        if (sprite[i].picnum >= 0x3a6 && sprite[i].picnum <= 0x3a9 && gActivationCount < 511) {
            gActivationCount++;
            gActivationSprites[gActivationCount] = (short)i;
            gActivationCounter[gActivationCount] = 0;
        }
        h = sprite[i].hitag & 255;
        if (h >= 1 && h <= 15) gSwitchSprite[h] = (short)i;
        if ((sprite[i].lotag & 255) == 3 && gSpinCount < 64) gSpinSprites[gSpinCount++] = (short)i;
    }
}

// initialize_board_entry (0x2e133): the player's sprite, statnum 8, tile 0x78, owner
// 0x1000 + the player; hidden from its own view (the original kept a visibility mask)
static void init_player_sprite(short p)
{
    fateplayer_t *pl = &gPlayer[p];
    spritetype *s;
    pl->spr = (short)insertsprite(pl->sect, 8);
    s = &sprite[pl->spr];
    s->x = pl->x; s->y = pl->y; s->z = pl->z + 0x2000;
    s->cstat = 0x101 | 0x8000;
    s->picnum = 0x78; s->shade = 0; s->pal = (unsigned char)p; s->clipdist = 0x20;
    s->xrepeat = s->yrepeat = 0x40; s->xoffset = s->yoffset = 0;
    s->ang = pl->ang; s->owner = (short)(0x1000 + p);
    s->xvel = s->yvel = s->zvel = 0; s->lotag = s->hitag = s->extra = 0;
    gOldSpritePos[pl->spr][0] = s->x; gOldSpritePos[pl->spr][1] = s->y; gOldSpritePos[pl->spr][2] = s->z;
    gSpriteActor[pl->spr] = -1;
}

// load_level: the board of a level, the player at the map's start (px == 0 && py == 0) or
// at a given spot; the lists and actors of the board
void load_level(short level, int px, int py, short pang, short entry, int modified)
{
    fateplayer_t *pl = &gPlayer[0];
    int i, x, y, z;
    short ang, sect;
    (void)entry;

    gCurrentLevel = level;
    snprintf(gBoardFilename, sizeof gBoardFilename, "%s%s", kLevelNames[level], modified ? ".MOD" : ".MAP");
    for (i = 0; i < MAXSPRITES; i++) { sprite[i].hitag = sprite[i].lotag = sprite[i].extra = 0; gSpriteActor[i] = -1; }
    gMovingCount = gFloatCount = gProjectileCount = gActiveSequenceCount = gPendingEffectCount = 0;
    gSpriteEventCount = 0;
    memset(gSwitchSprite, 0xff, sizeof gSwitchSprite);
    memset(gSpriteSwitch, 0, sizeof gSpriteSwitch);
    if (!modified) gLevelSectorCount[level] = 0;
    if (loadboard(gBoardFilename, 0, &x, &y, &z, &ang, &sect) == -1) {
        char msg[128];
        snprintf(msg, sizeof msg, "Could not load %s", gBoardFilename);
        fate_report_error(msg);
    }
    if (!modified) for (i = 0; i < MAXSPRITES; i++) sprite[i].extra = 0;
    if (px || py) { pl->x = px; pl->y = py; pl->ang = pang; }
    else { pl->x = x; pl->y = y; pl->ang = ang; }
    updatesector(pl->x, pl->y, &pl->sect);
    if (pl->sect < 0) pl->sect = sect;
    pl->z = sector[pl->sect].floorz - 0x2000;
    pl->horiz = 100;
    pl->zoom = 0x300;
    pl->mode = 1;
    pl->zvel = 0; pl->jumpclock = 0; pl->hitx = pl->hity = 0; pl->hittimer = 0; pl->knockback = 0;
    pl->usedwall = -1; pl->usecount = pl->pushcount = 0;
    if (pl->health <= 0) pl->health = 1000;
    pl->spr = -1;
    pl->ox = pl->x; pl->oy = pl->y; pl->oz = pl->z; pl->oang = pl->ang; pl->ohoriz = pl->horiz; pl->ozoom = pl->zoom;
    reset_board_environment();
    restore_board_actor_sprites();
    if (getenv("FATE_TEST_NEAR") && atoi(getenv("FATE_TEST_NEAR"))) {
        // test switch (WindyCityJess, written with AI assistance, 2026-12-17): the player put 400 units west of the
        // board's first live actor, facing it, so a scripted run on the SS1 can fight without walking there (the kill
        // count, fate_kill_count). Nothing changes without the switch.
        int k;
        for (k = 0; k <= 500; k++) {
            short s = gActorSprite[k], sec;
            if (gActorEnabled[k] == -1 || gActorBoard[k] != level || s < 0 || gActorKind[k] == 3) continue;
            sec = sprite[s].sectnum;
            updatesector(sprite[s].x - 400, sprite[s].y, &sec);
            if (sec < 0) continue;
            pl->x = sprite[s].x - 400; pl->y = sprite[s].y; pl->sect = sec; pl->ang = 0;
            pl->z = sector[sec].floorz - 0x2000;
            pl->ox = pl->x; pl->oy = pl->y; pl->oz = pl->z; pl->oang = pl->ang;
            buildprintf("fate: test: player put beside actor %d (sprite %d)\n", k, s);
            break;
        }
    }
    scan_board(modified);
    init_player_sprite(0);
    for (i = 0; i < MAXSPRITES; i++) { gOldSpritePos[i][0] = sprite[i].x; gOldSpritePos[i][1] = sprite[i].y; gOldSpritePos[i][2] = sprite[i].z; }
    reset_board_environment();
    gActorClock = 0;
    gLastStepClock = gLastSequenceClock = totalclock;
    gWindowLeft = 0; gWindowTop = 0; gWindowRight = xdim - 1; gWindowBottom = ydim - 1;
    gLoadedLevel = level;
    {
        int k, n = 0;
        for (k = 0; k <= 500; k++) if (gActorEnabled[k] != -1 && gActorBoard[k] == level && gActorSprite[k] >= 0) n++;
        buildprintf("fate: %s loaded: %d sectors, %d walls, %d doors, %d actors on board\n", gBoardFilename, numsectors, numwalls,
                    gLevelSectorCount[level], n);
    }
}

// save_level_and_load_board + initialize_destination: a teleport to another board
static void change_level(void)
{
    short next = gDestinationLevel;
    int i;
    if (next == gLoadedLevel) { gDestinationLevel = -1; return; }
    deletesprite(gPlayer[0].spr);
    save_board_actors(gLoadedLevel);
    gModifiedLevels[gLoadedLevel] = 1;
    for (i = 0; i < MAXSPRITES; i++) if (sprite[i].statnum < MAXSTATUS) deletesprite((short)i);
    gDestinationLevel = -1;
    load_level(next, gDestinationX, gDestinationY, gPlayer[0].ang, gDestinationEntry, 0);
}

// restart_level (MiSTer, 2026-12-15): after a death the board again as it was first entered, the player at its
// start with full health and armor; what he carries stays
void restart_level(void)
{
    short lvl = gCurrentLevel;
    int i;
    for (i = 0; i < MAXSPRITES; i++) if (sprite[i].statnum < MAXSTATUS) deletesprite((short)i);
    gProjectileCount = 0;
    gDestinationLevel = -1;
    gSpecialCaseFlag = 0; gSpecialCaseCounter = 0; gRestartRequest = 0; gDeathSteps = 0;
    gPlayer[0].health = 1000; gStatusLeft = 1000;
    load_level(lvl, 0, 0, 0, 0, 0);
}

int gMisterNoClip;   // the OSD Cheats page's No Clipping, as it stands (fplayer.c reads it)

// update_gameplay (0x14133)
void update_gameplay(void)
{
    short lvl = gCurrentLevel;
    int i, k;
    gGameClock = totalclock;
    // the 8 Hz object clock
    if (gGameClock - gLastStepClock >= 15) { gAdvanceClock = 1; gLastStepClock = gGameClock; }
    else gAdvanceClock = 0;
    // the cheats: the demo's F8 toggles god mode; the core's OSD Cheats page has God Mode,
    // Give All (the demo's inventory override: the three guns, their ammo, the keys) and
    // Next Level (the demo's four maps in order)
    {
        int god, clip, triggers = mistercheatbits(&god, &clip);
        if (keystatus[0x42]) { keystatus[0x42] = 0; gGodMode ^= 1; select_item(gGodMode ? 18 : 19); }
        if (god || gGodMode) { if (gPlayer[0].health < 1000) gPlayer[0].health = 1000; gStatusLeft = 1000; }
        if (triggers & 1) {
            for (i = 1; i <= 3; i++) { gItemEnabled[i] = 1; gItemStock[i] = 250; gItemAltStock[i] = 250; }
            gLeftIcon = gMiddleIcon = gRightIcon = 1; gEffectCount = 50; gStatusFlag = 1;
            gPlayer[0].health = 1000; gStatusLeft = 1000;
            select_item(0x12);
        }
        if ((triggers & 2) && gDestinationLevel == -1) {
            static const short kOrder[4] = { 7, 4, 5, 6 };
            for (i = 0; i < 4; i++) if (kOrder[i] == gCurrentLevel) break;
            gDestinationLevel = kOrder[(i + 1) & 3];
            gDestinationX = gDestinationY = 0;
            gDestinationEntry = 0;
        }
        gMisterNoClip = clip;   // No Clipping: fplayer.c moves the player straight (2026-12-04)
    }
    check_teleport_terminals();
    // the hitag 1 door sectors open when the player or an actor comes within 0x5dc of them
    for (i = 1; i <= gLevelSectorCount[lvl]; i++) {
        short s = gLevelSectorIds[lvl][i];
        int near = 0;
        if ((sector[s].hitag & 255) != 1) continue;
        if (klabs(gLevelSectorX[lvl][i] - gPlayer[0].x) < 0x5dc && klabs(gLevelSectorY[lvl][i] - gPlayer[0].y) < 0x5dc) near = 1;
        for (k = 0; k <= 500 && !near; k++) {
            if (gActorEnabled[k] == -1 || gActorBoard[k] != lvl || gActorSprite[k] < 0) continue;
            if (klabs(gLevelSectorX[lvl][i] - sprite[gActorSprite[k]].x) < 0x5dc && klabs(gLevelSectorY[lvl][i] - sprite[gActorSprite[k]].y) < 0x5dc) near = 1;
        }
        if (near ? gLevelSectorActive[lvl][i] == 0 : gLevelSectorActive[lvl][i] == 1) activate_sector(s);
    }
    update_weapon_animation();
    if (sector[gPlayer[0].sect].hitag & 0x400) gSpecialSector = gPlayer[0].sect;
    if (gGameClock - gLastSequenceClock >= 12) { advance_sequences(); gLastSequenceClock = gGameClock; }
    update_proximity_sprites();
    update_float_sprites();
    update_moving_sprite_physics();
    update_projectiles();
    update_sector_panning();
    melee_trigger();
    update_level_effects(lvl);
    if (gDestinationLevel != -1) change_level();
    update_board_actors_and_script();
    gAlternateFireRequested = 0;
    gPlayerAction = 0;
}

// process_gameplay_frame (0x2d23e): one movement step
void simulation_step_game(void)
{
    int i, p;
    for (p = 0; p < gNumPlayers; p++) {
        fateplayer_t *pl = &gPlayer[p];
        pl->ox = pl->x; pl->oy = pl->y; pl->oz = pl->z; pl->oang = pl->ang; pl->ohoriz = pl->horiz; pl->ozoom = pl->zoom;
    }
    for (i = 0; i < MAXSPRITES; i++)
        if (sprite[i].statnum < MAXSTATUS) { gOldSpritePos[i][0] = sprite[i].x; gOldSpritePos[i][1] = sprite[i].y; gOldSpritePos[i][2] = sprite[i].z; }
    updateinterpolations();
    gActorClock += FATE_MOVETICS;
    for (p = 0; p < gNumPlayers; p++) {
        update_player_motion((short)p);
        interact_with_sector_sprites((short)p, gPlayer[p].sect);
    }
    update_board_animations();
    update_board_environment();
    update_gameplay();
    update_audio();
}

// The saved game (fsave.c, 2026-12-07): this file's state, written or read by io in this order
void fboard_state(fate_io_t io)
{
#define S(v) io(&(v), sizeof(v))
    S(gCurrentLevel); S(gLoadedLevel); S(gModifiedLevels); S(gBoardFilename); S(gAdvanceClock);
    S(gLastStepClock); S(gLastSequenceClock);
#undef S
}

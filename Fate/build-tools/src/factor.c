// Fate on the MiSTer: the actors. The table of the demo's actors (board_actor_initialization,
// through factors.py), their sprites on a board (restore_board_actor_sprites 0x26749), their
// state across boards (save_level_and_load_board). The behaviors (the actor profiles, the
// navigation) follow. (WindyCityJess, written with AI assistance)

#include "fate.h"


unsigned char gActorKind[FATE_MAXACTORS];
signed char gActorEnabled[FATE_MAXACTORS];
unsigned char gActorBoard[FATE_MAXACTORS];
short gActorSprite[FATE_MAXACTORS];
short gActorHealth[FATE_MAXACTORS];
static unsigned char gActorProfile[FATE_MAXACTORS], gActorMode[FATE_MAXACTORS], gActorProjectile[FATE_MAXACTORS], gActorSeqInit[FATE_MAXACTORS];
static short gActorTiles[FATE_MAXACTORS][9], gActorLotag[FATE_MAXACTORS], gActorFirstWp[FATE_MAXACTORS];
static int gActorZoff[FATE_MAXACTORS], gActorDest[FATE_MAXACTORS][4];
static int gSavedX[FATE_MAXACTORS], gSavedY[FATE_MAXACTORS], gSavedZ[FATE_MAXACTORS];
static int gActorsInitialized;

// the 29-byte actor sprite templates of actor_initial_state.asm (shade, clipdist, repeats, tile)
typedef struct { signed char shade; unsigned char clipdist, xrepeat, yrepeat; short picnum; } actortemplate_t;
static const actortemplate_t kActorTemplates[11] = {
    { -64, 32, 22, 18, 2406 }, { -4, 32, 22, 18, 2411 }, { -64, 32, 33, 27, 2672 }, { -64, 32, 22, 18, 2296 },
    { -4, 32, 17, 17, 2488 }, { -64, 64, 22, 18, 2562 }, { 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0 } };

void init_actors_for_board(void)
{
    int i;
    if (gActorsInitialized) return;
    gActorsInitialized = 1;
    memset(gActorEnabled, 0xff, sizeof gActorEnabled);
    memset(gActorSprite, 0xff, sizeof gActorSprite);
    for (i = 0; i < gNumActorDefs; i++) {
        const fateactordef_t *d = &gActorDefs[i];
        int k = d->slot, j;
        gActorEnabled[k] = d->kind;
        gActorBoard[k] = (unsigned char)d->board;
        gActorProfile[k] = (unsigned char)d->profile;
        gActorMode[k] = (unsigned char)d->mode;
        gActorProjectile[k] = (unsigned char)d->projectile;
        gActorSeqInit[k] = (unsigned char)d->seqinit;
        gActorHealth[k] = d->health;
        gActorLotag[k] = d->lotag;
        for (j = 0; j < 9; j++) gActorTiles[k][j] = d->tiles[j];
        gActorFirstWp[k] = d->firstwp;
        gActorZoff[k] = d->zoff;
        for (j = 0; j < 4; j++) gActorDest[k][j] = d->dest[j];
        gSavedX[k] = d->x; gSavedY[k] = d->y; gSavedZ[k] = d->z;
        gActorKind[k] = 0;
    }
}

// restore_board_actor_sprites: the board's actors get their sprites at the saved spots
void restore_board_actor_sprites(void)
{
    int k;
    init_actors_for_board();
    for (k = 0; k <= 500; k++) {
        short sect = -1, s;
        int tile;
        const actortemplate_t *t;
        if (gActorEnabled[k] == -1 || gActorBoard[k] != gCurrentLevel) continue;
        updatesector(gSavedX[k], gSavedY[k], &sect);
        if (sect < 0) {
            buildprintf("fate: actor %d at %d,%d is outside the map\n", k, gSavedX[k], gSavedY[k]);
            if (gActorKind[k] == 3) continue;
            continue;
        }
        if (gActorKind[k] == 3) {
            // dead: the final tile of its sequence
            tile = gSequences[(gActorLotag[k] >> 8) & 0xff].final;
            t = &kActorTemplates[gActorEnabled[k]];
        } else {
            tile = gActorTiles[k][gActorMode[k]];
            t = &kActorTemplates[gActorEnabled[k]];
            gSavedZ[k] = sector[sect].floorz + gActorZoff[k] - t->yrepeat * tilesizy[tile] * 2;
        }
        s = (short)insertsprite(sect, 0);
        if (s < 0) continue;
        sprite[s].x = gSavedX[k]; sprite[s].y = gSavedY[k]; sprite[s].z = gSavedZ[k];
        sprite[s].cstat = gActorKind[k] == 3 ? 0 : 0x181;
        sprite[s].shade = t->shade; sprite[s].pal = 0; sprite[s].clipdist = t->clipdist;
        sprite[s].xrepeat = t->xrepeat; sprite[s].yrepeat = t->yrepeat; sprite[s].xoffset = sprite[s].yoffset = 0;
        sprite[s].picnum = (short)tile; sprite[s].ang = 0x320; sprite[s].xvel = sprite[s].yvel = sprite[s].zvel = 0;
        sprite[s].owner = -1; sprite[s].lotag = gActorLotag[k]; sprite[s].hitag = 0; sprite[s].extra = 0;
        gOldSpritePos[s][0] = sprite[s].x; gOldSpritePos[s][1] = sprite[s].y; gOldSpritePos[s][2] = sprite[s].z;
        gSpriteActor[s] = (short)k;
        gActorSprite[k] = s;
    }
}

void save_board_actors(short level)
{
    int k;
    for (k = 0; k <= 500; k++) {
        short s = gActorSprite[k];
        if (gActorEnabled[k] == -1 || gActorBoard[k] != level || s < 0) continue;
        gSavedX[k] = sprite[s].x; gSavedY[k] = sprite[s].y; gSavedZ[k] = sprite[s].z;
        gActorLotag[k] = sprite[s].lotag;
        gActorSprite[k] = -1;
    }
}

// update_board_actors_and_script (0x1e7b0): the actors of the board, then its script. The
// behaviors are not ported yet: a hit actor plays its sequence and dies.
void update_board_actors_and_script(void)
{
    int k;
    for (k = 0; k <= 500; k++) {
        short s = gActorSprite[k];
        if (gActorEnabled[k] == -1 || gActorBoard[k] != gCurrentLevel || s < 0) continue;
        if (gActorKind[k] == 3) continue;
        if (gActorKind[k] == 4 || gActorKind[k] == 5) gActorKind[k] = 0;
    }
}

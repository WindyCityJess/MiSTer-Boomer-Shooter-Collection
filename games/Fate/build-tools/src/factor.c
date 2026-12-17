// Fate on the MiSTer: the actors. The table of the demo's actors (board_actor_initialization,
// through factors.py), their sprites on a board (restore_board_actor_sprites 0x26749), the
// dispatcher (0x14610), the shared hit and death handling (update_actor_common 0x14897), the
// approach and turn (move_actor 0x196b2), the route navigation of the boards (the zones,
// waypoints and next-hop matrices of sprite_navigation_data.asm: route_actor_toward_target
// 0x1d38a, select_sprite_path_target 0x19c7d, move_sprite_toward_target 0x197f8), the
// behaviors (profile one modes 2..6, profile two modes 2..5: the guard that shoots, the
// patrol, the walk to a post) and the actors' shots (activate_sprite_at_position 0x129e4).
// Translated from Fate-RE. (WindyCityJess, written with AI assistance)

#include "fate.h"

unsigned char gActorKind[FATE_MAXACTORS];
signed char gActorEnabled[FATE_MAXACTORS];
unsigned char gActorBoard[FATE_MAXACTORS];
short gActorSprite[FATE_MAXACTORS];
short gActorHealth[FATE_MAXACTORS];
static unsigned char gActorProfile[FATE_MAXACTORS], gActorMode[FATE_MAXACTORS], gActorPrevMode[FATE_MAXACTORS];
static unsigned char gActorProjectile[FATE_MAXACTORS], gActorSpeed[FATE_MAXACTORS];   // actor_sequence_initial
static short gActorTiles[FATE_MAXACTORS][9], gActorLotag[FATE_MAXACTORS], gActorFirstWp[FATE_MAXACTORS], gActorNextWp[FATE_MAXACTORS];
static int gActorZoff[FATE_MAXACTORS], gActorDest[FATE_MAXACTORS][4];
static int gSavedX[FATE_MAXACTORS], gSavedY[FATE_MAXACTORS], gSavedZ[FATE_MAXACTORS];
static int gActorX[FATE_MAXACTORS], gActorY[FATE_MAXACTORS];      // actor_x/y: where it goes
static short gActorSector[FATE_MAXACTORS];                         // actor_sector
static unsigned char gActorEngaged[FATE_MAXACTORS], gActorFired[FATE_MAXACTORS], gActorRecovery[FATE_MAXACTORS], gActorSeen[FATE_MAXACTORS];
static short gActorAction[FATE_MAXACTORS];
static int gActorLastClock[FATE_MAXACTORS], gActorFrameCounter[FATE_MAXACTORS];
static int gRouteCache[FATE_MAXACTORS][2];
static short gAvoidOffset[FATE_MAXACTORS], gAvoidSteps[FATE_MAXACTORS];
static unsigned char gBlockedSteps[FATE_MAXACTORS];
static int gActorsInitialized;
short gDeferModeChange;      // defer_mode_change: a melee hit in progress holds the modes
static int gActionClock;     // action_clock: the distance to the player, of the last update
static short gActorTarget;   // actor_target

// the 29-byte actor sprite templates of actor_initial_state.asm (shade, clipdist, repeats, tile)
typedef struct { signed char shade; unsigned char clipdist, xrepeat, yrepeat; short picnum; } actortemplate_t;
static const actortemplate_t kActorTemplates[11] = {
    { -64, 32, 22, 18, 2406 }, { -4, 32, 22, 18, 2411 }, { -64, 32, 33, 27, 2672 }, { -64, 32, 22, 18, 2296 },
    { -4, 32, 17, 17, 2488 }, { -64, 64, 22, 18, 2562 }, { 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0 } };

// the patrol waypoints (actor_initial_state.asm): pairs of x, y ending in -1, -1
#define WAYPOINTS ((const int *)(fdata_actor_initial_state + FDATA_ACTOR_INITIAL_STATE_WAYPOINTS))

// ---- the navigation data of the boards ----
// Each board: its zones (bounds x1, y1, x2, y2), the transition table (from zone, to zone:
// exit waypoint, next zone, entry waypoint, one-based), and per zone a route: its waypoints
// (pairs ending -1, -1), the next-hop matrix (width x width, one-based) and the height the
// visibility checks are traced at. Addresses are the DOS data segment's; the blob starts at
// 0x4d1c.
#define NAVBASE 0x4d1c
#define NAV(addr) (fdata_sprite_navigation_data + ((addr) - NAVBASE))
typedef struct { int waypoints, nexthops; short width; int ceiloff, flooroff; } routedef_t;
typedef struct { short lastzone; int bounds, transitions; const routedef_t *routes; } boardnav_t;
static const routedef_t kRoutes7[15] = {
    { 0xe2fb, 0xe323, 4, -1000, 0 }, { 0xe333, 0xe3b3, 15, -3000, 0 }, { 0xe494, 0xe4e4, 9, -8000, 0 }, { 0xe535, 0xe59d, 12, -4000, 0 },
    { 0xe62d, 0xe66d, 7, -1000, 0 }, { 0xe69e, 0xe6de, 7, -1000, 0 }, { 0xe70f, 0xe72f, 3, -3000, 0 }, { 0xe738, 0xe758, 3, -3000, 0 },
    { 0xe761, 0xe7a9, 8, -2000, 0 }, { 0xe7e9, 0xe801, 2, -1000, 0 }, { 0xe805, 0xe81d, 2, -1000, 0 }, { 0xe821, 0xe839, 2, -1000, 0 },
    { 0xe83d, 0xe85d, 3, -1000, 0 }, { 0xe866, 0xe88e, 4, -10000, 0 }, { 0xe89e, 0xe8b6, 2, -1000, 0 } };
static const routedef_t kRoutes6[9] = {
    { 0xea3f, 0xea97, 10, -1000, 0 }, { 0xeafb, 0xeb1b, 3, -1000, 0 }, { 0xeb24, 0xeb64, 7, -2000, 0 }, { 0xeb95, 0xebdd, 8, -1000, 0 },
    { 0xec1d, 0xec75, 10, -1000, 0 }, { 0xecd9, 0xed01, 4, -1000, 0 }, { 0xed11, 0xed51, 7, -1000, 0 }, { 0xed82, 0xedea, 12, -1000, 0 },
    { 0xee7a, 0xeeaa, 5, -1000, 0 } };
static const routedef_t kRoutes5[16] = {
    { 0xf2c4, 0xf394, 25, -4000, 0 }, { 0xf605, 0xf665, 11, -5000, 0 }, { 0xf6de, 0xf706, 4, -3000, 0 }, { 0xf716, 0xf766, 9, -2000, 0 },
    { 0xf7b7, 0xf7f7, 7, -3000, 0 }, { 0xf828, 0xf860, 6, -6000, 0 }, { 0xf884, 0xf8c4, 7, -6000, 0 }, { 0xf8f5, 0xf955, 11, -5000, 0 },
    { 0xf9ce, 0xf9ee, 3, -5000, 0 }, { 0xf9f7, 0xfa17, 3, -5000, 0 }, { 0xfa20, 0xfac8, 20, -5000, 0 }, { 0xfc58, 0xfcc0, 12, -15000, 0 },
    { 0xfd50, 0xfdf0, 19, -6000, 0 }, { 0xff59, 0xff91, 6, -6000, 0 }, { 0xffb5, 0x10015, 11, -2000, 0 }, { 0x1008e, 0x1015e, 25, -6000, 0 } };
static const routedef_t kRoutes4[11] = {
    { 0x105eb, 0x10603, 2, -1000, 0 }, { 0x10607, 0x10667, 11, -1000, 0 }, { 0x106e0, 0x10700, 3, -1000, 0 }, { 0x10709, 0x107d1, 24, -1000, 0 },
    { 0x10a11, 0x10a49, 6, -1000, 0 }, { 0x10a6d, 0x10a9d, 5, -1000, 0 }, { 0x10ab6, 0x10b16, 11, -1000, 0 }, { 0x10b8f, 0x10be7, 10, -5000, 0 },
    { 0x10c4b, 0x10c63, 2, 0, 1000 }, { 0x10c67, 0x10c7f, 2, -1000, 0 }, { 0x10c83, 0x10cdb, 10, -1000, 0 } };
static const boardnav_t kBoardNav[FATE_MAXBOARDS] = {
    { -1, 0, 0, NULL }, { -1, 0, 0, NULL }, { -1, 0, 0, NULL }, { -1, 0, 0, NULL },
    { 10, 0x103d0, 0x10480, kRoutes4 }, { 15, 0xeec4, 0xefc4, kRoutes5 }, { 8, 0xe8bc, 0xe94c, kRoutes6 }, { 14, 0xdf68, 0xe058, kRoutes7 },
    { -1, 0, 0, NULL }, { -1, 0, 0, NULL }, { -1, 0, 0, NULL }, { -1, 0, 0, NULL }, { -1, 0, 0, NULL }, { -1, 0, 0, NULL }, { -1, 0, 0, NULL },
    { -1, 0, 0, NULL }, { -1, 0, 0, NULL }, { -1, 0, 0, NULL }, { -1, 0, 0, NULL }, { -1, 0, 0, NULL }, { -1, 0, 0, NULL }, { -1, 0, 0, NULL },
    { -1, 0, 0, NULL }, { -1, 0, 0, NULL }, { -1, 0, 0, NULL } };
static short gRouteSectors[16][51];   // the sector of each waypoint of each zone
static short gNavBoard = -1;

static int rd32(int addr) { const unsigned char *p = NAV(addr); return (int)(p[0] | (p[1] << 8) | (p[2] << 16) | (p[3] << 24)); }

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
        gActorSpeed[k] = (unsigned char)d->seqinit;
        gActorHealth[k] = d->health;
        gActorLotag[k] = d->lotag;
        for (j = 0; j < 9; j++) gActorTiles[k][j] = d->tiles[j];
        gActorFirstWp[k] = gActorNextWp[k] = d->firstwp;
        gActorZoff[k] = d->zoff;
        for (j = 0; j < 4; j++) gActorDest[k][j] = d->dest[j];
        gSavedX[k] = d->x; gSavedY[k] = d->y; gSavedZ[k] = d->z;
        gActorKind[k] = 0;
        gActorSector[k] = -1;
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
            continue;
        }
        t = &kActorTemplates[gActorEnabled[k]];
        if (gActorKind[k] == 3) {
            tile = gSequences[(gActorLotag[k] >> 8) & 0xff].final;   // dead: the final tile
        } else {
            tile = gActorTiles[k][gActorMode[k]];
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
        gActorPrevMode[k] = 0;
        gRouteCache[k][0] = -1;
    }
}

// The kill count of the board (QOL.txt N5; WindyCityJess, written with AI assistance, 2026-12-17): the board's
// actors that are dead, of all its actors. Taken from the actors themselves, so a loaded game and a board
// visited again count right without anything new in the save.
void fate_kill_count(int *kills, int *total)
{
    int k;
    *kills = *total = 0;
    for (k = 0; k <= 500; k++) {
        if (gActorEnabled[k] == -1 || gActorBoard[k] != gCurrentLevel) continue;
        ++*total;
        if (gActorKind[k] == 3) ++*kills;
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

// ---- the navigation ----
// move_sprite_toward_target: the sprite walks at its speed toward (tx, ty); after two
// blocked steps it sidesteps for a while
static void move_sprite_toward_target(short s, int tx, int ty, int speed)
{
    spritetype *sp = &sprite[s];
    short a = gSpriteActor[s];
    int x = sp->x, y = sp->y, z = sp->z, xv, yv, ang;
    short sect = sp->sectnum;
    if (a < 0) return;
    if (!gAvoidOffset[a]) {
        ang = getangle(tx - sp->x, ty - sp->y) & 2047;
        sp->ang = (short)ang;
        xv = ((sintable[(ang + 512) & 2047] * gTicksPerStep) << 2) * speed;
        yv = ((sintable[ang] * gTicksPerStep) << 2) * speed;
        if (klabs(xv >> 14) > klabs(tx - x)) xv = (tx - x) << 14;
        if (klabs(yv >> 14) > klabs(ty - y)) yv = (ty - y) << 14;
        clipmove(&x, &y, &z, &sect, xv, yv, sp->clipdist << 2, 0x1c80, 0x3e8, CLIPMASK0);
        if (klabs(x - sp->x) < gTicksPerStep * 8 && klabs(y - sp->y) < gTicksPerStep * 8) gBlockedSteps[a]++;
        else gBlockedSteps[a] = 0;
        if (gBlockedSteps[a] >= 2) {
            // blocked: which side is open? probe 45 degrees left and right
            int sx, sy, left = 0, right = 0;
            short ps = -1;
            sx = sp->x + (sintable[(sp->ang + 0x800) & 2047] >> 5); sy = sp->y + (sintable[(sp->ang + 0x600) & 2047] >> 5);
            updatesector(sx, sy, &ps);
            if (ps >= 0) left = cansee(sp->x, sp->y, sp->z, sp->sectnum, sx, sy, sp->z, ps);
            sx = sp->x + (sintable[(sp->ang + 0x400) & 2047] >> 5); sy = sp->y + (sintable[(sp->ang + 0x200) & 2047] >> 5);
            ps = -1;
            updatesector(sx, sy, &ps);
            if (ps >= 0) right = cansee(sp->x, sp->y, sp->z, sp->sectnum, sx, sy, sp->z, ps);
            if (left == right) gAvoidOffset[a] = (short)(((krand() & 1) ? 5 + (krand() & 1) : 1 + (krand() & 1)) << 8);
            else if (left == 1) gAvoidOffset[a] = (short)((5 + (krand() & 1)) << 8);
            else gAvoidOffset[a] = (short)((1 + (krand() & 1)) << 8);
            gAvoidOffset[a] &= 0x7ff;
            gAvoidSteps[a] = 0;
        }
    }
    if (gAvoidOffset[a]) {
        if (++gAvoidSteps[a] >= 0x18 / (gTicksPerStep + 1)) gAvoidOffset[a] = 0;
        x = sp->x; y = sp->y; z = sp->z; sect = sp->sectnum;
        ang = (sp->ang + gAvoidOffset[a]) & 2047;
        xv = ((sintable[(ang + 512) & 2047] * gTicksPerStep) << 2) * speed;
        yv = ((sintable[ang] * gTicksPerStep) << 2) * speed;
        clipmove(&x, &y, &z, &sect, xv, yv, sp->clipdist << 2, 0x1c80, 0x3e8, CLIPMASK0);
        if (sect >= 0 && (sector[sect].lotag == 4 || sector[sect].lotag == 0x100)) sect = -1;
    }
    if (sect < 0) return;
    sp->x = x; sp->y = y;
    sp->z = sector[sect].floorz + gActorZoff[a] - tilesizy[sp->picnum] * sp->yrepeat * 2;
    if (sect != sp->sectnum) changespritesect(s, sect);
}

// the waypoints of a route (pairs until -1, -1)
static int route_waypoint(const routedef_t *r, int i, int *x, int *y)
{
    *x = rd32(r->waypoints + i * 8); *y = rd32(r->waypoints + i * 8 + 4);
    return *x != -1;
}
static int nearest_waypoint(const routedef_t *r, int x, int y)
{
    int radius = 0x9c4, best = -1;
    while (best < 0 && radius <= 0x4e20) {
        int i, bestd = 0x7fffffff, wx, wy;
        for (i = 0; i <= 50 && route_waypoint(r, i, &wx, &wy); i++) {
            int dx = x - wx, dy = y - wy, d;
            if (klabs(dx) >= radius || klabs(dy) >= radius) continue;
            d = ksqrt(dx * dx + dy * dy);
            if (d < bestd) { bestd = d; best = i; }
        }
        radius += radius;
    }
    return best;
}

// select_sprite_path_target: straight at the destination when it is in view, else along the
// zone's waypoints by the next-hop matrix (the hop cached while it is 128..2400 away)
static void select_sprite_path_target(short s, int dx, int dy, short dsect, int wpindex, const routedef_t *r, int zone, int speed, int *cache)
{
    spritetype *sp = &sprite[s];
    int tx, ty, ceilok, floorok, destwp, sprwp, hop, hx, hy;
    if (cache[0] != -1) { tx = cache[0]; ty = cache[1]; goto check_cache; }
    if (wpindex == -1) {
        ceilok = r->ceiloff ? cansee(sp->x, sp->y, sp->z + r->ceiloff, sp->sectnum, dx, dy, sector[dsect].ceilingz + r->ceiloff, dsect) : 1;
        floorok = r->flooroff ? cansee(sp->x, sp->y, sector[sp->sectnum].floorz + r->flooroff, sp->sectnum, dx, dy, sector[dsect].floorz + r->flooroff, dsect) : 1;
        if (ceilok == 1 && floorok == 1) { tx = dx; ty = dy; goto move; }
        destwp = nearest_waypoint(r, dx, dy);
    } else
        destwp = wpindex;
    sprwp = nearest_waypoint(r, sp->x, sp->y);
    if (destwp < 0 || sprwp < 0) { tx = dx; ty = dy; goto move; }
    hop = NAV(r->nexthops)[sprwp * r->width + destwp] - 1;
    if (hop < 0 || hop >= r->width) hop = sprwp;
    route_waypoint(r, hop, &hx, &hy);
    if (cansee(sp->x, sp->y, sector[sp->sectnum].floorz + r->ceiloff, sp->sectnum, hx, hy,
               sector[gRouteSectors[zone][hop]].floorz + r->ceiloff, gRouteSectors[zone][hop]) != 1) {
        hop = sprwp;
        route_waypoint(r, hop, &hx, &hy);
    }
    tx = hx; ty = hy;
check_cache:
    {
        int d = ksqrt((sp->x - tx) * (sp->x - tx) + (sp->y - ty) * (sp->y - ty));
        if (d > 0x960 || d < 0x80) cache[0] = -1;
        else { cache[0] = tx; cache[1] = ty; }
    }
move:
    move_sprite_toward_target(s, tx, ty, speed);
}

// route_actor_toward_target: the zones of the actor and the destination; the same zone goes
// through its route, another through the transition's exit waypoint, warping to the entry
static void route_actor_toward_target(short a, int dx, int dy, short dsect)
{
    const boardnav_t *nav = &kBoardNav[gCurrentLevel];
    short s = gActorSprite[a];
    spritetype *sp;
    int z, zs = -1, zd = -1, n;
    if (nav->lastzone < 0 || s < 0) {
        // no routes for this board: straight at it
        move_sprite_toward_target(s, dx, dy, gActorSpeed[a]);
        return;
    }
    sp = &sprite[s];
    if (sp->hitag & 0x4000) return;
    if (gNavBoard != gCurrentLevel) {
        int i;
        gNavBoard = gCurrentLevel;
        for (i = 0; i <= 500; i++) gRouteCache[i][0] = -1;
        for (z = 0; z <= nav->lastzone; z++) {
            int wx, wy, k;
            for (k = 0; k <= 50 && route_waypoint(&nav->routes[z], k, &wx, &wy); k++) {
                short ws = -1;
                updatesector(wx, wy, &ws);
                if (ws < 0) { buildprintf("fate: waypoint %d of zone %d at %d,%d is outside the map\n", k, z, wx, wy); ws = 0; }
                gRouteSectors[z][k] = ws;
            }
        }
    }
    n = nav->lastzone + 1;
    for (z = 0; z < n; z++) {
        int x1 = rd32(nav->bounds + z * 16), y1 = rd32(nav->bounds + z * 16 + 4), x2 = rd32(nav->bounds + z * 16 + 8), y2 = rd32(nav->bounds + z * 16 + 12);
        int minx = min(x1, x2), maxx = max(x1, x2), miny = min(y1, y2), maxy = max(y1, y2);
        if (dx >= minx && dx <= maxx && dy >= miny && dy <= maxy) zd = z;
        if (sp->x >= minx && sp->x <= maxx && sp->y >= miny && sp->y <= maxy) zs = z;
    }
    if (zs < 0) zs = 0;
    if (zd < 0) zd = zs;
    if (zs == zd) {
        select_sprite_path_target(s, dx, dy, dsect, -1, &nav->routes[zs], zs, gActorSpeed[a], gRouteCache[a]);
        return;
    }
    {
        const unsigned char *t = NAV(nav->transitions) + (zs * n + zd) * 3;
        int exitwp = t[0] - 1, nextzone = t[1] - 1, entrywp = t[2] - 1, ex, ey;
        if (exitwp < 0 || nextzone < 0 || entrywp < 0) { select_sprite_path_target(s, dx, dy, dsect, -1, &nav->routes[zs], zs, gActorSpeed[a], gRouteCache[a]); return; }
        route_waypoint(&nav->routes[zs], exitwp, &ex, &ey);
        if (klabs(ex - sp->x) < 0x100 && klabs(ey - sp->y) < 0x100) {
            // at the exit: through to the next zone's entry waypoint
            int nx, ny;
            short nsect = gRouteSectors[nextzone][entrywp];
            route_waypoint(&nav->routes[nextzone], entrywp, &nx, &ny);
            sp->z += sector[nsect].floorz - sector[sp->sectnum].floorz;
            changespritesect(s, nsect);
            sp->x = nx; sp->y = ny;
            gRouteCache[a][0] = -1;
            return;
        }
        select_sprite_path_target(s, ex, ey, gRouteSectors[zs][exitwp], exitwp, &nav->routes[zs], zs, gActorSpeed[a], gRouteCache[a]);
    }
}

// move_actor: toward (tx, ty); within 512 it stops (kind 0) or turns to face (lx, ly)
static void move_actor(short a, int tx, int ty, short tsect, int lx, int ly)
{
    short s = gActorSprite[a];
    spritetype *sp = &sprite[s];
    if (klabs(tx - sp->x) <= 0x200 && klabs(ty - sp->y) <= 0x200) {
        int want, diff, step;
        if (!lx && !ly) { gActorKind[a] = 0; return; }
        if (!gAdvanceClock) return;
        gActorKind[a] = 2;
        want = getangle(lx - sp->x, ly - sp->y) & 2047;
        diff = klabs((short)(want - sp->ang));
        if (diff < 0x100) { gActorKind[a] = 0; sp->ang = (short)want; return; }
        step = (short)want > sp->ang ? 0x100 : -0x100;
        if (diff > 0x400) step = -step;
        sp->ang = (short)((sp->ang + step) & 2047);
        if (klabs((short)(want - sp->ang)) < 0x100) sp->ang = (short)want;
        return;
    }
    gActorKind[a] = 1;
    route_actor_toward_target(a, tx, ty, tsect);
}

// activate_sprite_at_position (0x129e4): an actor's shot from its sprite at (x, y, z) with
// the given speed; close to the player it is a direct hit
static void actor_hit_sound(int type);
static void activate_sprite_at_position(short s, int x, int y, int z, int speed, int type)
{
    spritetype *sp = &sprite[s];
    int sx = sp->x, sy = sp->y, sz = sp->z - sp->yrepeat * tilesizy[sp->picnum];
    int dx = x - sx, dy = y - sy, dz = z - sz, dist, vx, vy, vz, px, py;
    short sect = -1, p;
    static const short kSound[6] = { 0x40, 0x2e, 0x1b, 0x4f, 0x9b, 0xa2 }, kTile[6] = { 0x2fe, 0x30b, 0x311, 0x366, 0x30e, 0x366 };
    static const short kLotag[6] = { 0x100, 0xa00, 0x100, 0x3000, 0x100, 0x4200 }, kRepeat[6] = { 8, 6, 8, 8, 8, 0x12 };
    if (x == gPlayer[0].x && y == gPlayer[0].y) gPlayerAction = 2;
    dist = ksqrt(dx * dx + dy * dy);
    if (!dist) dist = 1;
    vx = (int)((float)speed / dist * dx); vy = (int)((float)speed / dist * dy); vz = (int)((float)speed / dist * dz);
    if (dist < 0x200 && x == gPlayer[0].x && y == gPlayer[0].y && z == gPlayer[0].z) {
        adjust_status_value(-50);
        if (gPlayer[0].mode == 2) return;
        switch (type) {
        case 1: gCloseHitTile = 0x323; break;
        case 3: gCloseHitTile = 0x362; break;
        case 4: gCloseHitTile = 0x303; break;
        case 0: case 2: default: gCloseHitTile = 0x327; break;
        }
        return;
    }
    px = sx + (vx >> 1); py = sy + (vy >> 1);
    updatesector(px, py, &sect);
    if (sect < 0) return;
    if (type < 0 || type > 5) type = 0;
    play_sound(kSound[type], sx, sy, 0);
    p = (short)insertsprite(sect, 0);
    if (p < 0) return;
    sprite[p].x = px; sprite[p].y = py; sprite[p].z = sz + (vz >> 1);
    sprite[p].cstat = 0x80; sprite[p].shade = -64; sprite[p].pal = 0; sprite[p].clipdist = 0;
    sprite[p].xrepeat = sprite[p].yrepeat = (unsigned char)kRepeat[type]; sprite[p].xoffset = sprite[p].yoffset = 0;
    sprite[p].picnum = kTile[type];
    sprite[p].ang = (type == 1 || type == 4 || type == 5) ? 0 : sp->ang;
    sprite[p].owner = type == 5 ? s : 2;
    sprite[p].lotag = kLotag[type]; sprite[p].hitag = 0; sprite[p].extra = 0;
    sprite[p].xvel = (short)vx; sprite[p].yvel = (short)vy; sprite[p].zvel = (short)vz;
    gOldSpritePos[p][0] = sprite[p].x; gOldSpritePos[p][1] = sprite[p].y; gOldSpritePos[p][2] = sprite[p].z;
    gSpriteActor[p] = -1;
    if (gProjectileCount + 1 > 511) { fate_report_error("Too many projectiles"); return; }
    gProjectiles[++gProjectileCount] = p;
    (void)actor_hit_sound;
}
static void actor_hit_sound(int type) { (void)type; }

// the sight and pain sounds by the actor's kind of sprite (mode five tile)
static void actor_sight_sound(short a)
{
    short s = gActorSprite[a];
    int t = gActorTiles[a][5], snd = -1;
    if (t == 0x8f8 || t == 0x966) snd = 0x1f + krand() % 5;
    else if (t == 0x9b8) snd = 0x38 + krand() % 2;
    else if (t == 0xa02) snd = 0x54 + krand() % 3;
    else if (t == 0xa70) snd = 0x46 + krand() % 3;
    if (snd >= 0) play_sound(snd, sprite[s].x, sprite[s].y, 4);
}
static void actor_pain_sound(short a)
{
    short s = gActorSprite[a];
    int t = gActorTiles[a][0], snd = -1;
    if (t == 0x966) snd = 0x24 + krand() % 4;
    else if (t == 0x9b8) snd = 0x3a + krand() % 2;
    else if (t == 0xa02) snd = 0x57 + krand() % 2;
    else if (t == 0xa70) snd = 0x49 + krand() % 2;
    if (snd >= 0) play_sound(snd, sprite[s].x, sprite[s].y, 0);
}

// update_actor_common: recovery from a hit, death, the player's punch at close range
static void update_actor_common(short a)
{
    short s = gActorSprite[a];
    spritetype *sp = &sprite[s];
    if (gActorKind[a] == 3) return;
    if (gActorRecovery[a] && gAdvanceClock) {
        if (++gActorRecovery[a] > 6) { gActorRecovery[a] = 0; gActorKind[a] = 0; }
    }
    if (gActorHealth[a] <= 0) {
        sp->z = sector[sp->sectnum].floorz;
        sp->cstat = 0;
        sp->xrepeat *= 2;
        gActorKind[a] = 3;
        start_sequence(s);
        { int kills, total; fate_kill_count(&kills, &total); buildprintf("fate: kill %d of %d\n", kills, total); }
        return;
    }
    if (gAlternateFireRequested) {
        int dx = sp->x - gPlayer[0].x, dy = sp->y - gPlayer[0].y;
        if (ksqrt(dx * dx + dy * dy) < 0x15e) {
            int diff = klabs((short)(getangle(dx, dy) - gPlayer[0].ang));
            if (diff > 0x400) diff = 0x7ff - diff;
            if (diff < 0x78) {
                if (INPUT_WEAPON(gInput[0].actions) & 7) { gActorKind[a] = 4; gActorHealth[a] = (short)(gActorHealth[a] - 0x12c); }
                else if ((krand() & 3) == 3 || gActorMode[a] == 2) { gActorKind[a] = 5; gActorHealth[a] = (short)(gActorHealth[a] - 0xc8); }
            }
        }
    }
    if ((gActorKind[a] == 4 || gActorKind[a] == 5) && !gActorRecovery[a]) {
        actor_pain_sound(a);
        gActorRecovery[a] = 3;
    }
}

// the player seen in the view cone (two thirds of a half turn) or acting nearby: engaged
static int actor_notices_player(short a, int *seen)
{
    short s = gActorSprite[a];
    spritetype *sp = &sprite[s];
    int visible = cansee(sp->x, sp->y, sp->z, sp->sectnum, gPlayer[0].x, gPlayer[0].y, gPlayer[0].z, gPlayer[0].sect);
    int diff = klabs((short)(getangle(gPlayer[0].x - sp->x, gPlayer[0].y - sp->y) - sp->ang));
    if (diff > 0x400) diff = 0x7ff - diff;
    *seen = visible == 1 && diff <= 0x2aa;
    if (*seen) return 1;
    if (gPlayerAction == 1 && klabs(gPlayer[0].x - sp->x) <= 0xbb8 && klabs(gPlayer[0].y - sp->y) <= 0xbb8) return 2;
    if (gPlayerAction == 2 && klabs(gPlayer[0].x - sp->x) <= 0xfa0 && klabs(gPlayer[0].y - sp->y) <= 0xfa0) return 3;
    return 0;
}

// the ranged behavior (profile one mode two 0x163f2, profile two mode two 0x15e07): from one
// of its idle stances the actor fires at the target it sees; out of sight it picks a spot
// near the target to walk to
static void update_ranged(short a, int px, int py, int pz, short psect, int tile, int profile)
{
    short s = gActorSprite[a];
    spritetype *sp = &sprite[s];
    int retarget = 0, idle1 = tile + 0x37, idle2 = tile + 0x4b, fire1 = tile + 0x3c, fire1end = tile + 0x46, fire2 = tile + 0x50, fire2end = tile + 0x5a;
    int react = tile + 0x5f, walk = tile + 0x23, visible = 0;
    if (profile == 2) { idle1 = idle2 = tile + 0x19; fire1 = tile + 0x1e; fire1end = tile + 0x28; fire2 = fire2end = -1; react = tile + 0x3b; walk = tile + 5; }
    if (gActorKind[a] == 3) return;
    if (gActorKind[a] == 4 || gActorKind[a] == 5) {
        sp->picnum = (short)react;
        gActorX[a] = sp->x; gActorY[a] = sp->y; gActorSector[a] = sp->sectnum;
        return;
    }
    // a firing strip runs five tiles a clock tick
    if (sp->picnum >= fire1 && sp->picnum <= fire1end) {
        if (!gAdvanceClock) return;
        sp->picnum = (short)(sp->picnum + 5);
        if (profile == 2 && sp->picnum == fire1end) {
            activate_sprite_at_position(s, px, py, pz, 0x200, gActorProjectile[a]);
            gActorFired[a] = 1;
        }
        if (sp->picnum > fire1end) sp->picnum = (short)idle1;
        return;
    }
    if (fire2 >= 0 && sp->picnum >= fire2 && sp->picnum <= fire2end) {
        if (!gAdvanceClock) return;
        sp->picnum = (short)(sp->picnum + 5);
        if (sp->picnum > fire2end) sp->picnum = (short)idle2;
        return;
    }
    if (gActorKind[a] == 0) {
        if (!gAdvanceClock) goto movement;
        visible = cansee(sp->x, sp->y, sp->z, sp->sectnum, px, py, pz, psect);
        if ((krand() & 0xf) == 7 && gActorFired[a] == 1) retarget = 1;
        else if (visible != 1) retarget = 1;
        else if (gActorSector[a] == -1) retarget = 1;
        if (sp->picnum == idle1 && (krand() & 0xff) < 0x50 && visible == 1) {
            sp->picnum = (short)fire1;
            if (profile == 1) { activate_sprite_at_position(s, px, py, pz, 0x200, gActorProjectile[a]); gActorFired[a] = 1; }
            gActorRecovery[a] = 1;
        } else if (profile == 1 && sp->picnum == idle2 && (krand() & 0xff) < 0x50 && visible == 1) {
            sp->picnum = (short)fire2;
            activate_sprite_at_position(s, px, py, pz, 0x200, gActorProjectile[a]);
            gActorRecovery[a] = 1; gActorFired[a] = 1;
        }
    } else {
        // on the way: is the spot still in view of the target and standing room?
        int fz = sector[gActorSector[a] < 0 ? sp->sectnum : gActorSector[a]].floorz - 0xbb8;
        if (gActorSector[a] >= 0 && cansee(gActorX[a], gActorY[a], fz, gActorSector[a], px, py, pz, psect) == 1) {
            int cz, ch, flz, fh;
            short saved = sp->cstat;
            sp->cstat &= ~1;
            getzrange(gActorX[a], gActorY[a], fz, gActorSector[a], &cz, &ch, &flz, &fh, sp->xrepeat << (profile == 1 ? 2 : 1), 0);
            sp->cstat = saved;
            if ((unsigned)fh < 0xc000 || (profile == 2 && (fh & 0x3fff) == s)) retarget = 0; else retarget = 1;
        } else retarget = 1;
    }
    if (retarget) {
        int tries;
        for (tries = 0; tries <= 1; tries++) {
            int ox = ((krand() * 2) >> 3) & 0xf880, oy = ((krand() * 2) >> (profile == 1 ? 4 : 3)) & 0xf880, cx, cy;
            short cs = -1;
            if (!(short)ox && !(short)oy) continue;
            if (profile == 1) { cx = px + (short)ox; cy = py + (short)oy; }
            else { cx = sp->x + (short)ox; cy = sp->y + (short)oy; }
            updatesector(cx, cy, &cs);
            if (cs < 0 || (sector[cs].hitag & 0x8000)) continue;
            if (profile == 1) {
                if (cansee(cx, cy, sector[cs].floorz - 0xbb8, cs, px, py, pz, psect) != 1) continue;
            } else {
                int dnow = ksqrt((sp->x - gPlayer[0].x) * (sp->x - gPlayer[0].x) + (sp->y - gPlayer[0].y) * (sp->y - gPlayer[0].y));
                int dnew = ksqrt((cx - gPlayer[0].x) * (cx - gPlayer[0].x) + (cy - gPlayer[0].y) * (cy - gPlayer[0].y));
                if (dnew > dnow) continue;
            }
            gActorFired[a] = 0;
            gActorX[a] = cx; gActorY[a] = cy; gActorSector[a] = cs;
            break;
        }
    }
movement:
    if (gActorSector[a] != -1 && gActorKind[a] != 4 && gActorKind[a] != 5) {
        move_actor(a, gActorX[a], gActorY[a], gActorSector[a], px, py);
        if (gActorKind[a] == 1) sp->picnum = (short)walk;
    }
    if (gActorRecovery[a]) return;
    if (gActorKind[a] == 0) {
        if (sp->picnum == idle1 || sp->picnum == idle2) return;
        sp->picnum = (short)((profile == 1 && (krand() & 0xff) > 0x7f) ? idle1 : (profile == 1 ? idle2 : idle1));
        sp->z = sector[sp->sectnum].floorz - tilesizy[sp->picnum] * sp->yrepeat * 2;
    } else if (gActorKind[a] == 1)
        sp->picnum = (short)walk;
    else if (sp->picnum != (profile == 1 ? idle2 : tile)) {
        sp->picnum = (short)(profile == 1 ? tile : tile);
        gActorRecovery[a] = 1;
        sp->z = sector[sp->sectnum].floorz - tilesizy[sp->picnum] * sp->yrepeat * 2;
    }
}

// the patrol (modes three and six) and the post (modes four and five): until the player is
// noticed, then the ranged or the close behavior for as long as he stays in sight
static void update_watcher(short a, int tile, int profile, int mode)
{
    short s = gActorSprite[a];
    spritetype *sp = &sprite[s];
    int seen, notice, engagedspeed = profile == 1 ? 0x10 : 8;
    int reactoff = (profile == 1 && (mode == 5 || mode == 6)) ? 0x40 : (profile == 2 && mode == 4) ? 0x2d : (profile == 2 && mode == 3) ? 0x3b : 0x5f;
    if (gActorEngaged[a] == 1) {
        gActorSpeed[a] = (unsigned char)engagedspeed;
        if (profile == 1 && (mode == 5 || mode == 6)) update_ranged(a, gPlayer[0].x, gPlayer[0].y, gPlayer[0].z, gPlayer[0].sect, gActorTiles[a][mode == 5 ? 5 : 1], 1);
        else update_ranged(a, gPlayer[0].x, gPlayer[0].y, gPlayer[0].z, gPlayer[0].sect, gActorTiles[a][2], profile);
        if (cansee(sp->x, sp->y, sp->z, sp->sectnum, gPlayer[0].x, gPlayer[0].y, gPlayer[0].z, gPlayer[0].sect) == 1) gActorSeen[a] = 30;
        else if (gAdvanceClock) gActorSeen[a]--;
        if (gActorSeen[a] == 0 || gActorSeen[a] > 200) gActorEngaged[a] = 0;
        return;
    }
    gActorSpeed[a] = (unsigned char)(profile == 1 ? 6 : 8);
    if (gActorKind[a] == 3) return;
    if (gActorKind[a] == 4 || gActorKind[a] == 5)
        sp->picnum = (short)(tile + reactoff);
    else {
        sp->picnum = (short)(gActorKind[a] ? tile + 5 : tile);
        if (mode == 3 || mode == 6) {
            // along the waypoints
            int guard = 0;
            for (;;) {
                int wx = WAYPOINTS[gActorNextWp[a] * 2];
                if (wx != -1 || ++guard > 2) break;
                gActorNextWp[a] = gActorFirstWp[a];
            }
            gActorX[a] = WAYPOINTS[gActorNextWp[a] * 2]; gActorY[a] = WAYPOINTS[gActorNextWp[a] * 2 + 1];
            gActorSector[a] = -1;
            updatesector(gActorX[a], gActorY[a], &gActorSector[a]);
            if (gActorSector[a] != -1 && gActorKind[a] != 4) {
                move_actor(a, gActorX[a], gActorY[a], gActorSector[a], 0, 0);
                if (gActorKind[a] == 0) gActorNextWp[a]++;
            }
        } else {
            // to the post, then facing the post's look-at point
            gActorX[a] = gActorDest[a][0]; gActorY[a] = gActorDest[a][1];
            gActorSector[a] = -1;
            updatesector(gActorX[a], gActorY[a], &gActorSector[a]);
            if (gActorSector[a] != -1 && gActorKind[a] != 4)
                move_actor(a, gActorX[a], gActorY[a], gActorSector[a], gActorDest[a][2], gActorDest[a][3]);
        }
    }
    notice = actor_notices_player(a, &seen);
    if (!notice) return;
    gActorEngaged[a] = 1; gActorSeen[a] = 30;
    actor_sight_sound(a);
    if (profile == 1 && (mode == 5 || mode == 6)) {
        gActorKind[a] = 0;
        if (notice >= 2 && mode == 5) gActorSector[a] = -1;
    } else {
        gActorX[a] = sp->x; gActorY[a] = sp->y; gActorSector[a] = sp->sectnum;
        gActorFired[a] = 0;
        gActorKind[a] = 2;
    }
}

// dispatch_actor_update (0x14610): a mode change resets the actor, then its behavior runs
static void update_actor(short a)
{
    short s = gActorSprite[a];
    int mode = gActorMode[a], profile = gActorProfile[a];
    if (gActorKind[a] == 3 || s < 0) return;
    if (mode != gActorPrevMode[a]) {
        if (gDeferModeChange) mode = gActorPrevMode[a];
        else {
            gActorPrevMode[a] = (unsigned char)mode;
            gActorKind[a] = 2;
            gActorEngaged[a] = gActorFired[a] = gActorRecovery[a] = 0;
            if (mode) {
                gActorX[a] = sprite[s].x; gActorY[a] = sprite[s].y; gActorSector[a] = sprite[s].sectnum;
                sprite[s].picnum = gActorTiles[a][mode];
            }
        }
    }
    if (profile < 1 || profile > 2 || !mode) return;
    update_actor_common(a);
    if (gActorKind[a] == 3) return;
    switch (mode) {
    case 2: update_ranged(a, gPlayer[0].x, gPlayer[0].y, gPlayer[0].z, gPlayer[0].sect, gActorTiles[a][2], profile); break;
    case 3: case 4: case 5: case 6: update_watcher(a, gActorTiles[a][mode], profile, mode); break;
    default: break;   // mode one (the melee brute) is not on the demo's boards
    }
}

// update_board_actors_and_script (0x1e7b0): the actors of the board, then its script
void update_level_script(void);
void update_board_actors_and_script(void)
{
    int k;
    static int steps;
    int dump = getenv("FATE_DEBUG") && (++steps % 100) == 0;
    gActionClock = 0;
    for (k = 0; k <= 500; k++) {
        if (gActorEnabled[k] == -1 || gActorBoard[k] != gCurrentLevel || gActorSprite[k] < 0) continue;
        update_actor((short)k);
        if (dump) {
            short s = gActorSprite[k];
            buildprintf("fate: step %d actor %d kind %d mode %d engaged %d at %d,%d sect %d tile %d hp %d\n", steps, k, gActorKind[k], gActorMode[k],
                        gActorEngaged[k], sprite[s].x, sprite[s].y, sprite[s].sectnum, sprite[s].picnum, gActorHealth[k]);
        }
    }
    (void)gActorTarget;
    update_level_script();
}

// the board scripts: START's hook (start_hook.c), POWER2's four scripted actors; the rest
// of the demo's boards have none
static short startDone, startPrev, startGuard;   // the START hook's state (a saved game keeps it)
static short p2Step[4];                         // POWER2's four scripted actors
void update_level_script(void)
{
    const short *p2Actors = (const short *)(fdata_level_script_defaults + FDATA_LEVEL_SCRIPT_DEFAULTS_BOARD_FIVE_ACTORS);
    const int *p2Dest = (const int *)(fdata_level_script_defaults + FDATA_LEVEL_SCRIPT_DEFAULTS_BOARD_FIVE_DESTINATIONS);
    static const short startSectors[16] = { 87, 76, 75, 74, 72, 86, 80, 79, 78, 77, 56, 57, 58, 59, 60, 159 };
    int i;
    if (gCurrentLevel == 5) {
        if (p2Step[0] == 0 && (gPlayer[0].sect == 0xec || gPlayer[0].sect == 0xed || gPlayer[0].sect == 0xee)) {
            for (i = 0; i < 4; i++) p2Step[i] = 1;
            play_sound(0x8e, 0, 0, 0);
        }
        for (i = 0; i < 4; i++) {
            short a = p2Actors[i], s = gActorSprite[a], trig = gSwitchSprite[1 + i];
            if (a < 0 || a > 500 || s < 0 || gActorKind[a] == 3) continue;
            if (p2Step[i] == 1) {
                if (trig >= 0) { sprite[trig].lotag = 0x4400; start_sequence(trig); }
                p2Step[i] = 2;
            } else if (p2Step[i] >= 2 && p2Step[i] <= 7) {
                if (gAdvanceClock) p2Step[i]++;
            } else if (p2Step[i] == 8) {
                short ds = -1;
                sprite[s].picnum = 0x91b;
                sprite[s].lotag |= 0x65;
                updatesector(p2Dest[i * 2], p2Dest[i * 2 + 1], &ds);
                move_actor(a, p2Dest[i * 2], p2Dest[i * 2 + 1], ds, gPlayer[0].x, gPlayer[0].y);
                if (gActorKind[a] == 0) { gActorMode[a] = 2; p2Step[i] = 9; }
            }
        }
    }
    if (gCurrentLevel == 7) {
        short cur = 0;
        if (!startGuard) for (i = 0; i < 16; i++) sector[startSectors[i]].lotag = 0;
        for (i = headspritesect[150]; i >= 0; i = nextspritesect[i]) cur = 1;
        if (startPrev != cur) {
            startPrev = cur;
            play_sound(156, 0, 0, 0);
            for (i = 0; i < 16; i++) {
                sector[startSectors[i]].lotag = 6;
                activate_sector(startSectors[i]);
                sector[startSectors[i]].lotag = 0;
            }
        }
        if (!startDone)
            for (i = 1; i <= gSpriteEventCount; i++) {
                short s = gSpriteEvents[i].sprite;
                unsigned short e = gSpriteEvents[i].encoded;
                if (e < 32768 && (unsigned short)(e - 16384) == 93 && sprite[s].picnum == 527) {
                    remove_sprite(s);
                    startDone = 1;
                    wall[761].picnum = 1673;
                }
            }
    }
}

// The saved game (fsave.c, 2026-12-07): this file's state, written or read by io in this order
void factor_state(fate_io_t io)
{
#define S(v) io(&(v), sizeof(v))
    S(gActorKind); S(gActorEnabled); S(gActorBoard); S(gActorSprite); S(gActorHealth);
    S(gActorProfile); S(gActorMode); S(gActorPrevMode); S(gActorProjectile); S(gActorSpeed);
    S(gActorTiles); S(gActorLotag); S(gActorFirstWp); S(gActorNextWp); S(gActorZoff); S(gActorDest);
    S(gSavedX); S(gSavedY); S(gSavedZ); S(gActorX); S(gActorY); S(gActorSector);
    S(gActorEngaged); S(gActorFired); S(gActorRecovery); S(gActorSeen); S(gActorAction);
    S(gActorLastClock); S(gActorFrameCounter); S(gRouteCache); S(gAvoidOffset); S(gAvoidSteps); S(gBlockedSteps);
    S(gActorsInitialized); S(gDeferModeChange); S(gActionClock); S(gActorTarget); S(gRouteSectors); S(gNavBoard);
    S(startDone); S(startPrev); S(startGuard); S(p2Step);
#undef S
}

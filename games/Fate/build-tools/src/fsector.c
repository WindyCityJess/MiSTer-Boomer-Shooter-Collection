// Fate on the MiSTer: the sectors. Doors and lifts (activate_sector 0x28710: lotag 6/7/8
// ceilings and floors, 16 and 0xa1..0xa3 sliding walls, 0x3d..0x3f, 0x47..0x49, 0x51..0x53
// their keyed kinds), the per-step environment (board_environment_update 0x2a56e: the sector
// triggers, pulsing and scrolling sectors, rotating sprites, the lotag 12 drifting sectors,
// the lotag 14 rotating sectors), the panning sectors (0x11e5e), the teleport terminals
// (0x13d9f), the hit events (0x2b369), the crushers (Fate-RE's C files and
// update_level_effects 0x40662) and Ken's sector animations. (WindyCityJess, written with AI
// assistance)

#include "fate.h"

short gLevelSectorCount[FATE_MAXBOARDS];
short gLevelSectorIds[FATE_MAXBOARDS][32], gLevelSectorActive[FATE_MAXBOARDS][32];
int gLevelSectorX[FATE_MAXBOARDS][32], gLevelSectorY[FATE_MAXBOARDS][32];
short gPanSectors[64], gPanSectorCount;
short gDestinationLevel = -1, gDestinationEntry;
int gDestinationX, gDestinationY;
short gSpecialSector;

// the per-board lists of the loader (board_setup): pulsing (lotag 10), wall-scrolling (11),
// drifting (12), rotating (14) sectors, the floor-scrolling ones (4), the scrolling walls
// (wall lotag 1) and the spinning sprites (sprite lotag 3)
short gPulseSectors[32], gPulseCount;           // board_state_1ccac / 7dece
short gScrollSectors[32], gScrollCount;         // board_state_1cc8c / 7dec4
short gFloorScrollSectors[32], gFloorScrollCount; // board_state_1d08c / 7dec2
short gScrollWalls[64], gScrollWallCount;       // board_state_1ceec / 7decc
short gSpinSprites[64], gSpinCount;             // board_state_1cf6c / 7deca
short gDriftSectors[16], gDriftCount;           // board_state_1d10c / 7dec6
short gDriftDx[16], gDriftDy[16];               // board_state_1cc4c / 1cc6c
int gDriftMinX[16], gDriftMinY[16], gDriftMaxX[16], gDriftMaxY[16]; // 1ce2c 1ceac 1cdec 1ce6c
int gDriftBaseZ[16];                            // board_state_1cd2c
short gRotateSectors[16], gRotateCount;         // board_state_1bab4 / 7dec0 (encounter_actor_field)
int gRotateCX[16], gRotateCY[16];               // board_state_1baa4 / 1ba94
short gRotateAng[16];                           // board_state_1cc44
int gRotateWallX[16][16], gRotateWallY[16][16]; // board_state_1c2fc / 1c1fc

// Ken's sector animations (animation.c, advance_animation.c of Fate-RE) with interpolation
#define MAXANIMATES 512
static int animatecnt;
static int *animateptr[MAXANIMATES];
static int animategoal[MAXANIMATES], animatevel[MAXANIMATES], animateacc[MAXANIMATES];
#define MAXINTERPOLATIONS 1024
static int numinterpolations;
static int *curipos[MAXINTERPOLATIONS];
static int oldipos[MAXINTERPOLATIONS], bakipos[MAXINTERPOLATIONS];

void setinterpolation(int *p)
{
    int i;
    if (numinterpolations >= MAXINTERPOLATIONS) return;
    for (i = numinterpolations - 1; i >= 0; i--) if (curipos[i] == p) return;
    curipos[numinterpolations] = p;
    oldipos[numinterpolations] = *p;
    numinterpolations++;
}
void stopinterpolation(int *p)
{
    int i;
    for (i = numinterpolations - 1; i >= 0; i--)
        if (curipos[i] == p) {
            numinterpolations--;
            oldipos[i] = oldipos[numinterpolations];
            bakipos[i] = bakipos[numinterpolations];
            curipos[i] = curipos[numinterpolations];
        }
}
void updateinterpolations(void) { int i; for (i = numinterpolations - 1; i >= 0; i--) oldipos[i] = *curipos[i]; }
void dointerpolations(int smoothratio)
{
    int i, j = 0, odelta, ndelta = 0;
    for (i = numinterpolations - 1; i >= 0; i--) {
        bakipos[i] = *curipos[i];
        odelta = ndelta; ndelta = *curipos[i] - oldipos[i];
        if (odelta != ndelta) j = mulscale16(ndelta, smoothratio);
        *curipos[i] = oldipos[i] + j;
    }
}
void restoreinterpolations(void) { int i; for (i = numinterpolations - 1; i >= 0; i--) *curipos[i] = bakipos[i]; }
void clearinterpolations(void) { numinterpolations = 0; animatecnt = 0; }

int find_sector_animation(int *p)
{
    int i;
    for (i = animatecnt - 1; i >= 0; i--) if (p == animateptr[i]) return i;
    return -1;
}
int set_sector_animation(int *p, int goal, int vel, int acc)
{
    int i, j = animatecnt;
    if (animatecnt >= MAXANIMATES) return -1;
    for (i = animatecnt - 1; i >= 0; i--) if (p == animateptr[i]) { j = i; break; }
    setinterpolation(p);
    animateptr[j] = p; animategoal[j] = goal; animatevel[j] = vel; animateacc[j] = acc;
    if (j == animatecnt) animatecnt++;
    return j;
}
void update_board_animations(void)
{
    int i, j;
    for (i = animatecnt - 1; i >= 0; i--) {
        j = *animateptr[i];
        if (j < animategoal[i]) j = min(j + animatevel[i] * gTicksPerStep, animategoal[i]);
        else j = max(j - animatevel[i] * gTicksPerStep, animategoal[i]);
        animatevel[i] += animateacc[i];
        *animateptr[i] = j;
        if (j == animategoal[i]) {
            animatecnt--;
            if (i != animatecnt) {
                stopinterpolation(animateptr[i]);
                animateptr[i] = animateptr[animatecnt];
                animategoal[i] = animategoal[animatecnt];
                animatevel[i] = animatevel[animatecnt];
                animateacc[i] = animateacc[animatecnt];
            }
        }
    }
}

// ---- the crushers (lotag 100..114 sectors): one bank per board ----
typedef struct {
    short sector;
    int ceiling_z, floor_z, from_ceiling_z, last_z;
    unsigned char visibility;
    signed char shade, base_shade;
    int active, direction, shade_step, speed, accel, cx, cy, automatic, repeat, pending;
} crushentry_t;
typedef struct { int enabled, count; crushentry_t entries[16]; } crushbank_t;
static crushbank_t gCrushBanks[FATE_MAXBOARDS];
static int gCrushSilent;

int is_crush_sector(short sect)
{
    unsigned short tag;
    if (sect < 0 || sect >= numsectors) return 0;
    tag = (unsigned short)sector[sect].lotag;
    return tag >= 100 && tag <= 114;
}
static int find_crush_sector(short level, short sect)
{
    int i;
    for (i = 0; i < gCrushBanks[level].count; i++)
        if (gCrushBanks[level].entries[i].sector == sect) return i;
    return -1;
}
void init_crush_bank(short level)
{
    crushbank_t *bank = &gCrushBanks[level];
    int s;
    if (bank->enabled == 1) return;
    memset(bank, 0, sizeof *bank);
    for (s = 0; s < numsectors; s++) {
        crushentry_t *e;
        int w, x = 0, y = 0, count, divisor;
        if (bank->count == 16) { fate_report_error("Too many crushers"); return; }
        if (!is_crush_sector((short)s)) continue;
        if (sector[s].floorshade > 32) sector[s].floorshade = 32;
        else if (sector[s].floorshade < -32) sector[s].floorshade = -32;
        e = &bank->entries[bank->count];
        e->sector = (short)s;
        e->ceiling_z = e->from_ceiling_z = e->last_z = sector[s].ceilingz;
        e->floor_z = sector[s].floorz;
        e->visibility = sector[s].visibility;
        e->shade = e->base_shade = sector[s].floorshade;
        divisor = klabs(32 - e->shade); if (!divisor) divisor = 1;
        e->shade_step = (e->floor_z - e->from_ceiling_z) / divisor;
        switch (sector[s].lotag) {
        case 100: e->speed = e->accel = 1; break;
        case 101: e->speed = e->accel = 4; break;
        case 102: e->speed = e->accel = 12; break;
        case 103: e->speed = e->accel = 32; break;
        case 104: e->speed = e->accel = 128; break;
        case 105: e->speed = e->accel = 1; e->automatic = e->repeat = 1; break;
        case 106: e->speed = e->accel = 6; e->automatic = e->repeat = 1; break;
        case 107: e->speed = e->accel = 32; e->automatic = e->repeat = 1; break;
        case 108: e->speed = e->accel = 64; e->automatic = e->repeat = 1; break;
        case 109: e->speed = e->accel = 160; e->automatic = e->repeat = 1; break;
        case 110: e->speed = e->accel = 1; e->automatic = 1; break;
        case 111: e->speed = e->accel = 6; e->automatic = 1; break;
        case 112: e->speed = e->accel = 32; e->automatic = 1; break;
        case 113: e->speed = e->accel = 64; e->automatic = 1; break;
        case 114: e->speed = e->accel = 160; e->automatic = 1; break;
        }
        for (w = sector[s].wallptr; w < sector[s].wallptr + sector[s].wallnum; w++) { x += wall[w].x; y += wall[w].y; }
        count = sector[s].wallnum;
        if (count) { x /= count; y /= count; }
        e->cx = x; e->cy = y;
        bank->count++;
    }
    bank->enabled = 1;
}
static void play_crusher_sound(crushentry_t *e)
{
    if (klabs(gPlayer[0].x - e->cx) + klabs(gPlayer[0].y - e->cy) < 0x21e2)
        play_sound(4, e->cx, e->cy, 0);
}
static void activate_crush_sector(short level, short sect)
{
    crushbank_t *bank = &gCrushBanks[level];
    crushentry_t *e;
    int slot, goal, anim;
    if (!bank->enabled || sect < 0 || sect >= numsectors) return;
    slot = find_crush_sector(level, sect);
    if (slot < 0) return;
    e = &bank->entries[slot];
    anim = find_sector_animation(&sector[sect].ceilingz);
    if (anim >= 0) {
        if (animategoal[anim] == sector[sect].floorz - 1024) animategoal[anim] = e->from_ceiling_z;
        else animategoal[anim] = sector[sect].floorz - 1024;
        animatevel[anim] = 0;
        play_crusher_sound(e);
        e->active = 1;
    } else {
        goal = e->floor_z - 1024;
        if (goal == e->ceiling_z) { goal = e->from_ceiling_z; e->direction = 1; }
        else e->direction = 2;
        anim = set_sector_animation(&sector[sect].ceilingz, goal, e->speed, e->accel);
        if (anim >= 0) {
            e->active = 1;
            if (!gCrushSilent) play_crusher_sound(e);
        }
    }
}
void activate_initial_crushers(short level)
{
    crushbank_t *bank = &gCrushBanks[level];
    int i;
    if (!bank->enabled) return;
    for (i = 0; i < bank->count; i++)
        if (bank->entries[i].automatic == 1 && bank->entries[i].repeat == 1) {
            gCrushSilent = 1;
            activate_crush_sector(level, bank->entries[i].sector);
        }
    gCrushSilent = 0;
}
void trigger_tagged_crushers(short level, short sect)
{
    int slot = find_crush_sector(level, sect);
    crushentry_t *e;
    if (slot < 0 || !gCrushBanks[level].enabled) return;
    e = &gCrushBanks[level].entries[slot];
    if (e->active != 1) { activate_crush_sector(level, sect); return; }
    if (e->pending == 1) { e->pending = 0; return; }
    e->pending = 1;
    activate_crush_sector(level, sect);
}
void trigger_crusher_on_entry(short level, short sect)
{
    int slot = find_crush_sector(level, sect);
    if (slot < 0 || !gCrushBanks[level].enabled) return;
    if (gCrushBanks[level].entries[slot].active != 1) activate_crush_sector(level, sect);
}
static void check_crushed_player(crushentry_t *e, short sect)
{
    fateplayer_t *pl = &gPlayer[0];
    if (pl->sect != sect) return;
    if (sector[sect].floorz - 0x4000 >= sector[sect].ceilingz) return;
    if (pl->horiz > 100) pl->horiz = 100;
    pl->horiz -= (e->speed >> 1) + 8;
    if (pl->horiz < 0) pl->horiz = 0;
    adjust_status_value(-(short)(e->speed << 4));
}
static void flatten_sprite(short s)
{
    spritetype *sp = &sprite[s];
    sectortype *sc = &sector[sp->sectnum];
    int height = tilesizy[sp->picnum] * sp->yrepeat * 2;
    if (!(sp->cstat & 128)) {
        if (sp->z != sc->floorz) {
            sp->z = (sc->floorz + sc->ceilingz) >> 1;
            if (sp->z < sc->floorz) sp->z = sc->floorz;
        }
    } else if (sc->floorz - 0xc00 <= sp->z) {
        sp->z = (sc->floorz + sc->ceilingz) >> 1;
        if (sp->z < sc->floorz) sp->z = sc->floorz - height;
    }
}
static void crush_sprite(short s)
{
    spritetype *sp = &sprite[s];
    short a = gSpriteActor[s];
    if (a != -1) {
        gActorHealth[a] = 0;
        sp->z = sector[sp->sectnum].floorz;
        sp->clipdist *= 2;
        gActorKind[a] = 3;
        sp->cstat = 0;
        start_sequence(s);
        return;
    }
    if (s == gPlayer[0].spr) { adjust_status_value(0x32); return; }
    if (gButtonLatchDisabled == sp->picnum) { gButtonLatchDisabled = 0; gMapMode = 0; return; }
    if ((sp->lotag & 0xff00) >> 8) { start_sequence(s); return; }
    flatten_sprite(s);
}
static void check_crushed_sprites(crushentry_t *e, short sect)
{
    short s, next;
    (void)e;
    for (s = headspritesect[sect]; s >= 0; s = next) {
        next = nextspritesect[s];
        if (s == gPlayer[0].spr) continue;
        if (sector[sect].floorz - tilesizy[sprite[s].picnum] * sprite[s].yrepeat * 2 < sector[sect].ceilingz)
            crush_sprite(s);
    }
}
void update_level_effects(short level)
{
    crushbank_t *bank = &gCrushBanks[level];
    int i;
    if (!bank->enabled) return;
    for (i = 0; i < bank->count; i++) {
        crushentry_t *e = &bank->entries[i];
        short sect = e->sector;
        if (e->active != 1) continue;
        e->ceiling_z = sector[sect].ceilingz;
        if (e->ceiling_z > e->from_ceiling_z && e->floor_z - 0x400 != e->ceiling_z) {
            if (klabs(e->ceiling_z - e->last_z) >= e->shade_step) {
                if (e->last_z > e->ceiling_z) { e->shade--; if (e->shade < e->base_shade) e->shade = e->base_shade; }
                else { e->shade++; if (e->shade > 32) e->shade = 32; }
                e->last_z = e->ceiling_z;
            }
            sector[sect].floorshade = e->shade;
            if (e->direction == 2) { check_crushed_player(e, sect); check_crushed_sprites(e, sect); }
        }
        if (find_sector_animation(&sector[sect].ceilingz) < 0) {
            e->active = 0;
            if (e->direction == 2) {
                check_crushed_player(e, sect); check_crushed_sprites(e, sect);
                e->ceiling_z = e->floor_z - 0x400;
            }
            e->direction = 0;
            play_crusher_sound(e);
            if (e->automatic == 1 && e->repeat == 1) e->pending = 1;
            else if (e->automatic == 1 && e->repeat == 0 && e->floor_z - 0x400 == e->ceiling_z) e->pending = 1;
        }
    }
    for (i = 0; i < bank->count; i++)
        if (bank->entries[i].pending == 1) {
            activate_crush_sector(level, bank->entries[i].sector);
            bank->entries[i].pending = 0;
        }
}

// ---- activate_sector: doors ----
static int sector_message(int lotag, int hitag)
{
    (void)lotag; (void)hitag;
    return 0;
}
void activate_sector(short sect)
{
    int lotag = sector[sect].lotag, hitag = sector[sect].hitag & 0xff, i, n = -1, sound, cx, cy, anim, goal, pos[2];
    short start, end;
    short lvl = gCurrentLevel;

    for (i = 1; i <= gLevelSectorCount[lvl]; i++)
        if (gLevelSectorIds[lvl][i] == sect) { n = i; break; }
    if (n < 0) return;
    start = sector[sect].wallptr; end = start + sector[sect].wallnum;
    cx = gLevelSectorX[lvl][n]; cy = gLevelSectorY[lvl][n];
    pos[0] = cx; pos[1] = cy;

    // the door sound: open or close, the first six boards have their own pair
    {
        int opening = gLevelSectorActive[lvl][n] == 0;
        if (lotag == 6 || lotag == 7 || lotag == 8 || lotag == 16 || (lotag >= 0x3d && lotag <= 0x3f) || (lotag >= 0x47 && lotag <= 0x49) ||
            (lotag >= 0x51 && lotag <= 0x53) || (lotag >= 0xa1 && lotag <= 0xa3)) {
            if (lvl > 5) sound = opening ? 0x75 : 0x76; else sound = opening ? 0x73 : 0x74;
            if (lotag == 0x3d || lotag == 0x47 || lotag == 0x51 || lotag == 0xa1) {
                if (!gLeftIcon) { select_item(0xf); goto locked; }
            } else if (lotag == 0x3e || lotag == 0x48 || lotag == 0x52 || lotag == 0xa2) {
                if (!gMiddleIcon) { select_item(0x10); goto locked; }
            } else if (lotag == 0x3f || lotag == 0x49 || lotag == 0x53 || lotag == 0xa3) {
                if (!gRightIcon) { select_item(lvl == 7 ? 0x18 : 0x11); goto locked; }
            } else if ((lotag == 6 || lotag == 7 || lotag == 8 || lotag == 16) && hitag == 2)
                goto nosound;
            play_sound(sound, cx, cy, 2);
        }
    }
nosound:
    // the ceiling: lotag 6 and 8, the keyed 0x3d..0x3f and 0x51..0x53
    if (lotag == 6 || lotag == 8 || (lotag == 0x3d && gLeftIcon) || (lotag == 0x3e && gMiddleIcon) || (lotag == 0x3f && gRightIcon) ||
        (lotag == 0x51 && gLeftIcon) || (lotag == 0x52 && gMiddleIcon) || (lotag == 0x53 && gRightIcon)) {
        gLevelSectorActive[lvl][n] ^= 1;
        anim = find_sector_animation(&sector[sect].ceilingz);
        if (anim >= 0) {
            int target = (lotag == 8 || lotag >= 0x51) ? (sector[sect].ceilingz + sector[sect].floorz) >> 1 : sector[sect].floorz;
            if (target == animategoal[anim])
                target = sector[nextsectorneighborz(sect, sector[sect].floorz, -1, -1)].ceilingz;
            animategoal[anim] = target;
            animatevel[anim] = 0;
        } else {
            if (sector[sect].ceilingz == sector[sect].floorz)
                goal = sector[nextsectorneighborz(sect, sector[sect].floorz, -1, -1)].ceilingz;
            else if (lotag == 8 || lotag >= 0x51) goal = (sector[sect].ceilingz + sector[sect].floorz) >> 1;
            else goal = sector[sect].floorz;
            if (set_sector_animation(&sector[sect].ceilingz, goal, 0x30, 0x30) >= 0)
                play_positioned_sound(0x504, (krand() & 0xff) + 0xf80, 0x100, pos, 0);
        }
    }
    // the floor: lotag 7 and 8, the keyed 0x47..0x49 and 0x51..0x53
    if (lotag == 7 || lotag == 8 || (lotag == 0x47 && gLeftIcon) || (lotag == 0x48 && gMiddleIcon) || (lotag == 0x49 && gRightIcon) ||
        (lotag == 0x51 && gLeftIcon) || (lotag == 0x52 && gMiddleIcon) || (lotag == 0x53 && gRightIcon)) {
        if (lotag == 7 || (lotag >= 0x47 && lotag <= 0x49)) gLevelSectorActive[lvl][n] ^= 1;
        anim = find_sector_animation(&sector[sect].floorz);
        if (anim >= 0) {
            int target = (lotag == 8 || lotag >= 0x51) ? (sector[sect].ceilingz + sector[sect].floorz) >> 1 : sector[sect].ceilingz;
            if (target == animategoal[anim])
                target = sector[nextsectorneighborz(sect, sector[sect].ceilingz, 1, 1)].floorz;
            animategoal[anim] = target;
            animatevel[anim] = 0;
        } else {
            if (sector[sect].floorz == sector[sect].ceilingz)
                goal = sector[nextsectorneighborz(sect, sector[sect].ceilingz, 1, 1)].floorz;
            else if (lotag == 8 || lotag >= 0x51) goal = (sector[sect].ceilingz + sector[sect].floorz) >> 1;
            else goal = sector[sect].ceilingz;
            if (set_sector_animation(&sector[sect].floorz, goal, 0x30, 0x30) >= 0)
                play_positioned_sound(0x504, (krand() & 0xff) + 0xf80, 0x100, pos, 0);
        }
    }
    // the sliding walls: lotag 16 and the keyed 0xa1..0xa3: the two walls of lotag 6 (or the
    // key's 0x3d..0x3f) slide with their neighbours to the sector's center and back
    if (lotag == 16 || (lotag == 0xa1 && gLeftIcon) || (lotag == 0xa2 && gMiddleIcon) || (lotag == 0xa3 && gRightIcon)) {
        short doorwall[2] = { -1, -1 };
        int w, k;
        gLevelSectorActive[lvl][n] &= ~1;
        for (w = start; w < end; w++) {
            int wl = wall[w].lotag;
            if (wl == 6 || (wl == 0x3d && gLeftIcon) || (wl == 0x3e && gMiddleIcon) || (wl == 0x3f && gRightIcon)) {
                if (doorwall[0] == -1) doorwall[0] = (short)w; else doorwall[1] = (short)w;
            }
        }
        for (k = 0; k < 2; k++) {
            int dw = doorwall[k], prev, dx, dy, nw, nnw;
            if (dw < 0) continue;
            nw = wall[dw].point2; nnw = wall[nw].point2;
            prev = dw - 1; if (prev < start) prev = end - 1;
            if ((wall[dw].x + wall[nw].x) >> 1 == cx && (wall[dw].y + wall[nw].y) >> 1 == cy) {
                // closed: open toward the previous wall's direction
                gLevelSectorActive[lvl][n] |= 1;
                dx = wall[prev].x - wall[dw].x; dy = wall[prev].y - wall[dw].y;
                if (dx) {
                    int d = wall[nnw].x - wall[wall[nnw].point2].x;
                    (void)d;
                    set_sector_animation(&wall[dw].x, wall[dw].x + dx, 0x30, 0);
                    set_sector_animation(&wall[prev].x, wall[prev].x + dx, 0x30, 0);
                    set_sector_animation(&wall[nw].x, wall[nw].x + dx, 0x30, 0);
                    set_sector_animation(&wall[nnw].x, wall[nnw].x + dx, 0x30, 0);
                } else if (dy) {
                    set_sector_animation(&wall[dw].y, wall[dw].y + dy, 0x30, 0);
                    set_sector_animation(&wall[prev].y, wall[prev].y + dy, 0x30, 0);
                    set_sector_animation(&wall[nw].y, wall[nw].y + dy, 0x30, 0);
                    set_sector_animation(&wall[nnw].y, wall[nnw].y + dy, 0x30, 0);
                }
            } else {
                // open: back to the center
                dx = wall[prev].x - wall[dw].x; dy = wall[prev].y - wall[dw].y;
                if (dx) {
                    set_sector_animation(&wall[dw].x, cx, 0x30, 0);
                    set_sector_animation(&wall[prev].x, cx + dx, 0x30, 0);
                    set_sector_animation(&wall[nw].x, cx, 0x30, 0);
                    set_sector_animation(&wall[nnw].x, cx + dx, 0x30, 0);
                } else if (dy) {
                    set_sector_animation(&wall[dw].y, cy, 0x30, 0);
                    set_sector_animation(&wall[prev].y, cy + dy, 0x30, 0);
                    set_sector_animation(&wall[nw].y, cy, 0x30, 0);
                    set_sector_animation(&wall[nnw].y, cy + dy, 0x30, 0);
                }
            }
        }
        play_positioned_sound(0x504, 0xfc0, 0x100, pos, 0);
        play_positioned_sound(0x504, 0x1040, 0x100, pos, 0);
    }
locked:
    (void)sector_message;
}

// register_pan_sector / update_sector_panning: lotag 18..29 scroll a plane with the clock
void register_pan_sector(short sect)
{
    if (gPanSectorCount + 1 > 63) { fate_report_error("Too many panning sectors"); return; }
    gPanSectors[++gPanSectorCount] = sect;
}
void update_sector_panning(void)
{
    int i;
    for (i = 1; i <= gPanSectorCount; i++) {
        short s = gPanSectors[i];
        int k = sector[s].lotag - 18;
        unsigned char slow = (unsigned char)((gActorClock >> 2) & 255), normal = (unsigned char)gActorClock, fast = (unsigned char)(gActorClock << 2);
        unsigned char vslow = (unsigned char)((gActorClock >> 4) & 255);
        switch (k) {
        case 0: sector[s].floorxpanning = slow; break;
        case 1: sector[s].floorxpanning = normal; break;
        case 2: sector[s].floorxpanning = fast; break;
        case 3: sector[s].floorypanning = slow; break;
        case 4: sector[s].floorypanning = normal; break;
        case 5: sector[s].floorypanning = fast; sector[s].ceilingxpanning = vslow; break;
        case 6: sector[s].ceilingxpanning = vslow; break;
        case 7: sector[s].ceilingxpanning = normal; break;
        case 8: sector[s].ceilingxpanning = fast; break;
        case 9: sector[s].ceilingypanning = vslow; break;
        case 10: sector[s].ceilingypanning = normal; break;
        case 11: sector[s].ceilingypanning = fast; break;
        default: break;
        }
    }
}

// check_teleport_terminals: a terminal of the board under the player sends him to its
// destination once nothing is flying about
typedef struct { int x, y, dx, dy, level, entry; } terminal_t;
#define TERMINALS ((const terminal_t *)(fdata_terminal_and_inventory_defaults + FDATA_TERMINAL_AND_INVENTORY_DEFAULTS_ITEM_GROUPS + 2 * 41))
void check_teleport_terminals(void)
{
    int i;
    for (i = 0; i < 5; i++) {
        const terminal_t *t = &TERMINALS[gCurrentLevel * 5 + i];
        if (t->x == -1) return;
        if (klabs(t->x - gPlayer[0].x) >= 0x100 || klabs(t->y - gPlayer[0].y) >= 0x100) continue;
        {
            int k;
            for (k = 1; k <= gProjectileCount; k++) deletesprite(gProjectiles[k]);
            gProjectileCount = 0;
        }
        if (gMovingCount + gFloatCount + gPendingEffectCount != 0) continue;
        gDestinationX = t->dx; gDestinationY = t->dy;
        gDestinationLevel = (short)t->level; gDestinationEntry = (short)t->entry;
        if (gCurrentLevel == 5 && i == 1) {
            gSpecialCaseFlag = 1;
            if (gPlayer[0].health < 100) gPlayer[0].health = 100;   // MiSTer 2026-12-15: was a plain = 100, which took a healthy player down to a tenth (the scale runs to 1000)
            gSpecialCaseCounter = 0;
        }
    }
}

// dispatch_hit_event: sectors with the hitag act (crushers trigger), tagged sprites start
void dispatch_hit_event(int hitag)
{
    int s;
    short sp, next;
    for (s = 0; s < numsectors; s++) {
        if (sector[s].hitag != hitag) continue;
        if (is_crush_sector((short)s)) trigger_tagged_crushers(gCurrentLevel, (short)s);
        else activate_sector((short)s);
    }
    for (sp = headspritestat[0]; sp >= 0; sp = next) {
        next = nextspritestat[sp];
        if ((sprite[sp].hitag & 255) == hitag) start_sequence(sp);
    }
}

// update_board_environment (0x2a56e): once per step after the players moved
static int sectors_share_portal(short a, short b)
{
    int w;
    if (sector[b].wallnum > sector[a].wallnum) {
        for (w = sector[a].wallptr; w < sector[a].wallptr + sector[a].wallnum; w++) if (wall[w].nextsector == b) return 1;
    } else
        for (w = sector[b].wallptr; w < sector[b].wallptr + sector[b].wallnum; w++) if (wall[w].nextsector == a) return 1;
    return 0;
}
static short gPrevPlayerSector[FATE_MAXPLAYERS];
void teleport_sprite(short s);
void update_board_environment(void)
{
    int p, i;
    for (p = 0; p < gNumPlayers; p++) {
        fateplayer_t *pl = &gPlayer[p];
        sectortype *sc = &sector[pl->sect];
        if (sc->lotag == 1) {           // a one-shot trigger
            dispatch_hit_event(sc->hitag & 255);
            sc->lotag = 0; sc->hitag &= ~0xff;
        }
        if (sector[pl->sect].lotag == 2 && pl->sect != gPrevPlayerSector[p])   // on entry
            dispatch_hit_event(sector[pl->sect].hitag & 255);
        if (pl->sect != gPrevPlayerSector[p] && is_crush_sector(pl->sect))
            trigger_crusher_on_entry(gCurrentLevel, pl->sect);
    }
    // pulsing sectors (lotag 10): a triangle wave of shade on both planes and the walls
    for (i = 0; i < gPulseCount; i++) {
        short s = gPulseSectors[i];
        int v = (gActorClock & 0x7f) >> 2, w;
        if (v >= 16) v = 31 - v;
        sector[s].ceilingshade = sector[s].floorshade = (signed char)v;
        for (w = sector[s].wallptr; w < sector[s].wallptr + sector[s].wallnum; w++) wall[w].shade = (signed char)v;
    }
    // lotag 10 also teleports the player who enters it (teleport_sprite of his sprite)
    for (p = 0; p < gNumPlayers; p++) {
        fateplayer_t *pl = &gPlayer[p];
        if (sector[pl->sect].lotag == 10 && pl->sect != gPrevPlayerSector[p]) {
            teleport_sprite(pl->spr);
            pl->x = sprite[pl->spr].x; pl->y = sprite[pl->spr].y; pl->z = sprite[pl->spr].z;
            pl->ang = sprite[pl->spr].ang;
            sprite[pl->spr].z += 0x2000;
            pl->sect = sprite[pl->spr].sectnum;
        }
    }
    // lotag 11: the walls' x panning scrolls
    for (i = 0; i < gScrollCount; i++) {
        short s = gScrollSectors[i];
        int w;
        for (w = sector[s].wallptr; w < sector[s].wallptr + sector[s].wallnum; w++) wall[w].xpanning = (unsigned char)((gActorClock >> 2) & 255);
    }
    // walls of lotag 1: y panning scrolls down
    for (i = 0; i < gScrollWallCount; i++) wall[gScrollWalls[i]].ypanning = (unsigned char)~gActorClock;
    // sprites of lotag 3 spin
    for (i = 0; i < gSpinCount; i++) sprite[gSpinSprites[i]].ang = (short)((sprite[gSpinSprites[i]].ang + 12) & 2047);
    // lotag 4: the floor's panning scrolls
    for (i = 0; i < gFloorScrollCount; i++) {
        short s = gFloorScrollSectors[i];
        sector[s].floorxpanning = sector[s].floorypanning = (unsigned char)((gActorClock >> 2) & 255);
    }
    // lotag 12: a drifting sector: its walls wander within the recorded bounds, its floor
    // bobs with a sine, the player standing in it is carried
    for (i = 0; i < gDriftCount; i++) {
        short s = gDriftSectors[i];
        int w, first = sector[s].wallptr;
        if (wall[first].x + gDriftDx[i] < gDriftMinX[i]) gDriftDx[i] = 16;
        if (wall[first].y + gDriftDy[i] < gDriftMinY[i]) gDriftDy[i] = 16;
        if (wall[first].x + gDriftDx[i] > gDriftMaxX[i]) gDriftDx[i] = -16;
        if (wall[first].y + gDriftDy[i] > gDriftMaxY[i]) gDriftDy[i] = -16;
        for (w = first; w < first + sector[s].wallnum; w++) dragpoint((short)w, wall[w].x + gDriftDx[i], wall[w].y + gDriftDy[i]);
        sector[s].floorz = gDriftBaseZ[i] + (sintable[(gActorClock << 4) & 2047] >> 3);
        for (p = 0; p < gNumPlayers; p++) {
            fateplayer_t *pl = &gPlayer[p];
            if (pl->sect != s) continue;
            pl->x += gDriftDx[i]; pl->y += gDriftDy[i];
            setsprite(pl->spr, pl->x, pl->y, pl->z + 0x2000);
            sprite[pl->spr].ang = pl->ang;
        }
    }
    // lotag 14: a rotating sector: its walls turn about the center
    for (i = 0; i < gRotateCount; i++) {
        short s = gRotateSectors[i];
        int w, first = sector[s].wallptr, x, y;
        gRotateAng[i] = (short)((gRotateAng[i] - 12) & 2047);
        for (w = first; w < first + sector[s].wallnum; w++) {
            rotatepoint(gRotateCX[i], gRotateCY[i], gRotateWallX[i][w - first], gRotateWallY[i][w - first], gRotateAng[i], &x, &y);
            dragpoint((short)w, x, y);
        }
    }
    for (p = 0; p < gNumPlayers; p++) gPrevPlayerSector[p] = gPlayer[p].sect;
    (void)sectors_share_portal;
}
void reset_board_environment(void)
{
    int p;
    for (p = 0; p < FATE_MAXPLAYERS; p++) gPrevPlayerSector[p] = gPlayer[p].sect;
    gPulseCount = gScrollCount = gFloorScrollCount = gScrollWallCount = gSpinCount = gDriftCount = gRotateCount = 0;
    gPanSectorCount = 0;
    clearinterpolations();
}

// teleport_sprite (0x2e9ec) with resolve_teleport_destination: the sprite jumps to the
// matching teleporter of the board (the other lotag 10 sector's center)
void teleport_sprite(short s)
{
    spritetype *sp = &sprite[s];
    int i, best = -1;
    for (i = 0; i < gPulseCount; i++) if (gPulseSectors[i] != sp->sectnum) { best = gPulseSectors[i]; break; }
    if (best < 0) return;
    {
        int w, x = 0, y = 0, n = sector[best].wallnum;
        for (w = sector[best].wallptr; w < sector[best].wallptr + n; w++) { x += wall[w].x; y += wall[w].y; }
        if (n) { x /= n; y /= n; }
        sp->x = x; sp->y = y; sp->z = sector[best].floorz - 0x2000;
        changespritesect(s, (short)best);
        gOldSpritePos[s][0] = sp->x; gOldSpritePos[s][1] = sp->y; gOldSpritePos[s][2] = sp->z;
    }
}

// The saved game (fsave.c, 2026-12-07): this file's state, written or read by io in this order
// The pointers of the animations and interpolations into the board's arrays go as offsets
static int ptr_to_offset(int *p)
{
    char *c = (char *)p;
    if (!p) return -1;
    if (c >= (char *)sector && c < (char *)(sector + MAXSECTORS)) return (int)(c - (char *)sector);
    if (c >= (char *)wall && c < (char *)(wall + MAXWALLS)) return 0x10000000 | (int)(c - (char *)wall);
    if (c >= (char *)sprite && c < (char *)(sprite + MAXSPRITES)) return 0x20000000 | (int)(c - (char *)sprite);
    return -1;
}
static int *offset_to_ptr(int o)
{
    if (o < 0) return NULL;
    switch (o >> 28) {
    case 0: return (int *)((char *)sector + o);
    case 1: return (int *)((char *)wall + (o & 0x0fffffff));
    case 2: return (int *)((char *)sprite + (o & 0x0fffffff));
    }
    return NULL;
}
void fsector_state(fate_io_t io)
{
    int i, o;
#define S(v) io(&(v), sizeof(v))
    S(gLevelSectorCount); S(gLevelSectorIds); S(gLevelSectorActive); S(gLevelSectorX); S(gLevelSectorY);
    S(gPanSectors); S(gPanSectorCount); S(gDestinationLevel); S(gDestinationEntry); S(gDestinationX); S(gDestinationY);
    S(gSpecialSector); S(gPulseSectors); S(gPulseCount); S(gScrollSectors); S(gScrollCount);
    S(gFloorScrollSectors); S(gFloorScrollCount); S(gScrollWalls); S(gScrollWallCount); S(gSpinSprites); S(gSpinCount);
    S(gDriftSectors); S(gDriftCount); S(gDriftDx); S(gDriftDy); S(gDriftMinX); S(gDriftMinY); S(gDriftMaxX); S(gDriftMaxY);
    S(gDriftBaseZ); S(gRotateSectors); S(gRotateCount); S(gRotateCX); S(gRotateCY); S(gRotateAng); S(gRotateWallX); S(gRotateWallY);
    S(gCrushBanks); S(gCrushSilent); S(gPrevPlayerSector);
    S(animatecnt); S(animategoal); S(animatevel); S(animateacc);
    for (i = 0; i < animatecnt; i++) { o = ptr_to_offset(animateptr[i]); S(o); animateptr[i] = offset_to_ptr(o); }
    S(numinterpolations); S(oldipos); S(bakipos);
    for (i = 0; i < numinterpolations; i++) { o = ptr_to_offset(curipos[i]); S(o); curipos[i] = offset_to_ptr(o); }
#undef S
}

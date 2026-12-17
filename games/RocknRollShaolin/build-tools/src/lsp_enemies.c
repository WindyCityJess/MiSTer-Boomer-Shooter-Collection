// Rock'n Shaolin on the MiSTer: the five enemies, the Buddha and the skull (Enemies.java).
// (WindyCityJess, written with AI assistance)
#include "lsp.h"
#include <string.h>

int gEnemyClock[MAXSPRITES];
short gMoveStatus[MAXSPRITES];
short nKills[6], nTotalKills[6];
int nEnemyKills, nEnemyMax;

// attack animations: frames of (tile, ticks, what happens when the frame starts)
enum { CB_NONE, CB_BLUE, CB_GREEN, CB_RED, CB_PURPLE, CB_YELLOW };
typedef struct { short tile, ticks, cb; } frame_t;
static const frame_t blueattack[] = { { 1556, 20, 0 }, { 1557, 12, CB_BLUE }, { 1558, 12, 0 } };
static const frame_t greenattack[] = { { 1812, 12, 0 }, { 1813, 12, CB_GREEN }, { 1814, 12, 0 } };
static const frame_t redattack[] = { { 2068, 8, 0 }, { 2069, 8, 0 }, { 2070, 8, 0 }, { 2071, 8, 0 }, { 2072, 8, 0 }, { 2073, 12, CB_RED } };
static const frame_t purpattack[] = { { 2324, 8, 0 }, { 2325, 8, 0 }, { 2326, 8, 0 }, { 2327, 16, CB_PURPLE } };
static const frame_t yellattack[] = { { 2580, 20, 0 }, { 2581, 12, 0 }, { 2582, 12, CB_YELLOW }, { 2583, 12, 0 } };
static const struct { const frame_t *frames; int count; } attacks[6] = {
    { NULL, 0 }, { blueattack, 3 }, { greenattack, 3 }, { redattack, 6 }, { purpattack, 4 }, { yellattack, 4 }
};
static unsigned char attackset[MAXSPRITES];   // 0 none, else the attacks[] index
static short timeCounter[MAXSPRITES], frameIndex[MAXSPRITES];

static int dudeset(int pic)
{
    switch (pic) {
    case BLUEDUDE: return 1;
    case GREENDUDE: return 2;
    case REDDUDE: return 3;
    case PURPLEDUDE: return 4;
    case YELLOWDUDE: return 5;
    }
    return 0;
}

static spritetype *buildProjectile(int i, int target, int dang)
{
    spritetype *spr = &sprite[i], *nspr;
    int j = insertsprite(spr->sectnum, PROJECTILE), dx, dy, d;
    if (j == -1) return NULL;
    nspr = &sprite[j];
    nspr->x = spr->x; nspr->y = spr->y; nspr->z = spr->z;
    nspr->cstat = 128;
    nspr->xrepeat = nspr->yrepeat = 64;
    dx = gPlayer[target].x - spr->x;
    dy = gPlayer[target].y - spr->y;
    nspr->ang = (short)((getangle(dx, dy) + dang) & 0x7FF);
    nspr->xvel = (short)(sintable[(nspr->ang + 2560) & 0x7FF] >> 6);
    nspr->yvel = (short)(sintable[(nspr->ang + 2048) & 0x7FF] >> 6);
    d = ksqrt(dx * dx + dy * dy);
    nspr->zvel = (short)(d > 0 ? ((gPlayer[target].z + 8192 - nspr->z) << 8) / d : 0);
    nspr->owner = (short)i;
    nspr->hitag = (short)target;
    return nspr;
}

static void callback(int cb, int i)
{
    spritetype *nspr;
    int target = sprite[i].hitag;

    if (target < 0 || target >= MAXPLAYERS) return;
    switch (cb) {
    case CB_BLUE: {
        int dx = gPlayer[target].x - sprite[i].x, dy = gPlayer[target].y - sprite[i].y;
        if (lsp_klabs(dx) + lsp_klabs(dy) < 1024) {
            changehealth(target, -((krand() & 3) + nDifficult));
            playsoundat(31, i);
        }
        break;
    }
    case CB_GREEN:
        if ((nspr = buildProjectile(i, target, (krand() & 3) + 2032)) != NULL) {
            nspr->z -= 2 * 3584; nspr->picnum = 1840; nspr->shade = -20;
            nspr->xrepeat = nspr->yrepeat = 32; nspr->lotag = (short)(-4 - nDifficult);
            playsoundat(6, i);
        }
        break;
    case CB_RED:
        if ((nspr = buildProjectile(i, target, (krand() & 1) + 2032)) != NULL) {
            nspr->z -= 2 * 2560; nspr->picnum = 2096; nspr->shade = -20; nspr->lotag = (short)(-8 - nDifficult);
            playsoundat(8, i);
        }
        break;
    case CB_PURPLE:
        if ((nspr = buildProjectile(i, target, (krand() & 1) + 2040)) != NULL) {
            nspr->z -= 2 * 2560; nspr->picnum = 2352; nspr->shade = -20; nspr->lotag = (short)(-16 - nDifficult);
            playsoundat(0, i);
        }
        break;
    case CB_YELLOW:
        if ((nspr = buildProjectile(i, target, (krand() & 1) + 2040)) != NULL) {
            nspr->z -= 2 * 2560; nspr->picnum = 2608; nspr->shade = -25; nspr->lotag = (short)(-32 - nDifficult);
            playsoundat(2, i);
        }
        break;
    }
}

static void setframes(short i, int set)
{
    spritetype *spr = &sprite[i];
    spr->extra = spr->picnum;
    frameIndex[i] = 0;
    attackset[i] = (unsigned char)set;
    spr->picnum = attacks[set].frames[0].tile;
    timeCounter[i] = attacks[set].frames[0].ticks;
}

// 1 when the animation is over
static int frameprocess(short spr)
{
    int set = attackset[spr];
    const frame_t *frm;

    if (!set) return 1;
    timeCounter[spr] -= TICSPERFRAME;
    if (cfg_original) {   // the DOS game fired every tick of the attack
        switch (sprite[spr].extra) {
        case GREENDUDE: callback(CB_GREEN, spr); break;
        case REDDUDE: callback(CB_RED, spr); break;
        case PURPLEDUDE: callback(CB_PURPLE, spr); break;
        case YELLOWDUDE: callback(CB_YELLOW, spr); break;
        }
    }
    if (timeCounter[spr] < 0) {
        if (++frameIndex[spr] >= attacks[set].count) {
            sprite[spr].picnum = (short)sprite[spr].extra;
            changespritestat(spr, CHASE);
            attackset[spr] = 0;
            return 1;
        }
        frm = &attacks[set].frames[frameIndex[spr]];
        timeCounter[spr] += frm->ticks;
        if (frm->cb) callback(frm->cb, spr);
        sprite[spr].picnum = frm->tile;
    }
    return 0;
}

void inienemies(void)
{
    short i;
    int k;

    for (i = 0; i < MAXSPRITES; i++) gMoveStatus[i] = 1;
    memset(nKills, 0, sizeof nKills);
    memset(nTotalKills, 0, sizeof nTotalKills);
    memset(attackset, 0, sizeof attackset);
    nEnemyKills = 0;
    nEnemyMax = 0;
    // the attack frames are not engine animations
    picanm[1556] &= ~0xC0; picanm[1812] &= ~0xC0; picanm[2068] &= ~0xC0; picanm[2324] &= ~0xC0; picanm[2580] &= ~0xC0;
    for (i = 0; i < 1024; i++) {
        spritetype *spr = &sprite[i];
        if (spr->statnum >= 32) continue;
        switch (spr->picnum) {
        case 232: case 1410:   // the Buddha, the skull
            changespritestat(i, GUARD); spr->lotag = 9999; break;
        case BLUEDUDE: changespritestat(i, GUARD); spr->lotag = 24; nTotalKills[1]++; nEnemyMax++; break;
        case GREENDUDE: changespritestat(i, GUARD); spr->lotag = 48; nTotalKills[2]++; nEnemyMax++; break;
        case REDDUDE: changespritestat(i, GUARD); spr->lotag = 72; nTotalKills[3]++; nEnemyMax++; break;
        case PURPLEDUDE: changespritestat(i, GUARD); spr->lotag = 240; nTotalKills[4]++; nEnemyMax++; break;
        case YELLOWDUDE: changespritestat(i, GUARD); spr->lotag = 480; nTotalKills[5]++; nEnemyMax++; break;
        }
        switch (spr->picnum) {
        case 50: case 232: case 1410: case 1536: case 1600: case 1700: case 1792: case 2048: case 2304: case 2560:
            spr->cstat |= 257; break;
        }
        if (nNextMap == 6) {
            k = spr->picnum;
            if (k == 2608 || k == 2356 || k == 2352 || k == 2096 || k == 1844 || k == 1840 || k == 1374 || k == 1369 || k == 1364 || k == 1358
                || k == 1354 || k == 1345 || k == 1341 || k == 1335 || k == 1328 || k == 1259 || k == 1225 || k == 1214 || k == 1203 || k == 1192
                || k == 1179 || k == 1166 || k == 1156 || k == 1146 || k == 1136 || k == 1126 || k == 1116 || k == 249)
                deletesprite(i);
        }
    }
}

void enemydie(int i)
{
    spritetype *spr = &sprite[i];
    short sec, j;

    if (spr->statnum == DYING) return;
    switch (spr->picnum) {
    case BLUEDUDE: nKills[1]++; nEnemyKills++; break;
    case GREENDUDE: nKills[2]++; nEnemyKills++; break;
    case REDDUDE: nKills[3]++; nEnemyKills++; break;
    case PURPLEDUDE: nKills[4]++; nEnemyKills++; break;
    case YELLOWDUDE: nKills[5]++; nEnemyKills++; break;
    }
    if (dudeset(spr->picnum))   /* the map's kill line, in the log too (QOL.txt N5 check, 2026-12-17) */
        buildprintf("lsp: kill %d of %d\n", nEnemyKills, nEnemyMax);
    for (sec = 0; sec < numsectors; sec++) {
        for (j = headspritesect[sec]; j != -1; j = nextspritesect[j]) {
            spritetype *ps = &sprite[j];
            if (dudeset(ps->picnum) && ps->statnum == GUARD) {
                if (cansee(spr->x, spr->y, spr->z, spr->sectnum, ps->x, ps->y, ps->z - (tilesizy[ps->picnum] << 7), ps->sectnum))
                    changespritestat(j, CHASE);
            }
        }
    }
    if (spr->picnum != PURPLEDUDE && spr->picnum != YELLOWDUDE) spr->picnum += 4 * (krand() & 1) + 28;
    else spr->picnum += 28;
    spr->cstat = 0;
    spr->lotag = 240;
    spr->owner = spr->picnum;
    changespritestat((short)i, DYING);
}

static int findplayer(int i)
{
    int mindist = 0x7fffffff, target = connecthead, p;
    for (p = connecthead; p >= 0; p = connectpoint2[p]) {
        int dist = lsp_klabs(sprite[i].x - gPlayer[p].x) + lsp_klabs(sprite[i].y - gPlayer[p].y);
        if (dist < mindist) { mindist = dist; target = p; }
    }
    return target;
}

// the step towards the player, stopping 350 short (sub_16849)
static void chasevel(int nTarget, short nSprite, int *xvel, int *yvel)
{
    int dx = gPlayer[nTarget].x - sprite[nSprite].x, dy = gPlayer[nTarget].y - sprite[nSprite].y;
    int xfar = 0, yfar = 0, vel;

    if ((*xvel < 0 && (dx - *xvel) < -350) || (*xvel > 0 && (dx - *xvel) > 350)) xfar = 1;
    if ((*yvel < 0 && (dy - *yvel) < -350) || (*yvel > 0 && (dy - *yvel) > 350)) yfar = 1;
    if (!xfar) {
        vel = dx < 0 ? (dx + 350) : (dx - 350);
        *xvel = ((vel >= 0) == (*xvel >= 0)) ? vel : 0;
    }
    if (!yfar) {
        vel = dy < 0 ? (dy + 350) : (dy - 350);
        *yvel = ((vel >= 0) == (*yvel >= 0)) ? vel : 0;
    }
}

static int ocount;

void moveenemies(void)
{
    int j, dx, dy, dz, dang, canAttack, count = 0, target, r, h, move, zTop, cansee_;
    short i, nexti, ang, sect, p;

    for (i = headspritestat[ATTACK]; i >= 0; i = nexti) {
        nexti = nextspritestat[i];
        if (dudeset(sprite[i].extra)) {
            if (!frameprocess(i)) count++;
        }
    }
    for (i = headspritestat[CHASE]; i >= 0; i = nexti) {
        spritetype *spr = &sprite[i];
        nexti = nextspritestat[i];
        target = findplayer(i);
        r = krand();
        switch (spr->picnum) {
        case 232:   // the Buddha spits fire
            if (cfg_original || (totalmoves % 4) == 0) {
                if (cansee(gPlayer[target].x, gPlayer[target].y, gPlayer[target].z, gPlayer[target].sectnum,
                           spr->x, spr->y, spr->z - (tilesizy[232] << 7), spr->sectnum) && (krand() & 3) == 0) {
                    j = insertsprite(spr->sectnum, PROJECTILE);
                    if (j >= 0) {
                        int d;
                        sprite[j].x = spr->x; sprite[j].y = spr->y; sprite[j].z = spr->z - 2560;
                        sprite[j].cstat = 128; sprite[j].picnum = 1179; sprite[j].shade = -20;
                        sprite[j].xrepeat = sprite[j].yrepeat = 32;
                        sprite[j].ang = (short)(krand() & 0x7FF);
                        sprite[j].xvel = (short)(sintable[(sprite[j].ang + 2560) & 0x7FF] >> 6);
                        sprite[j].yvel = (short)(sintable[(sprite[j].ang + 2048) & 0x7FF] >> 6);
                        dx = gPlayer[target].x - sprite[j].y;   // as the original has it
                        dy = gPlayer[target].y - sprite[j].x;
                        d = ksqrt(dx * dx + dy * dy);
                        sprite[j].zvel = (short)(d > 0 ? ((gPlayer[target].z + 2048 - sprite[j].z) << 8) / d : 0);
                        sprite[j].owner = i;
                        sprite[j].lotag = -8;
                    }
                }
            }
            break;
        case 1410:   // the skull
            if (cfg_original || (totalmoves % 4) == 0) {
                if (cansee(spr->x, spr->y, spr->z - (tilesizy[spr->picnum] << 7), spr->sectnum, gPlayer[target].x,
                           gPlayer[target].y, gPlayer[target].z, gPlayer[target].sectnum) && (krand() & 7) == 0) {
                    j = insertsprite(spr->sectnum, PROJECTILE);
                    if (j >= 0) {
                        int d;
                        sprite[j].x = spr->x; sprite[j].y = spr->y; sprite[j].z = spr->z - 2560;
                        sprite[j].cstat = 128; sprite[j].picnum = 1322; sprite[j].shade = -20;
                        sprite[j].xrepeat = sprite[j].yrepeat = 32;
                        dx = gPlayer[target].x - spr->x; dy = gPlayer[target].y - spr->y;
                        sprite[j].ang = (short)(((krand() & 1) + getangle(dx, dy) + 2040) & 0x7FF);
                        sprite[j].xvel = (short)(sintable[(sprite[j].ang + 2560) & 0x7FF] >> 6);
                        sprite[j].yvel = (short)(sintable[(sprite[j].ang + 2048) & 0x7FF] >> 6);
                        d = ksqrt(dx * dx + dy * dy);
                        sprite[j].zvel = (short)(d > 0 ? ((gPlayer[target].z + 2048 - sprite[j].z) << 8) / d : 0);
                        sprite[j].owner = i;
                        sprite[j].lotag = -16;
                        playsoundat(0, i);
                    }
                }
            }
            break;
        case GREENDUDE: case REDDUDE: case PURPLEDUDE: case YELLOWDUDE: case BLUEDUDE: {
            int ox, oy, cz, chit, fz, fhit;
            if (spr->sectnum < 0 || spr->sectnum >= numsectors) break;
            count++;
            if (lockclock - gEnemyClock[i] < 0) gEnemyClock[i] = lockclock;
            if (spr->z < sector[spr->sectnum].floorz) spr->z += 18 << 6;
            h = (tilesizy[spr->picnum] * spr->yrepeat) << 2;
            zTop = spr->z - h;
            if (spr->z >= sector[spr->sectnum].floorz && zTop < sector[spr->sectnum].floorz) spr->z = sector[spr->sectnum].floorz;
            if (sector[spr->sectnum].lotag == 4 || sector[spr->sectnum].lotag == 5) spr->z = sector[spr->sectnum].floorz + h / 2;
            dx = gPlayer[target].x - spr->x;
            dy = gPlayer[target].y - spr->y;
            dz = (gPlayer[target].z + 0x2000) - spr->z;
            ang = (short)getangle(dx, dy);
            dang = ((1024 + ang - spr->ang) & 0x7FF) - 1024;
            cansee_ = cansee(gPlayer[target].x, gPlayer[target].y, gPlayer[target].z, gPlayer[target].sectnum, spr->x, spr->y, spr->z, spr->sectnum);
            if (spr->picnum == BLUEDUDE) {
                canAttack = 0;
                if (cansee_ && lsp_klabs(dx) + lsp_klabs(dy) < 1024 && lsp_klabs(dz) < 8192) { spr->ang = ang; canAttack = 1; }
            } else canAttack = cansee_;
            if ((r % 10) == 9 && gMoveStatus[i] != 1) {
                if ((gMoveStatus[i] == 2 && lockclock - gEnemyClock[i] > 180) || gMoveStatus[i] == 0) {
                    gMoveStatus[i] = 1;
                    gEnemyClock[i] = lockclock;
                }
            } else if ((r % 10) == 0 && lsp_klabs(dang) < 256) {
                if (lockclock - gEnemyClock[i] > 60) {
                    if (canAttack && gPlayer[target].nHealth > 0) {
                        spr->hitag = (short)target;
                        setframes(i, dudeset(spr->picnum));
                        changespritestat(i, ATTACK);
                        gMoveStatus[i] = 0;
                        break;
                    }
                    gEnemyClock[i] = lockclock;
                }
            } else if (lockclock - gEnemyClock[i] > 120) {
                spr->ang = (short)(((krand() & 256) - 128 + ang) & 0x7FF);
                gEnemyClock[i] = lockclock;
            }
            if (gMoveStatus[i] == 0) break;
            ox = sintable[(spr->ang + 512) & 0x7FF] >> 9;
            oy = sintable[spr->ang & 0x7FF] >> 9;
            if (lsp_klabs(dang) < 256) chasevel(target, i, &ox, &oy);
            sect = spr->sectnum;
            move = lsp_movesprite(i, ox, oy, 0, spr->clipdist << 2, 1024, 1024, CLIPMASK0, TICSPERFRAME);
            {
                int px = spr->x, py = spr->y, pz = spr->z - h / 2;
                short ps = sect;
                pushmove(&px, &py, &pz, &ps, spr->clipdist << 2, 1024, 1024, CLIPMASK0);
                spr->x = px; spr->y = py; spr->z = pz + h / 2;
                if (ps >= 0 && sect != ps) changespritesect(i, ps);
            }
            (void)cz; (void)chit; (void)fz; (void)fhit;
            if (move == 0) break;
            if (spr->picnum == BLUEDUDE) {
                if ((krand() & 3) == 0) { spr->ang = (short)getangle(dx, dy); break; }
            } else {
                if (((spr->ang + 2048 - ang) & 0x7FF) >= 1024) spr->ang = (short)(spr->ang + 2 * TICSPERFRAME);
                else spr->ang = (short)((spr->ang + 2048) - 2 * TICSPERFRAME);
                spr->ang &= 0x7FF;
            }
            break;
        }
        }
    }
    // the music: the fight song while enemies chase, the level's song 6.5 s after the last one
    if (count < 1 && ocount != count) nMusicClock = lockclock;
    if (count < 1 && (lspmaps[mapnum].music - 1) != currSong) {
        if (lockclock - nMusicClock > 780) startmusic(lspmaps[mapnum].music - 1);
    } else if (count > 1 && currSong != 7) startmusic(7);
    ocount = count;

    for (i = headspritestat[DYING]; i >= 0; i = nexti) {
        spritetype *spr = &sprite[i];
        nexti = nextspritestat[i];
        spr->lotag -= TICSPERFRAME;
        if (spr->lotag < 210 && spr->lotag > 175) spr->picnum = (short)(spr->owner + 1);
        else if (spr->lotag < 155 && spr->lotag > 120) spr->picnum = (short)(spr->owner + 2);
        else if (spr->lotag < 75 && spr->lotag > 45) spr->picnum = (short)(spr->owner + 3);
        else if (spr->lotag < 0) { spr->picnum = (short)(spr->owner + 8); changespritestat(i, INANIMATE); }
    }
    for (i = headspritestat[GUARD]; i >= 0; i = nexti) {
        nexti = nextspritestat[i];
        for (p = connecthead; p >= 0; p = connectpoint2[p]) {
            if (isvisible(i, p)) {
                changespritestat(i, CHASE);
                switch (sprite[i].picnum) {
                case BLUEDUDE: playsoundat(28, i); break;
                case GREENDUDE: playsoundat(34, i); break;
                case REDDUDE: playsoundat(53, i); break;
                case PURPLEDUDE: playsoundat(52, i); break;
                case YELLOWDUDE: playsoundat(63, i); break;
                }
            }
        }
    }
}

int isvisible(int i, int target)
{
    lspplayer_t *pl = &gPlayer[target];
    spritetype *spr = &sprite[i];
    int sn = sintable[spr->ang & 2047], cs = sintable[(spr->ang + 512) & 2047];

    if (pl->sectnum >= 0 && cs * (pl->x - spr->x) + sn * (pl->y - spr->y) >= 0)
        return cansee(pl->x, pl->y, pl->z, pl->sectnum, spr->x, spr->y, spr->z - (tilesizy[spr->picnum] << 7), spr->sectnum);
    return 0;
}

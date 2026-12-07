// Rock'n Shaolin on the MiSTer: items, health, projectiles and the sprite lists (Sprites.java).
// (WindyCityJess, written with AI assistance)
#include "lsp.h"

int cfg_original = 0;   // "ProjectileSpam": the DOS game's explosion handling

void operatesprite(int dasprite)
{
    spritetype *spr = &sprite[dasprite];
    if (spr->lotag == 2) shoot(dasprite, spr->x, spr->y, spr->z, spr->ang, 100, spr->sectnum, 9);
}

int changeammo(int plr, int nWeapon, int value)
{
    lspplayer_t *pl = &gPlayer[plr];
    if (nWeapon < 0 || nWeapon >= 16) return 0;
    if (pl->nPlayerStatus == 5) { pl->nAmmo[nWeapon] = 160; return 0; }
    if (value <= 0) {
        pl->nAmmo[nWeapon] += value;
        if (pl->nAmmo[nWeapon] < 0) pl->nAmmo[nWeapon] = 0;
        return 0;
    }
    if (pl->nAmmo[nWeapon] >= 160) return 0;
    pl->nAmmo[nWeapon] += value;
    if (pl->nAmmo[nWeapon] > 160) pl->nAmmo[nWeapon] = 160;
    TintPalette(0, 16, 0);
    return 1;
}

int changemanna(int plr, int value)
{
    lspplayer_t *pl = &gPlayer[plr];
    if (pl->nPlayerStatus == 5) { pl->nMana = 160; return 0; }
    if (value <= 0) {
        pl->nMana += value;
        if (pl->nMana < 0) pl->nMana = 0;
        return 0;
    }
    if (pl->nMana >= 160) return 0;
    pl->nMana += value;
    if (pl->nMana > 160) pl->nMana = 160;
    TintPalette(0, 4, 16);
    return 1;
}

int changehealth(int snum, int deltahealth)
{
    lspplayer_t *pl = &gPlayer[snum];
    int out = 0;

    if (pl->nPlayerStatus == 5) { pl->nHealth = 160; return 0; }
    if (deltahealth <= 0) {
        if (pl->nHealth > 0) TintPalette(16, 0, 0);
#ifdef MISTER_HYBRID
        if (snum == myconnectindex && deltahealth < 0 && pl->nHealth > 0) { // MiSTer: hit, harder for a bigger one
            int strong = 90 - deltahealth * 5;
            misterrumble(strong > 255 ? 255 : strong, 60, 220);
        }
#endif
        switch (nDifficult) {
        case 1: pl->nHealth += deltahealth / 2; break;
        case 3: pl->nHealth += deltahealth * 2; break;
        default: pl->nHealth += deltahealth; break;
        }
    } else {
        if (pl->nHealth < 160) {
            pl->nHealth += deltahealth;
            if (pl->nHealth > 160) pl->nHealth = 160;
            out = 1;
        }
    }
    if (pl->nHealth <= 0) {
        playsound((krand() & 1) ? 9 : 10);
        lsp_setvisibility(15);
        pl->nHealth = 0;
        return 0;
    }
    if (pl->nHealth >= 25) { lsp_setvisibility(15); return out; }
    if (pl->nHealth < 8) lsp_setvisibility(9);
    else if (pl->nHealth < 18) lsp_setvisibility(11);
    else lsp_setvisibility(13);
    playsound(88);
    return out;
}

static void pickup(int snum, int i, const char *what, int sound, int tint)
{
    viewSetMessage("Picked up %s", what);
    if (tint) TintPalette(16, 16, 0);
    playsound(sound);
    deletesprite((short)i);
    (void)snum;
}

void checktouchsprite(int snum)
{
    lspplayer_t *pl = &gPlayer[snum];
    short sectnum = pl->sectnum, i, nexti;

    if (sectnum < 0 || sectnum >= numsectors) return;
    for (i = headspritesect[sectnum]; i != -1; i = nexti) {
        spritetype *s = &sprite[i];
        int height;
        nexti = nextspritesect[i];
        if (lsp_klabs(pl->x - s->x) + lsp_klabs(pl->y - s->y) >= 512) continue;
        height = (s->z >> 8) - (tilesizy[s->picnum] >> 1);
        if (lsp_klabs((pl->z >> 8) - height) > 40) continue;
        switch (s->picnum) {
        case 601: case 602:
            if (changehealth(snum, s->picnum == 601 ? 10 : 30)) pickup(snum, i, s->picnum == 601 ? "a Parasol" : "a Cookie", 51, 1);
            break;
        case 603:   // armor
            if (changehealth(snum, 100)) { pickup(snum, i, "an Armor", 51, 1); playsound(51); playsound(51); }
            break;
        case 604: if (changeammo(snum, 1, 12)) pickup(snum, i, "Shakens", 56, 0); break;
        case 605: if (changeammo(snum, 2, 10)) pickup(snum, i, "Balls", 26, 0); break;
        case 606: if (changeammo(snum, 3, 10)) pickup(snum, i, "Pikes", 27, 0); break;
        case 607: if (changeammo(snum, 4, 8)) pickup(snum, i, "Shurikens", 32, 0); break;
        case 608: if (changeammo(snum, 5, 6)) pickup(snum, i, "Daggers", 35, 0); break;
        case 609: if (changeammo(snum, 6, 3)) pickup(snum, i, "Kunai", 90, 0); break;
        case 700: case 701:
            if (changehealth(snum, s->picnum == 700 ? 50 : 32)) pickup(snum, i, "Lucky Charm", 51, 1);
            break;
        case 702: if (changehealth(snum, 16)) pickup(snum, i, "Po Chai pills", 50, 1); break;
        case 703: if (changehealth(snum, 8)) { pickup(snum, i, "Herbs", 50, 1); playsound(50); playsound(50); } break;
        case 705: if (changemanna(snum, 25)) pickup(snum, i, "a Flower", 29, 0); break;
        case 706: if (changemanna(snum, 12)) pickup(snum, i, "a Mushroom", 29, 0); break;
        case 707: if (changemanna(snum, 5)) pickup(snum, i, "a Mana bottle", 29, 0); break;
        case 710: case 711: case 712: case 713: case 714: {   // the magic books
            static const char *const names[5] = { "a Blue book", "a Brown book", "a Stone plate", "a Wooden slip", "a Scroll" };
            static const short mana[5] = { 25, 35, 50, 75, 100 };
            int k = s->picnum - 710;
            if (pl->nAmmo[8 + k] == 0) {
                TintPalette(0, 4, 16);
                viewSetMessage("Picked up %s", names[k]);
                changemanna(snum, mana[k]);
                playsound(58 + k);
                deletesprite(i);
                pl->nAmmo[8 + k] = 1;
            }
            break;
        }
        case 720: case 721: case 722: case 723: case 724: case 725: {   // the keys
            short pic = s->picnum;
            viewSetMessage("Picked up a Key");
            TintPalette(0, 16, 0);
            changehealth(snum, krand() % 100 + 60);
            changemanna(snum, krand() % 100 + 60);
            playsound(50); playsound(29); playsound(50); playsound(29);
            deletesprite(i);
            if (pic == 725) {   // the red key: every enemy in view dies
                short sec, spr;
                for (sec = 0; sec < numsectors; sec++) {
                    for (spr = headspritesect[sec]; spr != -1; spr = nextspritesect[spr]) {
                        spritetype *ps = &sprite[spr];
                        switch (ps->picnum) {
                        case 275: case 339: case BLUEDUDE: case GREENDUDE: case REDDUDE: case PURPLEDUDE: case YELLOWDUDE: {
                            int sn = sintable[(int)pl->ang & 2047], cs = sintable[((int)pl->ang + 512) & 2047];
                            if (pl->sectnum >= 0 && cs * (ps->x - pl->x) + sn * (ps->y - pl->y) >= 0) {
                                if (cansee(pl->x, pl->y, pl->z, pl->sectnum, ps->x, ps->y, ps->z - (tilesizy[ps->picnum] << 7), ps->sectnum)) {
                                    if (ps->picnum != 275 && ps->picnum != 339) enemydie(spr);
                                    if (spr % 5 == 1) playsoundat((krand() & 7) + 12, spr);
                                }
                            }
                            break;
                        }
                        }
                    }
                }
                changemanna(snum, -200);
            }
            break;
        }
        }
    }
}

// movesprite of the Java port: dx, dy, dz are velocities, vel the ticks
int lsp_movesprite(short spritenum, int dx, int dy, int dz, int clipdist, int ceildist, int flordist, unsigned int cliptype, int vel)
{
    spritetype *spr = &sprite[spritenum];
    int daz, zoffs, retval, x, y, z, ceilz, ceilhit, florz, florhit;
    short dasectnum, sect, oldcstat;

    zoffs = (spr->cstat & 128) == 0 ? -((tilesizy[spr->picnum] * spr->yrepeat) << 1) : 0;
    dasectnum = spr->sectnum;
    daz = spr->z + zoffs;
    x = spr->x; y = spr->y; z = daz; sect = dasectnum;
    retval = clipmove(&x, &y, &z, &sect, (vel * dx) << 11, (vel * dy) << 11, clipdist, ceildist, flordist, cliptype);
    if (sect != -1) { spr->x = x; spr->y = y; daz = z; dasectnum = sect; }
    if (dasectnum != spr->sectnum && dasectnum >= 0) changespritesect(spritenum, dasectnum);
    oldcstat = spr->cstat;
    spr->cstat &= ~1;
    getzrange(spr->x, spr->y, spr->z - 1, spr->sectnum, &ceilz, &ceilhit, &florz, &florhit, clipdist, cliptype);
    spr->cstat = oldcstat;
    daz = spr->z + zoffs + ((vel * dz) >> 3);
    if (daz <= ceilz || daz > florz) {
        if (retval != 0) return retval;
        return 16384 | dasectnum;
    }
    spr->z = daz - zoffs;
    return retval;
}

static int isprojectilegrav(int pic)   // the thrown weapons fall
{
    return pic == 1166 || pic == 1156 || pic == 1136 || pic == 1116 || pic == 1179 || pic == 1192 || pic == 1203 || pic == 1214;
}

static int blowup(spritetype *spr, int pic, int shade, int rep, int ang, int lotag)
{
    int b = insertsprite(spr->sectnum, EXPLOSION);
    if (b < 0) return -1;
    sprite[b].x = spr->x; sprite[b].y = spr->y; sprite[b].z = spr->z;
    sprite[b].cstat = 128;
    sprite[b].picnum = (short)pic;
    sprite[b].shade = (signed char)shade;
    sprite[b].xrepeat = sprite[b].yrepeat = (unsigned char)rep;
    sprite[b].ang = (short)ang;
    sprite[b].xvel = sprite[b].yvel = sprite[b].zvel = 0;
    sprite[b].owner = spr->owner;
    sprite[b].lotag = (short)lotag;
    return b;
}

static int isdude(int pic)
{
    return pic == BLUEDUDE || pic == GREENDUDE || pic == REDDUDE || pic == PURPLEDUDE || pic == YELLOWDUDE;
}

static int ismagicshot(int pic)
{
    return (pic >= 1225 && pic <= 1233) || pic == 1179 || pic == 1192 || pic == 1203 || pic == 1214 || pic == 1259;
}

static int isthrown(int pic)
{
    return pic == 1116 || pic == 1126 || pic == 1136 || pic == 1146 || pic == 1156 || pic == 1166;
}

static void moveprojectiles(void)
{
    int xvel, yvel, zvel, hitmove, blowspr, nHitObject, p;
    short i, nexti;

    for (i = headspritestat[PROJECTILE]; i >= 0; i = nexti) {
        spritetype *spr = &sprite[i];
        nexti = nextspritestat[i];
        if (!isprojectilegrav(spr->picnum)) {
            if (spr->picnum == 1259) {   // the boomerang
                spr->ang += 16;
                xvel = sintable[(spr->ang + 2560) & 0x7FF] >> 5;
                yvel = sintable[(spr->ang + 2048) & 0x7FF] >> 5;
            } else {
                xvel = spr->xvel;
                yvel = spr->yvel;
            }
            zvel = spr->zvel;
        } else {
            int cz, fz;
            spr->z += spr->zvel;
            spr->zvel += 32 * TICSPERFRAME;
            cz = sector[spr->sectnum].ceilingz + 512;
            if (cz > spr->z) { spr->z = cz; spr->zvel = (short)-(spr->zvel >> 1); }
            fz = sector[spr->sectnum].floorz - 512;
            if (fz < spr->z) { spr->z = fz; spr->zvel = (short)-(spr->zvel >> 1); }
            xvel = spr->xvel;
            yvel = spr->yvel;
            zvel = 0;
        }
        clipmoveboxtracenum = 1;
        blowspr = -1;
        hitmove = lsp_movesprite(i, xvel, yvel, zvel, spr->clipdist << 2, 512, 512, CLIPMASK0, TICSPERFRAME);
        clipmoveboxtracenum = 3;
        if (hitmove == 0) continue;

        switch (spr->picnum) {
        case 1203: blowspr = blowup(spr, 1354, -24, 72, 0, 80); break;
        case 1214: blowspr = blowup(spr, 1369, -24, 64, spr->ang, 100); break;
        case 1225: case 1226: case 1227: case 1228: case 1229: case 1230: case 1231: case 1232: case 1233:
            blowspr = blowup(spr, (krand() & 3) + 1374, -24, 48, spr->ang, (krand() & 0x7F) + 100); break;
        case 1259: blowspr = blowup(spr, 1328, -24, 72, 0, (krand() & 0x3F) + 12); break;
        case 1322: case 2352: blowspr = blowup(spr, 2356, -23, 32, 0, 63); break;
        case 1840: blowspr = blowup(spr, 1844, -23, 32, spr->ang, 63); break;
        case 2608: blowspr = blowup(spr, 2612, -23, 24, spr->ang, 63); break;
        case 2096: blowspr = blowup(spr, 1364, -23, 32, 0, 48); break;   // the grey coin
        case 1116: case 1126: case 1136: case 1146: case 1156: case 1166:
            blowspr = blowup(spr, 1364, -23, 48, 0, 63); break;
        case 1179: blowspr = blowup(spr, 1358, -24, 128, 0, 64); break;
        case 1192: blowspr = blowup(spr, 1345, -24, 72, 0, 64); break;
        }
        nHitObject = hitmove & 0x0FFF;
        switch (hitmove & 0xC000) {
        case 0x4000: case 0x8000:   // a floor or ceiling, a wall
            switch (spr->picnum) {
            case 1840: case 1322: case 2352: playsoundat(39, i); break;
            default:
                if (ismagicshot(spr->picnum)) playsoundat((krand() & 7) + 37, i);
                else if (isthrown(spr->picnum)) playsoundat(49, i);
                break;
            }
            if (spr->picnum == 1259 && (hitmove & 0xC000) != 0x4000) {   // the boomerang bounces off walls
                spr->ang = (short)((spr->ang + 0x100) & 0x7FF);
                spr->zvel -= 2;
                continue;
            }
            deletesprite(i);
            continue;
        case 0xC000: {   // a sprite
            spritetype *hs = &sprite[nHitObject];
            if (hs->picnum >= 256 && hs->picnum < 320) {   // breakable things
                if (isthrown(spr->picnum)) { deletesprite(i); continue; }
                if (ismagicshot(spr->picnum)) {
                    playsoundat((krand() & 7) + 37, i);
                    hs->picnum += 64;
                    hs->cstat &= ~257;
                    deletesprite(i);
                    continue;
                }
            }
            if (spr->owner != nHitObject) {
                if (!isdude(hs->picnum)) {
                    int hitplayer = 0;
                    for (p = connecthead; p >= 0; p = connectpoint2[p]) {
                        if (nHitObject == gPlayer[p].nSprite) {
                            hitplayer = 1;
                            if (spr->picnum == 2096) {
                                gPlayer[p].nWeaponImpact = -72;
                                gPlayer[p].nWeaponImpactAngle = (short)gPlayer[p].ang;
                                playsound(7);
                                changehealth(p, spr->lotag);
                                deletesprite(i);
                                break;
                            }
                            if (blowspr >= 0) {
                                switch (spr->picnum) {
                                case 1840:
                                    sprite[blowspr].picnum = 1844; sprite[blowspr].shade = -18;
                                    sprite[blowspr].xrepeat = sprite[blowspr].yrepeat = 24; sprite[blowspr].lotag = 64;
                                    playsound(33);
                                    gPlayer[p].nWeaponImpact = -100; gPlayer[p].nWeaponImpactAngle = (short)gPlayer[p].ang;
                                    break;
                                case 2352:
                                    sprite[blowspr].picnum = 2356; sprite[blowspr].shade = -16;
                                    sprite[blowspr].xrepeat = sprite[blowspr].yrepeat = 32; sprite[blowspr].lotag = 160;
                                    playsound(1);
                                    gPlayer[p].nWeaponImpact = -100; gPlayer[p].nWeaponImpactAngle = (short)gPlayer[p].ang;
                                    break;
                                case 2608:
                                    sprite[blowspr].picnum = 2612; sprite[blowspr].shade = -16;
                                    sprite[blowspr].xrepeat = sprite[blowspr].yrepeat = 32; sprite[blowspr].lotag = 160;
                                    playsound(5);
                                    gPlayer[p].nWeaponImpact = -100; gPlayer[p].nWeaponImpactAngle = (short)gPlayer[p].ang;
                                    break;
                                }
                                sprite[blowspr].z = spr->z + 2048;
                            }
                            changehealth(p, spr->lotag);
                            deletesprite(i);
                            break;
                        }
                    }
                    if (hitplayer) continue;
                    if (spr->picnum != 1259) deletesprite(i);   // the boomerang flies on
                    continue;
                }
            }
            if (spr->owner != nHitObject && spr->picnum != 1322 && spr->picnum != 1840 && spr->picnum != 2096
                && spr->picnum != 2352 && spr->picnum != 2608) {   // the player's shots at an enemy
                if (isdude(hs->picnum)) {
                    for (p = connecthead; p >= 0; p = connectpoint2[p]) {
                        if ((spr->owner - 4096) == p) {
                            if (hs->lotag > 0) {
                                hs->lotag -= spr->lotag + gPlayer[p].nSecondWeaponDamage;
                                gEnemyClock[nHitObject] = lockclock;
                                if (hs->statnum == GUARD) changespritestat((short)nHitObject, CHASE);
                            }
                        }
                    }
                    if (hs->lotag > 0) {   // hurt
                        if (ismagicshot(spr->picnum)) {
                            switch (hs->picnum) {
                            case BLUEDUDE: case YELLOWDUDE: playsoundat(12, nHitObject); break;
                            case GREENDUDE: playsoundat(68, nHitObject); break;
                            case REDDUDE: playsoundat(70, nHitObject); break;
                            case PURPLEDUDE: playsoundat(73, nHitObject); break;
                            }
                        } else if (isthrown(spr->picnum)) {
                            switch (hs->picnum) {
                            case BLUEDUDE: playsoundat(65, nHitObject); break;
                            case GREENDUDE: playsoundat(66, nHitObject); break;
                            case REDDUDE: playsoundat(70, nHitObject); break;
                            case PURPLEDUDE: playsoundat(72, nHitObject); break;
                            case YELLOWDUDE: playsoundat(68, nHitObject); break;
                            }
                        }
                        deletesprite(i);
                        continue;
                    }
                    // killed
                    if (ismagicshot(spr->picnum)) {
                        switch (hs->picnum) {
                        case BLUEDUDE: case REDDUDE: playsoundat(11, nHitObject); break;
                        case GREENDUDE: case PURPLEDUDE: playsoundat(16, nHitObject); break;
                        case YELLOWDUDE: playsoundat(19, nHitObject); break;
                        }
                    } else if (isthrown(spr->picnum)) {
                        switch (hs->picnum) {
                        case BLUEDUDE: case REDDUDE: playsoundat(15, nHitObject); break;
                        case GREENDUDE: case PURPLEDUDE: playsoundat(18, nHitObject); break;
                        case YELLOWDUDE: playsoundat(11, nHitObject); break;
                        }
                    }
                    enemydie(nHitObject);
                }
            }
            deletesprite(i);
            continue;
        }
        }
    }
}

void statuslistcode(void)
{
    short i, nexti;

    moveprojectiles();
    moveenemies();

    for (i = headspritestat[SHOTSPARK]; i >= 0; i = nexti) {
        nexti = nextspritestat[i];
        sprite[i].z -= TICSPERFRAME << 6;
        sprite[i].lotag -= TICSPERFRAME;
        if (sprite[i].lotag < 0) deletesprite(i);
    }
    for (i = headspritestat[4]; i >= 0; i = nexti) {
        nexti = nextspritestat[i];
        sprite[i].lotag -= TICSPERFRAME;
        sprite[i].picnum = (short)(((63 - sprite[i].lotag) >> 4) + 144);
        if (sprite[i].lotag < 0) deletesprite(i);
    }
    for (i = headspritestat[EXPLOSION]; i >= 0; i = nexti) {
        short sectnum = sprite[i].sectnum, spr;
        nexti = nextspritestat[i];
        if (!cfg_original && sprite[i].picnum != 1364 && sectnum >= 0) {
            for (spr = headspritesect[sectnum]; spr != -1; spr = nextspritesect[spr]) {
                int pic = sprite[spr].picnum;
                if (pic == PLAYER || isdude(pic)) {
                    int dx = sprite[i].x - sprite[spr].x, dy = sprite[i].y - sprite[spr].y;
                    int dist = lsp_klabs(dx) + lsp_klabs(dy);
                    if (dist <= sprite[i].xrepeat << 3) {
                        if (cansee(sprite[i].x, sprite[i].y, sprite[i].z, sectnum, sprite[spr].x, sprite[spr].y,
                                   sprite[spr].z - (tilesizy[pic] << 7), sprite[spr].sectnum)) {
                            if (pic != PLAYER) {
                                if (sprite[spr].statnum == GUARD) changespritestat(spr, CHASE);
                                sprite[spr].lotag--;
                                if (sprite[spr].lotag <= 0) {
                                    if (pic == PURPLEDUDE || pic == BLUEDUDE) playsoundat(14, spr);
                                    else if (pic == YELLOWDUDE) playsoundat(18, spr);
                                    else playsoundat(17, spr);
                                    enemydie(spr);
                                }
                            } else {
                                short p;
                                for (p = connecthead; p >= 0; p = connectpoint2[p]) {
                                    if (spr == gPlayer[p].nSprite) {
                                        if (gPlayer[p].nPlayerStatus != 5) {
                                            gPlayer[p].nHealth--;
                                            TintPalette(3, 0, 0);
                                        }
                                        gPlayer[p].nWeaponImpact = -32;
                                        gPlayer[p].nWeaponImpactAngle = (short)getangle(dx, dy);
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        sprite[i].lotag -= TICSPERFRAME;
        if (sprite[i].lotag < 0) deletesprite(i);
    }
    for (i = headspritestat[7]; i >= 0; i = nexti) {
        spritetype *spr = &sprite[i];
        nexti = nextspritestat[i];
        spr->x += (TICSPERFRAME * spr->xvel) >> 4;
        spr->y += (TICSPERFRAME * spr->yvel) >> 4;
        spr->z += (TICSPERFRAME * spr->zvel) >> 4;
        spr->zvel += TICSPERFRAME << 7;
        if (sector[spr->sectnum].ceilingz + 1024 > spr->z) { spr->z = sector[spr->sectnum].ceilingz + 1024; spr->zvel = (short)-(spr->zvel >> 1); }
        if (sector[spr->sectnum].floorz - 1024 < spr->z) { spr->z = sector[spr->sectnum].floorz - 1024; spr->zvel = (short)-(spr->zvel >> 1); }
        spr->xrepeat = spr->yrepeat = (unsigned char)(spr->lotag >> 2);
        spr->lotag -= TICSPERFRAME;
        if (spr->lotag < 0) deletesprite(i);
    }
}

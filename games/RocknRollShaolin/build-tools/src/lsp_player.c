// Rock'n Shaolin on the MiSTer: the player (Player.java). (WindyCityJess, written with AI assistance)
#include "lsp.h"
#include <string.h>

lspplayer_t gPlayer[MAXPLAYERS];
int nKickSprite = -1, nKickClock;
int cfg_headbob = 1;   // and the OSD's View Bob line (jfSW core bit 61, MiSTer_ViewBobOff, 2026-12-16)
int MiSTer_ViewBobOff(void);

extern short lsp_neartagsector, lsp_neartagwall, lsp_neartagsprite;
extern int lsp_neartaghitdist;

static int bobstep, bobcount[MAXPLAYERS];   // word_5174F, byte_58A94

void InitPlayer(int plr, int x, int y, int z, short ang, short sect)
{
    short spr = (short)insertsprite(sect, INANIMATE);
    spritetype *ps;

    gPlayer[plr].nSprite = spr;
    if (spr < 0) return;
    ps = &sprite[spr];
    ps->x = x; ps->y = y; ps->z = z + 0x2000;
    ps->cstat = 1 | 0x8000;    // blocking; the camera does not see itself
    ps->picnum = (short)(mapnum == 0 ? T0(PLAYER) : PLAYER);
    ps->shade = 0;
    ps->xrepeat = ps->yrepeat = 64;
    ps->ang = ang;
    ps->xvel = ps->yvel = ps->zvel = 0;
    ps->owner = (short)(plr * 4096);
    ps->lotag = 0;
    ps->clipdist = 32;
    gPlayer[plr].nNewWeapon = 999;
}

int isonwater(int snum)
{
    lspplayer_t *pl = &gPlayer[snum];
    return pl->sectnum != -1 && (sector[pl->sectnum].lotag == 4 || sector[pl->sectnum].lotag == 5)
        && lsp_klabs(pl->z - sector[pl->sectnum].floorz) <= 8192;
}

void UpdatePlayerLoc(int snum)
{
    lspplayer_t *pl = &gPlayer[snum];
    pl->ox = pl->x; pl->oy = pl->y; pl->oz = pl->z;
    pl->ozoom = pl->zoom;
    pl->ohoriz = pl->horiz + pl->nBobbing;
    pl->oang = pl->ang;
}

void calcRandomVariables(int snum)
{
    int v = krand();
    gPlayer[snum].nRandDamage1 = (short)(v % 9 + 7);
    gPlayer[snum].nRandDamage2 = (short)((v >> 5) % 5 + 6);
}

void savePlayersInventory(int snum)
{
    lspplayer_t *pl = &gPlayer[snum];
    pl->invWeapon = pl->nWeapon; pl->invChoosedWeapon = pl->nLastChoosedWeapon; pl->invMannaWeapon = pl->nLastManaWeapon;
    pl->invLastWeapon = pl->nLastWeapon; pl->invRand1 = pl->nRandDamage1; pl->invRand2 = pl->nRandDamage2;
}

void loadPlayersInventory(int snum)
{
    lspplayer_t *pl = &gPlayer[snum];
    pl->nWeapon = pl->invWeapon; pl->nLastChoosedWeapon = pl->invChoosedWeapon; pl->nLastManaWeapon = pl->invMannaWeapon;
    pl->nLastWeapon = pl->invLastWeapon; pl->nRandDamage1 = pl->invRand1; pl->nRandDamage2 = pl->invRand2;
}

static void playerclipmove(lspplayer_t *pl, int xvect, int yvect, int ceildist, int flordist)
{
    int x = pl->x, y = pl->y, z = pl->z;
    short sect = pl->sectnum;
    clipmove(&x, &y, &z, &sect, xvect, yvect, 128, ceildist, flordist, CLIPMASK0);
    if (sect != -1) { pl->x = x; pl->y = y; pl->z = z; pl->sectnum = sect; }
}

// The hub map's switches: the player picks a character at a wall (lotag 101, pictures 830..837), a
// difficulty at another (805..807), the sound setup walls open the options.
static void hubwall(int snum, short w)
{
    walltype *pw = &wall[w];
    if (pw->lotag == 102 || pw->lotag == 103) { lsp_menu_open(); return; }   // sound and music setup
    if (pw->lotag != 101) return;
    if (pw->picnum >= T0(830) && pw->picnum <= T0(837)) {   // choose the player
        if (oldchoose != 0) {
            wall[oldchoose].shade = 0;
            wall[oldchoose].picnum = oldpic;
        }
        pw->shade = -10;
        oldchoose = w;
        oldpic = pw->picnum;
        pw->picnum += 710;
        if (nDiffDoor >= 0) wall[nDiffDoor].cstat = 0;
        if (nDiffDoorBack >= 0) wall[nDiffDoorBack].cstat = 0;
        playsound(38);
    }
    if (pw->picnum >= T0(805) && pw->picnum <= T0(807)) {   // choose the difficulty: the game starts
        int nPlayersWeapon = 17;
        if (pw->picnum == T0(805)) nDifficult = 1;
        if (pw->picnum == T0(806)) nDifficult = 2;
        if (pw->picnum == T0(807)) nDifficult = 3;
        playsound(41);
        switch (oldpic - HUBBASE) {
        case 830: nPlayersWeapon = 17; break;
        case 831: nPlayersWeapon = 18; break;
        case 832: nPlayersWeapon = 19; break;
        case 833: nPlayersWeapon = 20; break;
        case 834: nPlayersWeapon = 21; break;
        case 835: nPlayersWeapon = 22; break;
        case 836: nPlayersWeapon = 23; break;
        case 837: nPlayersWeapon = 24; break;
        }
        lsp_setvisibility(15);
        nPlayerFirstWeapon = (short)nPlayersWeapon;
        lsp_newgame(1);
    }
    (void)snum;
}

void processinput(int snum)
{
    lspplayer_t *pl = &gPlayer[snum];
    int i, nexti, xvect, yvect, goalz, globhiz, globloz, globhihit, globlohit, onslime = 0;
    short ocstat;

    if (pl->nHealth <= 0) {   // dead: the view sinks to the floor
        if (pl->horiz < 300) pl->horiz += 4;
        if (pl->sectnum >= 0 && (sector[pl->sectnum].floorz - 1024) > pl->z) pl->z += 256;
        if (pl->horiz >= 200 && pl->nPlayerStatus != 1) {
            pl->nPlayerStatus = 1;
            pl->nWeaponState = 0;
            playsound(91);
        }
        if (lsp_screen == SCREEN_GAME && (pl->in.bits & 0x400)) {   // Use: the level again
            pl->nWeapon = nPlayerFirstWeapon;
            pl->nLastChoosedWeapon = 6;
            pl->nLastManaWeapon = 13;
            pl->nLastWeapon = 1;
            lsp_newgame(mapnum);
        }
        return;
    }
    if (nKickSprite != -1) {
        if (lockclock - nKickClock > 300) {
            playsoundat(93, nKickSprite);
            nKickClock = lockclock;
        }
    }
    if ((pl->in.xvel | pl->in.yvel | pl->nWeaponImpact) != 0) {
        xvect = pl->in.xvel;
        yvect = pl->in.yvel;
        if (pl->nWeaponImpact != 0) {
            int force = 3 * TICSPERFRAME * pl->nWeaponImpact;
            xvect += mulscale4(sintable[(pl->nWeaponImpactAngle + 512) & 0x7FF], force);
            yvect += mulscale4(sintable[pl->nWeaponImpactAngle & 0x7FF], force);
            pl->nWeaponImpact = 0;
        }
        if (pl->noclip || lsp_osdclip) {
            pl->x += xvect >> 14;
            pl->y += yvect >> 14;
            updatesector(pl->x, pl->y, &pl->sectnum);
            if (pl->sectnum >= 0) changespritesect(pl->nSprite, pl->sectnum);
        } else
            playerclipmove(pl, xvect, yvect, 1024, 1024);
    }
    if (!(pl->noclip || lsp_osdclip) && pl->sectnum >= 0) {
        int x = pl->x, y = pl->y, z = pl->z;
        short sect = pl->sectnum;
        pushmove(&x, &y, &z, &sect, 128, 1024, 1024, CLIPMASK0);
        pl->x = x; pl->y = y; pl->z = z;
        if (sect != pl->sectnum && sect != -1) {
            pl->sectnum = sect;
            changespritesect(pl->nSprite, sect);
        }
    }
    if (pl->in.angvel != 0) {
        pl->ang += pl->in.angvel * TICSPERFRAME / 16.0f;
        pl->ang = lsp_clampangle(pl->ang);
    }
    if (pl->sectnum < 0) return;

    ocstat = sprite[pl->nSprite].cstat;
    sprite[pl->nSprite].cstat &= ~1;
    getzrange(pl->x, pl->y, pl->z, pl->sectnum, &globhiz, &globhihit, &globloz, &globlohit, 128, CLIPMASK0);
    sprite[pl->nSprite].cstat = ocstat;

    if ((pl->in.bits & 8) && pl->horiz > 0) pl->horiz -= 8;      // look down
    if ((pl->in.bits & 4) && pl->horiz < 200) pl->horiz += 8;    // look up
    pl->horiz = (float)lsp_clamp((int)(pl->horiz + pl->in.horiz), 0, 200);

    goalz = globloz - 0x2000;
    // Ken's slime sector: slow and hurting
    if (pl->sectnum > 0 && (sector[pl->sectnum].lotag == 4 || sector[pl->sectnum].lotag == 5)) {
        int v23 = lockclock - pl->nSlimeDamageCount, depth;
        if (v23 > 120) {
            if (sector[pl->sectnum].lotag == 4 && pl->nHealth > 0) changehealth(snum, -3);
            pl->nSlimeDamageCount = lockclock;
        }
        depth = v23 >> 5;
        if (depth > 2) depth = 1;
        onslime = 1;
        if ((globlohit & 0xc000) != 49152) {   // not on a sprite
            goalz = globloz - ((depth + 8) << 8);
            if (pl->z >= goalz - 512) playerclipmove(pl, -TICSPERFRAME << 14, -TICSPERFRAME << 14, 4 << 8, 4 << 8);
        }
    } else
        pl->nSlimeDamageCount = lockclock;

    if (goalz < globhiz + 4096) goalz = (globloz + globhiz) >> 1;
    if (pl->in.bits & 1) {          // jump
        if (pl->z >= globloz - 8192) goalz -= (48 << 8);
    } else if (pl->in.bits & 2) {   // crouch
        if (pl->z < (sector[pl->sectnum].floorz - 2048)) goalz += (12 << 8);
    }
    // a sloped floor drawn from a height map (floorstat 2 with a tile as the map)
    if (pl->sectnum > 0 && (sector[pl->sectnum].floorstat & 2)) {
        int t = sector[pl->sectnum].floorheinum;
        if (t >= 0 && t < MAXTILES && tilesizx[t] > 0) {
            const unsigned char *data;
            if (!waloff[t]) loadtile((short)t);
            data = (const unsigned char *)waloff[t];
            if (data) goalz -= ((data[0] + (((pl->x >> 4) & 63) << 6) + ((pl->y >> 4) & 63)) << 8);
        }
    }
    if (goalz != pl->z) {
        if (goalz > pl->z) pl->hvel += TICSPERFRAME << 6;
        if (onslime) {
            if (goalz < pl->z) pl->hvel += (TICSPERFRAME * (goalz - pl->z)) >> 5;
        } else {
            if (goalz < pl->z) pl->hvel = (TICSPERFRAME * (goalz - pl->z)) >> 5;
        }
        pl->z += pl->hvel;
        if (globloz - 1024 < pl->z) { pl->z = globloz - 1024; pl->hvel = 0; }
        if (globhiz + 1024 > pl->z) { pl->z = globhiz + 1024; pl->hvel = 0; }
    }
    if (pl->gViewMode == kView2D) {
        if ((pl->in.bits & 0x20) && pl->zoom > 48) pl->zoom -= pl->zoom >> 4;
        if ((pl->in.bits & 0x10) && pl->zoom < 4096) pl->zoom += pl->zoom >> 4;
    }
    setsprite(pl->nSprite, pl->x, pl->y, pl->z + 0x2000);
    sprite[pl->nSprite].ang = (short)pl->ang;

    if (pl->sectnum < 0 || pl->sectnum >= numsectors || globhiz + 2048 > globloz) changehealth(snum, -TICSPERFRAME);   // crushed

    if (pl->in.bits & 0x400) {   // Use
        short sect = pl->sectnum;
        if (sector[sect].hitag == 0 && (sector[sect].lotag == 20 || sector[sect].lotag == 21)) operatesector(sect);
        neartag(pl->x, pl->y, pl->z + (8 << 8), pl->sectnum, (short)pl->ang, &lsp_neartagsector, &lsp_neartagwall, &lsp_neartagsprite, &lsp_neartaghitdist, 1024, 3);
        if (lsp_neartagwall >= 0) {
            if (mapnum == 0) hubwall(snum, lsp_neartagwall);
            else {   // Ken's water fountain
                walltype *pw = &wall[lsp_neartagwall];
                if (pw->overpicnum == 54) { pw->overpicnum = 53; waterfountainwall[snum] = lsp_neartagwall; }
                else if (pw->picnum == 54) { pw->picnum = 53; waterfountainwall[snum] = lsp_neartagwall; }
                if (waterfountainwall[snum] >= 0) {
                    waterfountaincnt[snum] -= TICSPERFRAME;
                    while (waterfountaincnt[snum] < 0) {
                        waterfountaincnt[snum] += 120;
                        changehealth(snum, 2);
                    }
                }
            }
        }
        if (lsp_neartagsector >= 0) {   // one-time triggers
            if (sector[lsp_neartagsector].hitag == 0) operatesector(lsp_neartagsector);
        }
        if (lsp_neartagwall >= 0 && wall[lsp_neartagwall].lotag == 2) {
            walltype *pw = &wall[lsp_neartagwall];
            for (i = 0; i < numsectors; i++)
                if (sector[i].hitag == pw->hitag && sector[i].lotag != 1) operatesector(i);
            i = headspritestat[0];
            while (i != -1) {
                nexti = nextspritestat[i];
                if (sprite[i].hitag == pw->hitag) operatesprite(i);
                i = nexti;
            }
            switch (pw->overpicnum) {   // the switches change their picture
            case 730: pw->overpicnum = 731; pw->lotag = 0; pw->hitag = 0; playsound(20); break;
            case 732: pw->overpicnum = 733; pw->lotag = 0; pw->hitag = 0; playsound(25); break;
            case 734: pw->overpicnum = 735; playsound(87); break;
            case 735: pw->overpicnum = 734; playsound(87); break;
            case 736: pw->overpicnum = 737; playsound(85); break;
            case 737: pw->overpicnum = 736; playsound(85); break;
            }
        }
    }
    if (mapnum > 0) {
        if (pl->in.bits & 0x800) weaponfire(snum);
        moveweapons(snum);
        switch ((pl->in.bits >> 14) & 7) {
        case 1: case 2: case 3: switchweapgroup(snum, (pl->in.bits >> 14) & 3); break;
        case 4: prevweapon(snum); break;
        case 5: nextweapon(snum); break;
        case 6: switchweapon(snum, pl->nLastWeapon); break;
        }
    }
    if (bobstep != 0 || lsp_klabs(pl->in.xvel) >= 65536 || lsp_klabs(pl->in.yvel) >= 65536) {
        if (bobcount[snum] >= 4) {
            pl->nBobCount = (short)((pl->nBobCount + 1) & 0xF);
            weaponbobbing(snum);
            if (cfg_headbob && !MiSTer_ViewBobOff()) pl->nBobbing = (float)(8 - lsp_klabs(8 - pl->nBobCount));
            bobstep = 1;
        }
        bobstep = 0;
        bobcount[snum]++;
    } else {
        bobcount[snum] = 0;
        pl->nBobCount = 0;
        pl->nBobbing = 0;
    }
}

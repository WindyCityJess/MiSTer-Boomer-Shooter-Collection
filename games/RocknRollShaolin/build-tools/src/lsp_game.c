// Rock'n Shaolin on the MiSTer: the game (Screens/GameScreen.java): a new game, a board, a move,
// a frame. (WindyCityJess, written with AI assistance)
#include "lsp.h"
#include <stdio.h>
#include <string.h>

// the 35 maps: number as "book, chapter, verse" (b, c, v digits of num), the next map for the
// three exits (99 = the end), the song
const lspmap_t lspmaps[NUMMAPS] = {
    { 111, { 1, 1, 1 }, 4 }, { 111, { 2, 3, 0 }, 9 }, { 121, { 3, 4, 5 }, 11 }, { 131, { 4, 5, 0 }, 9 }, { 211, { 5, 6, 7 }, 1 },
    { 221, { 6, 7, 0 }, 12 }, { 231, { 7, 8, 0 }, 11 }, { 112, { 8, 0, 0 }, 13 }, { 122, { 9, 10, 0 }, 16 }, { 132, { 10, 0, 0 }, 13 },
    { 142, { 11, 0, 0 }, 1 }, { 152, { 12, 0, 0 }, 16 }, { 113, { 13, 0, 0 }, 6 }, { 123, { 14, 0, 0 }, 17 }, { 133, { 15, 16, 0 }, 6 },
    { 143, { 16, 17, 0 }, 17 }, { 153, { 17, 0, 0 }, 6 }, { 114, { 18, 0, 0 }, 10 }, { 214, { 19, 0, 0 }, 14 }, { 115, { 20, 21, 0 }, 1 },
    { 125, { 22, 0, 0 }, 9 }, { 135, { 22, 0, 0 }, 1 }, { 145, { 23, 0, 0 }, 9 }, { 155, { 24, 0, 0 }, 6 }, { 165, { 25, 0, 0 }, 9 },
    { 116, { 26, 27, 0 }, 7 }, { 126, { 27, 28, 0 }, 11 }, { 136, { 29, 0, 0 }, 7 }, { 146, { 29, 30, 0 }, 17 }, { 216, { 30, 31, 0 }, 6 },
    { 226, { 31, 32, 0 }, 7 }, { 236, { 32, 0, 0 }, 11 }, { 246, { 33, 0, 0 }, 6 }, { 117, { 99, 99, 99 }, 4 }, { 117, { 99, 99, 99 }, 4 },
};

int lockclock, totalmoves;
int mapnum = -1;
short nDifficult = 1;
short nPlayerFirstWeapon = 17;
int oldchoose;
short oldpic;
int book, chapter, verse;
short nNextMap;
int nMusicClock;
int gPaused;
int recstat;
int gameclock;
static int gNameShowTime;

static void updatechapter(int map)
{
    int mnum = lspmaps[map].num;
    book = (mnum % 100) % 10;
    chapter = mnum / 100;
    verse = (mnum % 100) / 10;
}

void lsp_newgame(int num)
{
    int i;
    if (num < 0 || num >= NUMMAPS) return;
    mapnum = num;
    for (i = connecthead; i >= 0; i = connectpoint2[i]) {
        gPlayer[i].nHealth = MAXHEALTH;
        gPlayer[i].nMana = MAXMANNA;
        memset(gPlayer[i].nAmmo, 0, sizeof gPlayer[i].nAmmo);
        gPlayer[i].nAmmo[1] = 100;
        gPlayer[i].nAmmo[7] = 1;
        calcRandomVariables(i);
    }
    updatechapter(mapnum);
    if (lsp_prepareboard() == 0) lsp_setscreen(SCREEN_GAME);
}

void lsp_changemap(int num)
{
    if (num < 0 || num >= NUMMAPS) return;
    mapnum = num;
    updatechapter(mapnum);
    if (lsp_prepareboard() == 0) lsp_setscreen(SCREEN_GAME);
}

// 1 when the game is over
int lsp_nextmap(void)
{
    int nextmap;
    if (nNextMap < 1 || nNextMap > 3) nNextMap = 1;
    nextmap = lspmaps[mapnum].nextmap[nNextMap - 1];
    nNextMap = 0;
    if (nextmap == 99) return 1;
    if (nextmap == 0) nextmap = 1;
    lsp_changemap(nextmap);
    return 0;
}

static void firstweapondamage(lspplayer_t *pl)
{
    switch (nPlayerFirstWeapon) {
    case 18: pl->nFirstWeaponDamage = 9; pl->nSecondWeaponDamage = 18; break;
    case 19: pl->nFirstWeaponDamage = 7; pl->nSecondWeaponDamage = 21; break;
    case 20: pl->nFirstWeaponDamage = 9; pl->nSecondWeaponDamage = 18; break;
    case 21: pl->nFirstWeaponDamage = 8; pl->nSecondWeaponDamage = 18; break;
    case 22: pl->nFirstWeaponDamage = 6; pl->nSecondWeaponDamage = 17; break;
    case 23: pl->nFirstWeaponDamage = 6; pl->nSecondWeaponDamage = 16; break;
    case 24: pl->nFirstWeaponDamage = pl->nRandDamage1; pl->nSecondWeaponDamage = pl->nRandDamage1 + pl->nRandDamage2; break;
    default: pl->nFirstWeaponDamage = 9; pl->nSecondWeaponDamage = 16; break;
    }
}

int lsp_prepareboard(void)
{
    int x, y, z, i, j, k = 0, s, dax, day, dax2, day2, base;
    short ang, sect, startwall, endwall, dasector, w;

    stopmusic();
    stopallsounds();
    base = mapnum == 0 ? HUBBASE : 0;
    lsp_tilebase(base);
    if (lsp_loadmap(mapnum, &x, &y, &z, &ang, &sect)) return -1;
    if (sect < 0) return -1;

    for (i = connecthead; i >= 0; i = connectpoint2[i]) {
        lspplayer_t *pl = &gPlayer[i];
        if (mapnum > 1) savePlayersInventory(i);
        memset(&pl->in, 0, sizeof pl->in);
        pl->x = pl->ox = x; pl->y = pl->oy = y; pl->z = pl->oz = z;
        pl->ang = pl->oang = (float)ang;
        pl->osectnum = pl->sectnum = sect;
        pl->horiz = pl->ohoriz = 100;
        pl->nBobbing = 0;
        pl->gViewMode = kView3D;
        pl->zoom = pl->ozoom = 768;
        pl->nSprite = -1;
        pl->hvel = 0;
        pl->nWeaponState = 0;
        pl->nBobCount = 0;
        pl->nWeaponSeq = 0;
        pl->nWeapon = nPlayerFirstWeapon;
        pl->nLastChoosedWeapon = 6;
        pl->nLastManaWeapon = 13;
        pl->nPlayerStatus = lsp_osdgod && mapnum > 0 ? 5 : 0;
        pl->nWarped = 0;
        pl->nNewWeapon = 999;
        pl->isWeaponsSwitching = 0;
        pl->nWeaponImpact = 0;
        pl->noclip = 0;
        firstweapondamage(pl);
    }
    lsp_setvisibility(15);
    pskyoff[0] = pskyoff[1] = pskyoff[2] = pskyoff[3] = 0;
    parallaxtype = 0;
    parallaxyoffs = 256;
    pskybits = 2;
    totalmoves = 0;
    nNextMap = 0;
    resetQuotes();
    for (i = 0; i < MAXPLAYERS; i++) { waterfountainwall[i] = -1; waterfountaincnt[i] = 0; }
    warpsectorcnt = warpsector2cnt = xpanningsectorcnt = floorpanningcnt = 0;
    swingcnt = revolvecnt = subwaytrackcnt = dragsectorcnt = 0;
    nKickSprite = -1;
    nTrainWall = nDiffDoor = nDiffDoorBack = -1;
    initanimations();

    for (i = 0; i < numsectors; i++) {
        sectortype *sec = &sector[i];
        switch (sec->ceilingpicnum - base) {
        case 250: sec->ceilingpicnum = (short)(252 + base); break;
        case 251: sec->ceilingpicnum = (short)(255 + base); break;
        case 254: sec->ceilingpicnum = (short)(253 + base); break;
        }
        switch (sec->floorpicnum - base) {
        case 250: sec->floorpicnum = (short)(252 + base); break;
        case 251: sec->floorpicnum = (short)(255 + base); break;
        case 254: sec->floorpicnum = (short)(253 + base); break;
        }
        switch (sec->lotag) {
        case 4: case 5:
            if (floorpanningcnt < 16) floorpanninglist[floorpanningcnt++] = (short)i;
            break;
        case 10:
            if (warpsectorcnt < 16) warpsectorlist[warpsectorcnt++] = (short)i;
            break;
        case 11:
            if (xpanningsectorcnt < 16) xpanningsectorlist[xpanningsectorcnt++] = (short)i;
            break;
        case 12:   // a drag sector: a floor piece that slides back and forth
            if (dragsectorcnt >= 16) break;
            dax = 0x7fffffff; day = 0x7fffffff; dax2 = (int)0x80000000; day2 = (int)0x80000000;
            startwall = sec->wallptr;
            endwall = (short)(startwall + sec->wallnum - 1);
            k = startwall;
            for (j = startwall; j <= endwall; j++) {
                if (wall[j].x < dax) dax = wall[j].x;
                if (wall[j].y < day) day = wall[j].y;
                if (wall[j].x > dax2) dax2 = wall[j].x;
                if (wall[j].y > day2) day2 = wall[j].y;
                if (wall[j].lotag == 3) k = j;
            }
            dragxdir[dragsectorcnt] = dragydir[dragsectorcnt] = 0;
            if (wall[k].x == dax) dragxdir[dragsectorcnt] = -16;
            if (wall[k].y == day) dragydir[dragsectorcnt] = -16;
            if (wall[k].x == dax2) dragxdir[dragsectorcnt] = 16;
            if (wall[k].y == day2) dragydir[dragsectorcnt] = 16;
            dasector = wall[startwall].nextsector;
            if (dasector < 0) break;
            dragx1[dragsectorcnt] = 0x7fffffff; dragy1[dragsectorcnt] = 0x7fffffff;
            dragx2[dragsectorcnt] = (int)0x80000000; dragy2[dragsectorcnt] = (int)0x80000000;
            startwall = sector[dasector].wallptr;
            endwall = (short)(startwall + sector[dasector].wallnum - 1);
            for (j = startwall; j <= endwall; j++) {
                if (wall[j].x < dragx1[dragsectorcnt]) dragx1[dragsectorcnt] = wall[j].x;
                if (wall[j].y < dragy1[dragsectorcnt]) dragy1[dragsectorcnt] = wall[j].y;
                if (wall[j].x > dragx2[dragsectorcnt]) dragx2[dragsectorcnt] = wall[j].x;
                if (wall[j].y > dragy2[dragsectorcnt]) dragy2[dragsectorcnt] = wall[j].y;
            }
            dragx1[dragsectorcnt] += (wall[sec->wallptr].x - dax);
            dragy1[dragsectorcnt] += (wall[sec->wallptr].y - day);
            dragx2[dragsectorcnt] -= (dax2 - wall[sec->wallptr].x);
            dragy2[dragsectorcnt] -= (day2 - wall[sec->wallptr].y);
            dragfloorz[dragsectorcnt] = sec->floorz;
            dragsectorlist[dragsectorcnt++] = (short)i;
            sec->floorstat |= 64;
            break;
        case 13:   // swing doors
            startwall = sec->wallptr;
            endwall = (short)(startwall + sec->wallnum - 1);
            for (j = startwall; j <= endwall && swingcnt < MAXSWINGDOORS; j++) {
                if (wall[j].lotag == 4) {
                    swingdoor_t *sd = &swingdoor[swingcnt];
                    k = wall[wall[wall[wall[j].point2].point2].point2].point2;
                    if (wall[j].x == wall[k].x && wall[j].y == wall[k].y) {   // opens counterclockwise
                        sd->wall[0] = j;
                        sd->wall[1] = wall[j].point2;
                        sd->wall[2] = wall[wall[j].point2].point2;
                        sd->wall[3] = wall[wall[wall[j].point2].point2].point2;
                        sd->angopen = 1536; sd->angclosed = 0; sd->angopendir = -1;
                    } else {   // opens clockwise
                        sd->wall[0] = wall[j].point2;
                        sd->wall[1] = j;
                        sd->wall[2] = lastwall((short)j);
                        sd->wall[3] = lastwall((short)sd->wall[2]);
                        sd->angopen = 512; sd->angclosed = 0; sd->angopendir = 1;
                    }
                    for (k = 0; k < 4; k++) { sd->x[k] = wall[sd->wall[k]].x; sd->y[k] = wall[sd->wall[k]].y; }
                    sd->sector = i;
                    sd->ang = sd->angclosed;
                    sd->anginc = 0;
                    swingcnt++;
                }
            }
            break;
        case 14:   // a revolving door
            if (revolvecnt >= 4) break;
            startwall = sec->wallptr;
            endwall = (short)(startwall + sec->wallnum - 1);
            dax = 0; day = 0;
            for (j = startwall; j <= endwall; j++) { dax += wall[j].x; day += wall[j].y; }
            revolvepivotx[revolvecnt] = dax / (endwall - startwall + 1);
            revolvepivoty[revolvecnt] = day / (endwall - startwall + 1);
            k = 0;
            for (j = startwall; j <= endwall && k < 48; j++) { revolvex[revolvecnt][k] = wall[j].x; revolvey[revolvecnt][k] = wall[j].y; k++; }
            revolvesector[revolvecnt] = (short)i;
            revolveang[revolvecnt] = 0;
            revolvecnt++;
            break;
        case 15:   // the subway
            if (subwaytrackcnt >= 5) break;
            subwaytracksector[subwaytrackcnt][0] = (short)i;
            subwaystopcnt[subwaytrackcnt] = 0;
            dax = 0x7fffffff; day = 0x7fffffff; dax2 = (int)0x80000000; day2 = (int)0x80000000;
            startwall = sec->wallptr;
            endwall = (short)(startwall + sec->wallnum - 1);
            for (j = startwall; j <= endwall; j++) {
                if (wall[j].x < dax) dax = wall[j].x;
                if (wall[j].y < day) day = wall[j].y;
                if (wall[j].x > dax2) dax2 = wall[j].x;
                if (wall[j].y > day2) day2 = wall[j].y;
            }
            for (j = startwall; j <= endwall; j++) {
                if (wall[j].lotag == 5) {
                    if (wall[j].x > dax && wall[j].y > day && wall[j].x < dax2 && wall[j].y < day2) subwayx[subwaytrackcnt] = wall[j].x;
                    else if (subwaystopcnt[subwaytrackcnt] < 8) subwaystop[subwaytrackcnt][subwaystopcnt[subwaytrackcnt]++] = wall[j].x;
                }
            }
            for (j = 1; j < subwaystopcnt[subwaytrackcnt]; j++)
                for (k = 0; k < j; k++)
                    if (subwaystop[subwaytrackcnt][j] < subwaystop[subwaytrackcnt][k]) {
                        s = subwaystop[subwaytrackcnt][j];
                        subwaystop[subwaytrackcnt][j] = subwaystop[subwaytrackcnt][k];
                        subwaystop[subwaytrackcnt][k] = s;
                    }
            subwaygoalstop[subwaytrackcnt] = 0;
            for (j = 0; j < subwaystopcnt[subwaytrackcnt]; j++)
                if (lsp_klabs(subwaystop[subwaytrackcnt][j] - subwayx[subwaytrackcnt]) < lsp_klabs(subwaystop[subwaytrackcnt][subwaygoalstop[subwaytrackcnt]] - subwayx[subwaytrackcnt]))
                    subwaygoalstop[subwaytrackcnt] = j;
            subwaytrackx1[subwaytrackcnt] = dax; subwaytracky1[subwaytrackcnt] = day;
            subwaytrackx2[subwaytrackcnt] = dax2; subwaytracky2[subwaytrackcnt] = day2;
            subwaynumsectors[subwaytrackcnt] = 1;
            for (j = 0; j < numsectors; j++) {
                if (j == i) continue;
                startwall = sector[j].wallptr;
                if (wall[startwall].x > subwaytrackx1[subwaytrackcnt] && wall[startwall].y > subwaytracky1[subwaytrackcnt]
                    && wall[startwall].x < subwaytrackx2[subwaytrackcnt] && wall[startwall].y < subwaytracky2[subwaytrackcnt]) {
                    if (sector[j].lotag == 16) sector[j].lotag = 17;   // a subway door
                    if (sector[j].floorz != sec->floorz) { sector[j].ceilingstat |= 64; sector[j].floorstat |= 64; }
                    if (subwaynumsectors[subwaytrackcnt] < 128) subwaytracksector[subwaytrackcnt][subwaynumsectors[subwaytrackcnt]++] = (short)j;
                }
            }
            subwayvel[subwaytrackcnt] = 64;
            subwaypausetime[subwaytrackcnt] = 2400;
            subwaytrackcnt++;
            break;
        case 30:
            if (warpsector2cnt < 32) warpsector2list[warpsector2cnt++] = (short)i;
            break;
        case 99: case 98: case 97:
            if (cfg_showexit) show2dsector[i >> 3] |= (unsigned char)(1 << (i & 7));
            break;
        }
        for (s = headspritesect[i]; s != -1; s = nextspritesect[s]) {
            int pic = sprite[s].picnum - base;
            if (tilesizx[sprite[s].picnum] <= 0 || tilesizy[sprite[s].picnum] <= 0) sprite[s].cstat &= ~1;
            if (pic == 51 && mapnum == 0) nKickSprite = s;
            if (pic >= 186 && pic <= 189) sprite[s].cstat &= ~48;   // fire
            if ((pic >= 186 && pic <= 189) || (pic >= 601 && pic <= 609) || (pic >= 700 && pic <= 703) || (pic >= 705 && pic <= 707)
                || (pic >= 710 && pic <= 714) || (pic >= 720 && pic <= 725) || pic == 727)
                sprite[s].cstat &= ~257;   // things to pick up are not solid
        }
    }
    ypanningwallcnt = 0;
    for (w = 0; w < numwalls; w++) {
        if (wall[w].lotag == 1 && ypanningwallcnt < 16) ypanningwalllist[ypanningwallcnt++] = w;
        if ((wall[w].cstat & 1) && wall[w].nextwall != -1) wall[wall[w].nextwall].cstat |= 1;   // the Java port's blocked masked walls fix
        if (mapnum == 0) {
            if (wall[w].lotag == 121) nTrainWall = w;             // the train's finish wall
            else if (wall[w].lotag == 124) nDiffDoor = w;         // the door to the difficulty room
            else if (wall[w].lotag == 125) nDiffDoorBack = w;
        }
    }
    bActiveTrain = 0;
    inienemies();
    for (i = connecthead; i >= 0; i = connectpoint2[i]) {
        InitPlayer(i, x, y, z, ang, sect);
        if (mapnum > 1) loadPlayersInventory(i);
    }
    // the Java port's fixes of four maps
    if (mapnum == 4 && numsectors > 82 && sector[82].hitag == 0 && sector[82].lotag == 20) sector[82].lotag = 21;
    if (mapnum == 11 && numsectors > 22 && sector[22].floorz == -2048 && sector[22].lotag == 2 && sector[22].hitag == 3) {
        sector[22].floorz += 4096;
        for (s = headspritesect[22]; s != -1; s = nextspritesect[s]) sprite[s].z += 4096;
        sector[22].lotag = 1;
    }
    if (mapnum == 21 && numsectors > 32 && sector[32].ceilingz == sector[32].floorz && sector[32].lotag == 8 && sector[32].hitag == 2) {
        sector[32].ceilingz -= 8192;
        sector[32].floorz += 8192;
        sector[32].hitag = 0;
    }
    if (mapnum == 32 && numsectors > 29 && sector[29].floorz == -5120 && sector[29].lotag == 30) sector[29].floorz += 8192;

    resetQuotes();
    GrabPalette();
    randomseed = 17;
    lsp_input_reset();
    startmusic(lspmaps[mapnum].music - 1);
    gNameShowTime = totalclock + 500;
    gameclock = totalclock;
    lockclock = 0;
    gPaused = 0;
    buildprintf("lsp: map %d ready (%db %dc %dv)\n", mapnum, book, chapter, verse);
    return 0;
}

static int setOverHead(int mode)
{
    switch (mode) {
    case kView3D: return kView2D;
    case kView2D: return kView2DIcon;
    }
    return kView3D;
}

void lsp_processframe(void)
{
    short i;

    FixPalette();
    for (i = connecthead; i >= 0; i = connectpoint2[i]) {
        if (gPlayer[i].in.bits & (1 << 17)) {
            gPaused = !gPaused;
            lsp_music_pause(gPaused);
        }
    }
    lockclock += TICSPERFRAME;
    if (gPaused || lsp_menu_isopen()) return;

    if (lsp_osdtriggers & 1) {   // Give All
        lspplayer_t *pl = &gPlayer[myconnectindex];
        int k;
        for (k = 1; k < 13; k++) pl->nAmmo[k] = 160;
        pl->nMana = MAXMANNA;
        pl->nHealth = MAXHEALTH;
        viewSetMessage("Everything");
    }
    if ((lsp_osdtriggers & 2) && mapnum > 0 && nNextMap == 0) {   // Next Level
        nNextMap = 1;
        startmusic(1);
        stopallsounds();
        lsp_setscreen(SCREEN_STATS);
        return;
    }
    for (i = connecthead; i >= 0; i = connectpoint2[i]) {
        UpdatePlayerLoc(i);
        processinput(i);
        checktouchsprite(i);
    }
    MarkSectorSeen(gPlayer[myconnectindex].sectnum);
    if (followmode) {
        followa += (int)followang;
        followx += (followvel * sintable[(512 + 2048 - followa) & 2047]) >> 10;
        followy += (followvel * sintable[(1024 - followa) & 2047]) >> 10;
        followx += (followsvel * sintable[(1024 - followa) & 2047]) >> 10;
        followy -= (followsvel * sintable[(512 + 2048 - followa) & 2047]) >> 10;
    }
    doanimations(TICSPERFRAME);
    tagcode();
    statuslistcode();
    updatesounds();
    totalmoves++;
}

// the keys of the frame that are not moves
static void framekeys(void)
{
    lspplayer_t *pl = &gPlayer[myconnectindex];
    if (lsp_keypressed(0x0f) || lsp_padpressed(6)) {   // Tab, the pad's Map
        pl->gViewMode = (unsigned char)setOverHead(pl->gViewMode);
    }
    if (lsp_keypressed(0x21)) {   // F: follow mode of the map
        followmode = !followmode;
        if (followmode) { followx = pl->x; followy = pl->y; followa = (int)pl->ang; }
        viewSetMessage("Follow mode %s", followmode ? "ON" : "OFF");
    }
    if (pl->gViewMode != kView3D) {
        if (keystatus[0x0d]) pl->zoom += pl->zoom >> 4;   // =
        if (keystatus[0x0c]) pl->zoom -= pl->zoom >> 4;   // -
        pl->zoom = lsp_clamp(pl->zoom, 48, 2048);
    }
}

void lsp_gameframe(void)
{
    int smoothratio = ((totalclock - gameclock) << 16) / TICSPERFRAME;
    char buf[64];

    smoothratio = lsp_clamp(smoothratio, 0, 65536);
    framekeys();
    drawscreen(screenpeek, smoothratio);
    if (mapnum > 0) {
        if (gPlayer[screenpeek].gViewMode != kView2DIcon && gPlayer[screenpeek].nHealth > 0 && !isonwater(screenpeek)) drawweapons(screenpeek);
        drawbar(10, 200 - 50, cfg_hudsize, myconnectindex);
        viewDrawStats(10, 200 - 50, cfg_hudsize);
    }
    viewDisplayMessage();
    if (gPlayer[myconnectindex].gViewMode != kView3D) {
        int y = 25;
        if (followmode) { lsp_text(20, y, "Follow mode", 4, 0, 1); y += 10; }
        sprintf(buf, "%db %dc %dv", book, chapter, verse);
        lsp_text(20, y, buf, 4, 0, 1);
    }
    if (totalclock < gNameShowTime && mapnum > 0 && !lsp_menu_isopen()) {
        sprintf(buf, "%db %dc %dv", book, chapter, verse);
        lsp_textcenter(100, buf, 70, 1);
    }
    if (gPaused && !lsp_menu_isopen()) lsp_textcenter(100, "GAME PAUSED", 4, 1);
}

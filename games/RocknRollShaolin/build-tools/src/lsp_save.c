// Rock'n Shaolin on the MiSTer: saved games. One slot for now: the engine's map arrays, the
// sprite lists, the players and the game's globals, in the game's folder as shaolin0.sav.
// (WindyCityJess, written with AI assistance)
#include "lsp.h"
#include <stdio.h>
#include <string.h>

#define SAVESIGN "LSPM0001"

static const char *savename(int slot)
{
    static char name[32];
    sprintf(name, "shaolin%d.sav", slot);
    return name;
}

#define W(v) fwrite(&(v), sizeof(v), 1, f)
#define R(v) if (fread(&(v), sizeof(v), 1, f) != 1) goto bad

int lsp_saveexists(int slot)
{
    FILE *f = fopen(savename(slot), "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

int lsp_savegame(int slot)
{
    FILE *f = fopen(savename(slot), "wb");
    int i;
    if (!f) return -1;
    fwrite(SAVESIGN, 8, 1, f);
    W(mapnum); W(nDifficult); W(nPlayerFirstWeapon); W(lockclock); W(totalmoves); W(oldchoose); W(oldpic);
    W(numsectors); W(numwalls);
    fwrite(sector, sizeof(sectortype), numsectors, f);
    fwrite(wall, sizeof(walltype), numwalls, f);
    fwrite(sprite, sizeof(spritetype), MAXSPRITES, f);
    fwrite(headspritesect, sizeof(short), MAXSECTORS + 1, f);
    fwrite(headspritestat, sizeof(short), MAXSTATUS + 1, f);
    fwrite(prevspritesect, sizeof(short), MAXSPRITES, f);
    fwrite(prevspritestat, sizeof(short), MAXSPRITES, f);
    fwrite(nextspritesect, sizeof(short), MAXSPRITES, f);
    fwrite(nextspritestat, sizeof(short), MAXSPRITES, f);
    fwrite(gPlayer, sizeof(lspplayer_t), MAXPLAYERS, f);
    fwrite(gEnemyClock, sizeof gEnemyClock, 1, f);
    fwrite(gMoveStatus, sizeof gMoveStatus, 1, f);
    fwrite(nKills, sizeof nKills, 1, f); fwrite(nTotalKills, sizeof nTotalKills, 1, f);
    W(nEnemyKills); W(nEnemyMax);
    W(nDiffDoor); W(nDiffDoorBack); W(nTrainWall); W(bActiveTrain); W(bTrainSoundSwitch);
    W(visibility); W(randomseed);
    fwrite(show2dsector, sizeof show2dsector, 1, f); fwrite(show2dwall, sizeof show2dwall, 1, f); fwrite(show2dsprite, sizeof show2dsprite, 1, f);
    W(gAnimationCount); fwrite(gAnimationData, sizeof gAnimationData, 1, f);
    fwrite(waterfountainwall, sizeof waterfountainwall, 1, f); fwrite(waterfountaincnt, sizeof waterfountaincnt, 1, f);
    W(ypanningwallcnt); fwrite(ypanningwalllist, sizeof ypanningwalllist, 1, f);
    W(floorpanningcnt); fwrite(floorpanninglist, sizeof floorpanninglist, 1, f);
    W(warpsectorcnt); fwrite(warpsectorlist, sizeof warpsectorlist, 1, f);
    W(xpanningsectorcnt); fwrite(xpanningsectorlist, sizeof xpanningsectorlist, 1, f);
    W(warpsector2cnt); fwrite(warpsector2list, sizeof warpsector2list, 1, f);
    W(subwaytrackcnt); fwrite(subwaytracksector, sizeof subwaytracksector, 1, f); fwrite(subwaynumsectors, sizeof subwaynumsectors, 1, f);
    fwrite(subwaystop, sizeof subwaystop, 1, f); fwrite(subwaystopcnt, sizeof subwaystopcnt, 1, f);
    fwrite(subwaytrackx1, sizeof subwaytrackx1, 1, f); fwrite(subwaytracky1, sizeof subwaytracky1, 1, f);
    fwrite(subwaytrackx2, sizeof subwaytrackx2, 1, f); fwrite(subwaytracky2, sizeof subwaytracky2, 1, f);
    fwrite(subwayx, sizeof subwayx, 1, f); fwrite(subwaygoalstop, sizeof subwaygoalstop, 1, f);
    fwrite(subwayvel, sizeof subwayvel, 1, f); fwrite(subwaypausetime, sizeof subwaypausetime, 1, f);
    W(revolvecnt); fwrite(revolvesector, sizeof revolvesector, 1, f); fwrite(revolveang, sizeof revolveang, 1, f);
    fwrite(revolvex, sizeof revolvex, 1, f); fwrite(revolvey, sizeof revolvey, 1, f);
    fwrite(revolvepivotx, sizeof revolvepivotx, 1, f); fwrite(revolvepivoty, sizeof revolvepivoty, 1, f);
    W(swingcnt); fwrite(swingdoor, sizeof swingdoor, 1, f);
    W(dragsectorcnt); fwrite(dragsectorlist, sizeof dragsectorlist, 1, f); fwrite(dragxdir, sizeof dragxdir, 1, f); fwrite(dragydir, sizeof dragydir, 1, f);
    fwrite(dragx1, sizeof dragx1, 1, f); fwrite(dragy1, sizeof dragy1, 1, f); fwrite(dragx2, sizeof dragx2, 1, f); fwrite(dragy2, sizeof dragy2, 1, f);
    fwrite(dragfloorz, sizeof dragfloorz, 1, f);
    i = ferror(f);
    fclose(f);
    return i ? -1 : 0;
}

int lsp_loadgame(int slot)
{
    FILE *f = fopen(savename(slot), "rb");
    char sign[8];
    int i, map;

    if (!f) return -1;
    if (fread(sign, 8, 1, f) != 1 || memcmp(sign, SAVESIGN, 8)) goto bad;
    stopmusic();
    stopallsounds();
    R(map); R(nDifficult); R(nPlayerFirstWeapon); R(lockclock); R(totalmoves); R(oldchoose); R(oldpic);
    mapnum = map;
    lsp_tilebase(mapnum == 0 ? HUBBASE : 0);
    R(numsectors); R(numwalls);
    if (numsectors < 0 || numsectors > MAXSECTORS || numwalls < 0 || numwalls > MAXWALLS) goto bad;
    if (fread(sector, sizeof(sectortype), numsectors, f) != (size_t)numsectors) goto bad;
    if (fread(wall, sizeof(walltype), numwalls, f) != (size_t)numwalls) goto bad;
    if (fread(sprite, sizeof(spritetype), MAXSPRITES, f) != MAXSPRITES) goto bad;
    if (fread(headspritesect, sizeof(short), MAXSECTORS + 1, f) != MAXSECTORS + 1) goto bad;
    if (fread(headspritestat, sizeof(short), MAXSTATUS + 1, f) != MAXSTATUS + 1) goto bad;
    if (fread(prevspritesect, sizeof(short), MAXSPRITES, f) != MAXSPRITES) goto bad;
    if (fread(prevspritestat, sizeof(short), MAXSPRITES, f) != MAXSPRITES) goto bad;
    if (fread(nextspritesect, sizeof(short), MAXSPRITES, f) != MAXSPRITES) goto bad;
    if (fread(nextspritestat, sizeof(short), MAXSPRITES, f) != MAXSPRITES) goto bad;
    if (fread(gPlayer, sizeof(lspplayer_t), MAXPLAYERS, f) != MAXPLAYERS) goto bad;
    if (fread(gEnemyClock, sizeof gEnemyClock, 1, f) != 1) goto bad;
    if (fread(gMoveStatus, sizeof gMoveStatus, 1, f) != 1) goto bad;
    if (fread(nKills, sizeof nKills, 1, f) != 1 || fread(nTotalKills, sizeof nTotalKills, 1, f) != 1) goto bad;
    R(nEnemyKills); R(nEnemyMax);
    R(nDiffDoor); R(nDiffDoorBack); R(nTrainWall); R(bActiveTrain); R(bTrainSoundSwitch);
    R(visibility); R(randomseed);
    if (fread(show2dsector, sizeof show2dsector, 1, f) != 1 || fread(show2dwall, sizeof show2dwall, 1, f) != 1 || fread(show2dsprite, sizeof show2dsprite, 1, f) != 1) goto bad;
    R(gAnimationCount); if (fread(gAnimationData, sizeof gAnimationData, 1, f) != 1) goto bad;
    if (fread(waterfountainwall, sizeof waterfountainwall, 1, f) != 1 || fread(waterfountaincnt, sizeof waterfountaincnt, 1, f) != 1) goto bad;
    R(ypanningwallcnt); if (fread(ypanningwalllist, sizeof ypanningwalllist, 1, f) != 1) goto bad;
    R(floorpanningcnt); if (fread(floorpanninglist, sizeof floorpanninglist, 1, f) != 1) goto bad;
    R(warpsectorcnt); if (fread(warpsectorlist, sizeof warpsectorlist, 1, f) != 1) goto bad;
    R(xpanningsectorcnt); if (fread(xpanningsectorlist, sizeof xpanningsectorlist, 1, f) != 1) goto bad;
    R(warpsector2cnt); if (fread(warpsector2list, sizeof warpsector2list, 1, f) != 1) goto bad;
    R(subwaytrackcnt);
    if (fread(subwaytracksector, sizeof subwaytracksector, 1, f) != 1 || fread(subwaynumsectors, sizeof subwaynumsectors, 1, f) != 1) goto bad;
    if (fread(subwaystop, sizeof subwaystop, 1, f) != 1 || fread(subwaystopcnt, sizeof subwaystopcnt, 1, f) != 1) goto bad;
    if (fread(subwaytrackx1, sizeof subwaytrackx1, 1, f) != 1 || fread(subwaytracky1, sizeof subwaytracky1, 1, f) != 1) goto bad;
    if (fread(subwaytrackx2, sizeof subwaytrackx2, 1, f) != 1 || fread(subwaytracky2, sizeof subwaytracky2, 1, f) != 1) goto bad;
    if (fread(subwayx, sizeof subwayx, 1, f) != 1 || fread(subwaygoalstop, sizeof subwaygoalstop, 1, f) != 1) goto bad;
    if (fread(subwayvel, sizeof subwayvel, 1, f) != 1 || fread(subwaypausetime, sizeof subwaypausetime, 1, f) != 1) goto bad;
    R(revolvecnt);
    if (fread(revolvesector, sizeof revolvesector, 1, f) != 1 || fread(revolveang, sizeof revolveang, 1, f) != 1) goto bad;
    if (fread(revolvex, sizeof revolvex, 1, f) != 1 || fread(revolvey, sizeof revolvey, 1, f) != 1) goto bad;
    if (fread(revolvepivotx, sizeof revolvepivotx, 1, f) != 1 || fread(revolvepivoty, sizeof revolvepivoty, 1, f) != 1) goto bad;
    R(swingcnt); if (fread(swingdoor, sizeof swingdoor, 1, f) != 1) goto bad;
    R(dragsectorcnt);
    if (fread(dragsectorlist, sizeof dragsectorlist, 1, f) != 1 || fread(dragxdir, sizeof dragxdir, 1, f) != 1 || fread(dragydir, sizeof dragydir, 1, f) != 1) goto bad;
    if (fread(dragx1, sizeof dragx1, 1, f) != 1 || fread(dragy1, sizeof dragy1, 1, f) != 1 || fread(dragx2, sizeof dragx2, 1, f) != 1 || fread(dragy2, sizeof dragy2, 1, f) != 1) goto bad;
    if (fread(dragfloorz, sizeof dragfloorz, 1, f) != 1) goto bad;
    fclose(f);
    for (i = 0; i < MAXPLAYERS; i++) memset(&gPlayer[i].in, 0, sizeof gPlayer[i].in);
    GrabPalette();
    resetQuotes();
    lsp_input_reset();
    startmusic(lspmaps[mapnum].music - 1);
    gameclock = totalclock;
    gPaused = 0;
    lsp_setscreen(SCREEN_GAME);
    return 0;
bad:
    fclose(f);
    buildprintf("lsp: %s is not a saved game of this version\n", savename(slot));
    return -1;
}

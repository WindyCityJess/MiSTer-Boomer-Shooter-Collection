// Rock'n Shaolin on the MiSTer: the sector effects (Sectors.java, most of it Ken Silverman's 1994
// game.c: swing doors, revolving doors, drag sectors, warp sectors, the subway) and the doors
// (operatesector). (WindyCityJess, written with AI assistance)
#include "lsp.h"

short nDiffDoor, nDiffDoorBack, nTrainWall;
int bActiveTrain, bTrainSoundSwitch;
short waterfountainwall[MAXPLAYERS], waterfountaincnt[MAXPLAYERS];
short ypanningwallcnt, ypanningwalllist[16];
short floorpanningcnt, floorpanninglist[16];
short warpsectorcnt, warpsectorlist[16];
short xpanningsectorcnt, xpanningsectorlist[16];
short warpsector2cnt, warpsector2list[32];
short subwaytracksector[5][128], subwaynumsectors[5], subwaytrackcnt;
int subwaystop[5][8], subwaystopcnt[5];
int subwaytrackx1[5], subwaytracky1[5], subwaytrackx2[5], subwaytracky2[5];
int subwayx[5], subwaygoalstop[5], subwayvel[5], subwaypausetime[5];
short revolvesector[4], revolveang[4], revolvecnt;
int revolvex[4][48], revolvey[4][48], revolvepivotx[4], revolvepivoty[4];
short swingcnt;
swingdoor_t swingdoor[MAXSWINGDOORS];
short dragsectorlist[16], dragxdir[16], dragydir[16], dragsectorcnt;
int dragx1[16], dragy1[16], dragx2[16], dragy2[16], dragfloorz[16];

short lsp_neartagsector, lsp_neartagwall, lsp_neartagsprite;   // the last neartag() of the player
int lsp_neartaghitdist;

static void setplayersprite(int p)
{
    setsprite(gPlayer[p].nSprite, gPlayer[p].x, gPlayer[p].y, gPlayer[p].z + 0x2000);
    sprite[gPlayer[p].nSprite].ang = (short)gPlayer[p].ang;
}

void tagcode(void)
{
    int i, j, k, l, s, dax, day, cnt, good;
    short startwall, endwall, dasector, p, oldang, w;

    for (p = connecthead; p >= 0; p = connectpoint2[p]) {
        lspplayer_t *pl = &gPlayer[p];
        if (pl->sectnum == -1) continue;
        if (mapnum == 0) {
            if (sector[pl->sectnum].lotag == 77) { bActiveTrain = 1; bTrainSoundSwitch = 1; }
            if (sector[pl->sectnum].lotag == 78) {
                if (nTrainWall >= 0) wall[nTrainWall].cstat = 17;
                bActiveTrain = 0; bTrainSoundSwitch = 0;
            }
            if (pl->osectnum != pl->sectnum) {
                if (sector[pl->sectnum].lotag == 81) { /* advertising: a BuildGDX menu */ }
                if (sector[pl->sectnum].lotag == 82) lsp_menu_open();   // load game
            }
        }
        if (sector[pl->sectnum].lotag == 1 || (sector[pl->sectnum].lotag == 2 && pl->osectnum != pl->sectnum)) {
            for (i = 0; i < numsectors; i++)
                if (sector[i].hitag == sector[pl->sectnum].hitag && sector[i].lotag != 1) operatesector(i);
            if (sector[pl->sectnum].lotag == 1) sector[pl->sectnum].lotag = 0;
            if (lsp_neartagsprite != -1) {
                i = headspritestat[0];
                while (i != -1) {
                    int nexti = nextspritestat[i];
                    if (sprite[i].hitag == sprite[lsp_neartagsprite].hitag) operatesprite(i);
                    i = nexti;
                }
            }
        } else {
            switch (sector[pl->sectnum].lotag) {   // new level
            case 99: nNextMap = 1; break;
            case 98: nNextMap = 2; break;
            case 97: nNextMap = 3; break;
            }
            if (nNextMap != 0) {
                startmusic(1);
                stopallsounds();
                lsp_setscreen(SCREEN_STATS);
            }
        }
        pl->osectnum = pl->sectnum;
    }

    for (i = 0; i < warpsector2cnt; i++) {
        dasector = warpsector2list[i];
        j = (lockclock & 127) >> 2;
        if (j >= 16) j = 31 - j;
        sector[dasector].ceilingshade = (signed char)j;
        sector[dasector].floorshade = (signed char)j;
        startwall = sector[dasector].wallptr;
        endwall = (short)(startwall + sector[dasector].wallnum - 1);
        for (s = startwall; s <= endwall; s++) wall[s].shade = (signed char)j;
    }
    for (i = 0; i < warpsectorcnt; i++) {
        dasector = warpsectorlist[i];
        j = (lockclock & 127) >> 2;
        if (j >= 16) j = 31 - j;
        sector[dasector].ceilingshade = (signed char)j;
        sector[dasector].floorshade = (signed char)j;
        startwall = sector[dasector].wallptr;
        endwall = (short)(startwall + sector[dasector].wallnum - 1);
        for (s = startwall; s <= endwall; s++) wall[s].shade = (signed char)j;
    }
    for (p = connecthead; p >= 0; p = connectpoint2[p]) {
        lspplayer_t *pl = &gPlayer[p];
        if (pl->sectnum >= 0 && sector[pl->sectnum].lotag == 10) {   // warp sector
            if (pl->nWarped == 0) {
                for (i = 0; i < warpsectorcnt; i++) {
                    if (warpsectorlist[i] == pl->sectnum) {
                        pl->sectnum = (i == warpsectorcnt - 1) ? warpsectorlist[0] : warpsectorlist[i + 1];
                        break;
                    }
                }
                // the centre of the sector
                startwall = sector[pl->sectnum].wallptr;
                endwall = (short)(startwall + sector[pl->sectnum].wallnum - 1);
                dax = 0; day = 0; i = startwall;
                for (s = startwall; s <= endwall; s++) {
                    dax += wall[s].x; day += wall[s].y;
                    if (wall[s].nextsector >= 0) i = s;
                }
                pl->x = dax / (endwall - startwall + 1);
                pl->y = day / (endwall - startwall + 1);
                pl->z = sector[pl->sectnum].floorz - 0x2000;
                updatesector(pl->x, pl->y, &pl->sectnum);
                dax = (wall[wall[i].point2].x + wall[i].x) >> 1;
                day = (wall[wall[i].point2].y + wall[i].y) >> 1;
                pl->ang = (float)getangle(dax - pl->x, day - pl->y);
                setplayersprite(p);
                pl->nWarped = 1;
            }
        } else
            pl->nWarped = 0;
    }
    for (i = 0; i < xpanningsectorcnt; i++) {
        dasector = xpanningsectorlist[i];
        startwall = sector[dasector].wallptr;
        endwall = (short)(startwall + sector[dasector].wallnum - 1);
        for (s = startwall; s <= endwall; s++) wall[s].xpanning = (unsigned char)((lockclock >> 2) & 255);
    }
    for (i = 0; i < ypanningwallcnt; i++) wall[ypanningwalllist[i]].ypanning = (unsigned char)~(lockclock & 255);
    for (i = 0; i < floorpanningcnt; i++) {
        sector[floorpanninglist[i]].floorxpanning = (unsigned char)((lockclock >> 2) & 255);
        sector[floorpanninglist[i]].floorypanning = (unsigned char)((lockclock >> 2) & 255);
    }
    for (i = 0; i < dragsectorcnt; i++) {
        dasector = dragsectorlist[i];
        startwall = sector[dasector].wallptr;
        endwall = (short)(startwall + sector[dasector].wallnum - 1);
        if (wall[startwall].x + dragxdir[i] < dragx1[i]) dragxdir[i] = 16;
        if (wall[startwall].y + dragydir[i] < dragy1[i]) dragydir[i] = 16;
        if (wall[startwall].x + dragxdir[i] > dragx2[i]) dragxdir[i] = -16;
        if (wall[startwall].y + dragydir[i] > dragy2[i]) dragydir[i] = -16;
        for (w = startwall; w <= endwall; w++) dragpoint(w, wall[w].x + dragxdir[i], wall[w].y + dragydir[i]);
        j = sector[dasector].floorz;
        sector[dasector].floorz = dragfloorz[i] + (sintable[(lockclock << 4) & 2047] >> 3);
        for (p = connecthead; p >= 0; p = connectpoint2[p]) {
            if (gPlayer[p].sectnum == dasector) {
                gPlayer[p].x += dragxdir[i];
                gPlayer[p].y += dragydir[i];
                gPlayer[p].z += (sector[dasector].floorz - j);
                setplayersprite(p);
            }
        }
    }
    for (i = 0; i < swingcnt; i++) {
        swingdoor_t *sd = &swingdoor[i];
        if (sd->anginc != 0) {
            oldang = (short)sd->ang;
            for (j = 0; j < (TICSPERFRAME << 2); j++) {
                sd->ang = ((sd->ang + 2048 + sd->anginc) & 2047);
                if (sd->ang == sd->angclosed) { playsound(21); sd->anginc = 0; }
                if (sd->ang == sd->angopen) sd->anginc = 0;
            }
            for (k = 1; k <= 3; k++) {
                int ox, oy;
                rotatepoint(sd->x[0], sd->y[0], sd->x[k], sd->y[k], (short)sd->ang, &ox, &oy);
                dragpoint((short)sd->wall[k], ox, oy);
            }
            if (sd->anginc != 0) {
                for (p = connecthead; p >= 0; p = connectpoint2[p]) {
                    if (gPlayer[p].sectnum >= 0 && gPlayer[p].sectnum == sd->sector) {
                        cnt = 256;
                        do {
                            good = 1;
                            l = (sd->angopendir > 0) ? 1 : 0;   // angopendir is -1 forwards, 1 backwards
                            for (k = l + 3; k >= l; k--) {
                                if (clipinsidebox(gPlayer[p].x + 64, gPlayer[p].y + 64, (short)sd->wall[k], 128) != 0) {
                                    good = 0;
                                    break;
                                }
                            }
                            if (good == 0) {
                                if (cnt == 256) { sd->anginc = -sd->anginc; sd->ang = oldang; }
                                else sd->ang = ((sd->ang + 2048 - sd->anginc) & 2047);
                                for (k = 1; k <= 3; k++) {
                                    int ox, oy;
                                    rotatepoint(sd->x[0], sd->y[0], sd->x[k], sd->y[k], (short)sd->ang, &ox, &oy);
                                    dragpoint((short)sd->wall[k], ox, oy);
                                }
                                if (sd->ang == sd->angclosed) { sd->anginc = 0; break; }
                                if (sd->ang == sd->angopen) { sd->anginc = 0; break; }
                                cnt--;
                            }
                        } while (good == 0 && cnt > 0);
                    }
                }
            }
        }
    }
    for (i = 0; i < revolvecnt; i++) {
        startwall = sector[revolvesector[i]].wallptr;
        endwall = (short)(startwall + sector[revolvesector[i]].wallnum - 1);
        revolveang[i] = (short)((revolveang[i] + 2048 - (TICSPERFRAME << 2)) & 2047);
        for (w = startwall; w <= endwall; w++) {
            rotatepoint(revolvepivotx[i], revolvepivoty[i], revolvex[i][w - startwall], revolvey[i][w - startwall], revolveang[i], &dax, &day);
            dragpoint(w, dax, day);
        }
    }
    if (bActiveTrain) {
        for (i = 0; i < subwaytrackcnt; i++) {
            dasector = subwaytracksector[i][0];
            startwall = sector[dasector].wallptr;
            endwall = (short)(startwall + sector[dasector].wallnum - 1);
            for (k = startwall; k <= endwall; k++) {
                if (wall[k].x > subwaytrackx1[i] && wall[k].y > subwaytracky1[i] && wall[k].x < subwaytrackx2[i] && wall[k].y < subwaytracky2[i])
                    wall[k].x += (subwayvel[i] & 0xfffffffc);
            }
            for (j = 1; j < subwaynumsectors[i]; j++) {
                dasector = subwaytracksector[i][j];
                startwall = sector[dasector].wallptr;
                endwall = (short)(startwall + sector[dasector].wallnum - 1);
                for (k = startwall; k <= endwall; k++) wall[k].x += (subwayvel[i] & 0xfffffffc);
                s = headspritesect[dasector];
                while (s != -1) {
                    k = nextspritesect[s];
                    sprite[s].x += (subwayvel[i] & 0xfffffffc);
                    s = (short)k;
                }
            }
            for (p = connecthead; p >= 0; p = connectpoint2[p]) {
                lspplayer_t *pl = &gPlayer[p];
                if (pl->sectnum >= 0 && pl->sectnum != subwaytracksector[i][0])
                    if (sector[pl->sectnum].floorz != sector[subwaytracksector[i][0]].floorz)
                        if (pl->x > subwaytrackx1[i] && pl->y > subwaytracky1[i] && pl->x < subwaytrackx2[i] && pl->y < subwaytracky2[i]) {
                            pl->x += (subwayvel[i] & 0xfffffffc);
                            setplayersprite(p);
                        }
            }
            subwayx[i] += (subwayvel[i] & 0xfffffffc);
            if (subwaygoalstop[i] >= 8 || subwaygoalstop[i] < 0) continue;
            k = subwaystop[i][subwaygoalstop[i]] - subwayx[i];
            if (k > 0) {
                if (k > 2048) { if (subwayvel[i] < 128) subwayvel[i]++; }
                else subwayvel[i] = (k >> 4) + 1;
            } else if (k < 0) {
                if (k < -2048) { if (subwayvel[i] > -128) subwayvel[i]--; }
                else subwayvel[i] = ((k >> 4) - 1);
            }
            if (bTrainSoundSwitch && ((k <= 320 && k >= 280) || (k >= -320 && k <= -280))) {
                if ((gPlayer[0].x < 0 && subwaygoalstop[i] == 0) || (gPlayer[0].x > 0 && subwaygoalstop[i] == 1)) playsound(96);
                bTrainSoundSwitch = 0;
            } else if (!bTrainSoundSwitch) {
                if (k <= 44 && k >= -44 && subwaypausetime[i] < 490) {
                    if ((gPlayer[0].x < 0 && subwaygoalstop[i] == 0) || (gPlayer[0].x > 0 && subwaygoalstop[i] == 1)) playsound(95);
                    bTrainSoundSwitch = 1;
                }
            }
            if ((subwayvel[i] >> 2) == 0 && lsp_klabs(k) < 2048) {
                if (subwaypausetime[i] == 2400) {
                    for (j = 1; j < subwaynumsectors[i]; j++) {   // open all subway doors
                        dasector = subwaytracksector[i][j];
                        if (sector[dasector].lotag == 17) {
                            sector[dasector].lotag = 16;
                            playsound(98);
                            operatesector(dasector);
                            sector[dasector].lotag = 17;
                        }
                    }
                }
                if (subwaypausetime[i] >= 480 && subwaypausetime[i] - TICSPERFRAME < 480) {
                    for (j = 1; j < subwaynumsectors[i]; j++) {   // close all subway doors
                        dasector = subwaytracksector[i][j];
                        if (sector[dasector].lotag == 17) {
                            sector[dasector].lotag = 16;
                            playsound(99);
                            operatesector(dasector);
                            sector[dasector].lotag = 17;
                        }
                    }
                }
                subwaypausetime[i] -= TICSPERFRAME;
                if (subwaypausetime[i] < 0) {
                    subwaypausetime[i] = 2400;
                    if (subwayvel[i] < 0 && --subwaygoalstop[i] < 0) subwaygoalstop[i] = 1;
                    if (subwayvel[i] > 0) {
                        if (++subwaygoalstop[i] >= subwaystopcnt[i]) subwaygoalstop[i] = subwaystopcnt[i] - 2;
                    }
                }
            }
        }
    }
}

static short opwallfind[2];

void operatesector(int dasector)
{
    int i, j, dax2, day2, centx, centy, goalz, datag, s;
    short startwall, endwall;

    datag = sector[dasector].lotag;
    startwall = sector[dasector].wallptr;
    endwall = (short)(startwall + sector[dasector].wallnum - 1);
    centx = 0; centy = 0;
    for (i = startwall; i <= endwall; i++) { centx += wall[i].x; centy += wall[i].y; }
    centx /= (endwall - startwall + 1);
    centy /= (endwall - startwall + 1);

    if (datag == 6 || datag == 8) {   // ceiling door, split door
        i = getanimationgoal(dasector, ANIM_CEILZ);
        if (i >= 0) {
            goalz = (datag == 8) ? (sector[dasector].floorz + sector[dasector].ceilingz) >> 1 : sector[dasector].floorz;
            if (goalz == gAnimationData[i].goal) {
                s = nextsectorneighborz((short)dasector, sector[dasector].floorz, -1, -1);
                gAnimationData[i].goal = s >= 0 ? sector[s].ceilingz : goalz;
            } else gAnimationData[i].goal = goalz;
        } else {
            s = nextsectorneighborz((short)dasector, sector[dasector].ceilingz, -1, -1);
            if (sector[dasector].ceilingz == sector[dasector].floorz && s != -1) goalz = sector[s].ceilingz;
            else if (datag == 8) goalz = (sector[dasector].floorz + sector[dasector].ceilingz) >> 1;
            else goalz = sector[dasector].floorz;
            if (setanimation(dasector, goalz, 128, 0, ANIM_CEILZ) >= 0) playsound(74);
        }
    }
    if (datag == 7 || datag == 8) {   // floor door, split door
        i = getanimationgoal(dasector, ANIM_FLOORZ);
        if (i >= 0) {
            goalz = (datag == 8) ? (sector[dasector].floorz + sector[dasector].ceilingz) >> 1 : sector[dasector].ceilingz;
            if (gAnimationData[i].goal == goalz) {
                s = nextsectorneighborz((short)dasector, sector[dasector].ceilingz, 1, 1);
                gAnimationData[i].goal = s >= 0 ? sector[s].floorz : goalz;
            } else gAnimationData[i].goal = goalz;
        } else {
            s = nextsectorneighborz((short)dasector, sector[dasector].ceilingz, 1, 1);
            if (sector[dasector].ceilingz == sector[dasector].floorz && s != -1) goalz = sector[s].floorz;
            else if (datag == 8) goalz = (sector[dasector].floorz + sector[dasector].ceilingz) >> 1;
            else goalz = sector[dasector].ceilingz;
            if (setanimation(dasector, goalz, 128, 0, ANIM_FLOORZ) >= 0) playsound(76);
        }
    }
    if (datag == 20 || datag == 21) {   // elevators
        i = getanimationgoal(dasector, ANIM_FLOORZ);
        if (i >= 0) {
            s = nextsectorneighborz((short)dasector, sector[dasector].ceilingz, 1, 1);
            if (s >= 0) gAnimationData[i].goal = sector[s].floorz;
        } else {
            s = nextsectorneighborz((short)dasector, sector[dasector].floorz, 1, 1);
            if (s == -1) {
                if (datag == 20) s = nextsectorneighborz((short)dasector, sector[dasector].floorz, -1, -1);
                else s = nextsectorneighborz((short)dasector, sector[dasector].floorz, 1, -1);
            }
            if (s != -1 && setanimation(dasector, sector[s].floorz, 128, 0, ANIM_FLOORZ) >= 0) playsound(78);
        }
    }
    if (datag == 9) {   // sliding door of two walls at the centre
        opwallfind[0] = -1; opwallfind[1] = -1;
        for (i = startwall; i <= endwall; i++)
            if (wall[i].x == centx || wall[i].y == centy) {
                if (opwallfind[0] == -1) opwallfind[0] = (short)i;
                else opwallfind[1] = (short)i;
            }
        for (j = 0; j < 2; j++) {
            short ow = opwallfind[j];
            if (ow < 0) continue;
            if (wall[ow].x == centx && wall[ow].y == centy) {
                i = ow - 1;
                if (i < startwall) i = endwall;
                dax2 = ((wall[i].x + wall[wall[ow].point2].x) >> 1) - wall[ow].x;
                day2 = ((wall[i].y + wall[wall[ow].point2].y) >> 1) - wall[ow].y;
                if (dax2 != 0) {
                    dax2 = wall[wall[wall[ow].point2].point2].x - wall[wall[ow].point2].x;
                    setanimation(ow, wall[ow].x + dax2, 4, 0, ANIM_WALLX);
                    setanimation(i, wall[i].x + dax2, 4, 0, ANIM_WALLX);
                    setanimation(wall[ow].point2, wall[wall[ow].point2].x + dax2, 4, 0, ANIM_WALLX);
                } else if (day2 != 0) {
                    day2 = wall[wall[wall[ow].point2].point2].y - wall[wall[ow].point2].y;
                    setanimation(ow, wall[ow].y + day2, 4, 0, ANIM_WALLY);
                    setanimation(i, wall[i].y + day2, 4, 0, ANIM_WALLY);
                    setanimation(wall[ow].point2, wall[wall[ow].point2].y + day2, 4, 0, ANIM_WALLY);
                }
            } else {
                i = ow - 1;
                if (i < startwall) i = endwall;
                dax2 = ((wall[i].x + wall[wall[ow].point2].x) >> 1) - wall[ow].x;
                day2 = ((wall[i].y + wall[wall[ow].point2].y) >> 1) - wall[ow].y;
                if (dax2 != 0) {
                    setanimation(ow, centx, 4, 0, ANIM_WALLX);
                    setanimation(i, centx + dax2, 4, 0, ANIM_WALLX);
                    setanimation(wall[ow].point2, centx + dax2, 4, 0, ANIM_WALLX);
                } else if (day2 != 0) {
                    setanimation(ow, centy, 4, 0, ANIM_WALLY);
                    setanimation(i, centy + day2, 4, 0, ANIM_WALLY);
                    setanimation(wall[ow].point2, centy + day2, 4, 0, ANIM_WALLY);
                }
            }
        }
        playsound(74);
    }
    if (datag == 13) {   // Ken's swinging door
        for (i = 0; i < swingcnt; i++) {
            if (swingdoor[i].sector == dasector) {
                if (swingdoor[i].anginc == 0) {
                    if (swingdoor[i].ang == swingdoor[i].angclosed) {
                        swingdoor[i].anginc = swingdoor[i].angopendir;
                        playsound(22);
                    } else swingdoor[i].anginc = -swingdoor[i].angopendir;
                } else swingdoor[i].anginc = -swingdoor[i].anginc;
            }
        }
    }
    if (datag == 16) {   // Ken's true sideways double-sliding door
        opwallfind[0] = -1; opwallfind[1] = -1;
        for (i = startwall; i <= endwall; i++)
            if (wall[i].lotag == 6) {
                if (opwallfind[0] == -1) opwallfind[0] = (short)i;
                else opwallfind[1] = (short)i;
            }
        for (j = 0; j < 2; j++) {
            short ow = opwallfind[j];
            if (ow < 0) continue;
            if ((((wall[ow].x + wall[wall[ow].point2].x) >> 1) == centx) && (((wall[ow].y + wall[wall[ow].point2].y) >> 1) == centy)) {
                // the door was closed: find which way it opens
                i = ow - 1;
                if (i < startwall) i = endwall;
                dax2 = wall[i].x - wall[ow].x;
                day2 = wall[i].y - wall[ow].y;
                if (dax2 != 0) {
                    dax2 = wall[wall[wall[wall[ow].point2].point2].point2].x - wall[wall[wall[ow].point2].point2].x;
                    setanimation(ow, wall[ow].x + dax2, 4, 0, ANIM_WALLX);
                    setanimation(i, wall[i].x + dax2, 4, 0, ANIM_WALLX);
                    setanimation(wall[ow].point2, wall[wall[ow].point2].x + dax2, 4, 0, ANIM_WALLX);
                    setanimation(wall[wall[ow].point2].point2, wall[wall[wall[ow].point2].point2].x + dax2, 4, 0, ANIM_WALLX);
                } else if (day2 != 0) {
                    day2 = wall[wall[wall[wall[ow].point2].point2].point2].y - wall[wall[wall[ow].point2].point2].y;
                    setanimation(ow, wall[ow].y + day2, 4, 0, ANIM_WALLY);
                    setanimation(i, wall[i].y + day2, 4, 0, ANIM_WALLY);
                    setanimation(wall[ow].point2, wall[wall[ow].point2].y + day2, 4, 0, ANIM_WALLY);
                    setanimation(wall[wall[ow].point2].point2, wall[wall[wall[ow].point2].point2].y + day2, 4, 0, ANIM_WALLY);
                }
            } else {   // the door was not closed
                i = ow - 1;
                if (i < startwall) i = endwall;
                dax2 = wall[i].x - wall[ow].x;
                day2 = wall[i].y - wall[ow].y;
                if (dax2 != 0) {
                    setanimation(ow, centx, 4, 0, ANIM_WALLX);
                    setanimation(i, centx + dax2, 4, 0, ANIM_WALLX);
                    setanimation(wall[ow].point2, centx, 4, 0, ANIM_WALLX);
                    setanimation(wall[wall[ow].point2].point2, centx + dax2, 4, 0, ANIM_WALLX);
                } else if (day2 != 0) {
                    setanimation(ow, centy, 4, 0, ANIM_WALLY);
                    setanimation(i, centy + day2, 4, 0, ANIM_WALLY);
                    setanimation(wall[ow].point2, centy, 4, 0, ANIM_WALLY);
                    setanimation(wall[wall[ow].point2].point2, centy + day2, 4, 0, ANIM_WALLY);
                }
            }
        }
        if (mapnum > 1) playsound(23);
    }
}

void lsp_warp(int *x, int *y, int *z, short *daang, short *dasector)
{
    short startwall, endwall, s;
    int i = -1, dax, day;

    for (i = 0; i < warpsectorcnt; i++) {
        if (warpsectorlist[i] == *dasector) {
            *dasector = (i == warpsectorcnt - 1) ? warpsectorlist[0] : warpsectorlist[i + 1];
            break;
        }
    }
    startwall = sector[*dasector].wallptr;
    endwall = (short)(startwall + sector[*dasector].wallnum - 1);
    dax = 0; day = 0; i = startwall;
    for (s = startwall; s <= endwall; s++) {
        dax += wall[s].x; day += wall[s].y;
        if (wall[s].nextsector >= 0) i = s;
    }
    *x = dax / (endwall - startwall + 1);
    *y = day / (endwall - startwall + 1);
    *z = sector[*dasector].floorz - (42 << 8);
    updatesector(*x, *y, dasector);
    (void)daang;
}

void warpsprite(short spritenum)
{
    spritetype *spr = &sprite[spritenum];
    short sect = spr->sectnum;
    lsp_warp(&spr->x, &spr->y, &spr->z, &spr->ang, &sect);
    if (sect >= 0) changespritesect(spritenum, sect);
}

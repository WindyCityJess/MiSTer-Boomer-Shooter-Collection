/***************************************************************************
 *   CORR8GAM.C - GAME related functions for Corridor 8
 *
 *                                                     02/27/96  Les Bird
 ***************************************************************************/

#include "icorp.h"

#define   DEFAULTAMMO    25

int  gravityScale=4,
     jumpScale=7;

int  cheatUnlimitedAmmo=1,
     cheatGodMode;

int  bypassLevelFlag,
     dumpDebugInfoFlag,
     gameInitializedFlag,
     inGameFlag,
     loadLevelFlag,
     newGameFlag,
     newMapLoadedFlag,
     playingGameFlag;

int  currentMap=1,
     detailLevel=MAXDETAILLEVEL-1,
     goreLevel=MAXGORECHOICES-1;

short graphicLetAPic,
     graphicNum0Pic,
     graphicBigNum0Pic,
     menuMarkerBegPic,
     menuMarkerEndPic,
     menuBackgroundPic,
     menuTitleBarPic,
     menuSliderBarPic,
     menuSliderKnobPic,
     titleScreenPic,
     backgroundPic,
     statusBarPic,
     goreChunksBegPic,
     goreChunksEndPic;

//** reset when advancing levels

short aliensLeft,
     madeNoise;

short forceAng[MAXSPRITES],
     forceVel[MAXSPRITES],
     horizAdj[MAXSPRITES];

int horizVel[MAXSPRITES],
     jumpVel[MAXSPRITES];

char onGround[MAXSPRITES>>3],
     underWater[MAXSPRITES>>3];

//**

short starta,
     starts;

int startx,
     starty,
     startz;

int damageHeight,
     jumpVelocity=16,
     gravityConstant=32,
     defaultPlayerWidth=64,
     defaultPlayerHeight=64;

int loadpos;

int gameWindowx1,
     gameWindowx2,
     gameWindowy1,
     gameWindowy2;

char mapFileName[_MAX_PATH];

FILE *dbgfp;

enum {
     DEMO_TITLESCREEN,
     DEMO_GAMECREDITS,
     DEMO_GAMEPLAYBACK
};

enum {
     GAME_ALLIANCE,
     GAME_MISSION,
     GAME_SKILL,
     GAME_ACTOR,
     GAME_PLAY
};

void
GAM_init(void)
{
}

void
GAM_unInit(void)
{
}

W32
GAM_findPicName(_INI_INSTANCE *ins,char *name)
{
     W32  wTemp;

     hmiINIGetItemString(ins,name,tempbuf,128);
     if (strlen(tempbuf) == 0) {
          crash("GAM_findPicName: %s LABEL NOT FOUND IN CORR8.INI",name);
     }
     if (!WEP_findPicName(tempbuf,&wTemp)) {
          crash("GAM_findPicName: %s NOT FOUND IN NAMES.H",tempbuf);
     }
     return(wTemp);
}

void
GAM_initUniverse(void)
{
     int  i;
     char locbuf[40];
     W32  wTemp;
     _INI_INSTANCE weapIns;

     MEN_initMenus();
     for (i=0 ; i < MAXWEAPONS*2 ; i++) {
          weaponPtr[i]=&weaponParms[i];
     }
     if (!hmiINIOpen(&weapIns,GAMEINIFILE)) {
          crash("GAM_initUniverse: %s FILE NOT FOUND!",GAMEINIFILE);
     }
     else {
          for (i=0 ; i < MAXWEAPONS*2 ; i++) {
               memset(weaponPtr[i],0,sizeof(struct weaponData));
               if (i >= MAXWEAPONS) {   // the alien weapons (2026-12-15)
                    sprintf(tempbuf,"ALIENWEAPON%d",i-MAXWEAPONS+1);
               }
               else {
                    sprintf(tempbuf,"WEAPON%d",i+1);
               }
               if (!hmiINILocateSection(&weapIns,tempbuf)) {
                    if (i >= MAXWEAPONS) {
                         DSN_copyWeapon(weaponPtr[i],weaponPtr[i-MAXWEAPONS]);
                    }
                    continue;
               }
               hmiINIGetItemString(&weapIns,"WEAPNAME",tempbuf,128);
               strupr(tempbuf);
               weaponPtr[i]->name=strdup(tempbuf);
               hmiINIGetItemString(&weapIns,"TYPE",tempbuf,128);
               if (stricmp(tempbuf,"MISSILE") == 0) {
                    wTemp=WEAPON_MISSILE;
               }
               else if (stricmp(tempbuf,"MINE") == 0) {
                    wTemp=WEAPON_MINE;
               }
               else if (stricmp(tempbuf,"ENERGY") == 0) {
                    wTemp=WEAPON_ENERGY;
               }
               else if (stricmp(tempbuf,"SHELL") == 0) {
                    wTemp=WEAPON_SHELL;
               }
               else {
                    wTemp=WEAPON_BULLET;
               }
               weaponPtr[i]->registered=wTemp;
               hmiINIGetItemString(&weapIns,"GUIDANCE",tempbuf,128);
               if (stricmp(tempbuf,"HEATSEEKER") == 0) {
                    wTemp=GUIDANCE_HEATSEEKER;
               }
               else if (stricmp(tempbuf,"CRUISE") == 0) {
                    wTemp=GUIDANCE_CRUISE;
               }
               else {
                    wTemp=GUIDANCE_DUMB;
               }
               weaponPtr[i]->guidance=wTemp;
               hmiINIGetItemDecimal(&weapIns,"TRACKERFREQ",&wTemp);
               if (wTemp > 0 && wTemp <= 10) {
                    weaponPtr[i]->trackerFreq=TMR_getSecondTics(1)/wTemp;
               }
               else {
                    weaponPtr[i]->trackerFreq=TMR_getSecondFraction(2);
               }
               hmiINIGetItemString(&weapIns,"DETONATION",tempbuf,128);
               if (stricmp(tempbuf,"PROXIMITY") == 0) {
                    wTemp=STAT_PROXIMITY;
               }
               else {
                    wTemp=STAT_PROJECTILE;
               }
               weaponPtr[i]->detonation=wTemp;
               if (wTemp == STAT_PROXIMITY) {
                    hmiINIGetItemDecimal(&weapIns,"DETRANGE",&wTemp);
                    weaponPtr[i]->detrange=wTemp;
               }
               wTemp=0;
               hmiINIGetItemDecimal(&weapIns,"FIRERATE",&wTemp);
               if (wTemp > 0 && wTemp <= 10) {
                    wTemp=TMR_getSecondTics(1)/(wTemp<<1);
               }
               weaponPtr[i]->ticDelay=wTemp;
               wTemp=0;
               hmiINIGetItemDecimal(&weapIns,"ANIMRATE",&wTemp);
               if (wTemp > 0 && wTemp <= 10) {
                    wTemp=TMR_getSecondTics(1)/(wTemp<<1);
               }
               weaponPtr[i]->animDelay=wTemp;
               wTemp=0;
               hmiINIGetItemDecimal(&weapIns,"PROJECTILES",&wTemp);
               if (wTemp <= 0) {
                    wTemp=1;
               }
               weaponPtr[i]->projectiles=wTemp;
               hmiINIGetItemString(&weapIns,"DISPERSETYPE",tempbuf,128);
               if (stricmp(tempbuf,"FIXED") == 0) {
                    weaponPtr[i]->disperseType=DISPERSE_FIXED;
               }
               else {
                    weaponPtr[i]->disperseType=DISPERSE_RANDOM;
               }
               wTemp=0;
               if (hmiINIGetItemDecimal(&weapIns,"DISPERSEMENT",&wTemp)) {
                    if (wTemp >= 360) {
                         wTemp=2048;
                    }
                    else {
                         wTemp=((int)wTemp*568L)/100L;
                    }
                    wTemp>>=1;
               }
               weaponPtr[i]->dispersement=wTemp;
               hmiINIGetItemString(&weapIns,"PROJPIC",tempbuf,128);
               if (strlen(tempbuf) > 0 && WEP_findPicName(tempbuf,&wTemp)) {
                    if (weaponPtr[i]->registered == WEAPON_BULLET) {
                         weaponPtr[i]->registered=WEAPON_MISSILE;
                    }
                    weaponPtr[i]->projectilePic=wTemp;
                    if (hmiINIGetItemDecimal(&weapIns,"PROJXSIZE",&wTemp)) {
                         weaponPtr[i]->projectileXSize=wTemp;
                    }
                    else {
                         weaponPtr[i]->projectileXSize=64;
                    }
                    if (hmiINIGetItemDecimal(&weapIns,"PROJYSIZE",&wTemp)) {
                         weaponPtr[i]->projectileYSize=wTemp;
                    }
                    else {
                         weaponPtr[i]->projectileYSize=64;
                    }
                    hmiINIGetItemString(&weapIns,"PROJFACE",tempbuf,128);
                    wTemp=PROJNORMAL;
                    if (strlen(tempbuf) > 0) {
                         if (stricmp(tempbuf,"XFLAT") == 0) {
                              wTemp=PROJXFLAT;
                         }
                         else if (stricmp(tempbuf,"YFLAT") == 0) {
                              wTemp=PROJYFLAT;
                         }
                    }
                    weaponPtr[i]->projectileFace=wTemp;
                    wTemp=0;
                    hmiINIGetItemDecimal(&weapIns,"PROJSPEED",&wTemp);
                    if (wTemp > 0 && wTemp <= 10) {
                         weaponPtr[i]->projectileSpeed=10-wTemp;
                    }
                    else {
                         weaponPtr[i]->projectileSpeed=0;
                    }
                    if (hmiINIGetItemDecimal(&weapIns,"TRACKERTURN",&wTemp)) {
                         weaponPtr[i]->projectileTurnRate=(1<<wTemp);
                    }
                    if (hmiINIGetItemDecimal(&weapIns,"PROJVIEWS",&wTemp)) {
                         weaponPtr[i]->projectileViews=wTemp;
                    }
                    else {
                         weaponPtr[i]->projectileViews=1;
                    }
                    if (hmiINIGetItemDecimal(&weapIns,"TRACKERFOV",&wTemp)) {
                         weaponPtr[i]->projectileFOV=((int)wTemp*568L)/100L;
                         if (wTemp == 360) {
                              weaponPtr[i]->projectileFOV=2048;
                         }
                    }
                    else {
                         weaponPtr[i]->projectileFOV=2048;
                    }
                    hmiINIGetItemString(&weapIns,"SAMPLE",tempbuf,128);
                    weaponPtr[i]->sample=strdup(tempbuf);
               }
               else {
                    weaponPtr[i]->registered=WEAPON_BULLET;
                    weaponPtr[i]->hitscanFlag=1;
                    hmiINIGetItemString(&weapIns,"SAMPLE",tempbuf,128);
                    weaponPtr[i]->sample=strdup(tempbuf);
               }
               if (hmiINIGetQuery(&weapIns,"GRAVADJ")) {
                    weaponPtr[i]->gravityFlag=1;
               }
               if (hmiINIGetQuery(&weapIns,"WINDADJ")) {
                    weaponPtr[i]->windFlag=1;
               }
               if (hmiINIGetItemDecimal(&weapIns,"MINDAMAGE",&wTemp)) {
                    weaponPtr[i]->minDamage=wTemp;
               }
               if (hmiINIGetItemDecimal(&weapIns,"MAXDAMAGE",&wTemp)) {
                    weaponPtr[i]->maxDamage=wTemp;
               }
               if (hmiINIGetItemDecimal(&weapIns,"DEFAMMO",&wTemp)) {
                    weaponPtr[i]->defaultAmmo=wTemp;
               }
               else {
                    weaponPtr[i]->defaultAmmo=DEFAULTAMMO;
               }
               if (hmiINIGetQuery(&weapIns,"AUTOCENTER")) {
                    weaponPtr[i]->autoCenterFlag=1;
               }
               weaponPtr[i]->holdWeaponStartPic=GAM_findPicName(&weapIns,
                                                                "HOLDPIC1");
#if 0
               weaponPtr[i]->holdWeaponStopPic=GAM_findPicName(&weapIns,
                                                               "HOLDPIC2");
#endif
               weaponPtr[i]->fireWeaponStartPic=GAM_findPicName(&weapIns,
                                                                "FIREPIC1");
               weaponPtr[i]->fireWeaponStopPic=GAM_findPicName(&weapIns,
                                                               "FIREPIC2");
               weaponPtr[i]->fireFrames=weaponPtr[i]->fireWeaponStopPic-
                                        weaponPtr[i]->fireWeaponStartPic;
               if (weaponPtr[i]->fireFrames <= 0) {
                    weaponPtr[i]->fireFrames=1;
               }
               if (hmiINIGetItemDecimal(&weapIns,"FIREFRAME",&wTemp)) {
                    weaponPtr[i]->weaponShootFrame=wTemp;
               }
               if (weaponPtr[i]->weaponShootFrame == 0) {
                    weaponPtr[i]->weaponShootFrame=1;
               }
               if (hmiINIGetItemDecimal(&weapIns,"EXPLORANGE",&wTemp)) {
                    weaponPtr[i]->range=wTemp;
               }
               hmiINIGetItemString(&weapIns,"EXPLOTYPE",tempbuf,128);
               wTemp=EXPLOSION_NORMAL;
               if (strlen(tempbuf) > 0) {
                    if (stricmp(tempbuf,"SHOCKWAVE") == 0) {
                         wTemp=EXPLOSION_SHOCKWAVE;
                    }
               }
               weaponPtr[i]->explosionType=wTemp;
               weaponPtr[i]->explosionStartPic=GAM_findPicName(&weapIns,
                                                               "EXPLOPIC1");
               weaponPtr[i]->explosionStopPic=GAM_findPicName(&weapIns,
                                                              "EXPLOPIC2");
               if (hmiINIGetItemDecimal(&weapIns,"EXPLOSIZE",&wTemp)) {
                    weaponPtr[i]->explosionSize=wTemp;
               }
               else {
                    weaponPtr[i]->explosionSize=64;
               }
               wTemp=0;
               hmiINIGetItemDecimal(&weapIns,"EXPLORATE",&wTemp);
               if (wTemp > 0 && wTemp <= 10) {
                    wTemp=TMR_getSecondTics(1)/(wTemp<<1);
               }
               else {
                    wTemp=TMR_getSecondFraction(16);
               }
               weaponPtr[i]->explosionRate=wTemp;
          }
          if (hmiINILocateSection(&weapIns,"ENVIRONMENT")) {
               if (hmiINIGetItemDecimal(&weapIns,"GRAVITY",&wTemp)) {
                    gravityConstant=wTemp;
               }
               if (hmiINIGetItemDecimal(&weapIns,"GRAVITYSCALE",&wTemp)) {
                    gravityScale=wTemp;
               }
               if (hmiINIGetItemDecimal(&weapIns,"JUMPVELOCITY",&wTemp)) {
                    jumpVelocity=wTemp;
               }
               if (hmiINIGetItemDecimal(&weapIns,"JUMPSCALE",&wTemp)) {
                    jumpScale=wTemp;
               }
          }
          else {
               crash("GAM_initUniverse: NO ENVIRONMENT SECTION IN CORR8.INI");
          }
          if (hmiINILocateSection(&weapIns,"PLAYER")) {
               if (hmiINIGetItemDecimal(&weapIns,"PLAYERWIDTH",&wTemp)) {
                    defaultPlayerWidth=wTemp;
               }
               if (hmiINIGetItemDecimal(&weapIns,"PLAYERHEIGHT",&wTemp)) {
                    defaultPlayerHeight=wTemp;
               }
               if (hmiINIGetItemDecimal(&weapIns,"PLAYERMAXHEALTH",&wTemp)) {
                    playerMaxHealth=wTemp;
               }
          }
          else {
               crash("GAM_initUniverse: NO PLAYER SECTION IN CORR8.INI");
          }
          if (hmiINILocateSection(&weapIns,"ACTORS")) {
               memset(enemyPic,0,sizeof(short)*MAXDEFINEDACTORS);
               memset(enemyPicAngles,0,sizeof(short)*MAXDEFINEDACTORS);
               memset(enemyFirePic1,0,sizeof(short)*MAXDEFINEDACTORS);
               memset(enemyFirePic2,0,sizeof(short)*MAXDEFINEDACTORS);
               memset(enemyFireAngles,0,sizeof(short)*MAXDEFINEDACTORS);
               memset(enemyPainPic,0,sizeof(short)*MAXDEFINEDACTORS);
               memset(enemyPainAngles,0,sizeof(short)*MAXDEFINEDACTORS);
               memset(enemyDiePic1,0,sizeof(short)*MAXDEFINEDACTORS);
               memset(enemyDiePic2,0,sizeof(short)*MAXDEFINEDACTORS);
               memset(enemyGorePic1,0,sizeof(short)*MAXDEFINEDACTORS);
               memset(enemyGorePic2,0,sizeof(short)*MAXDEFINEDACTORS);
               memset(enemyDieAngles,0,sizeof(short)*MAXDEFINEDACTORS);
               for (i=0 ; i < MAXDEFINEDACTORS ; i++) {
                    sprintf(locbuf,"ACTOR%dPICANGLES",i+1);
                    if (hmiINIGetItemDecimal(&weapIns,locbuf,&wTemp)) {
                         enemyPicAngles[i]=wTemp;
                    }
                    sprintf(locbuf,"ACTOR%dPIC",i+1);
                    enemyPic[i]=GAM_findPicName(&weapIns,locbuf);
                    sprintf(locbuf,"ACTOR%dFIREANGLES",i+1);
                    if (hmiINIGetItemDecimal(&weapIns,locbuf,&wTemp)) {
                         enemyFireAngles[i]=wTemp;
                    }
                    sprintf(locbuf,"ACTOR%dFIREPIC1",i+1);
                    enemyFirePic1[i]=GAM_findPicName(&weapIns,locbuf);
                    sprintf(locbuf,"ACTOR%dFIREPIC2",i+1);
                    enemyFirePic2[i]=GAM_findPicName(&weapIns,locbuf);
                    sprintf(locbuf,"ACTOR%dPAINANGLES",i+1);
                    if (hmiINIGetItemDecimal(&weapIns,locbuf,&wTemp)) {
                         enemyPainAngles[i]=wTemp;
                    }
                    sprintf(locbuf,"ACTOR%dPAINPIC",i+1);
                    enemyPainPic[i]=GAM_findPicName(&weapIns,locbuf);
                    sprintf(locbuf,"ACTOR%dDIEANGLES",i+1);
                    if (hmiINIGetItemDecimal(&weapIns,locbuf,&wTemp)) {
                         enemyDieAngles[i]=wTemp;
                    }
                    sprintf(locbuf,"ACTOR%dDIEPIC1",i+1);
                    enemyDiePic1[i]=GAM_findPicName(&weapIns,locbuf);
                    sprintf(locbuf,"ACTOR%dDIEPIC2",i+1);
                    enemyDiePic2[i]=GAM_findPicName(&weapIns,locbuf);
                    sprintf(locbuf,"ACTOR%dGOREPIC1",i+1);
                    enemyGorePic1[i]=GAM_findPicName(&weapIns,locbuf);
                    sprintf(locbuf,"ACTOR%dGOREPIC2",i+1);
                    enemyGorePic2[i]=GAM_findPicName(&weapIns,locbuf);
               }
          }
          if (hmiINILocateSection(&weapIns,"FONTS")) {
               graphicLetAPic=GAM_findPicName(&weapIns,"GRAPHICLETTERA");
               graphicNum0Pic=GAM_findPicName(&weapIns,"GRAPHICNUMBER0");
               graphicBigNum0Pic=GAM_findPicName(&weapIns,"GRAPHICBIGNUM0");
          }
          else {
               crash("GAM_initUniverse: NO FONTS SECTION IN CORR8.INI");
          }
          if (hmiINILocateSection(&weapIns,"MENUS")) {
               menuMarkerBegPic=GAM_findPicName(&weapIns,"MENUMARKERBEG");
               menuMarkerEndPic=GAM_findPicName(&weapIns,"MENUMARKEREND");
               menuBackgroundPic=GAM_findPicName(&weapIns,"MENUBACKGROUND");
               menuTitleBarPic=GAM_findPicName(&weapIns,"MENUTITLEBAR");
               menuSliderBarPic=GAM_findPicName(&weapIns,"SLIDERBAR");
               menuSliderKnobPic=GAM_findPicName(&weapIns,"SLIDERKNOB");
          }
          else {
               crash("GAM_initUniverse: NO MENUS SECTION IN CORR8.INI");
          }
          if (hmiINILocateSection(&weapIns,"MISCGRAPHICS")) {
               titleScreenPic=GAM_findPicName(&weapIns,"TITLESCREEN");
               backgroundPic=GAM_findPicName(&weapIns,"BACKGROUND");
               statusBarPic=GAM_findPicName(&weapIns,"STATUSBAR");
               goreChunksBegPic=GAM_findPicName(&weapIns,"GORECHUNKSBEG");
               goreChunksEndPic=GAM_findPicName(&weapIns,"GORECHUNKSEND");
          }
          else {
               crash("GAM_initUniverse: NO MISCGRAPHICS SECTION IN CORR8.INI");
          }
          gravityConstant<<=gravityScale;
          jumpVelocity<<=jumpScale;
          damageHeight=defaultPlayerHeight<<1;
          hmiINIClose(&weapIns);
          ACT_buildPicBitArray();
          SND_initSounds(GAMEINIFILE);
     }
}

void
GAM_unInitPointers(void)
{
     int  i;

     for (i=0 ; i < MAXWEAPONS*2 ; i++) {
          if (weaponPtr[i]->name != NULL) {
               free(weaponPtr[i]->name);
          }
          if (weaponPtr[i]->sample != NULL) {
               free(weaponPtr[i]->sample);
          }
     }
}

void
GAM_setGoreLevel(int n)
{
     goreLevel=n;
}

int
GAM_getGoreLevel(void)
{
     return(goreLevel);
}

void
GAM_setDetailLevel(int n)
{
     detailLevel=n;
}

int
GAM_getDetailLevel(void)
{
     return(detailLevel);
}

void
GAM_adjAliensLeft(short n)
{
     aliensLeft+=n;
}

void
GAM_setAliensLeft(short n)
{
     aliensLeft=n;
}

short
GAM_getAliensLeft(void)
{
     return(aliensLeft);
}

void
GAM_setMadeNoise(short s)
{
     madeNoise=s;
}

short
GAM_getMadeNoise(void)
{
     return(-1);
#if 0
     return(madeNoise);
#endif
}

void
GAM_updateStatusBar(void)
{
     if (qsetmode != 200L) {
          return;
     }
     if (viewSize <= xdim) {
          rotatesprite(320<<15,(200-(tilesizy[statusBarPic]>>1))<<16,
                       65536L,0,statusBarPic,0,0,2+8+64+128,
                       0L,0L,xdim-1L,ydim-1L);
          PLR_updateStatusBar();
     }
}

int
GAM_inSetupVideoMode(void)
{
     if (windowx1 != gameWindowx1 || windowy1 != gameWindowy1 ||
         windowx2 != gameWindowx2 || windowy2 != gameWindowy2) {
          return(0);
     }
     return(1);
}

void
GAM_setupVideo(int vsize)
{
     int  scaledTileY,x1,y1,x2,y2;

     viewSize=vsize;
     ENG_setupVideo();
     if (viewSize == 0) {
          viewSize=xdim;
     }
     else if (viewSize < 64) {
          viewSize=64;
     }
     if (viewSize > xdim) {
          x1=0;
          y1=0;
          x2=xdim-1;
          y2=ydim-1;
     }
     else {
          if (viewSize < xdim) {
               if (gotpic[backgroundPic>>3]&(1<<(backgroundPic&7)) == 0) {
                    loadtile(backgroundPic);
               }
               rotatesprite(320L<<15,200L<<15,65536L,0,
                            backgroundPic,0,0,2+8+64+128,
                            0L,0L,xdim-1L,ydim-1L);
          }
          if (gotpic[statusBarPic>>3]&(1<<(statusBarPic&7)) == 0) {
               loadtile(statusBarPic);
          }
          x1=((xdim-viewSize)>>1);
          x2=x1+viewSize-1;
          scaledTileY=scale(ydim,100L,200L);
          scaledTileY=scale(scaledTileY,tilesizy[statusBarPic],100L);
          y1=(((ydim-scaledTileY)-scale(viewSize,ydim-scaledTileY,xdim))>>1);
          y2=y1+scale(viewSize,ydim-scaledTileY,xdim)-1;
          GAM_updateStatusBar();
     }
     setview(x1,y1,x2,y2);
     gameWindowx1=windowx1;
     gameWindowy1=windowy1;
     gameWindowx2=windowx2;
     gameWindowy2=windowy2;
     clearview(0L);
}

void
GAM_scanDetailSprites(void)
{
     int  detail,i;
     spritetype *spr;
     
     detail=GAM_getDetailLevel();
     for (i=0 ; i < MAXSPRITES ; i++) {
          spr=spritePtr[i];
          if (spr->statnum < MAXSTATUS) {
               switch (spr->lotag) {
               case SPR_DETAIL1:
                    spr->cstat&=~SPRC_INVISIBLE;
                    switch (detail) {
                    case DETAILLEVEL_1:
                         spr->cstat|=SPRC_INVISIBLE;
                         break;
                    }
                    break;
               case SPR_DETAIL2:
                    spr->cstat&=~SPRC_INVISIBLE;
                    switch (detail) {
                    case DETAILLEVEL_1:
                    case DETAILLEVEL_2:
                         spr->cstat|=SPRC_INVISIBLE;
                         break;
                    }
                    break;
               case SPR_DETAIL3:
                    spr->cstat&=~SPRC_INVISIBLE;
                    switch (detail) {
                    case DETAILLEVEL_1:
                    case DETAILLEVEL_2:
                    case DETAILLEVEL_3:
                         spr->cstat|=SPRC_INVISIBLE;
                         break;
                    }
                    break;
               case SPR_DETAIL4:
                    spr->cstat&=~SPRC_INVISIBLE;
                    break;
               }
          }
     }
}

void
GAM_scanSprite(short i)
{
     spritetype *spr;

     spr=spritePtr[i];
     if (EFF_testSpriteFlag(i,EXTFLAGS_HEATSOURCE)) {
          WEP_addHeatSource(i);
     }
     if (spr->z >= sectorPtr[spr->sectnum]->floorz) {
          GAM_onGround(i,1);
     }
     else {
          GAM_onGround(i,0);
     }
}

void
GAM_scanMap(void)
{
     short i;

     EFF_computeSectorCenters();
     ENG_checksumReset();
     if (!newMapLoadedFlag) {   // a loaded game keeps the count it saved
          GAM_setAliensLeft(0);
     }
     EFF_notify(0L,"INITIALIZING SPRITES");
     WEP_resetHeatSourceIndex();
     for (i=0 ; i < MAXSPRITES ; i++) {
          if (spritePtr[i]->statnum >= MAXSTATUS) {
               continue;
          }
          ENG_checksumSprite(i);
          if (!newMapLoadedFlag) {
               if (EFF_testSpriteFlag(i,31) == 0) {
                    EFF_setSpriteFlag(i,31);
               }
               else {
                    switch (curSkill) {
                    case SKILL_CORPORAL:
                    case SKILL_LIEUTENANT:
                         if (EFF_testSpriteFlag(i,3) == 0) {
                              ENG_deletesprite(i);
                              continue;
                         }
                         break;
                    case SKILL_CAPTAIN:
                         if (EFF_testSpriteFlag(i,4) == 0) {
                              ENG_deletesprite(i);
                              continue;
                         }
                         break;
                    case SKILL_MAJOR:
                    case SKILL_PRESIDENT:
                         if (EFF_testSpriteFlag(i,24) == 0) {
                              ENG_deletesprite(i);
                              continue;
                         }
                         break;
                    }
               }
          }
          GAM_scanSprite(i);
     }
     if (!newMapLoadedFlag) {
          ACT_scanMap();
          EFF_scanMap();
          MUL_scanMap();
          SND_scanMap();
          WEP_scanMap();
     }
     GAM_scanDetailSprites();
     EFF_buildHitagIndex();
}

void
GAM_onGround(short s,short flag)
{
     if (flag) {
          onGround[s>>3]|=(1<<(s&7));
     }
     else {
          onGround[s>>3]&=~(1<<(s&7));
     }
}

int
GAM_isOnGround(short s)
{
     if ((onGround[s>>3]&(1<<(s&7))) != 0) {
          return(1);
     }
     return(0);
}

void
GAM_underWater(short s,short flag)
{
     if (flag) {
          underWater[s>>3]|=(1<<(s&7));
     }
     else {
          underWater[s>>3]&=~(1<<(s&7));
     }
}

int
GAM_isUnderWater(short s)
{
     if ((underWater[s>>3]&(1<<(s&7))) != 0) {
          return(1);
     }
     return(0);
}

int
GAM_isOnWater(short s)
{
     if (EFF_isAboveWaterSector(spritePtr[s]->sectnum)) {
          if (GAM_isOnGround(s)) {
               return(1);
          }
     }
     return(0);
}

int
GAM_doWaterPhysics(short s)
{
     if (GAM_isUnderWater(s) || GAM_isOnWater(s)) {
          return(1);
     }
     return(0);
}

short
GAM_getViewSprite(void)
{
     return(PLR_getPlayerSprite(currentView));
}

int
GAM_isViewSprite(short s)
{
     if (s == PLR_getPlayerSprite(currentView)) {
          return(1);
     }
     return(0);
}

void
GAM_loadTextures(void)
{
     short endwall,i,j,startwall;

     EFF_notify(0L,"LOADING TEXTURES");
     for (i=0 ; i < numsectors ; i++) {
          if (waloff[sectorPtr[i]->ceilingpicnum] == 0) {
               loadtile(sectorPtr[i]->ceilingpicnum);
          }
          if (waloff[sectorPtr[i]->floorpicnum] == 0) {
               loadtile(sectorPtr[i]->floorpicnum);
          }
          startwall=sectorPtr[i]->wallptr;
          endwall=startwall+sectorPtr[i]->wallnum;
          for (j=startwall ; j < endwall ; j++) {
               if (waloff[wallPtr[j]->picnum] == 0) {
                    loadtile(wallPtr[j]->picnum);
               }
          }
     }
}

void
GAM_loadLevel(int mapNumber)
{
     if (bypassLevelFlag == 0 && strlen(mapFileName) == 0) {
          strcpy(mapFileName,DSN_mapName(mapNumber));   // the mission's maps (2026-12-14)
     }
     if (c8_loadboard(mapFileName,&startx,&starty,&startz,
                   &starta,&starts) == -1) {
          crash("Map %s not found",mapFileName);
     }
     EFF_resetDamageClock();
     c8_music_level(DSN_musicNumber(mapNumber));   // MiSTer: the mission's music
     GAM_loadTextures();
     ENG_init2DMap();
     SND_stopAllSounds();
     GAM_scanMap();
     DSN_levelStart();
     fakeClock=totalclock;
     loadLevelFlag=0;
}

int
GAM_demoTitleScreen(void)
{
     int k=0,lastClock,waitClock,zoom;

     SMK_playFlic("logo.smk");
     zoom=256;
     KBD_resetKeys();
     lastClock=totalclock;
     waitClock=lastClock+TMR_getSecondTics(4);
     while (!(k=KBD_keyPressed()) && totalclock < waitClock) {
          if (zoom < 65536) {
               zoom+=((totalclock-lastClock)<<8);
               lastClock=totalclock;
               if (zoom > 65536) {
                    zoom=65536;
               }
          }
          clearview(0L);
          rotatesprite(320L<<15, 200L<<15, zoom, 0, titleScreenPic, 0, 0, 2,
                       0L, 0L, xdim-1L, ydim-1L);
          nextpage();
          GFX_fadeIn(8);
     }
     if (k) {
          return(k);
     }
     return(0);
}

int
GAM_demoGameCredits(void)
{
     int k=0,waitClock;

     ENG_setupVideo();             // sets up full screen view window
     GFX_waitFadeOut(8);
     KBD_resetKeys();
     waitClock=totalclock+TMR_getSecondTics(4);
     while (!(k=KBD_keyPressed()) && totalclock < waitClock) {
          rotatesprite(320L<<15,200L<<15,65536L,0,titleScreenPic,0,0,2,
                       0L,0L,xdim-1L,ydim-1L);
          nextpage();
          GFX_fadeIn(8);
     }
     GFX_waitFadeOut(8);
     if (k) {
          return(k);
     }
     return(0);
}

int
GAM_demoGame(void)
{
     GFX_waitFadeOut(8);
     return(0);
}

int                                // return 1 to play game, 0 exit program
GAM_demoLoop(void)
{
     int  demoState=0,r;

     GFX_fadeOut(255);
     if (gameType != GAMETYPE_SINGLE || noWaitFlag) {
          return(1);
     }
     while (1) {
          switch (demoState) {
          case DEMO_TITLESCREEN:        // showing title screen
               r=GAM_demoTitleScreen();
               break;
          case DEMO_GAMECREDITS:        // showing game credits
               r=GAM_demoGameCredits();
               break;
          case DEMO_GAMEPLAYBACK:       // play recorded game
               r=GAM_demoGame();
               break;
          default:
               demoState=DEMO_TITLESCREEN;
               continue;
               break;
          }
          if (r) {
               return(1);
          }
          demoState++;
     }
}

int
GAM_orderScreen(void)
{
     int k=0,waitClock;

     ENG_setupVideo();             // sets up full screen view window
     GFX_waitFadeOut(8);
     KBD_resetKeys();
     waitClock=totalclock+TMR_getSecondTics(15);
     while (!(k=KBD_keyPressed()) && totalclock < waitClock) {
          rotatesprite(320L<<15,200L<<15,65536L,0,titleScreenPic,0,0,2,
                       0L,0L,xdim-1L,ydim-1L);
          nextpage();
          GFX_fadeIn(8);
     }
     GFX_waitFadeOut(8);
     if (k) {
          return(k);
     }
     return(0);
}

int
GAM_helpScreen(void)
{
#if 0
     int k=0,waitClock;

     ENG_setupVideo();             // sets up full screen view window
     GFX_waitFadeOut(8);
     KBD_resetKeys();
     waitClock=totalclock+TMR_getSecondTics(15);
     rotatesprite(320L<<15,200L<<15,65536L,0,helpScreenPic,0,0,2,
                  0L,0L,xdim-1L,ydim-1L);
     nextpage();
     while (!(k=KBD_keyPressed()) && totalclock < waitClock) {
          GFX_fadeIn(8);
     }
     GFX_waitFadeOut(8);
     if (k) {
          return(k);
     }
#endif
     return(0);
}

void
GAM_checkCheats(void)
{
     while (keyfifoplc != keyfifoend) {
          if (keyfifo[(keyfifoplc+1)&(KEYFIFOSIZ-1)] == 1) {
               switch (keyfifo[keyfifoplc]) {
               case K_G:
                    cheatGodMode^=1;
                    EFF_displayMessage("GOD MODE %s",
                                       cheatGodMode ? "ON" : "OFF");
                    break;
               case K_O:
                    cheatUnlimitedAmmo^=1;
                    EFF_displayMessage("UNLIMITED AMMO %s",
                                       cheatUnlimitedAmmo ? "ON" : "OFF");
                    break;
               }
          }
          keyfifoplc=(keyfifoplc+2)&(KEYFIFOSIZ-1);
     }
}

void
GAM_moveThings(void)
{
     GAM_doStatusCode();
     PLR_doActors();
}

int  c8GameClock;                // the game's tic clock (patch_c8gameclock.py): its own timing, saved

void
GAM_doMoveThings(void)
{
     c8GameClock+=TICWAITPERFRAME;   // the tic clock (patch_c8gameclock.py)
     int  i,s;

     if (dbgfp != NULL) {
          for (i=0 ; i < numplayers ; i++) {
               s=PLR_getPlayerSprite(i);
               debugFPOut("BEG=%03d RSEED=%9ld PLR %d: H=%4d X=%8ld Y=%8ld Z=%8ld\n",
                          moveFIFObeg,randomseed,i,ACT_getHealth(s),
                          spritePtr[s]->x,spritePtr[s]->y,spritePtr[s]->z);
          }
     }
     GAM_moveThings();
}

extern
int gotLastPacketClock;
#ifdef MISTER_HYBRID
void mistercheats(void); // below: the core's OSD Cheats page
#include "mister_hybrid.h"
extern int inMenuFlag;
extern int c8DemoPlaying __attribute__((weak));

// the jfSW core's Game Speed line, 55:53 (patch_c8qol.py, 2026-12-16): jfbuild's mistertimer asks every step
int mister_game_speed(void)
{
     static const int percent[8] = { 100, 150, 200, 50, 75, 100, 100, 100 };
     static int last = 100;
     int pct = 100;

     if (MH_IsOpen() && playingGameFlag && !inMenuFlag && gameType == GAMETYPE_SINGLE
         && !(&c8DemoPlaying && c8DemoPlaying)) {
          pct = percent[MH_OSD_GAME_BITS(MH_OSDStatus(), 53, 3) & 7];
     }
     if (pct != last) {
          printf("mister: game speed %d%%\n", pct);
          fflush(stdout);
          last = pct;
     }
     return pct;
}

// the jfSW core's Difficulty line, 60:58: a number picked during a mission becomes curSkill, once
static void misterdifficulty(void)
{
     static const char *const names[5] = { "CORPORAL", "LIEUTENANT", "CAPTAIN", "MAJOR", "PRESIDENT" };
     static int last = -1;
     int want = MH_IsOpen() ? MH_OSD_GAME_BITS(MH_OSDStatus(), 58, 3) : 0;

     if (last < 0) {
          last = want;             // the setting the game started with is no change
     }
     if (want == last || !playingGameFlag || gameType != GAMETYPE_SINGLE || (&c8DemoPlaying && c8DemoPlaying)) {
          return;
     }
     last = want;
     if (want < 1 || want > 5) {
          return;                  // As chosen
     }
     curSkill = want - 1;
     EFF_displayMessage("DIFFICULTY: %s", (char *)names[curSkill]);
}
#endif

void
GAM_doFrame(void)
{
     short viewSprite;
     static short lastViewSprite;

     GAM_setMadeNoise(-1);
     GAM_checkCheats();
#ifdef MISTER_HYBRID
     mistercheats();
     misterdifficulty();   // patch_c8qol.py
#endif
     while (moveFIFObeg != moveFIFOend) {
          GAM_doMoveThings();
          C8_demoTicDone();
          moveFIFObeg=(moveFIFObeg+1)&(MOVEFIFOSIZE-1);
     }
     GFX_animatePalette();
     SND_playAmbientSounds(GAM_getViewSprite());
     viewSprite=WEP_getMissileView();
     if (viewSprite < 0) {
          viewSprite=GAM_getViewSprite();
     }
     if (viewSprite != lastViewSprite) {
          GAM_setupVideo(viewSize);
     }
     DSN_frame();
     PLR_checkStatusBar();
     ENG_drawScreen(viewSprite,(totalclock-gotLastPacketClock)*(65536/TICWAITPERFRAME));
     lastViewSprite=viewSprite;
     ACT_setMadeNoise(GAM_getMadeNoise());
}

void
GAM_gamePlay(void)                 // actual game loop is here
{
     clearview(0L);
     nextpage();
     if (!newMapLoadedFlag || ENG_editorGameMode()) {
          GFX_fadeIn(8);
          GAM_loadLevel(currentMap);
          if (gameType == GAMETYPE_SINGLE) {
               numplayers=waitplayers;
               MUL_buildConnectPoints();
          }
          if (MUL_waitForPlayers() == 0) {
               inGameFlag=0;
               clearview(0L);
               nextpage();
               return;
          }
          PLR_initPlayerSprites(waitplayers);
          DSN_playersReady();
     }
     GAM_setupVideo(player[currentView]->viewSize);
     if (dumpDebugInfoFlag) {
          sprintf(tempbuf,"DEBUG.%03d",myconnectindex);
          dbgfp=fopen(tempbuf,"w");
     }
     moveFIFObeg=0;
     moveFIFOend=0;
     randomseed=17L;
     loadLevelFlag=0;
     C8_demoRecordStart();
     newMapLoadedFlag=0;
     if (playingGameFlag == -1) {
          playingGameFlag=0;
     }
     else {
          playingGameFlag=1;
     }
     while (playingGameFlag && !loadLevelFlag) {
          GAM_doFrame();
          nextpage();
          if (doMainMenuFlag) {
               noEnemiesFlag=1;
               playingGameFlag=MEN_mainMenu();
               noEnemiesFlag=0;
               doMainMenuFlag=0;
          }
     }
     if (dumpDebugInfoFlag) {
          fclose(dbgfp);
          dbgfp=NULL;
     }
     C8_demoRecordStop();
     ENG_setupVideo();
     nextpage();
     DSN_afterLevel();
}

void
GAM_gameLoop(void)                 // prepare to play game
{
     int  gameState=0;

     if (gameType != GAMETYPE_SINGLE || (!playingGameFlag && noWaitFlag)
         || newMapLoadedFlag) {
          gameState=GAME_PLAY;
     }
     while (1) {
          switch (gameState) {
          case GAME_ALLIANCE:
               if (MEN_getAlliance()) {
                    gameState++;
               }
               else if (gameState > 0) {
                    gameState--;
               }
               else {
                    return;
               }
               break;
          case GAME_MISSION:       // ask what mission
               if (MEN_getMission()) {
                    gameState++;
               }
               else if (gameState > 0) {
                    gameState--;
               }
               else {
                    return;
               }
               break;
          case GAME_SKILL:
               if (MEN_getSkill()) {
                    gameState++;
               }
               else if (gameState > 0) {
                    gameState--;
               }
               else {
                    return;
               }
               break;
          case GAME_ACTOR:
               if (curAlliance == 0 && MEN_getAlliedActor()) {
                    gameState++;
               }
               else if (curAlliance == 1 && MEN_getAxisActor()) {
                    gameState++;
               }
               else if (gameState > 0) {
                    gameState--;
               }
               else {
                    return;
               }
               break;
          case GAME_PLAY:
               if (!newMapLoadedFlag) {
                    DSN_newGame();   // map 1 of the mission, the character (2026-12-14)
               }
               do {
                    GAM_gamePlay();
               } while (loadLevelFlag);
               if (newGameFlag) {
                    gameState=0;
                    newGameFlag=0;
               }
               else {
                    gameState++;
               }
               break;
          default:
               return;
          }
     }
}

enum {
     INGAME_MAINMENU,
     INGAME_GAMELOOP,
     INGAME_DEMOLOOP
};

void
GAM_initGame(void)
{
     int  inGameState=INGAME_DEMOLOOP;

     gameInitializedFlag=1;
     inGameFlag=1;
     ENG_setupVideo();
     c8_music_play("title");   // MiSTer: menu music
     while (inGameFlag) {
          switch (inGameState) {
          case INGAME_MAINMENU:
               if (C8_demoMenu()) {   // the demo behind it (patch_c8demo.py)
                    inGameState=INGAME_GAMELOOP;
               }
               else {
                    inGameState=INGAME_DEMOLOOP;
               }
               break;
          case INGAME_GAMELOOP:
               GAM_gameLoop();
               c8_music_play("title");   // MiSTer: back to the menus
               inGameState=INGAME_MAINMENU;
               break;
          default:
               GAM_demoLoop();
               inGameState=INGAME_MAINMENU;
               break;
          }
     }
}

void
GAM_uninitGame(void)
{
     if (gameInitializedFlag) {
          gameInitializedFlag=0;
     }
}

void
GAM_nextLevel(void)
{
     DSN_levelDone();
     memset(mapFileName,0,sizeof(mapFileName));
     bypassLevelFlag=0;
     loadLevelFlag=1;
     currentMap++;
}

//**
//** GAM_doPhysics: expects globloz & globhiz to be set using getzrange()
//**

void
GAM_doPhysics(short s,spritetype *spr,int *x,int *y,int *z,short *sect,
              short zAdj,short zHeight,short clipheight)
{
     int goalz,newzvel;
     
//** find the Z point of view we want to be at
     newzvel=spr->zvel;
     if (*z > (globloz-clipheight) || *z < (globhiz+clipheight)) {
          getzsofslope(spr->sectnum,spr->x,spr->y,&globhiz,&globloz);
     }
     goalz=globloz-zAdj;
#if 0
     if (goalz < globhiz+clipheight) {
          goalz=(globhiz+clipheight);
     }
#endif
     if (GAM_doWaterPhysics(s) && GAM_isOnGround(s)) {
          goalz=globloz-(clipheight<<6);
     }
//** apply physics to current Z until goalz reached
     *z+=newzvel;
     if (*z > globloz-clipheight) {     // too close to floor
          if (GAM_isOnWater(s)) {
               EFF_warpBelowWater(s,spr,sect,x,y,z);
          }
          else {
               *z=globloz-clipheight;
               newzvel=0L;
          }
     }
     if (*z < globhiz+clipheight) {     // too close to ceiling
          if (GAM_isUnderWater(s)) {
               EFF_warpAboveWater(s,spr,sect,x,y,z);
          }
          else {
               *z=globhiz+clipheight;
               newzvel=0L;
          }
     }
     if (GAM_doWaterPhysics(s)) {
          *z+=sintable[(fakeClock<<3)&2047]>>9;
          if (newzvel > 0L) {
               newzvel=kmax(newzvel-(TICWAITPERFRAME<<4),0L);
          }
          else if (newzvel < 0L) {
               newzvel=kmin(newzvel+(TICWAITPERFRAME<<4),0L);
          }
     }
     if (!GAM_isUnderWater(s)) {
          if (newzvel <= 0L) {     // don't hop if going down a slope
               if (*z < goalz && goalz-*z < clipheight) {
                    *z=goalz;
               }
          }
          if (*z < globloz-zHeight) {        // off the ground
               GAM_onGround(s,0);
               newzvel+=gravityConstant;
          }
          else {
               GAM_onGround(s,1);
               if (*z < goalz) {
                    newzvel+=gravityConstant;
               }
               else if (!GAM_isOnWater(s)) {
                    newzvel=(((goalz-*z)*TICWAITPERFRAME)>>4);
               }
          }
          if (newzvel > 32767L) {
               newzvel=32767L;
          }
     }
     spr->zvel=newzvel;
}

void
GAM_applyForce(short target,short source,int force)
{
     short a;
     spritetype *spr1,*spr2;

     spr1=spritePtr[source];
     spr2=spritePtr[target];
     a=getangle(spr2->x-spr1->x,spr2->y-spr1->y);
     forceAng[target]=a;
     forceVel[target]=kmin(force,256);
}

void
GAM_doStatusCode(void)
{
     WEP_doStatusCode();
     EFF_doStatusCode();
     PLR_doStatusCode();
     ACT_doStatusCode();
     DSN_tick();
}

void
GAM_fwrite(void *buf,size_t elsize,size_t nelem,FILE *fp)
{
     int total,totalwritten=0;
     char c,*ptr,run;

     ptr=(char *)buf;
     total=elsize*nelem;
     if (total < 4) {
          fwrite(buf,elsize,nelem,fp);
          return;
     }
     do {
          run=0;
          c=ptr[totalwritten];
          do {
               totalwritten++;
               run++;
               if (run == 255) {
                    break;
               }
          } while (ptr[totalwritten] == c && totalwritten < total);
          fwrite(&run,sizeof(char),1,fp);
          fwrite(&c,sizeof(char),1,fp);
     } while (totalwritten < total);
}

size_t
GAM_fread(void *buf,size_t elsize,size_t nelem,FILE *fp)
{
     int total,totalread=0;
     char c,*ptr,run;

     ptr=(char *)buf;
     total=elsize*nelem;
     if (total < 4) {
          fread(buf,elsize,nelem,fp);
          return(total);
     }
     do {
          fread(&run,sizeof(char),1,fp);
          fread(&c,sizeof(char),1,fp);
          do {
               ptr[totalread++]=c;
               run--;
          } while (run > 0 && totalread < total);
     } while (totalread < total);
     return(totalread);
}

void
GAM_saveGame(short savespot)
{
     FILE *fp;

     sprintf(tempbuf,SAVENAMEFMT,savespot);
     fp=fopen(tempbuf,"wb");
     if (fp == NULL) {
          return;
     }
     GAM_saveGameFp(fp);
     fclose(fp);
}

void                               // patch_c8demo.py: the save on an open file (the demo's snapshot too)
GAM_saveGameFp(FILE *fp)
{
     MEN_saveGame(fp);
     GAM_fwrite(&numsectors,sizeof(short),1,fp);
     GAM_fwrite(sector,sizeof(sectortype),numsectors,fp);
     GAM_fwrite(&numwalls,sizeof(short),1,fp);
     GAM_fwrite(wall,sizeof(walltype),numwalls,fp);
     GAM_fwrite(sprite,sizeof(spritetype),MAXSPRITES,fp);
     GAM_fwrite(headspritesect,sizeof(short),MAXSECTORS+1,fp);
     GAM_fwrite(prevspritesect,sizeof(short),MAXSPRITES,fp);
     GAM_fwrite(nextspritesect,sizeof(short),MAXSPRITES,fp);
     GAM_fwrite(headspritestat,sizeof(short),MAXSTATUS+1,fp);
     GAM_fwrite(prevspritestat,sizeof(short),MAXSPRITES,fp);
     GAM_fwrite(nextspritestat,sizeof(short),MAXSPRITES,fp);
     GAM_fwrite(&numplayers,sizeof(short),1,fp);
     GAM_fwrite(&myconnectindex,sizeof(short),1,fp);
     GAM_fwrite(&connecthead,sizeof(short),1,fp);
     GAM_fwrite(connectpoint2,sizeof(short),MAXPLAYERS,fp);
     GAM_fwrite(&startx,sizeof(int),1,fp);
     GAM_fwrite(&starty,sizeof(int),1,fp);
     GAM_fwrite(&startz,sizeof(int),1,fp);
     GAM_fwrite(&starts,sizeof(short),1,fp);
     GAM_fwrite(&starta,sizeof(short),1,fp);
     GAM_fwrite(&aliensLeft,sizeof(short),1,fp);
     ACT_saveGame(fp);
     EFF_saveGame(fp);
     ENG_saveGame(fp);
     MUL_saveGame(fp);
     PLR_saveGame(fp);
     WEP_saveGame(fp);
     DSN_saveGame(fp);
}

void
GAM_loadGame(short savespot)
{
     FILE *fp;

     sprintf(tempbuf,SAVENAMEFMT,savespot);
     fp=fopen(tempbuf,"rb");
     if (fp == NULL) {
          return;
     }
     GAM_loadGameFp(fp);
     fclose(fp);
}

void                               // patch_c8demo.py: the load from an open file (the demo's snapshot too)
GAM_loadGameFp(FILE *fp)
{
     newMapLoadedFlag=1;
     MEN_loadGame(fp);
     GAM_fread(&numsectors,sizeof(short),1,fp);
     GAM_fread(sector,sizeof(sectortype),numsectors,fp);
     GAM_fread(&numwalls,sizeof(short),1,fp);
     GAM_fread(wall,sizeof(walltype),numwalls,fp);
     GAM_fread(sprite,sizeof(spritetype),MAXSPRITES,fp);
     GAM_fread(headspritesect,sizeof(short),MAXSECTORS+1,fp);
     GAM_fread(prevspritesect,sizeof(short),MAXSPRITES,fp);
     GAM_fread(nextspritesect,sizeof(short),MAXSPRITES,fp);
     GAM_fread(headspritestat,sizeof(short),MAXSTATUS+1,fp);
     GAM_fread(prevspritestat,sizeof(short),MAXSPRITES,fp);
     GAM_fread(nextspritestat,sizeof(short),MAXSPRITES,fp);
     GAM_fread(&numplayers,sizeof(short),1,fp);
     GAM_fread(&myconnectindex,sizeof(short),1,fp);
     GAM_fread(&connecthead,sizeof(short),1,fp);
     GAM_fread(connectpoint2,sizeof(short),MAXPLAYERS,fp);
     GAM_fread(&startx,sizeof(int),1,fp);
     GAM_fread(&starty,sizeof(int),1,fp);
     GAM_fread(&startz,sizeof(int),1,fp);
     GAM_fread(&starts,sizeof(short),1,fp);
     GAM_fread(&starta,sizeof(short),1,fp);
     GAM_fread(&aliensLeft,sizeof(short),1,fp);
     ACT_loadGame(fp);
     EFF_loadGame(fp);
     ENG_loadGame(fp);
     MUL_loadGame(fp);
     PLR_loadGame(fp);
     WEP_loadGame(fp);
     DSN_loadGame(fp);
     GAM_scanMap();
     GAM_loadTextures();
     fakeClock=totalclock;
}

// ---- the demo behind the title menu (patch_c8demo.py, WindyCityJess, 2026-12-15) ----------------------------
int  c8DemoPlaying,                 // the demo world is loaded and runs behind the menu
     c8DemoEnded;                   // its last tic was read: it starts again at the next menu frame
static FILE *c8DemoFp, *c8RecFp;
static int c8RecDone;
static int c8Keep[6];               // the menu's mission, skill, character, side, map; kept while the demo runs
static const char c8Magic[8] = "C8DEMO1",    // tics only
                  c8Magic2[8] = "C8DEMO2",   // tics and sync markers (claude-ac, 2026-12-16)
                  c8Magic3[8] = "C8DEMO3";   // and the build's layout (2026-12-16)
#define C8_SIGN 8
static void                        // what a snapshot's reader must share with its writer
C8_layout(int *sig)
{
     sig[0]=sizeof(sectortype); sig[1]=sizeof(walltype); sig[2]=sizeof(spritetype); sig[3]=sizeof(struct player);
     sig[4]=MAXSPRITES; sig[5]=MAXSECTORS; sig[6]=MAXWALLS; sig[7]=sizeof(void *);
}
static int c8DemoVer,c8DemoNum,c8Kept;        // the file's format; which demoN.c8d; the menu's choices kept
static int c8RecTics,c8PlayTics,c8Desync,c8SyncOk,c8PendTic,c8Pend[3],c8Hist[64][3];

static void
C8_put16(unsigned char *b, int v) { b[0]=v&0xFF; b[1]=(v>>8)&0xFF; }

static FILE *                      // the next demoN.c8d (1-9) after the one played last; NULL when there is none
C8_openNext(void)
{
     char name[16];
     FILE *fp;
     int  k,n;

     for (k=1 ; k <= 9 ; k++) {
          n=(c8DemoNum+k-1)%9+1;
          sprintf(name,"demo%d.c8d",n);
          if ((fp=fopen(name,"rb")) == NULL) {
               sprintf(name,"DEMO%d.C8D",n);
               fp=fopen(name,"rb");
          }
          if (fp != NULL) {
               c8DemoNum=n;
               return(fp);
          }
     }
     return(NULL);
}

void
C8_demoStart(void)
{
     char magic[8];
     int  hdr[5],keep;

     if (gameType != GAMETYPE_SINGLE || c8RecFp != NULL) {
          return;
     }
     if (c8DemoFp != NULL && c8DemoEnded) {   // the demo ended: the next one (claude-ac, 2026-12-16)
          if (!c8Desync && c8SyncOk > 0) {
               printf("c8demo: demo%d.c8d in sync, %d checks over %d tics\n",c8DemoNum,c8SyncOk,c8PlayTics);
          }
          else if (c8Desync) {
               printf("c8demo: demo%d.c8d put back on its route %d times, %d checks in sync, over %d tics\n",
                      c8DemoNum,c8Desync,c8SyncOk,c8PlayTics);
          }
          fclose(c8DemoFp);
          c8DemoFp=NULL;
     }
     if (c8DemoFp == NULL) {
          if ((c8DemoFp=C8_openNext()) == NULL) {
               c8DemoPlaying=0;
               return;
          }
          if (!c8Kept) {
               c8Keep[0]=curMission; c8Keep[1]=curSkill; c8Keep[2]=curActor; c8Keep[3]=curAlliance;
               c8Keep[4]=currentMap; c8Keep[5]=viewSize;
               MEN_demoName(0);    // the save slot's name, which the snapshot's MEN_loadGame replaces
               c8Kept=1;
          }
     }
     fseek(c8DemoFp,0L,SEEK_SET);
     if (fread(magic,8,1,c8DemoFp) != 1
         || (memcmp(magic,c8Magic,8) != 0 && memcmp(magic,c8Magic2,8) != 0 && memcmp(magic,c8Magic3,8) != 0)
         || fread(hdr,sizeof(int),5,c8DemoFp) != 5) {
          printf("c8demo: demo%d.c8d is not a demo\n",c8DemoNum);
          fclose(c8DemoFp);
          c8DemoFp=NULL;
          c8DemoPlaying=0;
          return;
     }
     c8DemoVer=magic[6]-'0';
     {    // the snapshot is the program's memory: only a build with the same layout may load it (2026-12-16: a
          // hybrid demo crashed the Pinedra build in kopen4load on a stale pointer). C8DEMO3 carries the layout;
          // the older, unsigned files are the hybrid's and a Pinedra build leaves them alone
          int  sig[C8_SIGN],own[C8_SIGN],ok=1;
          if (c8DemoVer >= 3) {
               C8_layout(own);
               ok=fread(sig,sizeof(int),C8_SIGN,c8DemoFp) == C8_SIGN && memcmp(sig,own,sizeof(own)) == 0;
          }
#ifdef MISTER_PINEDRA
          else {
               ok=0;
          }
#endif
          if (!ok) {
               printf("c8demo: demo%d.c8d was recorded by another build: the menu over its panel\n",c8DemoNum);
               fclose(c8DemoFp);
               c8DemoFp=NULL;
               c8DemoPlaying=0;
               return;
          }
     }
     c8PlayTics=c8Desync=c8SyncOk=c8PendTic=0;
     SND_stopAllSounds();
     keep=newMapLoadedFlag;
     currentMap=hdr[0]; curAlliance=hdr[1]; curMission=hdr[2]; curSkill=hdr[3];
     GAM_loadGameFp(c8DemoFp);
     newMapLoadedFlag=keep;
     randomseed=hdr[4];
     // the view size is in pixels of the screen it was saved on: this screen's own (Pinedra 640x480, 2026-12-16)
     player[myconnectindex]->viewSize=(c8Keep[5] > 0 && c8Keep[5] <= xdim) ? c8Keep[5] : xdim;
     viewSize=player[myconnectindex]->viewSize;
     GAM_setupVideo(viewSize);
     moveFIFObeg=0;
     moveFIFOend=0;
     fakeClock=totalclock;
     c8DemoEnded=0;
     c8DemoPlaying=1;
}

void
C8_demoStop(void)
{
     if (c8DemoFp == NULL && !c8Kept) {
          return;
     }
     c8DemoPlaying=0;
     c8DemoEnded=0;
     if (c8DemoFp != NULL) {
          fclose(c8DemoFp);
          c8DemoFp=NULL;
     }
     SND_stopAllSounds();
     moveFIFObeg=0;
     moveFIFOend=0;
     if (c8Kept && !newMapLoadedFlag) {   // no saved game was loaded from the menu: the menu's own choices again
          curMission=c8Keep[0]; curSkill=c8Keep[1]; curActor=c8Keep[2]; curAlliance=c8Keep[3];
          currentMap=c8Keep[4]; viewSize=c8Keep[5];
          MEN_demoName(1);
     }
     c8Kept=0;
     ENG_setupVideo();
}

int                                // the title menu with the demo behind it
C8_demoMenu(void)
{
     int  r;

     C8_demoStart();
     r=MEN_mainMenu();
     C8_demoStop();
     return(r);
}

static void                        // a sync marker against where the playback's player was after that tic
C8_syncCheck(int tic,const int *pos,int now)
{
     const int *h=c8Hist[tic&63];

     if (h[0] == pos[0] && h[1] == pos[1] && h[2] == pos[2]) {
          c8SyncOk++;
          return;
     }
     if (!c8Desync) {
          printf("c8demo: demo%d.c8d out of sync at tic %d: recorded %d,%d,%d, played %d,%d,%d\n",
                 c8DemoNum,tic,pos[0],pos[1],pos[2],h[0],h[1],h[2]);
     }
     c8Desync++;
     // right after that tic (now): the player is put back where the recording had it, so the demo keeps to its
     // route where the world drifts (effects on the clock, random numbers of the drawing; WindyCityJess, 2026-12-16)
     if (now) {
          short s=PLR_getPlayerSprite(myconnectindex);
          if (s >= 0 && s < MAXSPRITES) {
               setsprite(s,pos[0],pos[1],pos[2]);
          }
     }
}

void                               // after every tic the game ran: the sync markers (claude-ac, 2026-12-16)
C8_demoTicDone(void)
{
     short s;
     int  p[4];

     if (c8RecFp == NULL && !c8DemoPlaying) {
          return;
     }
     s=PLR_getPlayerSprite(myconnectindex);
     if (s < 0 || s >= MAXSPRITES) {
          return;
     }
     p[1]=spritePtr[s]->x; p[2]=spritePtr[s]->y; p[3]=spritePtr[s]->z;
     if (c8RecFp != NULL) {
          if (++c8RecTics%35 == 0) {
               p[0]=c8RecTics;
               fputc('S',c8RecFp);
               fwrite(p,sizeof(int),4,c8RecFp);
          }
          return;
     }
     c8PlayTics++;
     memcpy(c8Hist[c8PlayTics&63],p+1,sizeof(int)*3);
     if (c8PendTic == c8PlayTics) {
          C8_syncCheck(c8PendTic,c8Pend,1);
          c8PendTic=0;
     }
}

void                               // the next tic of the demo into the queue; zeros after its end
C8_demoInput(struct moveFIFO *m)
{
     unsigned char b[11],t;
     int  sm[4];

     memset(m,0,sizeof(struct moveFIFO));
     while (c8DemoFp != NULL && !c8DemoEnded && c8DemoVer >= 2) {   // C8DEMO2: a type byte before each record
          if (fread(&t,1,1,c8DemoFp) != 1) {
               c8DemoEnded=1;
               return;
          }
          if (t == 'T') {
               break;
          }
          if (t != 'S' || fread(sm,sizeof(int),4,c8DemoFp) != 4) {
               c8DemoEnded=1;
               return;
          }
          if (sm[0] >= 1 && sm[0] <= c8PlayTics && c8PlayTics-sm[0] < 64) {
               C8_syncCheck(sm[0],sm+1,0);
          }
          else if (sm[0] > c8PlayTics) {
               c8PendTic=sm[0];
               memcpy(c8Pend,sm+1,sizeof(c8Pend));
          }
     }
     if (c8DemoFp == NULL || c8DemoEnded || fread(b,11,1,c8DemoFp) != 1) {
          c8DemoEnded=1;
          return;
     }
     m->avel=(short)(b[0]|(b[1]<<8));
     m->fvel=(short)(b[2]|(b[3]<<8));
     m->svel=(short)(b[4]|(b[5]<<8));
     m->moves=(unsigned int)b[6]|((unsigned int)b[7]<<8)|((unsigned int)b[8]<<16)|((unsigned int)b[9]<<24);
     m->weapon=b[10];
}

void                               // C8_DEMO_RECORD=<file>: the first level of a normal game, from its first tic
C8_demoRecordStart(void)
{
     const char *path=getenv("C8_DEMO_RECORD");
     int  hdr[5];

     if (path == NULL || *path == 0 || c8RecDone || c8RecFp != NULL || c8DemoPlaying
         || gameType != GAMETYPE_SINGLE) {
          return;
     }
     if ((c8RecFp=fopen(path,"wb")) == NULL) {
          return;
     }
     hdr[0]=currentMap; hdr[1]=curAlliance; hdr[2]=curMission; hdr[3]=curSkill; hdr[4]=randomseed;
     fwrite(c8Magic3,8,1,c8RecFp);  // C8DEMO3: C8DEMO2 with the build's layout after the header
     c8RecTics=0;
     fwrite(hdr,sizeof(int),5,c8RecFp);
     {
          int  sig[C8_SIGN];
          C8_layout(sig);
          fwrite(sig,sizeof(int),C8_SIGN,c8RecFp);
     }
     GAM_saveGameFp(c8RecFp);
     fflush(c8RecFp);
     printf("c8demo: recording map %d to %s\n",currentMap,path);
}

void
C8_demoRecordTic(struct moveFIFO *m)
{
     unsigned char b[11];

     if (c8RecFp == NULL) {
          return;
     }
     C8_put16(b,m->avel); C8_put16(b+2,m->fvel); C8_put16(b+4,m->svel);
     b[6]=m->moves&0xFF; b[7]=(m->moves>>8)&0xFF; b[8]=(m->moves>>16)&0xFF; b[9]=(m->moves>>24)&0xFF;
     b[10]=(unsigned char)m->weapon;
     fputc('T',c8RecFp);           // C8DEMO2: the record's type
     fwrite(b,11,1,c8RecFp);
     fflush(c8RecFp);              // a program stopped from outside keeps what it recorded
}

void
C8_demoRecordStop(void)
{
     if (c8RecFp != NULL) {
          fclose(c8RecFp);
          c8RecFp=NULL;
          c8RecDone=1;
          printf("c8demo: recording done\n");
     }
}


#ifdef MISTER_HYBRID
// The core's OSD Cheats page, once a frame of the game (GAM_doFrame)
int misternoclip;
void mistercheats(void)
{
	static int lastgod = -1, lastclip = -1;
	int god, clip, t;
	int triggers = mistercheatbits(&god, &clip);
	short ps = PLR_getPlayerSprite(myconnectindex);

	if (lastgod >= 0 && god != lastgod) EFF_displayMessage("GOD MODE %s", god ? "ON" : "OFF");
	if (god) cheatGodMode = 1;
	else if (lastgod > 0) cheatGodMode = 0;
	lastgod = god;
	if (lastclip >= 0 && clip != lastclip) EFF_displayMessage("NO CLIPPING %s", clip ? "ON" : "OFF");
	lastclip = misternoclip = clip;
	if (triggers & 1) { // Give All: every ammo type full, full health
		for (t = 0; t < MAXWEAPONTYPES; t++) WEP_setAmmo(ps, t, WEP_getMaxAmmo(ps, t));
		ACT_setHealth(ps, playerHealth);
		EFF_displayMessage("GIVE ALL");
	}
	if (triggers & 2) GAM_nextLevel();
}
#endif

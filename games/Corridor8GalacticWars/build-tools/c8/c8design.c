/***************************************************************************
 *   C8DESIGN.C - Corridor 8: the features of Capstone's 1996 design packet
 *   (manual/Documents, c8doc1a) that the prototype never got:
 *   - three missions a side with the packet's names, each a run of maps
 *   - three characters a side (the packet's bosses) with their own health,
 *     fire power and speed
 *   - the power-ups the code had empty cases for: invulnerability sphere,
 *     adrenaline boost, cloaking device, personal security shield, surface
 *     area mapper, night vision battery, proximity map; body armor
 *   - pass cards in five colors (blue, red, gold, green, silver) that open
 *     the locked doors, with a message when one is missing
 *   - wall units that can be used more than once (FIRST AID, AMMO BAY)
 *   - secondary objectives in hard-to-reach places (MIA soldiers, shield
 *     generators, computer uploads; artifact fragments, prisoners, virus
 *     uploads), a warning at the exit while enemies are left, and a
 *     mission report after every map
 *   - the Camera Eye: a probe that patrols, lights the halls and calls the
 *     enemies when it sees you
 *   - colored distance lighting on the alien levels
 *   - kills, score, armor, shield, pass cards and power-ups on the status bar
 *
 *   WindyCityJess, 2026-12-14, developed with the assistance of AI.
 *   Same terms as the rest of src/ (Build license).
 ***************************************************************************/

#include "icorp.h"

extern int  currentMap;                  /* corr8gam.c */
extern int  fontXSize[];                /* corr8men.c */
#define DSN_SMALLFONT 0                 /* FONT_SMALLFONT of corr8men.c */
#define CLKIPS        TMR_getSecondTics(1)
#define MEDPRIORITY   128               /* corr8snd.c */

/* the tiles of make_design_art.py (tiles001.art) */
enum {
     T_INVULN=256, T_ADREN, T_CLOAK, T_SHIELD, T_MAPPER, T_NIGHTVIS, T_PROXMAP, T_ARMOR1, T_ARMOR2, T_ARMORBONUS,
     T_CARD0, T_MIA=271, T_ARTIFACT, T_PRISONER, T_GENON, T_GENOFF, T_TERMOFF, T_TERMON, T_CAMEYE,
     T_AMMOBAY, T_AMMOBAYEMPTY, T_FIRSTAIDEMPTY
};
#define T_FIRSTAID      1032         /* the game's own FIRST AID panel (tiles004) */
#define STAT_CAMERAEYE  120
#define ALIENPAL        60           /* the palookup that fades to purple on the alien levels */
#define MAXEYES         16
#define MAXEYEWALLS     48

/* missions: the same maps on both sides, the enemies' side and the light change */
#define MAXMAPSPERMISSION 5
static const char *dsnMaps[DSN_NUMMISSIONS][MAXMAPSPERMISSION+1]={   /* NULL ends a mission */
     {"ABLEV1.MAP","ABLEV2.MAP","ABLEV3.MAP","LES.MAP"},
     {"ABLEV4.MAP","ABLEV5.MAP","TESTA.MAP","ABLEV6.MAP","LES2.MAP"},   /* ablev5 back with its lifts (2026-12-15) */
     {"ABLEV7.MAP","ABLEV8.MAP","ABLEV9.MAP","ABLEV10.MAP"}
};
static int mapsInMission(void);
#define MAPSPERMISSION mapsInMission()   /* 4 maps, 5 in mission 2 */
static const char *dsnMissionNames[2][DSN_NUMMISSIONS]={
     {"ALIEN OUTPOST","ALIEN SPACESTATION","ALIEN SKYCITY"},
     {"ALPHA BASE","HUMAN SPACESTATION","HUMAN SPACESHIP"}
};

/* characters (c8doc1a p10 strength list, p15): health, fire power, speed in percent */
static const struct { const char *name; short health,damage,speed; } dsnActors[2][3]={
     {{"CYBORG",110,105,112},{"ASSAULT ROBOT",130,115,100},{"DEVASTATOR XPA",140,125,90}},
     {{"ONE EYE",100,100,118},{"ALIEN POWER ARMOR",120,110,100},{"DOMINATOR",150,130,85}}
};

/* secondary objectives by side and mission (c8doc1a p9) */
enum { OBJ_PICKUP, OBJ_USE };
static const struct { short kind,pic,donepic; const char *one,*done; } dsnObjectives[2][DSN_NUMMISSIONS]={
     {{OBJ_PICKUP,T_MIA,T_MIA,"MIA SOLDIER RESCUED","MIA SOLDIERS RESCUED"},
      {OBJ_USE,T_GENON,T_GENOFF,"SHIELD GENERATOR OFF","SHIELD GENERATORS OFF"},
      {OBJ_USE,T_TERMOFF,T_TERMON,"DATA UPLOADED","COMPUTERS UPLOADED"}},
     {{OBJ_PICKUP,T_ARTIFACT,T_ARTIFACT,"ARTIFACT FRAGMENT FOUND","ARTIFACT FRAGMENTS FOUND"},
      {OBJ_PICKUP,T_PRISONER,T_PRISONER,"PRISONER FREED","PRISONERS FREED"},
      {OBJ_USE,T_TERMOFF,T_TERMON,"VIRUS PROGRAM LOADED","VIRUS PROGRAMS LOADED"}}
};

enum { P_INVULN, P_ADREN, P_CLOAK, P_NIGHT, NUMPOWERS };
static const char *dsnPowerAbbr[NUMPOWERS]={"INV","ADR","CLK","NV"};
static const char *dsnCardNames[MAXINVENTORYITEMS]={"BLUE","GOLD","RED","GREEN","SILVER"};

/* the state that goes into the saved games (DSN_saveGame) */
static struct {
     int  magic;
     int  currentMap;
     int  armor,shield;               /* 1000 = 100 */
     int  powerLeft[NUMPOWERS];       /* tics, while saved */
     int  proxMap;
     int  levelKills,levelEnemies,levelSecrets,levelSecretsFound,levelObjectives,levelObjectivesDone;
     int  missionKills,missionEnemies,missionSecrets,missionSecretsFound,missionObjectives,missionObjectivesDone;
     int  numEyes;
     short eye[MAXEYES],eyeSect[MAXEYES];
     signed char eyeFloor[MAXEYES],eyeCeil[MAXEYES],eyeWall[MAXEYES][MAXEYEWALLS];
     int  eyeAlarm[MAXEYES];
} dsn;
#define DSNMAGIC 0x43384431          /* "C8D1" */

extern int c8GameClock;   // the game's tic clock (patch_c8gameclock.py, 2026-12-16): per-tic timing, saved
static int  powerEnd[NUMPOWERS];     /* c8GameClock when each power-up ends */
static int  levelEnded,exitWarnClock=-100000,messageClock=-100000,spotClock=-100000;
static int  baseHealth,baseMaxHealth;
static int  lastStatus;

/* C8_TEST=<maps> (eduke32_env.sh): a test tour, see "test tour" below */
static int  testMaps=-2;
static int  testOn(void);
static int  menuLog(void);
static void testShot(void);
static void testBuild(void);
static void testTick(short s);
static void tlog(const char *fmt,...);

/* 1 while a demo plays behind the menu (the QOL session's patch_c8demo.py defines it in
   corr8gam.c); this weak copy keeps a tree without that patch linking. In a demo the
   test tour and the after-map report stay off. */
int  c8DemoPlaying __attribute__((weak));

/*-------------------------------------------------------------------------*/

static short localSprite(void)
{
     return(PLR_getPlayerSprite(myconnectindex));
}

static int isLocal(short s)
{
     return(s >= 0 && s == localSprite());
}

static void addScore(int n)
{
     player[myconnectindex]->score+=n;
}

static int actorIndex(void)
{
     int  a=curActor;

     if (a < 0 || a > 2) {
          a=0;
     }
     return(a);
}

static int side(void)
{
     return(curAlliance ? 1 : 0);
}

static int mission(void)
{
     return(curMission >= 0 && curMission < DSN_NUMMISSIONS ? curMission : 0);
}

static int mapsInMission(void)
{
     int  n=0;

     while (n < MAXMAPSPERMISSION && dsnMaps[mission()][n] != NULL) {
          n++;
     }
     return(n);
}

static int powerActive(int p)
{
     return(powerEnd[p] > c8GameClock);
}

static int powerSeconds(int p)
{
     return(powerActive(p) ? (powerEnd[p]-c8GameClock+CLKIPS-1)/CLKIPS : 0);
}

static void sound(short s,char *wav)
{
     SND_playSampleLocation(s,MEDPRIORITY,wav,0);
}

const char *DSN_missionName(int alliance,int m)
{
     return(dsnMissionNames[alliance ? 1 : 0][m >= 0 && m < DSN_NUMMISSIONS ? m : 0]);
}

const char *DSN_actorName(int alliance,int a)
{
     return(dsnActors[alliance ? 1 : 0][a >= 0 && a < 3 ? a : 0].name);
}

/* the game's settings file: CORR8.INI; the original data of the prototype names it CORR7.INI, which
   is read when there is no CORR8.INI (patch_c8rename.py points GAMEINIFILE here, 2026-12-15) */
const char *DSN_iniFile(void)
{
     static const char *name;
     static const char *const names[]={"CORR8.INI","corr8.ini","CORR" "7.INI","corr" "7.ini"};   // split: patch_c8rename.py keeps them
     FILE *f;
     int  i;

     if (name == NULL) {
          name=names[0];
          for (i=0 ; i < 4 ; i++) {
               if ((f=fopen(names[i],"rb")) != NULL) {
                    fclose(f);
                    name=names[i];
                    break;
               }
          }
     }
     return(name);
}

const char *DSN_mapName(int mapNumber)
{
     static char buf[16];

     if (mapNumber >= 1 && mapNumber <= MAPSPERMISSION) {
          return(dsnMaps[mission()][mapNumber-1]);
     }
     sprintf(buf,"ABLEV%d.MAP",mapNumber);
     return(buf);
}

int DSN_musicNumber(int mapNumber)
{
     return(((mission()*4+mapNumber-1)%10)+1);   // 4: the same pieces as before mission 2 got its fifth map
}

/*-------------------------------------------------------------------------*/
/* game, level and player start                                            */

/* the start of a new game chosen without the menus: C8_START_SIDE / _MISSION / _MAP (for recording demos,
   2026-12-16), or the test tour's C8_TEST_SIDE / _MISSION / _MAP while C8_TEST is on */
static const char *startEnv(const char *what)
{
     char name[32];
     const char *e;

     snprintf(name,sizeof(name),"C8_START_%s",what);
     if ((e=getenv(name)) != NULL && *e) {
          return(e);
     }
     snprintf(name,sizeof(name),"C8_TEST_%s",what);
     return(testOn() ? getenv(name) : NULL);
}

void DSN_newGame(void)
{
     int  i,a,sd;
     const char *e;

     if ((e=startEnv("MISSION")) != NULL) {   // the mission (1-3) without the menu
          i=atoi(e)-1;
          if (i >= 0 && i < DSN_NUMMISSIONS) {
               curMission=i;
          }
     }
     if ((e=startEnv("SIDE")) != NULL) {   // 1 Allied, 2 Axis (2026-12-15)
          curAlliance=atoi(e) == 2 ? 1 : 0;
     }
     a=actorIndex();
     sd=side();
     if (baseMaxHealth == 0) {
          baseHealth=playerHealth;
          baseMaxHealth=playerMaxHealth;
     }
     playerHealth=baseHealth*dsnActors[sd][a].health/100;
     playerMaxHealth=baseMaxHealth*dsnActors[sd][a].health/100;
     memset(&dsn,0,sizeof(dsn));
     dsn.magic=DSNMAGIC;
     dsn.currentMap=1;
     currentMap=1;
     if ((e=startEnv("MAP")) != NULL && atoi(e) >= 1 && atoi(e) <= MAPSPERMISSION) {   // start on this map of the mission
          currentMap=dsn.currentMap=atoi(e);
     }
     for (i=0 ; i < MAXPLAYERS ; i++) {
          player[i]->score=0;
     }
     memset(powerEnd,0,sizeof(powerEnd));
     levelEnded=0;
}

static void colorLighting(void)
{
     static int made;
     unsigned char remap[256];
     int  i;

     if (side() != 0 || getenv("C8_NOFOG") != NULL) {   // the Axis side plays in the humans' buildings: normal light
          return;
     }
     if (!made) {
          for (i=0 ; i < 256 ; i++) {
               remap[i]=i;
          }
          makepalookup(ALIENPAL,remap,14,2,20,1);
          made=1;
     }
     for (i=0 ; i < numsectors ; i++) {
          if (sectorPtr[i]->floorpal == 0) sectorPtr[i]->floorpal=ALIENPAL;
          if (sectorPtr[i]->ceilingpal == 0) sectorPtr[i]->ceilingpal=ALIENPAL;
     }
     for (i=0 ; i < numwalls ; i++) {
          if (wallPtr[i]->pal == 0) wallPtr[i]->pal=ALIENPAL;
     }
}

static void setupEyes(void)
{
     short i,nexti,j;
     spritetype *spr;

     dsn.numEyes=0;
     for (i=headspritestat[STAT_NONE] ; i >= 0 ; i=nexti) {
          nexti=nextspritestat[i];
          spr=spritePtr[i];
          if (spr->lotag != DSN_CAMERAEYETAG || dsn.numEyes >= MAXEYES) {
               continue;
          }
          spr->picnum=T_CAMEYE;
          spr->cstat=0;
          spr->xrepeat=spr->yrepeat=40;
          spr->shade=-8;
          spr->z=(sectorPtr[spr->sectnum]->floorz+sectorPtr[spr->sectnum]->ceilingz)>>1;
          changespritestat(i,STAT_CAMERAEYE);
          j=dsn.numEyes++;
          dsn.eye[j]=i;
          dsn.eyeSect[j]=-1;
          dsn.eyeAlarm[j]=0;
     }
}

void DSN_levelStart(void)
{
     short i,nexti;
     int  k,m=mission(),sd=side();
     spritetype *spr;

     /* the footprints were sprites of the last map: PLR_initPlayerSprite deletes them by number and
        took whatever sprite of the new map had that number (items, enemies); the old game's bug */
     for (k=0 ; k < MAXPLAYERS ; k++) {
          if (player[k] != NULL) {
               for (i=0 ; i < MAXFOOTSTEPS ; i++) {
                    player[k]->footStepSprite[i]=-1;
               }
               player[k]->footSteps=0;
          }
     }
     dsn.currentMap=currentMap;
     dsn.levelKills=0;
     dsn.levelEnemies=GAM_getAliensLeft();
     dsn.levelSecrets=0;
     dsn.levelSecretsFound=0;
     dsn.levelObjectives=0;
     dsn.levelObjectivesDone=0;
     dsn.proxMap=0;
     memset(powerEnd,0,sizeof(powerEnd));
     levelEnded=0;
     exitWarnClock=-100000;
     for (k=0 ; k < numsectors ; k++) {
          if (sectorPtr[k]->lotag == SEC_SECRETTAG) {
               dsn.levelSecrets++;
          }
     }
     for (i=headspritestat[STAT_NONE] ; i >= 0 ; i=nexti) {
          nexti=nextspritestat[i];
          spr=spritePtr[i];
          switch (spr->lotag) {
          case DSN_OBJECTIVETAG:
               dsn.levelObjectives++;
               spr->picnum=dsnObjectives[sd][m].pic;
               spr->cstat=(dsnObjectives[sd][m].kind == OBJ_USE) ? 1 : 0;
               spr->xrepeat=spr->yrepeat=(spr->picnum == T_MIA || spr->picnum == T_ARTIFACT) ? 40 : 48;
               break;
          }
     }
     for (k=0 ; k < numwalls ; k++) {
          if (wallPtr[k]->lotag == DSN_WALLUNITTAG && wallPtr[k]->extra <= 0) {
               if (wallPtr[k]->picnum == T_FIRSTAID) wallPtr[k]->picnum=T_FIRSTAIDEMPTY;
               if (wallPtr[k]->picnum == T_AMMOBAY) wallPtr[k]->picnum=T_AMMOBAYEMPTY;
          }
     }
     setupEyes();
     colorLighting();
     dsn.missionEnemies+=dsn.levelEnemies;
     dsn.missionSecrets+=dsn.levelSecrets;
     dsn.missionObjectives+=dsn.levelObjectives;
}

void DSN_playersReady(void)
{
     short s=localSprite();
     int  i;

     if (s < 0) {
          return;
     }
     for (i=0 ; i < MAXINVENTORYITEMS ; i++) {    // pass cards are for one map
          PLR_removeInventoryItem(s,i);
     }
     EFF_displayMessage("%s: MAP %d OF %d",DSN_missionName(curAlliance,curMission),currentMap,MAPSPERMISSION);
     EFF_displayMessage("YOU ARE THE %s",DSN_actorName(curAlliance,curActor));
     if (dsn.levelObjectives > 0) {
          EFF_displayMessage("SECRET OBJECTIVE: %s",dsnObjectives[side()][mission()].done);
     }
     if (!testOn() && menuLog()) {   // the pad driver's sign that the level runs (the tour writes its own)
          tlog("map %d (%s) side %d mission %d: start",currentMap,DSN_mapName(currentMap),side(),mission());
     }
     testBuild();
}

/*-------------------------------------------------------------------------*/
/* exit, end of a map, mission report                                      */

int DSN_exitAllowed(void)
{
     int  left=GAM_getAliensLeft();

     if (left <= 0 || (c8GameClock-exitWarnClock) < CLKIPS*10) {
          return(1);
     }
     exitWarnClock=c8GameClock;
     EFF_displayMessage("MISSION NOT COMPLETE: %d %s LEFT",left,side() ? "HUMANS" : "ALIENS");
     EFF_displayMessage("USE THE EXIT AGAIN TO LEAVE ANYWAY");
     return(0);
}

void DSN_levelDone(void)
{
     if (levelEnded) {
          return;
     }
     levelEnded=1;
     dsn.missionKills+=dsn.levelKills;
     dsn.missionSecretsFound+=dsn.levelSecretsFound;
     dsn.missionObjectivesDone+=dsn.levelObjectivesDone;
}

static void reportLine(int y,char *fmt,...)
{
     char buf[64];
     va_list ap;

     va_start(ap,fmt);
     vsnprintf(buf,sizeof(buf),fmt,ap);
     va_end(ap);
     MEN_printext(160-(int)(strlen(buf)*fontXSize[DSN_SMALLFONT]/2),y,0,buf,DSN_SMALLFONT);
}

static void report(int final)
{
     int  start,m=mission(),sd=side();

     KBD_resetKeys();
     start=totalclock;
     while (totalclock-start < CLKIPS*30) {
          handleevents();
          clearview(0L);
          rotatesprite(320L<<15,200L<<15,65536L,0,backgroundPic,0,0,2,0L,0L,xdim-1L,ydim-1L);
          MEN_showHeader(final ? "MISSION COMPLETE" : "MISSION REPORT");
          reportLine(40,"%s",DSN_missionName(curAlliance,curMission));
          if (final) {
               reportLine(60,"KILLS %d OF %d",dsn.missionKills,dsn.missionEnemies);
               reportLine(74,"SECRET ROOMS %d OF %d",dsn.missionSecretsFound,dsn.missionSecrets);
               reportLine(88,"%s %d OF %d",dsnObjectives[sd][m].done,dsn.missionObjectivesDone,dsn.missionObjectives);
               reportLine(110,"SCORE %d",player[myconnectindex]->score);
               if (dsn.missionObjectives > 0 && dsn.missionObjectivesDone*2 >= dsn.missionObjectives) {
                    reportLine(132,"THE %s WIN THE WAR",sd ? "ALIENS" : "HUMANS");
               }
               else {
                    reportLine(132,"THE BATTLE IS WON BUT NOT THE WAR");
               }
          }
          else {
               reportLine(54,"MAP %d OF %d",currentMap-1,MAPSPERMISSION);
               reportLine(74,"KILLS %d OF %d",dsn.levelKills,dsn.levelEnemies);
               reportLine(88,"SECRET ROOMS %d OF %d",dsn.levelSecretsFound,dsn.levelSecrets);
               reportLine(102,"%s %d OF %d",dsnObjectives[sd][m].done,dsn.levelObjectivesDone,dsn.levelObjectives);
               reportLine(124,"SCORE %d",player[myconnectindex]->score);
          }
          reportLine(176,"PRESS A BUTTON");
          nextpage();
          if (totalclock-start > CLKIPS && KBD_keyPressed()) {
               break;
          }
          if (!c8DemoPlaying && (testOn() || testMaps == 0) && totalclock-start > CLKIPS*2) {   // the test tour: a picture, then on
               testShot();
               tlog("report %s: map %d kills %d/%d secrets %d/%d objectives %d/%d mission kills %d/%d objectives %d/%d score %d",
                    final ? "final" : "map",currentMap-1,dsn.levelKills,dsn.levelEnemies,dsn.levelSecretsFound,dsn.levelSecrets,
                    dsn.levelObjectivesDone,dsn.levelObjectives,dsn.missionKills,dsn.missionEnemies,
                    dsn.missionObjectivesDone,dsn.missionObjectives,player[myconnectindex]->score);
               break;
          }
     }
     KBD_resetKeys();
}

void DSN_afterLevel(void)
{
     if (!levelEnded) {
          return;
     }
     levelEnded=0;
     if (c8DemoPlaying) {   // a demo behind the menu: no report screen, no mission end
          return;
     }
     report(0);
     if (currentMap > MAPSPERMISSION) {
          report(1);
          loadLevelFlag=0;
          playingGameFlag=0;
          currentMap=1;
     }
}

/*-------------------------------------------------------------------------*/
/* pickups, pass cards, doors, wall units, objectives                      */

void DSN_card(short snum,short inv)
{
     PLR_addInventoryItem(snum,inv);
     if (isLocal(snum) && inv >= 0 && inv < MAXINVENTORYITEMS) {
          EFF_displayMessage("%s PASS CARD",dsnCardNames[inv]);
          sound(snum,"DSITEMUP.WAV");
     }
}

static void power(short snum,int p,int seconds,char *name)
{
     powerEnd[p]=c8GameClock+TMR_getSecondTics(seconds);
     EFF_displayMessage("%s",name);
     sound(snum,"DSGETPOW.WAV");
}

static void objectiveDone(short s)
{
     int  m=mission(),sd=side();

     dsn.levelObjectivesDone++;
     addScore(500);
     EFF_displayMessage("%s: %d OF %d",dsnObjectives[sd][m].one,dsn.levelObjectivesDone,dsn.levelObjectives);
     if (dsn.levelObjectivesDone == dsn.levelObjectives) {
          EFF_displayMessage("SECRET OBJECTIVE COMPLETE");
     }
}

void DSN_pickup(short snum,short onsprite)
{
     spritetype *spr=spritePtr[onsprite];
     int  take=1;

     if (!isLocal(snum)) {
          return;
     }
     switch (spr->lotag) {
     case SPR_SPIRITARMORTAG:
          dsn.armor=kmin(dsn.armor+20,2000);
          EFF_displayMessage("ARMOR SHARD");
          sound(snum,"DSITEMUP.WAV");
          break;
     case SPR_GREENARMORTAG:
          if (dsn.armor >= 1000) take=0;
          else { dsn.armor=1000; EFF_displayMessage("BODY ARMOR"); sound(snum,"DSITEMUP.WAV"); }
          break;
     case SPR_BLUEARMORTAG:
          if (dsn.armor >= 2000) take=0;
          else { dsn.armor=2000; EFF_displayMessage("HEAVY BODY ARMOR"); sound(snum,"DSITEMUP.WAV"); }
          break;
     case SPR_INVULNERABILITYTAG:
          power(snum,P_INVULN,30,"INVULNERABILITY SPHERE");
          break;
     case SPR_BERSERKTAG:
          power(snum,P_ADREN,15,"ADRENALINE BOOST");
          break;
     case SPR_INVISIBILITYTAG:
          power(snum,P_CLOAK,30,"CLOAKING DEVICE");
          break;
     case SPR_RADIATIONSUITTAG:
          if (dsn.shield >= 1000) take=0;
          else { dsn.shield=1000; EFF_displayMessage("PERSONAL SECURITY SHIELD"); sound(snum,"DSGETPOW.WAV"); }
          break;
     case SPR_COMPUTERMAPTAG:
          memset(show2dsector,0xFF,sizeof(show2dsector));
          memset(show2dwall,0xFF,sizeof(show2dwall));
          EFF_displayMessage("SURFACE AREA MAPPER");
          sound(snum,"DSGETPOW.WAV");
          break;
     case SPR_LIGHTAMPLIFICATIONTAG:
          power(snum,P_NIGHT,60,"NIGHT VISION BATTERY");
          break;
     case DSN_PROXMAPTAG:
          dsn.proxMap=1;
          EFF_displayMessage("PROXIMITY MAP: LIFEFORMS ON THE MAP");
          sound(snum,"DSGETPOW.WAV");
          break;
     case DSN_GREENCARDTAG:
          DSN_card(snum,INV_GREENKEY);
          break;
     case DSN_SILVERCARDTAG:
          DSN_card(snum,INV_SILVERKEY);
          break;
     case DSN_OBJECTIVETAG:
          if (dsnObjectives[side()][mission()].kind != OBJ_PICKUP) {
               return;
          }
          objectiveDone(onsprite);
          sound(snum,"DSGETPOW.WAV");
          break;
     default:
          return;
     }
     if (take) {
          ENG_deletesprite(onsprite);
     }
}

void DSN_useObjective(short s)
{
     spritetype *spr=spritePtr[s];
     int  m=mission(),sd=side();

     if (spr->lotag != DSN_OBJECTIVETAG || dsnObjectives[sd][m].kind != OBJ_USE) {
          return;
     }
     spr->lotag=DSN_OBJECTIVEDONETAG;
     spr->picnum=dsnObjectives[sd][m].donepic;
     SND_playSwitchOnSound(s);
     objectiveDone(s);
}

int DSN_doorKeyOk(short sect,short key)
{
     int  lock=EFF_getDoorLock(sect),card;
     short s=localSprite();

     if (lock >= 125 && lock < 125+MAXINVENTORYITEMS) {
          card=lock-125;
          if (s >= 0 && PLR_hasInventoryItem(s,card)) {
               return(1);
          }
          if (totalclock-messageClock > CLKIPS*2) {
               messageClock=totalclock;
               EFF_displayMessage("YOU NEED THE %s PASS CARD",dsnCardNames[card]);
               sound(s,"DSNOWAY.WAV");
          }
          return(0);
     }
     return(key == lock);
}

int DSN_useWall(short w)
{
     walltype *wal=wallPtr[w];
     short s=localSprite();
     int  need,give,type,max;

     if (wal->lotag != DSN_WALLUNITTAG || s < 0) {
          return(0);
     }
     if (wal->picnum == T_FIRSTAID || wal->picnum == T_FIRSTAIDEMPTY) {
          if (wal->extra <= 0) {
               EFF_displayMessage("FIRST AID STATION EMPTY");
               return(1);
          }
          need=playerMaxHealth-ACT_getHealth(s);
          if (need <= 0) {
               EFF_displayMessage("FIRST AID: %d LEFT",wal->extra/10);
               return(1);
          }
          give=kmin(need,wal->extra);
          wal->extra-=give;
          ACT_healActor(s,give);
          EFF_displayMessage("FIRST AID +%d, %d LEFT",give/10,wal->extra/10);
          sound(s,"DSITEMUP.WAV");
          if (wal->extra <= 0) {
               wal->picnum=T_FIRSTAIDEMPTY;
          }
          return(1);
     }
     if (wal->picnum == T_AMMOBAY || wal->picnum == T_AMMOBAYEMPTY) {
          if (wal->extra <= 0) {
               EFF_displayMessage("AMMO BAY EMPTY");
               return(1);
          }
          type=WEP_getSpriteAmmoType(s);
          max=WEP_getMaxAmmo(s,type);
          need=max-WEP_getAmmo(s,type);
          if (need <= 0) {
               EFF_displayMessage("AMMO BAY: %d LEFT",wal->extra);
               return(1);
          }
          give=kmin(need,wal->extra);
          wal->extra-=give;
          WEP_adjAmmo(s,type,give);
          EFF_displayMessage("AMMO BAY +%d, %d LEFT",give,wal->extra);
          sound(s,"DSITEMUP.WAV");
          if (wal->extra <= 0) {
               wal->picnum=T_AMMOBAYEMPTY;
          }
          return(1);
     }
     return(0);
}

void DSN_secretFound(short snum)
{
     if (isLocal(snum)) {
          dsn.levelSecretsFound++;
          addScore(250);
     }
}

void DSN_kill(short killer)
{
     if (isLocal(killer)) {
          dsn.levelKills++;
     }
}

/*-------------------------------------------------------------------------*/
/* the player's strengths: damage, speed, cloak                            */

int DSN_damageTaken(short s,int d)
{
     int  a;

     if (!isLocal(s) || d <= 0) {
          return(d);
     }
     if (powerActive(P_INVULN) || powerActive(P_ADREN)) {
          return(0);
     }
     if (dsn.shield > 0) {                   // the shield first, then armor, then health (c8doc1a p21)
          a=kmin(dsn.shield,d);
          dsn.shield-=a;
          d-=a;
          if (dsn.shield <= 0) {
               EFF_displayMessage("SHIELD DOWN");
          }
     }
     if (dsn.armor > 0 && d > 0) {
          a=kmin(dsn.armor,d>>1);
          dsn.armor-=a;
          d-=a;
     }
     return(d);
}

int DSN_damageDealt(short shooter,short target,int d)
{
     if (isLocal(shooter) && target != shooter) {
          d=d*dsnActors[side()][actorIndex()].damage/100;
     }
     return(d);
}

void DSN_scaleMove(short s,int *xvect,int *yvect)
{
     int  pct;

     if (isLocal(s)) {
          pct=dsnActors[side()][actorIndex()].speed;
          *xvect=(int)((long long)*xvect*pct/100);
          *yvect=(int)((long long)*yvect*pct/100);
     }
}

int DSN_isCloaked(short s)
{
     return(isLocal(s) && powerActive(P_CLOAK));
}

/* the weapons' names by side: corr8.ini has the human ones; the alien ones of the packet (c8doc1a
   "Alien" weapon list), matched to the slot by how the weapon works */
static const char *dsnAlienWeapons[10]={
     "Ion Pistol",                  /* semi-auto handgun */
     "Particle Beam Dual Blaster",  /* pump blaster (double shot) */
     "Particle Stream Cannon",      /* tribarrel blaster */
     "Gravatonic Gatling Gun",      /* machine gun */
     "Plasma Rocket Gun",           /* mini missile launcher */
     "Phonon Pistol",               /* lazer rifle (like a plasma rifle) */
     "Ion Assault Cannon",          /* photon cannon (like a BFG) */
     "Reflex Particle Launcher",
     "Cosmic Ray Gun",              /* the secret weapon of both sides */
     NULL                           /* proximity mines: the packet has no alien mines, the human name */
};

const char *DSN_weaponName(int w,const char *human)
{
     if (side() == 1 && w >= 0 && w < 10 && dsnAlienWeapons[w] != NULL) {
          return(dsnAlienWeapons[w]);
     }
     return(human);
}

/* each side its own weapons (2026-12-15): corr8.ini [ALIENWEAPON1]-[ALIENWEAPON10] fill weaponPtr[MAXWEAPONS..],
   a missing section copies the human weapon (patch_c8weapsets.py). The weapon numbers stay 0-9 for the keys,
   the menus and the saved games; the alien entry is used where a weapon is shot or drawn: the player's on
   the Axis side, the enemies' on the Allied side (their enemies are the aliens). Alien guns and their shots
   are drawn in a green-tinted palette (WEAPONPAL), the art stays the game's own. */
#define WEAPONPAL 61

int DSN_weaponIndex(short s,short w)
{
     if (w >= 0 && w < MAXWEAPONS && side() == 1 && isLocal(s) && weaponPtr[w+MAXWEAPONS]->registered) {
          return(w+MAXWEAPONS);
     }
     return(w);
}

int DSN_enemyWeapon(short s,short w)
{
     if (w >= 0 && w < MAXWEAPONS && side() == 0 && !isLocal(s) && weaponPtr[w+MAXWEAPONS]->registered) {
          return(w+MAXWEAPONS);
     }
     return(w);
}

void DSN_copyWeapon(struct weaponData *d,const struct weaponData *s)
{
     *d=*s;
     d->name=s->name != NULL ? strdup(s->name) : NULL;
     d->sample=s->sample != NULL ? strdup(s->sample) : NULL;
}

int DSN_weaponPal(int w)
{
     static int made;
     unsigned char remap[256];
     int  i,j,r,g,b,d,best,bestd;

     if (w < MAXWEAPONS) {
          return(0);
     }
     if (!made) {                  /* each color to the nearest one of a green-tinted copy */
          for (i=0 ; i < 256 ; i++) {
               r=palette[i*3]*55/100;
               g=palette[i*3+1]*110/100+6;
               b=palette[i*3+2]*75/100;
               if (g > 63) {
                    g=63;
               }
               best=i;
               bestd=0x7FFFFFFF;
               for (j=0 ; j < 255 ; j++) {    /* 255: the transparent color stays out */
                    d=(palette[j*3]-r)*(palette[j*3]-r)+(palette[j*3+1]-g)*(palette[j*3+1]-g)
                     +(palette[j*3+2]-b)*(palette[j*3+2]-b);
                    if (d < bestd) {
                         bestd=d;
                         best=j;
                    }
               }
               remap[i]=(i == 255) ? 255 : best;
          }
          makepalookup(WEAPONPAL,remap,0,0,0,1);
          made=1;
     }
     return(WEAPONPAL);
}


/* R3 let go alone centers the view (the collection's pad layout; the layer of patch_r3center_jf.py
   sets misterr3tap; weak, so a build without that layer still links) */
extern int misterr3tap __attribute__((weak));

static void r3Center(short s)
{
     if (&misterr3tap != NULL && misterr3tap) {
          misterr3tap=0;
          spriteHoriz[s]=100;
     }
}

/*-------------------------------------------------------------------------*/
/* every game tick: pickups by touch, power-ups, Camera Eyes               */

static int itemTag(short t)
{
     switch (t) {
     case SPR_BLUEKEYTAG: case SPR_YELLOWKEYTAG: case SPR_REDKEYTAG: case SPR_BACKPACKTAG:
     case SPR_CELLCHARGEPACKTAG: case SPR_REDSKULLKEYTAG: case SPR_YELLOWSKULLKEYTAG: case SPR_BLUESKULLKEYTAG:
     case SPR_DOUBLESHOTGUNTAG: case SPR_MEGASPHERETAG:
     case DSN_PROXMAPTAG: case DSN_GREENCARDTAG: case DSN_SILVERCARDTAG:
          return(1);
     case DSN_OBJECTIVETAG:
          return(dsnObjectives[side()][mission()].kind == OBJ_PICKUP);
     }
     return(t >= SPR_SHOTGUNTAG && t <= SPR_BOXOFSHELLSTAG);
}

static void touchItems(short s)
{
     short i,nexti,ang,sect;
     int  x,y,z;
     spritetype *pl=spritePtr[s],*spr;

     if (ACT_isDead(s)) {
          return;
     }
     for (i=headspritestat[STAT_NONE] ; i >= 0 ; i=nexti) {
          nexti=nextspritestat[i];
          spr=spritePtr[i];
          if (!itemTag(spr->lotag) || (spr->cstat&0x8000) != 0 || spr->picnum == PATHMARKERPIC
              || (spr->picnum >= SECTOREFFECTPIC && spr->picnum <= SECTOREFFECTPIC+5)) {
               continue;               // the editor's markers (sound, effect) share the key tags
          }
          if (klabs(spr->x-pl->x) > 320 || klabs(spr->y-pl->y) > 320 || klabs(spr->z-pl->z) > (40<<8)) {
               continue;
          }
          ang=pl->ang; sect=pl->sectnum; x=pl->x; y=pl->y; z=pl->z;
          EFF_onSprite(s,i,&ang,&sect,&x,&y,&z);
     }
}

static void powerTimers(short s)
{
     int  p;
     static int warned[NUMPOWERS];
     static const char *ending[NUMPOWERS]={"INVULNERABILITY","ADRENALINE","CLOAK","NIGHT VISION"};

     for (p=0 ; p < NUMPOWERS ; p++) {
          if (powerActive(p) && powerEnd[p]-c8GameClock < CLKIPS*3) {
               if (!warned[p]) {
                    warned[p]=1;
                    EFF_displayMessage("%s WEARING OFF",ending[p]);
               }
          }
          else {
               warned[p]=0;
          }
     }
     if (powerActive(P_CLOAK)) {
          spritePtr[s]->cstat|=2;
     }
     else {
          spritePtr[s]->cstat&=~2;
     }
}

static void eyeLight(int e,short sect)
{
     short w,k,startwall,endwall;
     sectortype *sec;

     if (dsn.eyeSect[e] >= 0) {               // back to how it was
          sec=sectorPtr[dsn.eyeSect[e]];
          sec->floorshade=dsn.eyeFloor[e];
          sec->ceilingshade=dsn.eyeCeil[e];
          startwall=sec->wallptr;
          endwall=startwall+kmin(sec->wallnum,MAXEYEWALLS);
          for (w=startwall,k=0 ; w < endwall ; w++,k++) {
               wallPtr[w]->shade=dsn.eyeWall[e][k];
          }
     }
     dsn.eyeSect[e]=sect;
     if (sect < 0) {
          return;
     }
     sec=sectorPtr[sect];
     dsn.eyeFloor[e]=sec->floorshade;
     dsn.eyeCeil[e]=sec->ceilingshade;
     sec->floorshade=kmax(sec->floorshade-14,-6);
     sec->ceilingshade=kmax(sec->ceilingshade-14,-6);
     startwall=sec->wallptr;
     endwall=startwall+kmin(sec->wallnum,MAXEYEWALLS);
     for (w=startwall,k=0 ; w < endwall ; w++,k++) {
          dsn.eyeWall[e][k]=wallPtr[w]->shade;
          wallPtr[w]->shade=kmax(wallPtr[w]->shade-14,-6);
     }
}

static void eyeAlarm(int e,short target)
{
     short i,nexti,st;
     spritetype *eye=spritePtr[dsn.eye[e]],*spr;

     for (st=STAT_PATROL ; st <= STAT_DODGING ; st++) {
          if (st == STAT_CHASE || st == STAT_CHASING || st == STAT_ATTACK || st == STAT_ATTACKING) {
               continue;
          }
          for (i=headspritestat[st] ; i >= 0 ; i=nexti) {
               nexti=nextspritestat[i];
               spr=spritePtr[i];
               if (klabs(spr->x-eye->x)+klabs(spr->y-eye->y) < 16000) {
                    ACT_attackSprite(spr,i,target);
               }
          }
     }
     if (c8GameClock-spotClock > CLKIPS*6) {
          spotClock=c8GameClock;
          EFF_displayMessage("CAMERA EYE: YOU HAVE BEEN SPOTTED");
          sound(dsn.eye[e],"DSBGSIT1.WAV");
     }
}

static void moveEyes(void)
{
     int  e,xv,yv,x,y,z,goalz,hit;
     short i,sect,target;
     spritetype *spr;

     for (e=0 ; e < dsn.numEyes ; e++) {
          i=dsn.eye[e];
          spr=spritePtr[i];
          if (spr->statnum != STAT_CAMERAEYE) {
               continue;
          }
          x=spr->x; y=spr->y; z=spr->z; sect=spr->sectnum;
          xv=(int)sintable[(spr->ang+512)&2047]*24;
          yv=(int)sintable[spr->ang&2047]*24;
          hit=clipmove(&x,&y,&z,&sect,xv,yv,128,4<<8,4<<8,CLIPMASK0);
          if (hit != 0 || (krand()&255) == 0) {
               spr->ang=(spr->ang+512+(krand()&1023))&2047;
          }
          if (sect < 0) {
               continue;
          }
          goalz=(sectorPtr[sect]->floorz+sectorPtr[sect]->ceilingz)>>1;
          goalz+=(sintable[(c8GameClock<<3)&2047]>>4);
          setsprite(i,x,y,goalz);
          if (spr->sectnum != dsn.eyeSect[e]) {
               eyeLight(e,spr->sectnum);
          }
          if (c8GameClock-dsn.eyeAlarm[e] > CLKIPS*3) {
               target=ACT_canSeePlayer(spr,512);
               if (target >= 0 && WEP_getDistance(spr,spritePtr[target]) < 9000) {
                    dsn.eyeAlarm[e]=c8GameClock;
                    eyeAlarm(e,target);
               }
          }
     }
}

void DSN_tick(void)
{
     short s=localSprite();

     if (s < 0 || spritePtr[s]->statnum >= MAXSTATUS) {
          return;
     }
     touchItems(s);
     powerTimers(s);
     moveEyes();
     r3Center(s);
     testTick(s);
}

void DSN_frame(void)
{
     short i,nexti,st;

     if (!dsn.proxMap) {
          return;
     }
     for (st=STAT_PATROL ; st <= STAT_DODGING ; st++) {   // lifeforms on the map
          for (i=headspritestat[st] ; i >= 0 ; i=nexti) {
               nexti=nextspritestat[i];
               show2dsprite[i>>3]|=(1<<(i&7));
          }
     }
     for (i=headspritestat[STAT_CAMERAEYE] ; i >= 0 ; i=nexti) {
          nexti=nextspritestat[i];
          show2dsprite[i>>3]|=(1<<(i&7));
     }
}

/*-------------------------------------------------------------------------*/
/* night vision: everything lit while the 3D view is drawn                 */

static signed char nvFloor[MAXSECTORS],nvCeil[MAXSECTORS],nvWall[MAXWALLS];
static int  nvSaved,nvVisibility;

void DSN_preDraw(void)
{
     int  i;

     nvSaved=0;
     if (!powerActive(P_NIGHT)) {
          return;
     }
     nvSaved=1;
     nvVisibility=visibility;
     visibility=0;
     for (i=0 ; i < numsectors ; i++) {
          nvFloor[i]=sectorPtr[i]->floorshade;
          nvCeil[i]=sectorPtr[i]->ceilingshade;
          if (sectorPtr[i]->floorshade > 2) sectorPtr[i]->floorshade=2;
          if (sectorPtr[i]->ceilingshade > 2) sectorPtr[i]->ceilingshade=2;
     }
     for (i=0 ; i < numwalls ; i++) {
          nvWall[i]=wallPtr[i]->shade;
          if (wallPtr[i]->shade > 2) wallPtr[i]->shade=2;
     }
}

void DSN_postDraw(void)
{
     int  i;

     if (!nvSaved) {
          return;
     }
     nvSaved=0;
     visibility=nvVisibility;
     for (i=0 ; i < numsectors ; i++) {
          sectorPtr[i]->floorshade=nvFloor[i];
          sectorPtr[i]->ceilingshade=nvCeil[i];
     }
     for (i=0 ; i < numwalls ; i++) {
          wallPtr[i]->shade=nvWall[i];
     }
}

/*-------------------------------------------------------------------------*/
/* the status bar: AMMO HEALTH (the game's) ARMOR ENEMIES, and the panel   */

static int statusValue(void)
{
     short s=localSprite();
     int  v=0,p,i;

     if (s < 0) {
          return(0);
     }
     v=v*31+dsn.armor/10;
     v=v*31+GAM_getAliensLeft();
     v=v*31+dsn.levelKills;
     v=v*31+player[myconnectindex]->score;
     v=v*31+dsn.shield/10;
     for (i=0 ; i < MAXINVENTORYITEMS ; i++) {
          v=v*3+PLR_hasInventoryItem(s,i);
     }
     for (p=0 ; p < NUMPOWERS ; p++) {
          v=v*61+powerSeconds(p);
     }
     return(v);
}

int DSN_statusChanged(void)
{
     int  v=statusValue();

     if (v != lastStatus) {
          lastStatus=v;
          return(1);
     }
     return(0);
}

static void bigNumber(int cx,int n)
{
     char buf[8];
     int  i,len=0,x,pic;

     sprintf(buf,"%d",n);
     for (i=0 ; buf[i] ; i++) {
          len+=tilesizx[graphicBigNum0Pic+buf[i]-'0'];
     }
     x=cx-(len>>1)+7;
     for (i=0 ; buf[i] ; i++) {
          pic=graphicBigNum0Pic+buf[i]-'0';
          rotatesprite(x<<16,180<<16,65536L,0,pic,0,0,2+8+128,0L,0L,xdim-1L,ydim-1L);
          x+=tilesizx[pic];
     }
}

static int smallText(int x,int y,int shade,const char *s)
{
     int  pic;

     for ( ; *s ; s++) {
          pic=0;
          if (*s >= 'A' && *s <= 'Z') pic=graphicLetAPic+(*s-'A');
          else if (*s >= '0' && *s <= '9') pic=graphicNum0Pic+(*s-'0');
          if (pic) {
               rotatesprite(x<<16,y<<16,32768L,0,pic,shade,0,2+8+16+128,0L,0L,xdim-1L,ydim-1L);
          }
          x+=6;
     }
     return(x);
}

void DSN_updateStatusBar(void)
{
     short s=GAM_getViewSprite();
     char buf[24];
     int  i,p,row;

     bigNumber(23,WEP_getAmmo(s,WEP_getSpriteAmmoType(s)));
     bigNumber(73,ACT_getHealth(s)/10);
     bigNumber(123,dsn.armor/10);
     bigNumber(173,GAM_getAliensLeft());
     sprintf(buf,"KILLS %d",dsn.levelKills);
     smallText(206,170,0,buf);
     sprintf(buf,"SCORE %d",player[myconnectindex]->score);
     smallText(206,178,0,buf);
     sprintf(buf,"SHIELD %d",dsn.shield/10);
     smallText(206,186,dsn.shield > 0 ? 0 : 16,buf);
     for (i=0 ; i < MAXINVENTORYITEMS ; i++) {   // the pass cards held
          if (PLR_hasInventoryItem(s,i)) {
               rotatesprite((270+i*9)<<16,170<<16,16384L,0,T_CARD0+(i == INV_YELLOWKEY ? 2 : i == INV_REDKEY ? 1 : i),
                            0,0,2+8+16+128,0L,0L,xdim-1L,ydim-1L);
          }
     }
     row=178;
     for (p=0 ; p < NUMPOWERS && row <= 186 ; p++) {
          if (powerActive(p)) {
               sprintf(buf,"%s %d",dsnPowerAbbr[p],powerSeconds(p));
               smallText(278,row,0,buf);   // clear of a five-digit SCORE
               row+=8;
          }
     }
}

/*-------------------------------------------------------------------------*/
/* saved games                                                             */

void DSN_saveGame(FILE *fp)
{
     int  p;

     dsn.magic=DSNMAGIC;
     dsn.currentMap=currentMap;
     for (p=0 ; p < NUMPOWERS ; p++) {
          dsn.powerLeft[p]=powerActive(p) ? powerEnd[p]-c8GameClock : 0;
     }
     fwrite(&dsn,sizeof(dsn),1,fp);
     fwrite(&c8GameClock,sizeof(int),1,fp);   // after the block, so older saves still load
}

void DSN_loadGame(FILE *fp)
{
     int  p;

     if (fread(&dsn,sizeof(dsn),1,fp) != 1 || dsn.magic != DSNMAGIC) {
          memset(&dsn,0,sizeof(dsn));      // a game saved before these features
          dsn.magic=DSNMAGIC;
          dsn.currentMap=currentMap;
     }
     if (fread(&c8GameClock,sizeof(int),1,fp) != 1) {
          c8GameClock=0;                   // a game saved before the tic clock
     }
     currentMap=dsn.currentMap > 0 ? dsn.currentMap : 1;
     for (p=0 ; p < NUMPOWERS ; p++) {
          powerEnd[p]=dsn.powerLeft[p] > 0 ? c8GameClock+dsn.powerLeft[p] : 0;
     }
     levelEnded=0;
}

/*-------------------------------------------------------------------------*/
/* test tour: C8_TEST=<maps> in eduke32_env.sh. On each map the player is  */
/* moved to every locked door, power-up, card, objective, wall unit and    */
/* Camera Eye in turn, uses what must be used, then leaves by the exit     */
/* (twice: the warning, then out), for <maps> maps. Every step is written  */
/* to /tmp/c8test.log and photographed (MiSTer screenshot). God mode is on.*/
/* Without C8_TEST nothing of this runs.                                   */

enum { K_LOCK1, K_ITEM, K_USEOBJ, K_WALL, K_DAMAGE, K_LOCK2, K_EYE, K_EXIT1, K_EXIT2 };
#define MAXTEST 128
static short testWhat[MAXTEST],testTag[MAXTEST];
static char  testKind[MAXTEST];
static int   testN,testIdx,testPhase,testNext,testSpot,testLook;
static FILE *testLog;

static int testOn(void)
{
     const char *e;

     if (testMaps == -2) {
          e=getenv("C8_TEST");
          testMaps=(e != NULL && atoi(e) > 0) ? atoi(e) : -1;
     }
     return(testMaps > 0 && !c8DemoPlaying);
}

static int menuLog(void)   // the screens to /tmp/c8test.log: the test tour, or C8_MENULOG=1 (demo recordings)
{
     testOn();
     return(testMaps > 0 || (getenv("C8_MENULOG") != NULL && atoi(getenv("C8_MENULOG")) > 0));
}

void DSN_menuShown(const char *hdr)   // a menu screen opened: the tour's pad driver waits for these lines
{
     if (menuLog()) {
          tlog("menu %s%s",hdr != NULL ? hdr : "",c8DemoPlaying ? " (demo)" : "");
     }
}

static void tlog(const char *fmt,...)
{
     va_list ap;

     if (testLog == NULL) {
          testLog=fopen("/tmp/c8test.log","a");
          if (testLog == NULL) {
               return;
          }
     }
     fprintf(testLog,"[%d] ",totalclock);
     va_start(ap,fmt);
     vfprintf(testLog,fmt,ap);
     va_end(ap);
     fputc('\n',testLog);
     fflush(testLog);
}

static void testShot(void)
{
     FILE *f=fopen("/dev/MiSTer_cmd","w");

     if (f != NULL) {
          fputs("screenshot\n",f);
          fclose(f);
     }
}

static void testState(short s,const char *what)
{
     int  i,cards=0,type=WEP_getSpriteAmmoType(s);

     for (i=0 ; i < MAXINVENTORYITEMS ; i++) {
          if (PLR_hasInventoryItem(s,i)) cards|=1<<i;
     }
     tlog("  %s: health %d/%d ammo %d armor %d shield %d score %d cards %x INV %d ADR %d CLK %d NV %d prox %d obj %d/%d cstat %x sect %d",
          what,ACT_getHealth(s),playerMaxHealth,WEP_getAmmo(s,type),dsn.armor,dsn.shield,player[myconnectindex]->score,cards,
          powerSeconds(P_INVULN),powerSeconds(P_ADREN),powerSeconds(P_CLOAK),powerSeconds(P_NIGHT),dsn.proxMap,
          dsn.levelObjectivesDone,dsn.levelObjectives,spritePtr[s]->cstat,spritePtr[s]->sectnum);
}

static void testAdd(int kind,short what,short tag)
{
     if (testN < MAXTEST) {
          testKind[testN]=kind;
          testWhat[testN]=what;
          testTag[testN]=tag;
          testN++;
     }
}

static int testItem(short t)
{
     switch (t) {
     case SPR_SPIRITARMORTAG: case SPR_GREENARMORTAG: case SPR_BLUEARMORTAG: case SPR_INVULNERABILITYTAG:
     case SPR_BERSERKTAG: case SPR_INVISIBILITYTAG: case SPR_RADIATIONSUITTAG: case SPR_COMPUTERMAPTAG:
     case SPR_LIGHTAMPLIFICATIONTAG: case SPR_BLUEKEYTAG: case SPR_YELLOWKEYTAG: case SPR_REDKEYTAG:
     case DSN_PROXMAPTAG: case DSN_GREENCARDTAG: case DSN_SILVERCARDTAG: case DSN_OBJECTIVETAG:
          return(1);
     }
     return(0);
}

static void testBuild(void)
{
     short i,s=localSprite();
     int  k,lock,locks=0,n;
     spritetype *spr;

     testN=testIdx=testPhase=0;
     if (!testOn() || s < 0) {
          return;
     }
     cheatGodMode=1;
     testNext=totalclock+CLKIPS*4;
     for (k=0 ; k < numsectors && locks < 4 ; k++) {
          lock=EFF_getDoorLock(k);
          if (lock >= 125 && lock < 125+MAXINVENTORYITEMS) {
               testAdd(K_LOCK1,k,lock);
               locks++;
          }
     }
     for (i=headspritestat[STAT_NONE] ; i >= 0 ; i=nextspritestat[i]) {
          spr=spritePtr[i];
          if (!testItem(spr->lotag) || (spr->cstat&0x8000) != 0 || spr->picnum == PATHMARKERPIC
              || (spr->picnum >= SECTOREFFECTPIC && spr->picnum <= SECTOREFFECTPIC+5)) {
               continue;
          }
          if (spr->lotag == DSN_OBJECTIVETAG && dsnObjectives[side()][mission()].kind == OBJ_USE) {
               testAdd(K_USEOBJ,i,spr->lotag);
          }
          else {
               testAdd(K_ITEM,i,spr->lotag);
          }
     }
     for (k=0 ; k < numwalls ; k++) {
          if (wallPtr[k]->lotag == DSN_WALLUNITTAG) {
               testAdd(K_WALL,k,wallPtr[k]->picnum);
          }
     }
     testAdd(K_DAMAGE,0,0);
     n=testN;
     for (k=0 ; k < n ; k++) {
          if (testKind[k] == K_LOCK1) testAdd(K_LOCK2,testWhat[k],testTag[k]);
     }
     if (dsn.numEyes > 0) {
          testAdd(K_EYE,0,0);
     }
     testAdd(K_EXIT1,0,0);
     testAdd(K_EXIT2,0,0);
     tlog("map %d (%s) side %d mission %d actor %d: %d steps, %d enemies, %d objectives, %d secrets, %d eyes",
          currentMap,DSN_mapName(currentMap),side(),mission(),actorIndex(),testN,dsn.levelEnemies,
          dsn.levelObjectives,dsn.levelSecrets,dsn.numEyes);
     {    /* the weapon set in use (2026-12-15): the player's slot 1-7 and what an enemy carries */
          short i,e=-1;
          for (i=0 ; i < MAXSPRITES && e < 0 ; i++) {
               if (spritePtr[i]->statnum < MAXSTATUS && i != s && ACT_isActor(i)) {
                    e=i;
               }
          }
          for (i=0 ; i < 7 ; i++) {
               tlog("weapon %d: %s (table %d, pal %d)",i+1,weaponPtr[DSN_weaponIndex(s,i)]->name,
                    DSN_weaponIndex(s,i),DSN_weaponPal(DSN_weaponIndex(s,i)));
          }
          if (e >= 0) {
               tlog("enemy %d carries table %d: %s",e,currentWeapon[e],weaponPtr[currentWeapon[e]]->name);
          }
     }
     testState(s,"start");
}

static void testGo(short s,int x,int y,short sect)
{
     if (sect < 0) {
          return;
     }
     setsprite(s,x,y,sectorPtr[sect]->floorz);
}

static void testWallSpot(short w,int *x,int *y,short *sect,short *ang)
{
     walltype *a=wallPtr[w],*b=wallPtr[a->point2];
     int  mx=(a->x+b->x)>>1,my=(a->y+b->y)>>1,dx=b->x-a->x,dy=b->y-a->y,len,nx=0,ny=0,i;
     short ws=sectorofwall(w);

     len=ksqrt(dx*dx+dy*dy);
     if (len <= 0) len=1;
     for (i=0 ; i < 2 ; i++) {                 // the side of the wall inside its sector
          nx=(i ? dy : -dy)*256/len;
          ny=(i ? -dx : dx)*256/len;
          if (inside(mx+nx,my+ny,ws) == 1) {
               break;
          }
     }
     *x=mx+nx; *y=my+ny; *sect=ws;
     *ang=getangle(mx-*x,my-*y);
}

static void testAction(short s)
{
     int  k=testKind[testIdx],x,y,r,type;
     short w=testWhat[testIdx],sect,ang;
     spritetype *spr;

     switch (k) {
     case K_LOCK1:
     case K_LOCK2:
          r=DSN_doorKeyOk(w,0);
          tlog("step %d: locked door sector %d needs %s card: open=%d (%s)",testIdx,w,dsnCardNames[testTag[testIdx]-125],r,
               k == K_LOCK1 ? "before the cards, want 0" : "after the cards, want 1");
          break;
     case K_ITEM:
     case K_USEOBJ:
          spr=spritePtr[w];
          if (spr->statnum != STAT_NONE || spr->lotag != testTag[testIdx]) {
               tlog("step %d: sprite %d tag %d already gone",testIdx,w,testTag[testIdx]);
               break;
          }
          tlog("step %d: %s sprite %d tag %d pic %d sector %d",testIdx,k == K_ITEM ? "pick up" : "use",w,spr->lotag,spr->picnum,spr->sectnum);
          if (k == K_ITEM) {                   // first a look at it from in front, then onto it (testTick)
               for (r=0 ; r < 8 ; r++) {
                    ang=(short)(r*256);
                    x=spr->x+(sintable[(ang+512)&2047]>>5);
                    y=spr->y+(sintable[ang&2047]>>5);
                    sect=spr->sectnum;
                    updatesector(x,y,&sect);
                    if (sect >= 0 && cansee(x,y,sectorPtr[sect]->floorz-(40<<8),sect,spr->x,spr->y,spr->z-(8<<8),spr->sectnum)) {
                         int  tz=sectorPtr[sect]->floorz-(40<<8);   // a spot the player fits in (no wall too near)
                         short ts=sect;
                         if (pushmove(&x,&y,&tz,&ts,128,4<<8,4<<8,0) >= 0 && ts >= 0) {
                              sect=ts;
                              break;
                         }
                    }
               }
               if (r < 8) {
                    testGo(s,x,y,sect);
                    spritePtr[s]->ang=getangle(spr->x-x,spr->y-y);
                    spriteHoriz[s]=130;          // a little down, at the floor
                    testLook=1;
                    break;
               }
          }
          ang=getangle(spr->x-spritePtr[s]->x,spr->y-spritePtr[s]->y);
          testGo(s,spr->x,spr->y,spr->sectnum);
          spritePtr[s]->ang=ang;
          if (k == K_USEOBJ) {
               DSN_useObjective(w);
          }
          break;
     case K_WALL:
          testWallSpot(w,&x,&y,&sect,&ang);
          testGo(s,x,y,sect);
          spritePtr[s]->ang=ang;
          if (testTag[testIdx] == T_FIRSTAID || testTag[testIdx] == T_FIRSTAIDEMPTY) {
               ACT_setHealth(s,ACT_getHealth(s)/2);
          }
          else {
               type=WEP_getSpriteAmmoType(s);
               WEP_setAmmo(s,type,WEP_getAmmo(s,type)/4);
          }
          testState(s,"before use");
          r=DSN_useWall(w);
          tlog("step %d: wall unit %d pic %d charge left %d: used=%d",testIdx,w,wallPtr[w]->picnum,wallPtr[w]->extra,r);
          break;
     case K_DAMAGE:
          r=DSN_damageTaken(s,100);
          tlog("step %d: 100 damage -> %d to health (INV %d ADR %d shield %d armor %d)",testIdx,r,
               powerSeconds(P_INVULN),powerSeconds(P_ADREN),dsn.shield,dsn.armor);
          break;
     case K_EYE:
          spr=spritePtr[dsn.eye[0]];
          testSpot=spotClock;
          for (r=1 ; r <= 4 ; r++) {           // in front of it, as far as the room allows: it must see you
               x=spr->x+(sintable[(spr->ang+512)&2047]>>(r+2));
               y=spr->y+(sintable[spr->ang&2047]>>(r+2));
               sect=spr->sectnum;
               updatesector(x,y,&sect);
               if (sect >= 0 && cansee(spr->x,spr->y,spr->z,spr->sectnum,x,y,sectorPtr[sect]->floorz-(32<<8),sect)) {
                    break;
               }
          }
          if (r > 4 || sect < 0) { x=spr->x; y=spr->y; sect=spr->sectnum; }
          powerEnd[P_CLOAK]=0;
          testGo(s,x,y,sect);
          spritePtr[s]->ang=getangle(spr->x-x,spr->y-y);
          tlog("step %d: next to Camera Eye %d in sector %d (eye lit sector %d)",testIdx,dsn.eye[0],spr->sectnum,dsn.eyeSect[0]);
          break;
     case K_EXIT1:
     case K_EXIT2:
          r=DSN_exitAllowed();
          tlog("step %d: exit %s: allowed=%d with %d enemies left",testIdx,k == K_EXIT1 ? "first" : "second",r,GAM_getAliensLeft());
          if (r) {
               testState(s,"leaving");
               testMaps--;
               testN=0;
               GAM_nextLevel();
          }
          break;
     }
}

static void testTick(short s)
{
     if (c8DemoPlaying || testIdx >= testN || totalclock < testNext) {
          return;
     }
     if (testPhase == 0) {
          testAction(s);
          if (testN == 0) {
               return;                         // left the map
          }
          testPhase=testLook ? 3 : 1;
          testNext=totalclock+(testKind[testIdx] == K_EYE ? CLKIPS*8 : CLKIPS*3/2);
          return;
     }
     if (testPhase == 3) {                     // the look at an item: a picture, then onto it
          testShot();
          testLook=0;
          testGo(s,spritePtr[testWhat[testIdx]]->x,spritePtr[testWhat[testIdx]]->y,spritePtr[testWhat[testIdx]]->sectnum);
          spriteHoriz[s]=100;
          testPhase=1;
          testNext=totalclock+CLKIPS*3/2;
          return;
     }
     testShot();
     if (testKind[testIdx] == K_EYE) {
          tlog("  Camera Eye alarm: %s",spotClock != testSpot ? "yes" : "no");
     }
     testState(s,"after");
     testPhase=0;
     testIdx++;
     testNext=totalclock+CLKIPS*3/2;
}

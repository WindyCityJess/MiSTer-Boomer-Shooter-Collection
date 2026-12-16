"""Corridor 8: a recorded demo runs behind the title menu, as Freedoom's demos run behind its menu (Jess, 2026-12-15:
"Freedoom doesn't have static art behind the menu, it runs a recorded animated demo scene behind it"; record and
play back chosen). The prototype had no demo: GAM_demoGame was an empty stub and nothing recorded input.
  A demo file (demo1.c8d in the game's folder): "C8DEMO1\\0", currentMap, curAlliance, curMission, curSkill and
  randomseed (5 ints), then a save snapshot (GAM_saveGame's body, GAM_saveGameFp) taken at the first tic of a level,
  then one record a tic: avel, fvel, svel (int16), moves (uint32), weapon (uint8), little-endian, 11 bytes; the
  game's own lockstep queue (moveFIFO) replays them, as a network game would.
  Recording: C8_DEMO_RECORD=<file> (eduke32_env.sh) records the first level played in a normal game, from its first
  tic to its end (or the program's end).
  Playback: the title menu (and the pages it opens) draws over the demo world, which keeps running; at the demo's
  end it starts again. Leaving the menu (New Mission, Back to Demo, Retrieve Mission, Quit) stops it and puts back
  the menu's mission, skill, character, side, map and save-slot name (unless a saved game was just loaded).
  c8DemoPlaying is 1 while the demo world is loaded: c8design.c's test tour and end-of-map screen skip it (claude-ac).
  The menus' screens and presses are unchanged.
  2026-12-16 (claude-ac, for WindyCityJess): several demos take turns, demo1.c8d .. demo9.c8d, the next one each time
  the last ends or the menu opens again. New recordings are "C8DEMO2": a type byte before each record, 'T' + the
  11-byte tic, and every 35 tics an 'S' sync marker (tic number, the player's x, y, z as 4 ints) written after the
  game ran that tic; playback compares and prints "c8demo: ... out of sync at tic N" once, or "... in sync, N checks"
  at the demo's end (the game's log). C8DEMO1 files play as before, without checks. C8_START_SIDE/MISSION/MAP
  (c8design.c) choose the recorded level without the test tour.
WindyCityJess, written with AI assistance, 2026-12-15. Idempotent. usage: patch_c8demo.py <jfcorr8 tree>"""
import os, sys
root = sys.argv[1]
TAG = 'patch_c8demo.py'

def edit(rel, pairs):
    p = os.path.join(root, 'src', rel)
    s = open(p, encoding='latin1', newline='').read()
    crlf = '\r\n' in s
    if TAG in s:
        print(rel, 'already'); return
    for old, new in pairs:
        if crlf: old, new = old.replace('\n', '\r\n'), new.replace('\n', '\r\n')
        assert s.count(old) == 1, '%s: %r x%d' % (rel, old[:70], s.count(old))
        s = s.replace(old, new)
    open(p, 'w', encoding='latin1', newline='').write(s)
    print(rel, 'patched')

edit('corr7.h', [(
    'struct moveFIFO {\n     short avel,fvel,svel;\n     unsigned int moves;\n     char weapon;\n};\n',
    'struct moveFIFO {\n     short avel,fvel,svel;\n     unsigned int moves;\n     char weapon;\n};\n\n'
    '// the demo behind the title menu (' + TAG + ', 2026-12-15)\n'
    'extern int c8DemoPlaying, c8DemoEnded;\n'
    'void C8_demoStart(void);\n'
    'void C8_demoStop(void);\n'
    'int  C8_demoMenu(void);\n'
    'void C8_demoInput(struct moveFIFO *m);\n'
    'void C8_demoRecordStart(void);\n'
    'void C8_demoRecordTic(struct moveFIFO *m);\n'
    'void C8_demoRecordStop(void);\n'
    'void C8_demoTicDone(void);\n'
    'void GAM_saveGameFp(FILE *fp);\n'
    'void GAM_loadGameFp(FILE *fp);\n'
    'void MEN_demoName(int restore);\n')])

GAMCODE = r'''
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
'''

edit('corr7gam.c', [
    # the save and load bodies on an open file, for the demo's snapshot
    ('GAM_saveGame(short savespot)\n{\n     FILE *fp;\n\n     sprintf(tempbuf,SAVENAMEFMT,savespot);\n'
     '     fp=fopen(tempbuf,"wb");\n     if (fp == NULL) {\n          return;\n     }\n     MEN_saveGame(fp);\n',
     'GAM_saveGame(short savespot)\n{\n     FILE *fp;\n\n     sprintf(tempbuf,SAVENAMEFMT,savespot);\n'
     '     fp=fopen(tempbuf,"wb");\n     if (fp == NULL) {\n          return;\n     }\n     GAM_saveGameFp(fp);\n'
     '     fclose(fp);\n}\n\n'
     'void                               // ' + TAG + ': the save on an open file (the demo\'s snapshot too)\n'
     'GAM_saveGameFp(FILE *fp)\n{\n     MEN_saveGame(fp);\n'),
    ('     DSN_saveGame(fp);\n     fclose(fp);\n}\n', '     DSN_saveGame(fp);\n}\n'),
    ('GAM_loadGame(short savespot)\n{\n     FILE *fp;\n\n     sprintf(tempbuf,SAVENAMEFMT,savespot);\n'
     '     fp=fopen(tempbuf,"rb");\n     if (fp == NULL) {\n          return;\n     }\n     newMapLoadedFlag=1;\n'
     '     MEN_loadGame(fp);\n',
     'GAM_loadGame(short savespot)\n{\n     FILE *fp;\n\n     sprintf(tempbuf,SAVENAMEFMT,savespot);\n'
     '     fp=fopen(tempbuf,"rb");\n     if (fp == NULL) {\n          return;\n     }\n     GAM_loadGameFp(fp);\n'
     '     fclose(fp);\n}\n\n'
     'void                               // ' + TAG + ': the load from an open file (the demo\'s snapshot too)\n'
     'GAM_loadGameFp(FILE *fp)\n{\n     newMapLoadedFlag=1;\n     MEN_loadGame(fp);\n'),
    ('     GAM_loadTextures();\n     fclose(fp);\n     fakeClock=totalclock;\n}\n',
     '     GAM_loadTextures();\n     fakeClock=totalclock;\n}\n' + GAMCODE),
    # recording: from the first tic of the level to its end
    ('     randomseed=17L;\n     loadLevelFlag=0;\n',
     '     randomseed=17L;\n     loadLevelFlag=0;\n     C8_demoRecordStart();\n'),
    ('          fclose(dbgfp);\n          dbgfp=NULL;\n     }\n     ENG_setupVideo();\n',
     '          fclose(dbgfp);\n          dbgfp=NULL;\n     }\n     C8_demoRecordStop();\n     ENG_setupVideo();\n'),
    # the sync markers: after every tic the game ran (claude-ac, 2026-12-16)
    ('     while (moveFIFObeg != moveFIFOend) {\n          GAM_doMoveThings();\n',
     '     while (moveFIFObeg != moveFIFOend) {\n          GAM_doMoveThings();\n          C8_demoTicDone();\n'),
    # the title menu with the demo behind it
    ('          case INGAME_MAINMENU:\n               if (MEN_mainMenu()) {\n',
     '          case INGAME_MAINMENU:\n               if (C8_demoMenu()) {   // the demo behind it (' + TAG + ')\n'),
])

edit('corr7mul.c', [(
    '     case GAMETYPE_SINGLE:\n          PLR_getInput();\n          movePtr=&moveFIFOBuf[myconnectindex][moveFIFOend];\n',
    '     case GAMETYPE_SINGLE:\n'
    '          if (c8DemoPlaying) {     // the demo\'s next tic (' + TAG + '); a full queue waits for the frames\n'
    '               if (((moveFIFOend+1)&(MOVEFIFOSIZE-1)) == moveFIFObeg) {\n'
    '                    break;\n'
    '               }\n'
    '               C8_demoInput(&moveFIFOBuf[myconnectindex][moveFIFOend]);\n'
    '               MUL_moveThings();\n'
    '               break;\n'
    '          }\n'
    '          PLR_getInput();\n          movePtr=&moveFIFOBuf[myconnectindex][moveFIFOend];\n'),
    ('          movePtr->weapon=PLR_getViewWeapon();\n          MUL_moveThings();\n          break;\n',
     '          movePtr->weapon=PLR_getViewWeapon();\n          C8_demoRecordTic(movePtr);\n          MUL_moveThings();\n'
     '          break;\n'),
])

edit('corr7.c', [(
    '          if (playingGameFlag) {\n               MUL_getInput();\n',
    '          if (playingGameFlag || c8DemoPlaying) {   // the demo too (' + TAG + ')\n               MUL_getInput();\n')])

edit('corr7men.c', [
    ('     char *ptr;\n\n     if (backpic != 0) {\n          if (!ENG_inSetupVideoMode()) {\n',
     '     char *ptr;\n\n'
     '     if (c8DemoPlaying) {          // the demo instead of the panel (' + TAG + ')\n'
     '          if (c8DemoEnded) {\n'
     '               C8_demoStart();\n'
     '          }\n'
     '          if (c8DemoPlaying) {\n'
     '               backpic=0;\n'
     '          }\n'
     '     }\n'
     '     if (backpic != 0) {\n          if (!ENG_inSetupVideoMode()) {\n'),
    ('     if (playingGameFlag) {\n          if (backpic == 0 && !GAM_inSetupVideoMode()) {\n',
     '     if (playingGameFlag || c8DemoPlaying) {\n          if (backpic == 0 && !GAM_inSetupVideoMode()) {\n'),
    ('     if (update || playingGameFlag) {\n', '     if (update || playingGameFlag || c8DemoPlaying) {\n'),
    # the current save slot's name kept and put back around the demo's snapshot (the names live in this file)
    ('void\nMEN_loadGame(FILE *fp)\n{\n',
     '// the current save slot\'s name kept (0) and put back (1) around the demo\'s snapshot (' + TAG + ')\n'
     'void\nMEN_demoName(int restore)\n{\n     static char keep[MAXSAVENAMESIZE];\n\n'
     '     if (restore) {\n          memcpy(saveGameName[curSaveSpot],keep,MAXSAVENAMESIZE);\n     }\n'
     '     else {\n          memcpy(keep,saveGameName[curSaveSpot],MAXSAVENAMESIZE);\n     }\n}\n\n'
     'void\nMEN_loadGame(FILE *fp)\n{\n'),
])

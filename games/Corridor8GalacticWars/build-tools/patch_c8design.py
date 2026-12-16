"""Corridor 8: hooks the design-packet features of c8design.c (build-tools/c8)
into the game's modules. usage: patch_c8design.py <tree>   (after every other
patch of q_c8full.sh; idempotent on a fresh tree only, like the others).
WindyCityJess, 2026-12-14, developed with the assistance of AI."""
import os, sys, shutil
t = sys.argv[1]; src = os.path.join(t, 'src'); here = os.path.dirname(os.path.abspath(__file__))

def sub(name, old, new, count=1):
    p = os.path.join(src, name); s = open(p, encoding='latin1', newline='').read()
    n = s.count(old)
    if n != count:
        sys.exit('patch_c8design: %s: %d matches (want %d) for %r' % (name, n, count, old[:70]))
    s = s.replace(old, new); open(p, 'w', encoding='latin1', newline='').write(s)

for f in ('c8design.c', 'c8design.h'):
    shutil.copy(os.path.join(here, 'c8', f), os.path.join(src, f))

# headers: the module's prototypes for every file; pass cards green and silver
sub('icorp.h', '#include "c8port.h"\n', '#include "c8port.h"\n#include "c8design.h"   /* the design packet features (2026-12-14) */\n')
sub('corr7.h', '     INV_REDKEY,\n     MAXINVENTORYITEMS', '     INV_REDKEY,\n     INV_GREENKEY,                 // pass cards of the design packet (2026-12-14)\n     INV_SILVERKEY,\n     MAXINVENTORYITEMS')

# missions: the map of each mission, its music; level start; the report after a map
sub('corr7gam.c', '          sprintf(mapFileName,"ABLEV%d.MAP",mapNumber);', '          strcpy(mapFileName,DSN_mapName(mapNumber));   // the mission\'s maps (2026-12-14)')
sub('corr7gam.c', '     c8_music_level(mapNumber);   // MiSTer: the mission\'s music', '     c8_music_level(DSN_musicNumber(mapNumber));   // MiSTer: the mission\'s music')
sub('corr7gam.c', '     GAM_scanMap();\n     fakeClock=totalclock;\n     loadLevelFlag=0;\n}', '     GAM_scanMap();\n     DSN_levelStart();\n     fakeClock=totalclock;\n     loadLevelFlag=0;\n}')
sub('corr7gam.c', '          PLR_initPlayerSprites(waitplayers);\n     }', '          PLR_initPlayerSprites(waitplayers);\n          DSN_playersReady();\n     }')
sub('corr7gam.c', '     ENG_setupVideo();\n     nextpage();\n}\n\nvoid\nGAM_gameLoop(void)', '     ENG_setupVideo();\n     nextpage();\n     DSN_afterLevel();\n}\n\nvoid\nGAM_gameLoop(void)')
sub('corr7gam.c', '          case GAME_PLAY:\n               do {', '          case GAME_PLAY:\n               if (!newMapLoadedFlag) {\n                    DSN_newGame();   // map 1 of the mission, the character (2026-12-14)\n               }\n               do {')
sub('corr7gam.c', 'GAM_nextLevel(void)\n{\n', 'GAM_nextLevel(void)\n{\n     DSN_levelDone();\n')
sub('corr7gam.c', '     ACT_doStatusCode();\n}', '     ACT_doStatusCode();\n     DSN_tick();\n}')
sub('corr7gam.c', '     PLR_checkStatusBar();\n     ENG_drawScreen(viewSprite', '     DSN_frame();\n     PLR_checkStatusBar();\n     ENG_drawScreen(viewSprite')
sub('corr7gam.c', '     WEP_saveGame(fp);\n     fclose(fp);', '     WEP_saveGame(fp);\n     DSN_saveGame(fp);\n     fclose(fp);')
sub('corr7gam.c', '     WEP_loadGame(fp);\n     GAM_scanMap();', '     WEP_loadGame(fp);\n     DSN_loadGame(fp);\n     GAM_scanMap();')

# the exit warns while enemies are left
sub('corr7eff.c', '                    else {\n                         GAM_nextLevel();\n                    }', '                    else if (DSN_exitAllowed()) {\n                         GAM_nextLevel();\n                    }', count=2)
# pickups: the empty cases, our own tags; pass card messages
sub('corr7eff.c', '''     case SPR_LIGHTAMPLIFICATIONTAG:
          break;''', '''     case SPR_LIGHTAMPLIFICATIONTAG:
     case DSN_OBJECTIVETAG:
     case DSN_PROXMAPTAG:
     case DSN_GREENCARDTAG:
     case DSN_SILVERCARDTAG:
          DSN_pickup(snum,onsprite);   // the design packet's power-ups (2026-12-14)
          break;''')
sub('corr7eff.c', 'PLR_addInventoryItem(snum,INV_', 'DSN_card(snum,INV_', count=6)
# objectives used like switches; wall units; locked doors; secret rooms
sub('corr7eff.c', '''     spr=spritePtr[s];
     switch (spr->lotag) {
     case SPR_SWITCHTAG:''', '''     spr=spritePtr[s];
     switch (spr->lotag) {
     case DSN_OBJECTIVETAG:
          DSN_useObjective(s);
          break;
     case SPR_SWITCHTAG:''')
sub('corr7eff.c', '''     wal=wallPtr[w];
     switch (wal->lotag) {
     case WAL_SWITCHTAG:
          hi=wal->hitag;''', '''     wal=wallPtr[w];
     if (DSN_useWall(w)) {   // FIRST AID, AMMO BAY (2026-12-14)
          return;
     }
     switch (wal->lotag) {
     case WAL_SWITCHTAG:
          hi=wal->hitag;''')
sub('corr7eff.c', '               if (key == EFF_getDoorLock(s)) {', '               if (DSN_doorKeyOk(s,key)) {   // pass cards (2026-12-14)')
sub('corr7eff.c', '                    EFF_displayMessage("SECRET ROOM");', '                    EFF_displayMessage("SECRET ROOM");\n                    DSN_secretFound(snum);')

# characters: three a side; the player's picture by side
p = os.path.join(src, 'corr7men.c'); s = open(p, encoding='latin1', newline='').read()
a = s.index('enum {\n     AMENU_ALLIEDSPACEMARINE,'); b = s.index('*axisActorNames[NUMACTORS];') + len('*axisActorNames[NUMACTORS];')
s = s[:a] + '''enum {                             // the design packet's bosses (c8doc1a p10, p15), 2026-12-14
     AMENU_ACTOR1,
     AMENU_ACTOR2,
     AMENU_ACTOR3,
     NUMACTORS
};

struct menuOption alliedActorNamesArr[NUMACTORS]={
     {1,MENUOPTION_GRAPHIC,"CYBORG",0,0,0,0,FONT_BIGFONT},
     {1,MENUOPTION_GRAPHIC,"ASSAULT ROBOT",0,0,0,0,FONT_BIGFONT},
     {1,MENUOPTION_GRAPHIC,"DEVASTATOR XPA",0,0,0,0,FONT_BIGFONT}
},*alliedActorNames[NUMACTORS];

struct menuOption axisActorNamesArr[NUMACTORS]={
     {1,MENUOPTION_GRAPHIC,"ONE EYE",0,0,0,0,FONT_BIGFONT},
     {1,MENUOPTION_GRAPHIC,"ALIEN POWER ARMOR",0,0,0,0,FONT_BIGFONT},
     {1,MENUOPTION_GRAPHIC,"DOMINATOR",0,0,0,0,FONT_BIGFONT}
},*axisActorNames[NUMACTORS];''' + s[b:]
open(p, 'w', encoding='latin1', newline='').write(s)
sub('corr7men.c', '''     pic=menuBackgroundPic;
     r=MEN_doMenu(&curMission,NUMMISSIONS,pic,"CHOOSE A MISSION",''', '''     pic=menuBackgroundPic;
     for (r=0 ; r < NUMMISSIONS ; r++) {   // the side's missions (2026-12-14)
          missionNames[r]->label=(char *)DSN_missionName(curAlliance,r);
     }
     r=MEN_doMenu(&curMission,NUMMISSIONS,pic,"CHOOSE A MISSION",''')
sub('corr7plr.c', '     spritePtr[j]->picnum=enemyPic[curActor];', '     spritePtr[j]->picnum=enemyPic[curAlliance ? 1 : 0];   // human or alien by side (2026-12-14)')

# damage, speed, kills, score, cloak
sub('corr7act.c', '     if (!cheatGodMode || s != PLR_getPlayerSprite(myconnectindex)) {\n          ACT_adjHealth(s,-d);', '     d=DSN_damageTaken(s,d);   // invulnerability, shield, armor (2026-12-14)\n     if (!cheatGodMode || s != PLR_getPlayerSprite(myconnectindex)) {\n          ACT_adjHealth(s,-d);')
sub('corr7act.c', '          trg=spritePtr[j];\n          if ((dx=WEP_getDistance(spr,trg)) > 10000L) {', '          trg=spritePtr[j];\n          if (DSN_isCloaked(j)) {   // the cloaking device (2026-12-14)\n               continue;\n          }\n          if ((dx=WEP_getDistance(spr,trg)) > 10000L) {')
sub('corr7wep.c', '          d=WEP_damagePoints(weapon,distx);\n', '          d=WEP_damagePoints(weapon,distx);\n          d=DSN_damageDealt(shooter,snum,d);   // the character\'s fire power (2026-12-14)\n')
sub('corr7plr.c', '          }\n#ifdef MISTER_HYBRID\n          if (misternoclip && s == PLR_getPlayerSprite(myconnectindex)) { // through the walls', '          }\n          DSN_scaleMove(s,&xvect,&yvect);   // the character\'s speed (2026-12-14)\n#ifdef MISTER_HYBRID\n          if (misternoclip && s == PLR_getPlayerSprite(myconnectindex)) { // through the walls')
sub('corr7plr.c', 'PLR_getKillScore(short s)\n{\n     return(1);', 'PLR_getKillScore(short s)\n{\n     if (gameMode != GAMEMODE_DEATHMATCH) {\n          return(100);   // points, the frag count stays 1 (2026-12-14)\n     }\n     return(1);')
sub('corr7plr.c', '''                         player[p]->score+=PLR_getKillScore(s);
                    }
               }
               GAM_adjAliensLeft(-1);''', '''                         player[p]->score+=PLR_getKillScore(s);
                    }
               }
               DSN_kill(k);
               GAM_adjAliensLeft(-1);''')
# the status bar
sub('corr7plr.c', '''          PLR_updateStatusHealth();
          PLR_updateStatusAmmo();
          PLR_updateStatusAliens();''', '''          DSN_updateStatusBar();   // ammo health armor enemies, kills score shield cards power-ups (2026-12-14)''')
sub('corr7plr.c', '''     if (update) {
          oldHealth=health;''', '''     if (DSN_statusChanged()) {
          update=1;
     }
     if (update) {
          oldHealth=health;''')
# weapon names by side (2026-12-15); the difficulty menu is the prototype's own (the EASY / MEDIUM / HARD
# three-choice menu of 2026-12-15 was taken out the same day at WindyCityJess's request)
sub('corr7wep.c', 'EFF_displayMessage("%s",weaponPtr[viewWeapon]->name);',
    'EFF_displayMessage("%s",DSN_weaponName(viewWeapon,weaponPtr[viewWeapon]->name));   // alien names on the Axis side (2026-12-15)')
# the enemy count of a loaded game (2026-12-16): GAM_scanMap zeroed it and only a new map's ACT_scanMap counts the
# actors again, so ENEMIES read 0 after Retrieve Mission and in the demo behind the menu (the original game's bug)
sub('corr7gam.c', '     GAM_setAliensLeft(0);\n     EFF_notify(0L,"INITIALIZING SPRITES");',
    '     if (!newMapLoadedFlag) {   // a loaded game keeps the count it saved\n          GAM_setAliensLeft(0);\n     }\n     EFF_notify(0L,"INITIALIZING SPRITES");')
# the test tour's driver presses on the screens it sees (2026-12-16): every menu screen goes to /tmp/c8test.log
sub('corr7men.c', '     inMenuFlag=1;\n     menuCur=cur;', '     inMenuFlag=1;\n     DSN_menuShown(hdr);   // the test tour\'s log (C8_TEST only)\n     menuCur=cur;')
# a saved game (and the demo's snapshot) holds the weapon table raw, its name and sound pointers too: from another
# program (Pinedra reading a demo recorded on the hybrid) or another run they point anywhere, and the next weapon
# sound crashed in kopen4load (2026-12-16). The pointers stay this program's.
sub('corr7wep.c', '     GAM_fread(weaponParms,sizeof(struct weaponData),MAXWEAPONS,fp);',
    '''     char *keepName[MAXWEAPONS],*keepSample[MAXWEAPONS];   // this program's strings (2026-12-16)
     int  i;

     for (i=0 ; i < MAXWEAPONS ; i++) {
          keepName[i]=weaponParms[i].name;
          keepSample[i]=weaponParms[i].sample;
     }
     GAM_fread(weaponParms,sizeof(struct weaponData),MAXWEAPONS,fp);
     for (i=0 ; i < MAXWEAPONS ; i++) {
          weaponParms[i].name=keepName[i];
          weaponParms[i].sample=keepSample[i];
     }''')
# the death screen's line (WindyCityJess 2026-12-16); the pad has no space bar
sub('corr7plr.c', '#define   DIEMESSAGE     "PRESS SPACEBAR TO CONTINUE"', '#define   DIEMESSAGE     "Press Button to Continue"')

# night vision around the 3D view
sub('corr7eng.c', '          drawrooms(renderX,renderY,renderZ,renderAng,hor,renderSect);\n          ENG_analyzeSprites(renderX,renderY);\n          drawmasks();',
    '          DSN_preDraw();\n          drawrooms(renderX,renderY,renderZ,renderAng,hor,renderSect);\n          ENG_analyzeSprites(renderX,renderY);\n          drawmasks();\n          DSN_postDraw();')

# CMake: the module
p = os.path.join(t, 'CMakeLists.txt'); s = open(p).read()
if 'src/c8design.c' not in s:
    s = s.replace('\tsrc/c8port.c\n', '\tsrc/c8port.c\n\tsrc/c8design.c\n', 1); open(p, 'w').write(s)
    if 'src/c8design.c' not in s: sys.exit('patch_c8design: CMakeLists.txt: no src/c8port.c line')
print('patch_c8design: done')

/* c8design.h - Corridor 8: the features of the 1996 design packet (see c8design.c).
   WindyCityJess, 2026-12-14, developed with the assistance of AI. Same terms as the rest of src/. */
#ifndef C8DESIGN_H
#define C8DESIGN_H

/* sprite and wall lo-tags of our own (the maps made by populate_maps.py use them) */
#define DSN_OBJECTIVETAG      4100   /* a secondary objective (picked up or used, by mission) */
#define DSN_OBJECTIVEDONETAG  4101
#define DSN_PROXMAPTAG        4102   /* proximity map */
#define DSN_GREENCARDTAG      4103
#define DSN_SILVERCARDTAG     4104
#define DSN_CAMERAEYETAG      4105   /* a Camera Eye starts here */
#define DSN_WALLUNITTAG       4110   /* a wall unit: FIRST AID or AMMO BAY by its picture, charge in extra */

#define DSN_NUMMISSIONS 3

const char *DSN_iniFile(void);
const char *DSN_missionName(int alliance, int mission);
const char *DSN_actorName(int alliance, int actor);
const char *DSN_mapName(int mapNumber);
int  DSN_musicNumber(int mapNumber);
void DSN_newGame(void);
void DSN_levelStart(void);
void DSN_playersReady(void);
void DSN_levelDone(void);
void DSN_afterLevel(void);
int  DSN_exitAllowed(void);
void DSN_tick(void);
void DSN_frame(void);
void DSN_pickup(short snum, short onsprite);
void DSN_card(short snum, short inv);
int  DSN_doorKeyOk(short sect, short key);
int  DSN_useWall(short w);
void DSN_useObjective(short s);
int  DSN_damageTaken(short s, int d);
int  DSN_damageDealt(short shooter, short target, int d);
void DSN_scaleMove(short s, int *xvect, int *yvect);
int  DSN_isCloaked(short s);
const char *DSN_weaponName(int w, const char *human);
struct weaponData;
int  DSN_weaponIndex(short s, short w);
int  DSN_enemyWeapon(short s, short w);
void DSN_copyWeapon(struct weaponData *d, const struct weaponData *s);
int  DSN_weaponPal(int w);
int  DSN_skillMenuIndex(int skill);
int  DSN_skillFromMenu(int m);
void DSN_kill(short killer);
void DSN_secretFound(short snum);
void DSN_preDraw(void);
void DSN_postDraw(void);
int  DSN_statusChanged(void);
void DSN_updateStatusBar(void);
void DSN_saveGame(FILE *fp);
void DSN_loadGame(FILE *fp);

#endif

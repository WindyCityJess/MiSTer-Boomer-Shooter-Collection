// Rock'n Shaolin: Legend of the Seven Paladins 3D (Accend, 1994) on the MiSTer: the game
// code translated to C from BuildGDX's LSP package (Alexander Makarov [M210], GPL-3.0,
// written from the DOS binary) onto JonoF's jfbuild, the MiSTer branch of the jfSW ports.
// (WindyCityJess, written with AI assistance, 2026-12)
//
// "Build Engine & Tools" Copyright (c) 1993-1997 Ken Silverman
// Ken Silverman's official web site: "http://www.advsys.net/ken"
// See the included license file "BUILDLIC.TXT" for license info.
#ifndef LSP_H
#define LSP_H

#include "compat.h"
#include "build.h"
#include "pragmas.h"
#include "cache1d.h"
#include "baselayer.h"
#include "mmulti.h"

#define TICSPERFRAME 4          // game ticks of the 120 Hz clock: 30 moves a second
#define MAXHEALTH 160
#define MAXMANNA 160
#define MAXAMMO 160

// sprite statnums
#define INANIMATE 0
#define CHASE 1
#define GUARD 2
#define SHOTSPARK 3
#define EXPLOSION 5
#define PROJECTILE 6
#define DYING 20
#define ATTACK 21

// tiles of the level set (L1ART000.DAT)
#define BLUEDUDE 1536
#define GREENDUDE 1792
#define REDDUDE 2048
#define PURPLEDUDE 2304
#define YELLOWDUDE 2560
#define PLAYER 197

// The two tile sets: the levels' L1ART000.DAT at 0, the hub's and intro's L0ART000.DAT
// (4096 tiles) at HUBBASE. The hub map (map 0) and the intro draw with T0().
#define HUBBASE 4608
#define T0(t) ((t) + HUBBASE)
#define TILE_ANIM (MAXTILES - 2)   // the movie frame

// the player's input for one move (Types/Input.java)
typedef struct {
    int xvel, yvel;
    float angvel;
    int bits;
    float horiz;
} lspinput_t;

// Types/PlayerStruct.java
typedef struct {
    int noclip;
    lspinput_t in;
    int x, y, z, ox, oy, oz;
    float oang, ang, ohoriz, horiz, nBobbing;
    short sectnum, osectnum;
    unsigned char gViewMode;
    int ozoom, zoom;
    short nSprite;
    int hvel;
    signed char nWeaponImpact;
    short nWeaponImpactAngle;
    short nHealth;
    short nWeaponState;
    short nBobCount;
    short nWeaponSeq;
    short nMana;
    short nAmmo[16];
    short nLastWeapon;
    short nWeapon;
    short nLastChoosedWeapon;
    short nLastManaWeapon;
    short nWarped;         // word_586FC: in a warp sector
    short nShotSound;      // word_58794
    short nElectricPic;    // word_5878C
    int nWeaponShootCount;
    int nSlimeDamageCount;
    short nPlayerStatus;   // live = 0, dead = 1, god = 5
    int nFirstWeaponDamage;
    int nSecondWeaponDamage;
    short nRandDamage1;
    short nRandDamage2;
    int nWeaponClock;
    int isWeaponFire;
    int nNewWeapon;
    int isWeaponsSwitching;
    int nSwitchingClock;
    // the inventory carried from level to level
    short invWeapon, invChoosedWeapon, invMannaWeapon, invLastWeapon, invRand1, invRand2;
} lspplayer_t;

typedef struct {
    unsigned char num;
    unsigned char nextmap[3];
    unsigned char music;
} lspmap_t;

#define NUMMAPS 35
extern const lspmap_t lspmaps[NUMMAPS];

// ---- globals (Globals.java) ----
extern lspplayer_t gPlayer[MAXPLAYERS];
extern short nDiffDoor, nDiffDoorBack, nTrainWall;
extern int bActiveTrain, bTrainSoundSwitch;
extern int lockclock, totalmoves;
extern int screenpeek;
extern int mapnum;
extern short nDifficult;
extern short nPlayerFirstWeapon;
extern int oldchoose;
extern short oldpic;
extern int book, chapter, verse;
extern short nNextMap;
extern int followmode, followx, followy, followvel, followsvel, followa;
extern float followang;
extern int nKickSprite, nKickClock, nMusicClock;
extern int gPaused;
extern int lspdebug;

extern short waterfountainwall[MAXPLAYERS], waterfountaincnt[MAXPLAYERS];
extern short ypanningwallcnt, ypanningwalllist[16];
extern short floorpanningcnt, floorpanninglist[16];
extern short warpsectorcnt, warpsectorlist[16];
extern short xpanningsectorcnt, xpanningsectorlist[16];
extern short warpsector2cnt, warpsector2list[32];
extern short subwaytracksector[5][128], subwaynumsectors[5], subwaytrackcnt;
extern int subwaystop[5][8], subwaystopcnt[5];
extern int subwaytrackx1[5], subwaytracky1[5], subwaytrackx2[5], subwaytracky2[5];
extern int subwayx[5], subwaygoalstop[5], subwayvel[5], subwaypausetime[5];
extern short revolvesector[4], revolveang[4], revolvecnt;
extern int revolvex[4][48], revolvey[4][48], revolvepivotx[4], revolvepivoty[4];
#define MAXSWINGDOORS 32
typedef struct {
    int wall[8], sector, angopen, angclosed, angopendir, ang, anginc, x[8], y[8];
} swingdoor_t;
extern short swingcnt;
extern swingdoor_t swingdoor[MAXSWINGDOORS];
extern short dragsectorlist[16], dragxdir[16], dragydir[16], dragsectorcnt;
extern int dragx1[16], dragy1[16], dragx2[16], dragy2[16], dragfloorz[16];

// options (Config.java), fixed or from the OSD
extern int cfg_autorun, cfg_headbob, cfg_crosshair, cfg_original, cfg_showexit, cfg_showmessages;
extern int gCamX, gCamY, gCamZ, gCamHoriz;   // the camera of the frame drawn (lsp_view.c), for the crosshair
extern short gCamAng, gCamSect;
extern int cfg_hudsize;     // 65536 = as the game draws it

// ---- lsp_data.c ----
int lsp_data_init(void);                           // the archives, the art, the palette fix
unsigned char *lsp_resfile(int idx, int *len);     // LVART000.DAT file idx (not a copy)
int lsp_loadmap(int num, int *x, int *y, int *z, short *ang, short *sect);  // LMART000.DAT map num
void lsp_tilebase(int base);                       // 0 (levels) or HUBBASE (hub): what loadmap adds
// the FLIC movies (LCART000.DAT: the intro, LFART000.DAT: between levels, LGART000.DAT)
int lsp_movie_open(const char *name);
int lsp_movie_frames(void);
int lsp_movie_rate(void);
const unsigned char *lsp_movie_palette(void);
const unsigned char *lsp_movie_frame(int frame);    // 320x200, row by row
void lsp_movie_close(void);
// PCX pictures of the archive (files 0, 120..133) into a tile
int lsp_pcx_totile(int idx, int tile, unsigned char *pal768);

// ---- lsp_anim.c ----
#define MAXANIMATES 512
enum { ANIM_WALLX = 1, ANIM_WALLY = 2, ANIM_FLOORZ = 4, ANIM_CEILZ = 8 };
typedef struct { short id; unsigned char type; int goal, vel, acc; } lspanim_t;
extern int gAnimationCount;
extern lspanim_t gAnimationData[MAXANIMATES];
void initanimations(void);
int getanimationgoal(int index, int type);
int setanimation(int index, int thegoal, int thevel, int theacc, int type);
void doanimations(int ticks);

// ---- lsp_sectors.c ----
void tagcode(void);
void operatesector(int dasector);
void warpsprite(short spritenum);
void lsp_warp(int *x, int *y, int *z, short *ang, short *sect);

// ---- lsp_sprites.c ----
void operatesprite(int dasprite);
int changeammo(int plr, int nWeapon, int value);
int changemanna(int plr, int value);
int changehealth(int snum, int deltahealth);
void checktouchsprite(int snum);
void statuslistcode(void);
int lsp_movesprite(short spritenum, int dx, int dy, int dz, int clipdist, int ceildist, int flordist, unsigned int cliptype, int vel);

// ---- lsp_enemies.c ----
extern int gEnemyClock[MAXSPRITES];
extern short gMoveStatus[MAXSPRITES];
extern short nKills[6], nTotalKills[6];
extern int nEnemyKills, nEnemyMax;
void inienemies(void);
void enemydie(int i);
void moveenemies(void);
int isvisible(int i, int target);

// ---- lsp_weapons.c ----
int getIcon(int nWeapon);
void moveweapons(int snum);
void weaponfire(int snum);
void nextweapon(int snum);
void prevweapon(int snum);
int switchweapon(int snum, int nWeapon);
int switchweapgroup(int snum, int nWeapon);
void weaponbobbing(int snum);
void drawweapons(int snum);
void shoot(int plr, int x, int y, int z, int ang, int horiz, short sectnum, int opt);

// ---- lsp_player.c ----
void InitPlayer(int plr, int x, int y, int z, short ang, short sect);
int isonwater(int snum);
void processinput(int snum);
void UpdatePlayerLoc(int snum);
void calcRandomVariables(int snum);
void savePlayersInventory(int snum);
void loadPlayersInventory(int snum);

// ---- lsp_view.c ----
#define kView2D 2
#define kView3D 3
#define kView2DIcon 4
void drawscreen(int snum, int smoothratio);
void MarkSectorSeen(int sect);
void drawbar(int x, int y, int scale, int snum);
void viewDrawStats(int x, int y, int zoom);
void TintPalette(int r, int g, int b);
void GrabPalette(void);
void FixPalette(void);
void lsp_setvisibility(int v);
void drawoverheadmap(int cposx, int cposy, int czoom, short cang);
// text: the 8x8 engine font at HUD scale; col = palette index
void lsp_text(int x, int y, const char *s, int col, int shade, int shadow);
int lsp_textwidth(const char *s);
void lsp_textcenter(int y, const char *s, int col, int shadow);
// messages (Quotes.java)
void resetQuotes(void);
void viewSetMessage(const char *fmt, ...);
void viewDisplayMessage(void);

// ---- lsp_sound.c ----
int lsp_sound_init(void);
void lsp_sound_shutdown(void);
void playsound(int num);
void playsoundat(int num, int spr);
void stopallsounds(void);
void updatesounds(void);
void startmusic(int num);
void stopmusic(void);
void lsp_music_pause(int pause);
extern int currSong;

// ---- lsp_input.c ----
void lsp_input_init(void);
void lsp_getinput(lspinput_t *in);       // keyboard and pad to the move of this tick
void lsp_input_reset(void);
int lsp_keypressed(int scancode);        // once per press, within the frame
int lsp_padpressed(int action);          // the same for the pad's actions 0..7
void lsp_input_endframe(void);           // at the end of every frame: the edges above
extern int lsp_osdgod, lsp_osdclip;      // the OSD Cheats page as it stands
extern int lsp_osdtriggers;

// ---- lsp_game.c ----
void lsp_newgame(int num);
void lsp_changemap(int num);
int lsp_nextmap(void);                   // 1 = the game is over
int lsp_prepareboard(void);
void lsp_processframe(void);
void lsp_gameframe(void);                // one shown frame: world, HUD, messages
extern int gameclock;                     // the clock the moves follow
extern int recstat;

// screens (lsp_main.c)
enum { SCREEN_INTRO, SCREEN_GAME, SCREEN_STATS, SCREEN_MOVIE, SCREEN_LOADING, SCREEN_MENU, SCREEN_QUIT };
extern int lsp_screen;
void lsp_setscreen(int screen);
void lsp_playmovie(const char *name, int nextscreen);
extern int lsp_quit;

// ---- lsp_save.c ----
int lsp_savegame(int slot);
int lsp_loadgame(int slot);
int lsp_saveexists(int slot);

// ---- lsp_menu.c ----
void lsp_menu_open(void);
int lsp_menu_isopen(void);
void lsp_menu_frame(void);               // handles keys and draws; sets screens

extern int clipmoveboxtracenum;          // engine.c, not in build.h

static inline int lsp_klabs(int a) { return a < 0 ? -a : a; }
static inline int lsp_clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline float lsp_clampangle(float a) { while (a < 0) a += 2048; while (a >= 2048) a -= 2048; return a; }

#endif

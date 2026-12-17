// Fate (DogBone Software, 1996 demo) on the MiSTer: the game code of FATE.EXE rewritten in C
// against JonoF's jfbuild (the MiSTer branch of the jfSW ports) from the Fate-RE reconstruction
// (Fate/src/fate: every routine of the demo named and disassembled). The engine, the DOS
// runtime, the HMI sound system and the IPX code of the original are replaced by jfbuild, SDL2
// and SDL2_mixer. (WindyCityJess, written with AI assistance)
//
// Licensed under the GNU General Public License version 2 (see GPL-2.0.TXT of Fate-RE); the
// engine under Ken Silverman's BUILD license (BUILDLIC.TXT).
#ifndef FATE_H
#define FATE_H

#include "compat.h"
#include "build.h"
#include "baselayer.h"
#include "cache1d.h"
#include "pragmas.h"
#include "fdata.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FATE_MAXPLAYERS 16
#define FATE_MAXACTORS 501        // actor slots 0..500 (0x1f4)
#define FATE_MAXBOARDS 25         // the level name table: START is 7, POWER 4, POWER2 5, BASMENT 6

// The demo's timer runs at 120 Hz (dispatch_ticks: units*120); the movement clock advances
// every three ticks (40 Hz); object animation every 12 ticks (10 Hz).
#define FATE_TICRATE 120
#define FATE_MOVETICS 3

// One player (the demo is single player; the arrays were 16 wide for its network mode)
typedef struct {
    int x, y, z;              // player_x/y/z: the eye position
    short sect;               // player_sector
    short ang;                // player_angle
    int horiz;                // player_horizon (100 = level, 0..200)
    int zoom;                 // the overhead map scale (board_state_5ae1c), 0x30..0x1000
    short spr;                // player_sprite
    unsigned char mode;       // player_mode: 1 = view, 2 = overhead map, 3 = both
    int zvel;                 // motion_state_62f4c: vertical velocity toward the eye target
    int jumpclock;            // board_state_62edc: jump/crouch held until actor_clock passes it
    int health;               // status_right_tenths (tenths; < 0 = dead)
    int hitx, hity;           // player_hit_x/y: knock-back velocity
    short hittimer;           // player_hit_timer
    short knockback;          // defer_mode_change: 1 while a knock-back is applied
    short attackframe;        // force_attack_frame
    unsigned char moved;      // motion_state_630ac
    short previnput;          // motion_state_6306c: the previous action word
    short usedwall;           // fini_table_end: the switch wall being held (-1 none)
    short usecount;           // board_state_1ba44: the countdown of a held switch
    short pushcount;          // board_state_1ba64: the crusher-sector push countdown
    // the interpolation copies (board_state_2caac etc.): the previous step's view
    int ox, oy, oz, ohoriz, ozoom;
    short oang;
} fateplayer_t;

extern fateplayer_t gPlayer[FATE_MAXPLAYERS];
extern short gNumPlayers, gLocalPlayer, gListener;

// The input record of the movement clock (collect_input: five bytes)
typedef struct {
    signed char fwd, strafe, turn;  // -120..119 (fwd, strafe), -112..111 (turn)
    unsigned short actions;
} fateinput_t;

#define INPUT_JUMP      0x0001
#define INPUT_CROUCH    0x0002
#define INPUT_LOOKUP    0x0004
#define INPUT_LOOKDOWN  0x0008
#define INPUT_ZOOMIN    0x0010
#define INPUT_ZOOMOUT   0x0020
#define INPUT_RUN       0x0100
#define INPUT_USE       0x0400
#define INPUT_FIRE      0x0800
#define INPUT_MAPMODE   0x1000
#define INPUT_WEAPON(a) (((a) >> 13) & 7)

extern fateinput_t gInput[FATE_MAXPLAYERS];

// the clocks
extern int gActorClock;       // actor_clock / pan_clock: the 40 Hz movement clock
extern int gGameClock;        // game_clock: totalclock at the step
extern int gCamX, gCamY, gCamZ, gCamHoriz;   // the camera of the frame drawn (render_frame), for the crosshair
extern short gCamAng, gCamSect;
extern int gTicksPerStep;     // ticks_per_step: the demo's loop_updates, the records consumed this frame so far
extern short gAdvanceClock;   // advance_clock: 1 on the steps where the 10 Hz object clock ticks
extern short gCurrentLevel;   // current_level: the board index (START = 7)
extern short gLoadedLevel;    // loaded_level
extern short gDestinationLevel, gDestinationEntry;  // destination_level/entry: a pending teleport
extern int gMisterNoClip;                           // the OSD's No Clipping cheat (fboard.c sets it, fplayer.c moves through walls)
extern int gDestinationX, gDestinationY;
extern unsigned char gModifiedLevels[FATE_MAXBOARDS];
extern char gBoardFilename[80];
extern const char *const kLevelNames[FATE_MAXBOARDS + 1];

// the inventory and status (the demo's globals)
extern short gItemEnabled[16], gItemStock[16], gItemAltStock[16]; // item_enabled/stock/alternate_stock [1..8]
extern short gLeftIcon, gMiddleIcon, gRightIcon;  // the three keys (blue, red, yellow)
extern short gEffectCount, gEffectSpeed;          // effect_count (grenades), effect_speed (the throw)
extern short gStatusFlag;                         // status_flag: the locator device owned (map mode)
extern short gStatusLeft;                         // status_left_tenths: armor
extern int gSelection;                            // selection: the weapon asked for (0..7)
extern short gWeaponAction, gWeaponAnimState, gSelectedWeapon, gDisplayedWeapon, gWeaponTile, gCloseHitTile;
extern short gWeaponX, gWeaponY;                  // weapon_x/y_offset
extern short gInventoryGrid[6][6];                // interaction_state_3b9d
extern short gSpriteSwitch[16];                   // interaction_state_729dc: sprites with hitag 1..15 touched
extern short gSwitchSprite[16];                   // board_state_7494c: the sprite with hitag 1..15
extern short gToggledWord, gToggledMode;
extern unsigned char gCursorMode;
extern short gMapMode, gHeldSprite;               // map_mode (holding a sprite), held_sprite
extern short gMapX, gMapScaleY, gMapOffsetY;
extern short gButtonLatchDisabled, gMouseMotionDisabled;
extern short gBrightness;
extern short gGrenadeCharge;
extern unsigned char gSpecialCaseFlag; extern int gSpecialCaseCounter;
extern int gRestartRequest, gDeathSteps, gDeathWaitSteps;
void restart_level(void);   // fboard.c: the board again from its start, full health (after a death)
extern short gDifficultyDivisor;                  // difficulty_divisor (1 easy .. )
extern short gAlternateFireRequested;
extern short gPlayerAction;                      // player_action: 1 the player punched, 2 he shot (this step)

// the sprite lists
#define MAXLISTED 1024
extern short gMovingSprites[MAXLISTED], gMovingCount;      // moving_sprites: thrown, falling, debris
extern short gFloatSprites[512], gFloatCount;              // float_sprite_list: rising effects
extern short gProjectiles[512], gProjectileCount;          // projectile_list
extern short gActiveSequences[512], gActiveSequenceCount;  // start_sequence_list
extern short gPendingEffectCount;                          // pending_effect_count
extern short gActivationSprites[512], gActivationCount;    // activation_sprite_index: tiles 0x3a6..0x3a9
extern unsigned char gActivationCounter[512];
extern short gPanSectors[64], gPanSectorCount;
extern short gSpriteActor[MAXSPRITES];                     // sprite_actor_index: the actor of a sprite or -1
extern int gOldSpritePos[MAXSPRITES][3];                   // projectile_positions: the last step's x, y, z

// the sprite event table (append_sprite_event: a hit sprite and what it hit)
typedef struct { short sprite; unsigned short encoded; } fateevent_t;
extern fateevent_t gSpriteEvents[101];
extern short gSpriteEventCount;

// the sprite templates (interaction_sprite_templates.asm): 31 bytes each
#pragma pack(push, 1)
typedef struct {
    short cstat;
    signed char shade;
    unsigned char pal, clipdist, xrepeat, yrepeat;
    signed char xoffset, yoffset;
    short picnum, ang, xvel, yvel, zvel, owner, statnum, lotag, hitag, extra, type;
} spritetemplate_t;
// the object sequences (init_object_sequences.c): tiles start..end, then final with the next
// sequence; 12 debris spawns (template, spread, speed, flag) and 8 sounds
typedef struct {
    short start, end, final, next;
    short debris[12][4];
    short sounds[8];
} objectsequence_t;
#pragma pack(pop)
#define NUMTEMPLATES 131
extern const spritetemplate_t *const gTemplates;
extern const objectsequence_t gSequences[74];

// fplayer.c
void collect_input(void);
void update_player_motion(short p);
extern unsigned char gKeys[25];

// fseq.c
int lookup_record_value(short picnum);     // GET_ICON: the type of a tile's template
int lookup_type_index(short type);         // GET_TYPE: the template of a type
short spawn_template_sprite(short type, const int *pos, short sect);
void remove_sprite(short s);               // deletesprite and the listed-sprite cleanup
void add_listed_sprite(short s);
void remove_listed_sprite(short s);
int move_listed_sprite(int s, int xvect, int yvect);
void start_sequence(short s);
void advance_sequences(void);
void append_sprite_event(short s, unsigned short encoded);
void apply_nearby_force(short source);
void apply_sprite_blast(short s, short slot);
void update_moving_sprite_physics(void);
void update_float_sprites(void);
short spawn_float_sprite(short type, short xshift, short yshift, const int *pos, short zvel);
void update_proximity_sprites(void);
void interact_with_sector_sprites(short p, short sect);
int move_sprite(short s, int xvect, int yvect, int zvect, int ceildist, int flordist, int cliptype);
void melee_trigger(void);

// fsector.c
void activate_sector(short sect);
void update_sector_panning(void);
void register_pan_sector(short sect);
void check_teleport_terminals(void);
void dispatch_hit_event(int hitag);
void update_level_effects(short level);
void init_crush_bank(short level);
void activate_initial_crushers(short level);
void trigger_tagged_crushers(short level, short sect);
void trigger_crusher_on_entry(short level, short sect);
int is_crush_sector(short sect);
void update_board_animations(void);        // Ken's doanimations with the step's tics
int set_sector_animation(int *ptr, int goal, int vel, int acc);
int find_sector_animation(int *ptr);
extern short gLevelSectorCount[FATE_MAXBOARDS];
extern short gLevelSectorIds[FATE_MAXBOARDS][32], gLevelSectorActive[FATE_MAXBOARDS][32];
extern int gLevelSectorX[FATE_MAXBOARDS][32], gLevelSectorY[FATE_MAXBOARDS][32];

// fboard.c
void load_level(short level, int px, int py, short pang, short entry, int modified);
void update_gameplay(void);
void restore_board_actor_sprites(void);
void fate_kill_count(int *kills, int *total);   // the board's dead actors, of all its actors (QOL N5)

// fweapon.c
void update_weapon_animation(void);
void fire_player_projectile(short type);
void apply_projectile_hit(short target, short projectile);
void update_projectiles(void);
int adjust_status_value(int delta);
int adjust_player_status(short p, int delta);
void refresh_inventory(void);

// fhud.c
void select_item(int message);             // a TEXT.DAT line for three seconds
void draw_status_message(int x, int y, int col, const char *text);
void draw_hud(void);
void hud_init(void);
void hud_reset(void);

// fsound.c
void sound_init(void);
void sound_shutdown(void);
int play_sound(int num, int x, int y, int flags);
int play_positioned_sound(int num, int pitch, int vol, const int *pos, int flag);
void stop_sound(int slot);
void update_audio(void);
void music_play_track(int track);
void music_stop(void);
void sound_stop_all(void);
int sound_fx_level(void);
int sound_fx_on(void);
void sound_set_fx(int on, int level);

// factor.c
typedef struct {
    short slot; signed char kind, board, profile, mode, projectile, seqinit;
    short health, lotag; short tiles[9]; short firstwp; int zoff; int dest[4]; int x, y, z;
} fateactordef_t;
extern const fateactordef_t gActorDefs[];
extern const int gNumActorDefs;
void init_actors_for_board(void);
void update_board_actors_and_script(void);
extern short gDeferModeChange;
void save_board_actors(short level);
extern unsigned char gActorKind[FATE_MAXACTORS];     // actor_kind: 0 live, 3 dead, 4 hit, 5 hit by player
extern signed char gActorEnabled[FATE_MAXACTORS];    // actor_enabled/active: template kind or -1
extern unsigned char gActorBoard[FATE_MAXACTORS];
extern short gActorSprite[FATE_MAXACTORS];           // actor_sprite_index
extern short gActorHealth[FATE_MAXACTORS];

// the saved game (fsave.c): each file's state goes through io(pointer, size), in writing and in reading
typedef void (*fate_io_t)(void *p, int size);
void factor_state(fate_io_t io);
void fseq_state(fate_io_t io);
void fboard_state(fate_io_t io);
void fweapon_state(fate_io_t io);
void fplayer_state(fate_io_t io);
void fsector_state(fate_io_t io);
int fate_save_game(int slot, const char *name);
int fate_load_game(int slot);
int fate_save_exists(int slot);
int fate_read_preview(int slot, unsigned char *buf);
const unsigned char *fate_preview_pixels(void);
void fate_snapshot_defaults(void);
void fate_restore_defaults(void);

// finv.c: the inventory panel
void draw_inventory_panel(void);
void inventory_input(void);
int inventory_owns_key(int scancode);
void inventory_reset(void);
void inventory_debug_give(void);

// fplayer.c
void get_strafe_limits(int *limit, int *step);
void set_strafe_limits(int limit, int step);
void reset_player_input(void);

// fmenu.c: the menus and the intro
int fate_main_menu(int ingame);
void fate_intro(void);
void fate_load_settings(void);

// fate.c
void fate_report_error(const char *msg);
void fate_reset_loop(void);
extern int gWindowLeft, gWindowTop, gWindowRight, gWindowBottom;   // window_left/top/right/bottom

#endif

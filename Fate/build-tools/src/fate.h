// Fate (DogBone Software, 1996 demo) on the MiSTer: the game code of FATE.EXE rewritten in C
// against JonoF's jfbuild (the MiSTer branch of the jfSW ports) from the Fate-RE reconstruction
// (Fate/src/fate: every routine of the demo named and disassembled). The engine, the DOS
// runtime, the HMI sound system and the IPX code of the original are replaced by jfbuild, SDL2
// and jfaudiolib. (WindyCityJess, written with AI assistance)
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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FATE_MAXPLAYERS 16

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
    unsigned char mode;       // player_mode: 1 = view, 2 = overhead map, 3 = map with view?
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
    // the interpolation copies (board_state_2caac etc.): the previous frame's view
    int ox, oy, oz, ohoriz, ozoom;
    short oang;
} fateplayer_t;

extern fateplayer_t gPlayer[FATE_MAXPLAYERS];
extern short gNumPlayers, gLocalPlayer, gListener;

// The input record of the movement clock (collect_input: five bytes)
typedef struct {
    signed char fwd, strafe, turn;  // -120..119 (fwd, strafe), -112..111 (turn)
    unsigned short actions;         // bit 0 jump, 1 crouch, 2 look down, 3 look up, 4 zoom in,
                                    // 5 zoom out, 8 run, 10 use, 12 cycle map mode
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

extern fateinput_t gInput[FATE_MAXPLAYERS];

// the clocks
extern int gActorClock;       // actor_clock: the 40 Hz movement clock
extern int gGameClock;        // game_clock (= totalclock)

// fplayer.c
void collect_input(void);
void update_player_motion(short p);

// fate.c
extern short gCurrentLevel;
extern char gBoardFilename[80];
void fate_report_error(const char *msg);

// the game's placeholders until their modules are ported (fstubs.c)
int move_listed_sprite(int cliphit, int xvect, int yvect);
void adjust_player_status(short p, int delta);
void dispatch_hit_event(int hitag);
void activate_sector(short sect);
void refresh_inventory(void);
void play_sound(int num, int a, int b, int c);
void play_positioned_sound(int num, int pitch, int vol, const int *pos, int flag);

#endif

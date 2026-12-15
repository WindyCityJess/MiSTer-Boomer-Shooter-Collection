// Fate on the MiSTer: the player. collect_input (0x2d51a) builds the five-byte input record
// of the 40 Hz movement clock from the keyboard and the mouse; update_player_motion (0x2b3ed)
// applies it: Build clipmove with radius 128, ceiling distance 3000 and floor distance 5000,
// pushmove and getzrange with radius 128/127, the eye target floor-9216 (or the midpoint of
// a low room), jumping, crouching, the knock-back of a hit, the switch and sprite "use"
// through neartag, the weapon keys. Translated from Fate-RE's disassembly.
// (WindyCityJess, written with AI assistance)

#include "fate.h"

fateplayer_t gPlayer[FATE_MAXPLAYERS];
fateinput_t gInput[FATE_MAXPLAYERS];
short gNumPlayers = 1, gLocalPlayer = 0, gListener = 0;
int gActorClock, gGameClock;

// The key bindings (the active set, CONFIG.DAT's; the demo's defaults)
enum { K_FORWARD, K_BACKWARD, K_LEFT, K_RIGHT, K_RUN, K_STRAFE, K_FIRE, K_USE, K_JUMP, K_DUCK,
       K_LOOKUP, K_LOOKDOWN, K_LOOKCENTER, K_STRAFELEFT, K_STRAFERIGHT, K_MAPMODE, K_ZOOMIN,
       K_ZOOMOUT, K_FIRE2, K_STATUS, K_INVENTORY, K_GRENADE, K_RUNLOCK, K_DISASSEMBLE,
       K_MOUSELOOK, K_COUNT };
unsigned char gKeys[K_COUNT] = {
    0xc8, 0xd0, 0xcb, 0xcd, 0x2a, 0xb8, 0x1d, 0x39, 0x1e, 0x2c,
    0xc9, 0xd1, 0xc7, 0x33, 0x34, 0x0f, 0x0c, 0x0d, 0x38, 0x1f,
    0x1c, 0x2d, 0x13, 0x20, 0xd3 };
// the weapon keys 1..8 (scancodes 2..9 are the digits)
#define KEY_WEAPON(n) (1 + (n))

// the game's state the input touches
short gToggledWord;        // toggled_word: run lock
short gToggledMode;        // toggled_mode: the status meters shown
unsigned char gCursorMode; // cursor_mode: the inventory panel shown
short gMapX, gMapScaleY, gMapOffsetY;  // map_x, map_scale_or_y, map_offset_y
short gButtonLatchDisabled, gMouseMotionDisabled;
short gCursorX = 0x200, gCursorY = 0x180;
int gSelection;            // selection: the weapon asked for (0..7)
short gBrightness;         // brightness: 0..8
short gGrenadeCharge;      // motion_state_12c28
unsigned char gSpecialCaseFlag; int gSpecialCaseCounter;
int gRestartRequest;          // set by the death sequence: the board starts again (fate.c)
int gDeathSteps;              // simulation steps since the player died
int gDeathWaitSteps = 80;     // ... before a button restarts the board (two seconds at 40 steps a second)

static int kbTurn, kbStrafe, kbForward;    // keyboard_turn/strafe/forward
static int strafeLimit = 0x7f, strafeStep = 6; // strafe_limit, strafe_step (CONFIG.DAT; the demo's)
static short mouseHistory[4], mouseHistoryIndex, smoothedMouseDx;
static unsigned char adjustViewHeld;
static short activeMouseButtons, savedMouseButtons, mouseButtons;
static short primaryLatch, secondaryLatch, buttonAlternate;
static short priorActionWord;              // prior_action_word: the record before this one
static short turnHistory[17], turnIndex;   // motion_state_8525a/85258: the keyboard turn average
static short lastNearWall;                 // the wall neartag found last (near_sprite in Fate-RE)

// the arrows move the inventory panel's cursor while it is open (finv.c), not the player
static int keydown(int k) { return keystatus[gKeys[k]] != 0 && !inventory_owns_key(gKeys[k]); }
static void keyclear(int k) { keystatus[gKeys[k]] = 0; }
static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

// collect_input: one input record every three ticks
void collect_input(void)
{
    fateinput_t *in = &gInput[gLocalPlayer];
    int i, mx = 0, my = 0, mb = 0;

    if (keydown(K_STATUS)) { keyclear(K_STATUS); gToggledMode ^= 1; }
    // the weapon keys: 1 always, 2 needs stock or alternate stock, the rest stock
    if (keystatus[KEY_WEAPON(0)]) { keystatus[KEY_WEAPON(0)] = 0; gSelection = 0; }
    for (i = 1; i <= 7; i++) {
        if (!keystatus[KEY_WEAPON(i)]) continue;
        keystatus[KEY_WEAPON(i)] = 0;
        if (gItemEnabled[i] != 1) continue;
        if (i == 1) gSelection = 1;
        else if (i == 2) { if (gItemStock[2] > 0 || gItemAltStock[2] > 0) gSelection = 2; }
        else if (gItemStock[i] > 0) gSelection = i;
    }
    // MiSTer (patch_fatepad.py, Y): the next weapon the player has, round; scan code 0x5b, no key of the demo's
    if (keystatus[0x5b]) {
        keystatus[0x5b] = 0;
        for (i = 1; i <= 8; i++) {
            int w = (gSelection + i) & 7;
            if (w == 0 || (gItemEnabled[w] == 1 && (gItemStock[w] > 0 || gItemAltStock[w] > 0))) { gSelection = w; break; }
        }
    }

    // keyboard turning, or strafing with the strafe modifier held
    if (!keydown(K_STRAFE)) {
        if (keydown(K_LEFT)) kbTurn = clampi(kbTurn - 0x30, -0x80, 0x7f);
        if (keydown(K_RIGHT)) kbTurn = clampi(kbTurn + 0x30, -0x80, 0x7f);
    } else {
        if (keydown(K_LEFT)) { kbStrafe += strafeStep * 3; if (kbStrafe >= strafeLimit) kbStrafe = strafeLimit; }
        if (keydown(K_RIGHT)) { kbStrafe -= strafeStep * 3; if (kbStrafe <= -strafeLimit) kbStrafe = -strafeLimit; }
    }
    if (keystatus[gKeys[K_RUNLOCK]] == 1) { keyclear(K_RUNLOCK); gToggledWord = ~gToggledWord; }
    if (keystatus[gKeys[K_LOOKCENTER]] == 1) { keyclear(K_LOOKCENTER); gPlayer[gLocalPlayer].horiz = 100; }

    // the pad's sticks (the engine's MiSTer layer: 0 strafe, 1 move, 2 turn, 3 look)
    if (inputdevices & 4) {
        int ly = joyaxis[3] / 256;
        if (ly < -40) { gPlayer[gLocalPlayer].horiz += 2; if (gPlayer[gLocalPlayer].horiz > 200) gPlayer[gLocalPlayer].horiz = 200; }
        else if (ly > 40) { gPlayer[gLocalPlayer].horiz -= 2; if (gPlayer[gLocalPlayer].horiz < 0) gPlayer[gLocalPlayer].horiz = 0; }
    }
    // the mouse
    readmousexy(&mx, &my);
    readmousebstatus(&mb);
    mouseButtons = (short)mb;
    if (keydown(K_FORWARD) || (activeMouseButtons & 2)) { kbForward += 0xc; if (kbForward >= 0x7f) kbForward = 0x7f; }
    if (keydown(K_BACKWARD)) { kbForward -= 0xc; if (kbForward <= -0x80) kbForward = -0x80; }
    if (keydown(K_STRAFELEFT)) { kbStrafe += strafeStep * 3; if (kbStrafe >= strafeLimit) kbStrafe = strafeLimit; }
    if (keydown(K_STRAFERIGHT)) { kbStrafe -= strafeStep * 3; if (kbStrafe <= -strafeLimit) kbStrafe = -strafeLimit; }
    // the decay toward rest
    if (kbTurn < 0) { kbTurn += 0x24; if (kbTurn > 0) kbTurn = 0; }
    if (kbTurn > 0) { kbTurn -= 0x24; if (kbTurn < 0) kbTurn = 0; }
    if (kbStrafe < 0) { kbStrafe += 6; if (kbStrafe > 0) kbStrafe = 0; }
    if (kbStrafe > 0) { kbStrafe -= 6; if (kbStrafe < 0) kbStrafe = 0; }
    if (kbForward < 0) { kbForward += 6; if (kbForward > 0) kbForward = 0; }
    if (kbForward > 0) { kbForward -= 6; if (kbForward < 0) kbForward = 0; }
    // the sticks, in proportion (Jess, 2026-12-04: "the player weaves back and forth": the stick used to ramp the
    // keyboard's strafe to full within a few ticks whenever the thumb drifted past the dead zone, so a slightly
    // tilted forward push became full side bursts). Beyond the dead zone the stick sets the value itself, over the
    // keyboard's ramp; the right stick turns at up to the keys' speed
    if (inputdevices & 4) {
        int sx = joyaxis[0] / 256, sy = joyaxis[1] / 256, tx = joyaxis[2] / 256;
        if (sy < -16 || sy > 16) kbForward = clampi(-(sy - (sy > 0 ? 16 : -16)) * 0x80 / 112, -0x80, 0x7f);
        if (sx < -16 || sx > 16) kbStrafe = clampi(-(sx - (sx > 0 ? 16 : -16)) * strafeLimit / 112, -strafeLimit, strafeLimit);
        if (tx < -16 || tx > 16) kbTurn = clampi((tx - (tx > 0 ? 16 : -16)) * 0x80 / 112, -0x80, 0x7f);
    }
    in->fwd = (signed char)clampi(kbForward, -0x78, 0x77);
    in->strafe = (signed char)clampi(kbStrafe, -0x78, 0x77);
    in->turn = (signed char)clampi(kbTurn, -0x70, 0x6f);

    if (gCursorMode || gMapMode) {
        // the mouse moves the inventory cursor or the overhead map
        activeMouseButtons = 0;
        if (!gMapMode) {
            gCursorX = (short)clampi(gCursorX + mx, 0x13c, 0x3dc);
            gCursorY = (short)clampi(gCursorY + my, 0x16c, 0x1b8);
            gMapX = gCursorX >> 2;
            gMapScaleY = gCursorY >> 2;
            if (mouseButtons & 2) gCursorMode = 0;
        } else if (!(mouseButtons & 2)) {
            int lim;
            gMapX -= (short)mx;
            gMapScaleY = (short)clampi(gMapScaleY - my, 0x100, 0x800);
            lim = gMapScaleY - (gMapScaleY >> 3);
            gMapX = (short)clampi(gMapX, -lim, lim);
        } else
            gMapOffsetY = (short)clampi(gMapOffsetY + my, -0x100, 0x100);
        mx = my = 0;
    } else if (!gMouseMotionDisabled)
        activeMouseButtons = mouseButtons;
    else { mx = my = 0; activeMouseButtons = 0; }

    if (keystatus[gKeys[K_MOUSELOOK]] == 1) adjustViewHeld = 1;
    else if (adjustViewHeld == 1) { adjustViewHeld = 0; gPlayer[gLocalPlayer].horiz = 100; }

    if (!keydown(K_STRAFE)) {
        // a four-sample average of the horizontal mouse motion turns the player
        if (++mouseHistoryIndex > 3) mouseHistoryIndex = 0;
        mouseHistory[mouseHistoryIndex] = (short)mx;
        smoothedMouseDx = (short)((mouseHistory[0] + mouseHistory[1] + mouseHistory[2] + mouseHistory[3]) >> 2);
        if (adjustViewHeld) {
            if (my > 0) { gPlayer[gLocalPlayer].horiz += 4; if (gPlayer[gLocalPlayer].horiz > 200) gPlayer[gLocalPlayer].horiz = 200; }
            else if (my < 0) { gPlayer[gLocalPlayer].horiz -= 4; if (gPlayer[gLocalPlayer].horiz < 0) gPlayer[gLocalPlayer].horiz = 0; }
        } else
            in->fwd = (signed char)clampi(in->fwd - (my << 3), -0x80, 0x7f);
    } else {
        smoothedMouseDx = 0;
        in->strafe = (signed char)(in->strafe + clampi(in->turn - (mx << 3), -0x80, 0x7f));
    }

    // the action word
    in->actions = (unsigned short)(gSelection << 13);
    if (keystatus[gKeys[K_MAPMODE]] == 1) in->actions |= INPUT_MAPMODE;
    // the inventory panel open (finv.c): the pad's Menu OK and Back are A and B on most pads, X
    // takes a part off, so these do not jump, use or punch meanwhile
    if (keydown(K_JUMP) && !gCursorMode) in->actions |= INPUT_JUMP;
    if (keydown(K_DUCK)) in->actions |= INPUT_CROUCH;
    if (keydown(K_ZOOMIN)) in->actions |= INPUT_ZOOMIN;
    if (keydown(K_ZOOMOUT)) in->actions |= INPUT_ZOOMOUT;
    if (keydown(K_RUN)) in->actions |= INPUT_RUN;
    if (keydown(K_LOOKUP)) in->actions |= INPUT_LOOKUP;
    if (keydown(K_LOOKDOWN)) in->actions |= INPUT_LOOKDOWN;
    if (keystatus[gKeys[K_USE]] == 1 && !gCursorMode) in->actions |= INPUT_USE;
    if (keystatus[gKeys[K_FIRE]] == 1) in->actions |= INPUT_FIRE;
    if ((activeMouseButtons & 1) > (savedMouseButtons & 1)) in->actions |= INPUT_FIRE;
    // the left mouse button presses the fire key, or the second weapon key in turn
    if ((activeMouseButtons & 1) && !gButtonLatchDisabled) {
        if ((priorActionWord >> 13) & 7) buttonAlternate = 0;
        if (!primaryLatch && !secondaryLatch) {
            if (!buttonAlternate) { keystatus[gKeys[K_FIRE]] = 1; primaryLatch = 1; buttonAlternate = 1; }
            else { keystatus[gKeys[K_FIRE2]] = 1; secondaryLatch = 1; buttonAlternate = 0; }
        }
    } else {
        if (primaryLatch == 1) { primaryLatch = 0; keystatus[gKeys[K_FIRE]] = 0; }
        if (secondaryLatch == 1) { secondaryLatch = 0; keystatus[gKeys[K_FIRE2]] = 0; }
    }
    savedMouseButtons = activeMouseButtons;
    if ((in->actions & INPUT_FIRE) && gSelection == 3) savedMouseButtons &= ~1;
    priorActionWord = (short)in->actions;

    // the brightness key (F11 in Build: scancode 0x57): nine steps
    if (keystatus[0x57]) {
        keystatus[0x57] = 0;
        if (++gBrightness > 8) gBrightness = 0;
        setbrightness(gBrightness, palette, 0);
    }
}

// the General Options menu's strafe speed and acceleration (run_control_limits_menu: the limit
// in sixteenths, at least 3; fmenu.c)
void get_strafe_limits(int *limit, int *step) { *limit = strafeLimit; *step = strafeStep; }
void set_strafe_limits(int limit, int step) { strafeLimit = limit; strafeStep = step; }

// a new game, a loaded one: no motion carried over
void reset_player_input(void)
{
    kbTurn = kbStrafe = kbForward = 0;
    memset(turnHistory, 0, sizeof turnHistory);
    memset(mouseHistory, 0, sizeof mouseHistory);
    smoothedMouseDx = 0;
    priorActionWord = 0;
}

// update_player_motion: one movement step of player p from its input record
void update_player_motion(short p)
{
    fateplayer_t *pl = &gPlayer[p];
    fateinput_t *in = &gInput[p];
    const int actions = in->actions;
    int xvect = 0, yvect = 0, scale, eyez, hit;
    int ceilz, ceilhit, florz, florhit;
    short nearsect, nearwall, nearspr;
    int neardist;
    spritetype *ps = &sprite[pl->spr];

    if (pl->knockback == 1) {
        // knocked back by a hit: the stored velocity moves the player
        pl->attackframe = (short)clipmove(&pl->x, &pl->y, &pl->z, &pl->sect, pl->hitx, pl->hity, 128, 1024, 1024, CLIPMASK0);
        pl->moved = 1;
        ps->xvel = ps->yvel = ps->zvel = 0;
    } else if (in->fwd || in->strafe) {
        if (gToggledWord) scale = 8;
        else scale = 4 << ((actions & INPUT_RUN) ? 1 : 0);
        if (in->fwd) {
            int f = in->fwd * scale;
            xvect = (f * sintable[(pl->ang + 512) & 2047]) >> 3;
            yvect = (f * sintable[pl->ang & 2047]) >> 3;
        }
        if (in->strafe) {
            int s = in->strafe * scale;
            xvect += (s * sintable[pl->ang & 2047]) >> 2;
            yvect += (s * sintable[(pl->ang + 1536) & 2047]) >> 2;
        }
        if (gMisterNoClip) {   // the OSD's No Clipping cheat (2026-12-04): straight through walls and sprites
            pl->x += xvect >> 14; pl->y += yvect >> 14;
            { short ns = pl->sect; updatesector(pl->x, pl->y, &ns); if (ns >= 0) pl->sect = ns; }   // never a sector of -1 (the void)
            hit = 0;
        } else
        hit = clipmove(&pl->x, &pl->y, &pl->z, &pl->sect, xvect, yvect, 128, 3000, 5000, CLIPMASK0);
        if ((short)hit == 0) { ps->xvel = (short)(xvect >> 12); ps->yvel = (short)(yvect >> 12); }
        else ps->xvel = ps->yvel = ps->zvel = 0;
        if ((hit & 0xffff) >= 0xc000)
            move_listed_sprite((hit & 0xffff) - 0xc000, xvect, yvect);   // pushed a movable sprite
        pl->moved = 1;
    } else
        pl->moved = 0;

    // the room around the player, the player's own sprite not blocking
    ps->cstat &= ~1;
    if (!gMisterNoClip)   // No Clipping: not pushed back out of the walls walked into
    pushmove(&pl->x, &pl->y, &pl->z, &pl->sect, 128, 1024, 1024, CLIPMASK0);
    getzrange(pl->x, pl->y, pl->z, pl->sect, &ceilz, &ceilhit, &florz, &florhit, 127, CLIPMASK0);
    ps->cstat |= 1;

    // turning: the keyboard through a 17-sample average, the mouse smoothed
    if (in->turn) {
        int t = in->turn > 0 ? 0x1e : -0x1e, sum = 0, i;
        if (actions & INPUT_RUN) t += t > 0 ? 0x14 : -0x14;
        if (++turnIndex > 16) turnIndex = 0;
        turnHistory[turnIndex] = (short)t;
        for (i = 0; i <= 16; i++) sum += turnHistory[i];
        pl->ang = (short)((pl->ang + (short)sum / 17) & 2047);
    } else
        memset(turnHistory, 0, sizeof turnHistory);
    pl->ang = (short)((pl->ang + (smoothedMouseDx - (smoothedMouseDx >> 2))) & 2047);

    if (pl->health < 0) {
        // dead: the death sequence (MiSTer, 2026-12-15; the demo only raised its special-case flag here and
        // stood still for ever): the view sinks to the floor and tips up, the counter runs, and after two
        // seconds fire, use or jump starts the board again (fate.c: gRestartRequest)
        if (!gDeathSteps) { gSpecialCaseCounter = 0; gSpecialCaseFlag = 1; }
        if (gDeathSteps < 0x7fff) gDeathSteps++;
        if (pl->z < florz - 0x700) pl->z += 0x180;
        if (pl->z > florz - 0x700) pl->z = florz - 0x700;
        if (pl->horiz < 150) pl->horiz += 2;
        if (gDeathSteps > gDeathWaitSteps && (actions & (INPUT_FIRE | INPUT_USE | INPUT_JUMP))) gRestartRequest = 1;
        return;
    }
    gDeathSteps = 0;
    if ((actions & INPUT_LOOKDOWN) && pl->horiz > 0) pl->horiz -= 4;
    if ((actions & INPUT_LOOKUP) && pl->horiz < 200) pl->horiz += 4;

    // the eye target: standing height, with the hit timer's kick
    eyez = florz - 0x2400 + (pl->hittimer << 8);
    if (sector[pl->sect].lotag == 4 && (florhit & 0xc000) != 0xc000) {
        // a crusher sector (lotag 4): once the floor is near the eye, pushed back and hurt
        if (florz - 0xa00 <= pl->z) {
            clipmove(&pl->x, &pl->y, &pl->z, &pl->sect, -0xc000, -0xc000, 128, 1024, 1024, CLIPMASK0);
            if (pl->pushcount >= 0) pl->pushcount -= 3;
            while (pl->pushcount < 0) {
                int pos[2] = { pl->x, pl->y };
                pl->pushcount += 0x78;
                play_positioned_sound(0x548, (krand() & 0x7f) + 0xfc0, 0x100, pos, 1);
            }
        }
        eyez = florz - 0x800;
    }
    if (eyez < ceilz + 0x1000) eyez = (ceilz + florz) >> 1;   // a low room: the midpoint

    if (pl->health >= 0) {
        if (actions & INPUT_JUMP) {
            if (pl->jumpclock <= gActorClock) {
                if (florz - 0x2400 <= pl->z) {
                    eyez -= 0x2000;
                    if (actions & INPUT_RUN) eyez -= 0x2000;
                }
            } else {
                pl->zvel -= 0xc0;
                if (actions & INPUT_RUN) pl->zvel -= 0xc0;
            }
        }
        if (actions & INPUT_CROUCH) {
            if (pl->jumpclock <= gActorClock) {
                eyez += 0xc00;
                if (actions & INPUT_RUN) eyez += 0xc00;
            } else {
                pl->zvel += 0xc0;
                if (actions & INPUT_RUN) pl->zvel += 0xc0;
            }
        }
    }
    // the vertical motion toward the target
    if (gActorClock >= pl->jumpclock) {
        if (eyez > pl->z) pl->zvel += 0x60;                 // falling
        else pl->zvel = ((eyez - pl->z) * 3) >> 5;          // rising to the target
    } else {
        // the jump's lift fades toward rest
        pl->zvel -= pl->zvel >> 2;
        if (pl->zvel > 0) pl->zvel--;
        else if (pl->zvel < 0) pl->zvel++;
    }
    pl->z += pl->zvel;
    if (pl->z > sector[pl->sect].floorz) pl->z = sector[pl->sect].floorz - 0x400;

    // the knock-back decays
    if (pl->hitx || pl->hity) {
        pl->knockback = 1;
        pl->hitx -= pl->hitx >> 3;
        pl->hity -= pl->hity >> 3;
        if (klabs(pl->hitx) < 0x1000) pl->hitx = 0;
        if (klabs(pl->hity) < 0x1000) pl->hity = 0;
        pl->hittimer = 0;
    } else if (klabs(pl->zvel) < 0x14) {
        pl->knockback = 0;
        pl->hittimer = 0;
    }
    // clamped to the room
    if (florz - 0x400 < pl->z) { pl->z = florz - 0x400; pl->zvel = 0; }
    if (ceilz + 0x400 > pl->z) { pl->z = ceilz + 0x400; pl->zvel = 0; }
    if (sector[pl->sect].floorz - 0x400 < pl->z) pl->z = sector[pl->sect].floorz - 0x400;

    // the overhead map's zoom
    if (pl->mode != 3) {
        if ((actions & INPUT_ZOOMOUT) && pl->zoom > 0x30) pl->zoom -= pl->zoom >> 4;
        if ((actions & INPUT_ZOOMIN) && pl->zoom < 0x1000) pl->zoom += pl->zoom >> 4;
    }

    // the player's sprite follows
    setsprite(pl->spr, pl->x, pl->y, pl->z + 0x2000);
    ps->ang = pl->ang;

    if (pl->health >= 0) {
        if (pl->sect < 0 || pl->sect >= numsectors) {
            // outside the map: hurt
            int pos[2] = { pl->x, pl->y };
            play_positioned_sound(0x552, (krand() & 0x7f) + 0xfc0, 0x40, pos, 1);
            adjust_player_status(p, -3);
        } else if (ceilz + 0x800 > florz) {
            // squeezed between the ceiling and the floor
            int pos[2] = { pl->x, pl->y };
            play_positioned_sound(0x552, (krand() & 0x7f) + 0xfc0, 0x40, pos, 1);
            adjust_player_status(p, -3);
        }
    }

    // a switch held down (wall lotag 7, overpicnum or picnum 0x5a/0x5b) springs back when
    // the use key is released, or when the player is dead
    if (pl->usedwall >= 0 && pl->health >= 0 && !(wall[lastNearWall].lotag == 7 && (actions & INPUT_USE))) {
        walltype *w = &wall[pl->usedwall];
        if (w->overpicnum == 0x5b) w->overpicnum = 0x5a;
        else if (w->picnum == 0x5b) w->picnum = 0x5a;
        pl->usedwall = -1;
    }

    // the use key: what is in front of the player
    if (actions & INPUT_USE) {
        neartag(pl->x, pl->y, pl->z, pl->sect, pl->ang, &nearsect, &nearwall, &nearspr, &neardist, 1024, 3);
        if (nearwall >= 0) lastNearWall = nearwall;
        if (nearsect == -1 && (sector[pl->sect].lotag | (sector[pl->sect].hitag & 0xff)))
            nearsect = pl->sect;    // the player's own tagged sector
        if (nearwall >= 0 && wall[nearwall].lotag == 7) {
            // a switch: its picture flips, held until the key is released
            walltype *w = &wall[nearwall];
            if (w->overpicnum == 0x5a) {
                int pos[2] = { pl->x, pl->y };
                play_positioned_sound(0x55b, (krand() & 0x7f) + 0xfc0, 0x100, pos, 1);
                pl->usedwall = nearwall;
                w->overpicnum = 0x5b;
            } else if (w->picnum == 0x5a) {
                int pos[2] = { pl->x, pl->y };
                play_positioned_sound(0x55b, (krand() & 0x7f) + 0xfc0, 0x100, pos, 1);
                pl->usedwall = nearwall;
                w->picnum = 0x5b;
            }
            if (pl->usedwall >= 0) {
                // a held switch hurts every 0x78 counts (a shock)
                pl->usecount -= 3;
                while (pl->usecount < 0) {
                    int pos[2] = { pl->x, pl->y };
                    pl->usecount += 0x78;
                    play_positioned_sound(0x55b, (krand() & 0x7f) + 0xfc0, 0x100, pos, 1);
                    adjust_player_status(p, 2);
                }
            }
        }
        if (!(pl->previnput & INPUT_USE)) {
            // the first tick of the key
            if (nearsect >= 0 && (sector[nearsect].hitag & 0xff) == 0)
                activate_sector(nearsect);
            if (nearwall >= 0 && wall[nearwall].lotag == 2) {
                // a tagged wall: its hitag is the event; picture 0x567/0x568 toggles
                walltype *w = &wall[nearwall];
                int pic = w->overpicnum;
                int pos[2];
                dispatch_hit_event(w->hitag);
                if (pic == 0x568) w->overpicnum = 0x567;
                else if (pic == 0x567) w->overpicnum = 0x568;
                pos[0] = (w->x + wall[w->point2].x) >> 1;
                pos[1] = (w->y + wall[w->point2].y) >> 1;
                play_positioned_sound(0x565, (krand() & 0xff) + 0xf80, 0x100, pos, 0);
            }
            if (nearspr >= 0 && (sprite[nearspr].lotag & 0xff) == 4) {
                // a tagged sprite: its hitag is the event; 0x567/0x568 toggle, 0x3aa breaks
                spritetype *s = &sprite[nearspr];
                int pic = s->picnum;
                int pos[2];
                dispatch_hit_event(s->hitag & 0xff);
                if (pic == 0x568) s->picnum = 0x567;
                else if (pic == 0x567) s->picnum = 0x568;
                if (pic == 0x3aa) {
                    play_sound(0xa0, 0, 0, 0);
                    s->picnum = 0x3ab;
                    s->lotag = (short)(s->lotag & 0xff00);
                    s->hitag = (short)(s->hitag & 0xff00);
                }
                pos[0] = s->x; pos[1] = s->y;
                play_positioned_sound(0x565, (krand() & 0xff) + 0xf80, 0x100, pos, 0);
            }
        }
    }

    // the weapon keys
    if (keystatus[gKeys[K_FIRE]]) {
        if (gDisplayedWeapon == 0) keystatus[gKeys[K_FIRE]] = 0;
        if (gDisplayedWeapon == 1 && gItemStock[1] <= 0) gWeaponAction = 2;
        if (!gMouseMotionDisabled) {
            if (gDisplayedWeapon >= 1) {
                if (gItemStock[gDisplayedWeapon] > 0) gWeaponAction = 1;
                if (gItemStock[gDisplayedWeapon] == 0 && gItemAltStock[gDisplayedWeapon] == 0) refresh_inventory();
            } else
                gWeaponAction = 1;
        }
    }
    if (keystatus[gKeys[K_FIRE2]] && !gCursorMode) {
        keystatus[gKeys[K_FIRE2]] = 0;
        if (gDisplayedWeapon >= 1) {
            if (gItemAltStock[gDisplayedWeapon] > 0) gWeaponAction = 2;
            if (gItemStock[gDisplayedWeapon] == 0 && gItemAltStock[gDisplayedWeapon] == 0) refresh_inventory();
        } else
            gWeaponAction = 2;
    }
    // the grenade: charged while the key is held, thrown on release
    if (keystatus[gKeys[K_GRENADE]])
        gGrenadeCharge += 0x10;
    else if ((unsigned short)gGrenadeCharge > 0x100) {
        gEffectSpeed = (short)((unsigned short)gGrenadeCharge >> 8);
        if (gEffectSpeed > 4) gEffectSpeed = 4;
        gGrenadeCharge = 0x100;
        gWeaponAction = 3;
    }
    // the map mode key cycles the view (1 view, 2 map, 3 both) while the status flag allows
    if ((actions & INPUT_MAPMODE) > (pl->previnput & INPUT_MAPMODE) && gStatusFlag == 1) {
        if (++pl->mode > 3) pl->mode = 1;
    }
    pl->previnput = (short)actions;
}

// The saved game (fsave.c, 2026-12-07): this file's state, written or read by io in this order
void fplayer_state(fate_io_t io)
{
#define S(v) io(&(v), sizeof(v))
    S(gPlayer); S(gActorClock); S(gGameClock); S(gToggledWord); S(gToggledMode); S(gSelection);
    S(gGrenadeCharge); S(gSpecialCaseFlag); S(gSpecialCaseCounter); S(gButtonLatchDisabled); S(gMouseMotionDisabled);
    S(gMapX); S(gMapScaleY); S(gMapOffsetY); S(lastNearWall);
#undef S
}

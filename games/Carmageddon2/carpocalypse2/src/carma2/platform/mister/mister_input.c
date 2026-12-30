/*
 * The MiSTer platform (mister.h): keyboard, pad and mouse.
 *
 * The game polls an array of 151 keys (PDSetKeyArray) and binds its controls to
 * them (gKey_mapping, DATA/KEYMAP_n.TXT). Here that array is filled from
 *   - the keyboard: the hybrid library's key bitmap on the MiSTer (the Pinedra
 *     core's input ring, MH_ReadInput; MH_KeyToHID gives the USB usage, which
 *     is SDL's scancode), SDL's key events on a PC;
 *   - the pad (MH_ReadInput): in a race each button presses the key the game
 *     has bound to its function, whatever the player made that; in the menus
 *     the d-pad is the cursor keys, Menu OK is Return, Menu Back is Escape;
 *   - a script, for tests (C2_MISTER_SCRIPT).
 *
 * The pad's buttons in the order of this core's "J1" line, which the run script
 * gives the library as MISTER_HYBRID_JN (as the Dethrace core has them):
 *   Accelerate, Brake, Handbrake, Change View, Repair, Recover, Map, Pause
 *
 * A press of Pause, Menu OK or Menu Back is held until the game has had two
 * whole frames with it (or 300 ms where no frames are swapped): the game looks
 * for Escape once a frame, and a tap shorter than a slow frame was lost
 * otherwise. WindyCityJess, 2026-12-29.
 */
#define _GNU_SOURCE
#include "mister.h"

#include "globvars.h"
#include "input.h"
#include "joystick.h"
#include "platform.h"

#include <mister_hybrid.h>

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define NUM_KEYS 151
#define SCREEN_WIDTH 640
#define SCREEN_HEIGHT 480

/* the game's keys by number (KeyBegin of the Windows original; platform/sdl3/sdl3_input.c) */
enum {
    KEY_SHIFT_ANY = 0, KEY_ALT_ANY = 1, KEY_CTRL_ANY = 2, KEY_CTRL_ANY_2 = 3,
    KEY_RETURN = 51, KEY_ESCAPE = 63,
    KEY_LEFT = 70, KEY_RIGHT = 71, KEY_UP = 72, KEY_DOWN = 73,
};

/* the game's control slots (gKey_mapping; common/controls.c) */
enum {
    SLOT_ESCAPE = 0, SLOT_REPAIR = 45, SLOT_COCKPIT = 46, SLOT_LEFT = 47, SLOT_RIGHT = 48, SLOT_ACCELERATE = 49,
    SLOT_BRAKE = 50, SLOT_HANDBRAKE = 54, SLOT_MAP = 57, SLOT_RECOVERY = 60,
};

/* the pad: MH_JOY_* directions, then the buttons in the core's J1 order */
#define JOY_ACCELERATE MH_JOY_BUTTON(0)
#define JOY_BRAKE MH_JOY_BUTTON(1)
#define JOY_HANDBRAKE MH_JOY_BUTTON(2)
#define JOY_VIEW MH_JOY_BUTTON(3)
#define JOY_REPAIR MH_JOY_BUTTON(4)
#define JOY_RECOVER MH_JOY_BUTTON(5)
#define JOY_MAP MH_JOY_BUTTON(6)
#define JOY_PAUSE MH_JOY_BUTTON(7)
#define JOY_MENU_OK MH_JOY_BUTTON(8)
#define JOY_MENU_BACK MH_JOY_BUTTON(9)

#define STICK_THRESHOLD 48   /* of 128 */
#define TRIGGER_THRESHOLD 64 /* of 255 */

int gASCII_table[NUM_KEYS];
int gASCII_shift_table[NUM_KEYS];
int gJoystick_deadzone = 8000;

/* USB HID usages (SDL scancodes) of the game's keys; 0: none, 0xfff: a pair of modifiers (keys 0..3) */
#define HID_PAIR 0xfff
static const unsigned short key_hid[NUM_KEYS] = {
    [0] = HID_PAIR, [1] = HID_PAIR, [2] = HID_PAIR, [3] = HID_PAIR,
    [4] = 57 /* caps lock */, [5] = 229 /* r shift */, [6] = 230 /* r alt */, [7] = 228 /* r ctrl */,
    [8] = 225 /* l shift */, [9] = 226 /* l alt */, [10] = 224 /* l ctrl */,
    [11] = 39 /* 0 */, [12] = 30, [13] = 31, [14] = 32, [15] = 33, [16] = 34, [17] = 35, [18] = 36, [19] = 37, [20] = 38 /* 9 */,
    [21] = 4 /* a */, [22] = 5, [23] = 6, [24] = 7, [25] = 8, [26] = 9, [27] = 10, [28] = 11, [29] = 12, [30] = 13,
    [31] = 14, [32] = 15, [33] = 16, [34] = 17, [35] = 18, [36] = 19, [37] = 20, [38] = 21, [39] = 22, [40] = 23,
    [41] = 24, [42] = 25, [43] = 26, [44] = 27, [45] = 28, [46] = 29 /* z */,
    [47] = 53 /* grave */, [48] = 45 /* minus */, [49] = 46 /* equals */, [50] = 42 /* backspace */,
    [51] = 40 /* return */, [52] = 88 /* keypad enter */, [53] = 43 /* tab */, [54] = 56 /* slash */,
    [55] = 49 /* backslash */, [56] = 51 /* semicolon */, [57] = 52 /* apostrophe */, [58] = 55 /* period */,
    [59] = 54 /* comma */, [60] = 47 /* [ */, [61] = 48 /* ] */, [63] = 41 /* escape */,
    [64] = 73 /* insert */, [65] = 76 /* delete */, [66] = 74 /* home */, [67] = 77 /* end */,
    [68] = 75 /* page up */, [69] = 78 /* page down */,
    [70] = 80 /* left */, [71] = 79 /* right */, [72] = 82 /* up */, [73] = 81 /* down */,
    [74] = 83 /* num lock */, [75] = 84 /* keypad / */, [76] = 85 /* keypad * */, [77] = 86 /* keypad - */,
    [78] = 87 /* keypad + */, [79] = 99 /* keypad . */,
    [81] = 98 /* keypad 0 */, [82] = 89, [83] = 90, [84] = 91, [85] = 92, [86] = 93, [87] = 94, [88] = 95, [89] = 96,
    [90] = 97 /* keypad 9 */,
    [91] = 58 /* F1 */, [92] = 59, [93] = 60, [94] = 61, [95] = 62, [96] = 63, [97] = 64, [98] = 65, [99] = 66,
    [100] = 67, [101] = 68, [102] = 69 /* F12 */, [103] = 70 /* print screen */, [104] = 71 /* scroll lock */,
    [106] = 44 /* space */,
};

static unsigned char host_keys[512]; /* by scancode: SDL's events (a PC) */
static unsigned char core_keys[512]; /* by scancode: the core's keyboard */
static unsigned char script_keys[NUM_KEYS];
static unsigned char key_was_down[NUM_KEYS];
static uint32_t script_pad;
static int script_stick; /* the left stick's x from a script, -128 .. 127; 0: the pad's own */

static char char_buffer[20];
static int char_count;

static int mouse_x = SCREEN_WIDTH / 2, mouse_y = SCREEN_HEIGHT / 2;
static int mouse_buttons;
static int32_t last_mouse_acc_x, last_mouse_acc_y;
static int mouse_initialized;

/*
 * A script, for tests. One command a line, '#' starts a comment. The time is in
 * ms since the start, or "f<n>": once n frames have been swapped (a slow
 * machine loads for longer).
 *   <t> key <key> <hold_ms>     press a key: its number in the game's key list, or enter, esc, up, down,
 *                               left, right, space, kp8, kp2, kp4, kp6
 *   <t> pad <bits> <hold_ms>    press pad buttons (the joystick word, hexadecimal)
 *   <t> stick <x> <hold_ms>     push the left stick sideways (-128 .. 127)
 *   <t> shot                    a screenshot of the next frame (C2_MISTER_OUT)
 *   <t> term                    SIGTERM to the game itself (the Pinedra driver's way to end it)
 *   <t> quit                    exit at once
 */
typedef struct {
    uint32_t time;
    int by_frame;
    int cmd; /* 0 key down, 1 key up, 2 pad down, 3 pad up, 4 shot, 5 term, 6 quit */
    uint32_t arg;
    uint32_t hold;
} script_event;

#define SCRIPT_MAX 512
static script_event script[SCRIPT_MAX];
static int script_count, script_pos;
/* releases owed: a hold counts from when the press happened */
static struct {
    uint32_t at;
    int cmd;
    uint32_t arg;
} script_release[16];

static int key_by_name(const char* s) {
    static const struct {
        const char* name;
        int key;
    } names[] = {
        { "enter", KEY_RETURN }, { "esc", KEY_ESCAPE }, { "up", KEY_UP }, { "down", KEY_DOWN }, { "left", KEY_LEFT },
        { "right", KEY_RIGHT }, { "space", 106 }, { "kp8", 89 }, { "kp2", 83 }, { "kp4", 85 }, { "kp6", 87 },
    };
    unsigned i;

    for (i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        if (strcasecmp(s, names[i].name) == 0) {
            return names[i].key;
        }
    }
    return atoi(s);
}

static void load_script(const char* path) {
    char line[256], when[32], cmd[32], a1[32];
    unsigned hold;
    FILE* f = fopen(path, "r");
    int n;

    if (f == NULL) {
        fprintf(stderr, "mister: cannot open the script %s\n", path);
        return;
    }
    while (fgets(line, sizeof(line), f) != NULL && script_count < SCRIPT_MAX) {
        script_event* ev = &script[script_count];

        if (line[0] == '#' || line[0] == '\n') {
            continue;
        }
        a1[0] = '\0';
        hold = 150;
        n = sscanf(line, "%31s %31s %31s %u", when, cmd, a1, &hold);
        if (n < 2) {
            continue;
        }
        memset(ev, 0, sizeof(*ev));
        ev->by_frame = when[0] == 'f';
        ev->time = (uint32_t)strtoul(when + ev->by_frame, NULL, 10);
        ev->hold = hold;
        if (strcmp(cmd, "key") == 0 && n >= 3) {
            ev->cmd = 0;
            ev->arg = (uint32_t)key_by_name(a1);
        } else if (strcmp(cmd, "pad") == 0 && n >= 3) {
            ev->cmd = 2;
            ev->arg = (uint32_t)strtoul(a1, NULL, 16);
        } else if (strcmp(cmd, "stick") == 0 && n >= 3) {
            ev->cmd = 7;
            ev->arg = (uint32_t)atoi(a1);
        } else if (strcmp(cmd, "shot") == 0) {
            ev->cmd = 4;
        } else if (strcmp(cmd, "term") == 0) {
            ev->cmd = 5;
        } else if (strcmp(cmd, "quit") == 0) {
            ev->cmd = 6;
        } else {
            fprintf(stderr, "mister: bad script line: %s", line);
            continue;
        }
        script_count++;
    }
    fclose(f);
    printf("mister: %d script events from %s\n", script_count, path);
}

static void script_do(int cmd, uint32_t arg) {
    switch (cmd) {
    case 0:
    case 1:
        if (arg < NUM_KEYS) {
            script_keys[arg] = cmd == 0;
        }
        break;
    case 2:
        script_pad |= arg;
        break;
    case 3:
        script_pad &= ~arg;
        break;
    case 4:
        MiSTer_WriteScreenshot();
        break;
    case 5:
        printf("mister: script: SIGTERM\n");
        raise(SIGTERM);
        break;
    case 6:
        printf("mister: script: quit\n");
        exit(0);
    case 7:
        script_stick = (int)arg;
        break;
    case 8:
        script_stick = 0;
        break;
    }
}

static void run_script(void) {
    uint32_t now = MiSTer_Millis();
    unsigned i;

    for (i = 0; i < sizeof(script_release) / sizeof(script_release[0]); i++) {
        if (script_release[i].cmd != 0 && now >= script_release[i].at) {
            script_do(script_release[i].cmd, script_release[i].arg);
            script_release[i].cmd = 0;
        }
    }
    while (script_pos < script_count) {
        script_event* ev = &script[script_pos];

        if (ev->by_frame ? MiSTer_FrameCount() < ev->time : now < ev->time) {
            break;
        }
        script_pos++;
        script_do(ev->cmd, ev->arg);
        if (ev->cmd == 0 || ev->cmd == 2 || ev->cmd == 7) {
            for (i = 0; i < sizeof(script_release) / sizeof(script_release[0]); i++) {
                if (script_release[i].cmd == 0) {
                    script_release[i].cmd = ev->cmd + 1;
                    script_release[i].arg = ev->arg;
                    script_release[i].at = now + ev->hold;
                    break;
                }
            }
        }
    }
}

static void init_ascii(void) {
    static const char digits[] = "0123456789";
    int i;

    for (i = 0; i < 10; i++) {
        gASCII_table[11 + i] = digits[i];
    }
    for (i = 0; i < 26; i++) {
        gASCII_table[21 + i] = 'a' + i;
    }
    gASCII_table[48] = '-';
    gASCII_table[49] = '=';
    gASCII_table[50] = 0x7f;
    gASCII_table[51] = '\r';
    gASCII_table[52] = '\r';
    gASCII_table[53] = '\t';
    gASCII_table[58] = '.';
    gASCII_table[59] = ',';
    gASCII_table[63] = 0x1b;
    gASCII_table[106] = ' ';
    memcpy(gASCII_shift_table, gASCII_table, sizeof(gASCII_table));
    for (i = 0; i < 26; i++) {
        gASCII_shift_table[21 + i] = 'A' + i;
    }
}

void MiSTer_InputInit(void) {
    const char* env = getenv("C2_MISTER_SCRIPT");

    init_ascii();
    if (env != NULL) {
        load_script(env);
    }
}

void MiSTer_HostKey(int sdl_scancode, int down) {
    if (sdl_scancode >= 0 && sdl_scancode < 512) {
        host_keys[sdl_scancode] = down != 0;
    }
}

void MiSTer_HostMouse(int x, int y, int buttons, int have_buttons) {
    mouse_x = x;
    mouse_y = y;
    if (have_buttons) {
        mouse_buttons = buttons;
    }
}

/* once a frame, after the swap */
void MiSTer_InputFrame(void) {
    run_script();
}

static int scancode_down(int hid) {
    return hid > 0 && hid < 512 && (host_keys[hid] || core_keys[hid]);
}

/* a press that must not be missed: down while the button is, and until the game had two frames with it */
typedef struct {
    int was_down;
    int held;
    unsigned frame;
    uint32_t ms;
} latch;

static int latched(latch* l, int down) {
    uint32_t now = MiSTer_Millis();

    if (down && !l->was_down) {
        l->held = 1;
        l->frame = MiSTer_FrameCount();
        l->ms = now;
    }
    l->was_down = down;
    if (l->held && !down && (MiSTer_FrameCount() - l->frame >= 2 || now - l->ms >= 300)) {
        l->held = 0;
    }
    return down || l->held;
}

static void press(unsigned char* down, int key) {
    if (key >= 0 && key < NUM_KEYS) {
        down[key] = 1;
    }
}

/* the key the game has bound to a control */
static void press_slot(unsigned char* down, int slot) {
    press(down, gKey_mapping[slot]);
}

static int racing(void) {
    return gProgram_state.racing && !gInterface_within_race_mode;
}

/* the left stick's x as the core gives it (-128 .. 127), and whether it was ever pushed (a pad with a stick) */
static int stick_x, stick_seen;

#define STICK_DEAD 12 /* of 128: the stick at rest */

static int analog_steering(void) {
    static int on = -1;

    if (on < 0) {
        const char* env = getenv("C2_MISTER_ANALOG");
        on = env == NULL || atoi(env) != 0;
    }
    return on;
}

static void read_core(unsigned char* down) {
    static latch pause_latch, ok_latch, back_latch;
    mh_input in;
    uint32_t joy;
    int i, left = 0, right = 0, menu_ok = 0, menu_back = 0, dx, dy;

    memset(&in, 0, sizeof(in));
    if (MH_IsOpen()) {
        if (!MH_CheckAlive()) {
            /* the core is gone without a signal: the same way out */
            MiSTer_RequestQuit();
        }
        MH_ReadInput(&in);
        memset(core_keys, 0, sizeof(core_keys));
        for (i = 0; i < 512; i++) {
            if (in.keys[i >> 5] & (1u << (i & 31))) {
                int hid = MH_KeyToHID(i);
                if (hid > 0 && hid < 512) {
                    core_keys[hid] = 1;
                }
            }
        }
        if (!mouse_initialized) {
            mouse_initialized = 1;
            last_mouse_acc_x = in.mouse_x;
            last_mouse_acc_y = in.mouse_y;
        }
        dx = in.mouse_x - last_mouse_acc_x;
        dy = in.mouse_y - last_mouse_acc_y;
        last_mouse_acc_x = in.mouse_x;
        last_mouse_acc_y = in.mouse_y;
        mouse_x += dx * 2;
        mouse_y -= dy * 2;
        mouse_x = mouse_x < 0 ? 0 : (mouse_x >= SCREEN_WIDTH ? SCREEN_WIDTH - 1 : mouse_x);
        mouse_y = mouse_y < 0 ? 0 : (mouse_y >= SCREEN_HEIGHT ? SCREEN_HEIGHT - 1 : mouse_y);
        mouse_buttons = in.mouse_buttons;
        MH_ReadTriggers(&left, &right);
    }
    joy = in.joystick[0] | script_pad;
    /* the left stick: in a race it steers by how far it is pushed (PDSetKeysFromJoystick, below) once it has been
     * moved at all; as left and right keys in the menus, and in a race with C2_MISTER_ANALOG=0 */
    stick_x = script_stick != 0 ? script_stick : in.analog_lx[0];
    if (stick_x < -STICK_THRESHOLD || stick_x > STICK_THRESHOLD) {
        stick_seen = 1;
    }
    if (!(racing() && analog_steering() && stick_seen)) {
        if (stick_x < -STICK_THRESHOLD) {
            joy |= MH_JOY_LEFT;
        } else if (stick_x > STICK_THRESHOLD) {
            joy |= MH_JOY_RIGHT;
        }
    }
    /* The menus' OK and Back. On the SS1 the pad's A, read as the library's Menu OK (MH_MenuButtonsPressed: the
     * physical button, from Linux), confirmed the skill dialog back to the race list instead of into the race,
     * where the keyboard's Return and the pad's Start went on (2026-12-29); what else that press carried is not
     * known. So the menus go by the core's own buttons as the race does: A (the handbrake's button) takes, B (the
     * accelerator's) goes back. C2_MISTER_MENUBUTTONS=1: the library's buttons besides, as before. */
    {
        static int library_buttons = -1;

        if (library_buttons < 0) {
            const char* env = getenv("C2_MISTER_MENUBUTTONS");
            library_buttons = env != NULL && atoi(env) != 0;
        }
        if (library_buttons && MH_IsOpen()) {
            MH_MenuButtonsPressed(in.osd_status, joy, &menu_ok, &menu_back);
        }
        if (!racing()) {
            menu_ok = menu_ok || (joy & JOY_HANDBRAKE) != 0;
            menu_back = menu_back || (joy & JOY_ACCELERATE) != 0;
        }
    }
    menu_ok = latched(&ok_latch, menu_ok || (joy & JOY_MENU_OK) != 0);
    menu_back = latched(&back_latch, menu_back || (joy & JOY_MENU_BACK) != 0);
    i = latched(&pause_latch, (joy & JOY_PAUSE) != 0);

    if (racing()) {
        if (joy & MH_JOY_LEFT) {
            press_slot(down, SLOT_LEFT);
        }
        if (joy & MH_JOY_RIGHT) {
            press_slot(down, SLOT_RIGHT);
        }
        if ((joy & JOY_ACCELERATE) || right > TRIGGER_THRESHOLD) {
            press_slot(down, SLOT_ACCELERATE);
        }
        if ((joy & JOY_BRAKE) || left > TRIGGER_THRESHOLD) {
            press_slot(down, SLOT_BRAKE);
        }
        if (joy & JOY_HANDBRAKE) {
            press_slot(down, SLOT_HANDBRAKE);
        }
        if (joy & JOY_VIEW) {
            press_slot(down, SLOT_COCKPIT);
        }
        if (joy & JOY_REPAIR) {
            press_slot(down, SLOT_REPAIR);
        }
        if (joy & JOY_RECOVER) {
            press_slot(down, SLOT_RECOVERY);
        }
        if (joy & JOY_MAP) {
            press_slot(down, SLOT_MAP);
        }
        if (i) {
            press_slot(down, SLOT_ESCAPE);
        }
    } else {
        /* up and down only in the menus: in a race they are no control of the car */
        if (in.analog_ly[0] < -STICK_THRESHOLD) {
            joy |= MH_JOY_UP;
        } else if (in.analog_ly[0] > STICK_THRESHOLD) {
            joy |= MH_JOY_DOWN;
        }
        if (joy & MH_JOY_LEFT) {
            press(down, KEY_LEFT);
        }
        if (joy & MH_JOY_RIGHT) {
            press(down, KEY_RIGHT);
        }
        if (joy & MH_JOY_UP) {
            press(down, KEY_UP);
        }
        if (joy & MH_JOY_DOWN) {
            press(down, KEY_DOWN);
        }
        if (menu_ok || i) {
            press(down, KEY_RETURN);
        }
        if (menu_back) {
            press(down, KEY_ESCAPE);
        }
    }
}

static void push_char(int c) {
    if (char_count >= (int)sizeof(char_buffer)) {
        memmove(char_buffer, char_buffer + 1, sizeof(char_buffer) - 1);
        char_count = sizeof(char_buffer) - 1;
    }
    char_buffer[char_count++] = (char)c;
}

/* every key of the game: down or not */
static void scan_keys(unsigned char* down) {
    int i;

    memset(down, 0, NUM_KEYS);
    MiSTer_PumpEvents();
    /* (also here, not only once a frame: the game waits for a key's release in loops that swap no frames) */
    run_script();
    read_core(down);
    for (i = 0; i < NUM_KEYS; i++) {
        if (key_hid[i] != 0 && key_hid[i] != HID_PAIR && scancode_down(key_hid[i])) {
            down[i] = 1;
        }
        if (script_keys[i]) {
            down[i] = 1;
        }
    }
    down[KEY_SHIFT_ANY] |= down[8] | down[5];
    down[KEY_ALT_ANY] |= down[9] | down[6];
    down[KEY_CTRL_ANY] |= down[10] | down[7];
    down[KEY_CTRL_ANY_2] = down[KEY_CTRL_ANY];
    /* what was typed, for the game's text entry: printable keys as they go down */
    for (i = 4; i < NUM_KEYS; i++) {
        if (down[i] && !key_was_down[i]) {
            int c = down[KEY_SHIFT_ANY] ? gASCII_shift_table[i] : gASCII_table[i];
            if (c > 0x1f && c != 0x7f) {
                push_char(c);
            }
        }
        key_was_down[i] = down[i];
    }
}

void PDSetKeyArray(int* pKeys, int pMark) {
    unsigned char down[NUM_KEYS];
    int i;

    MiSTer_CheckQuit();
    gKeys_pressed = 0;
    scan_keys(down);
    for (i = 0; i < NUM_KEYS; i++) {
        if (down[i]) {
            pKeys[i] = pMark;
            if (i >= 4) {
                gKeys_pressed = gKeys_pressed << 8 | (i + 1);
            }
        } else if (pKeys[i] == pMark) {
            pKeys[i] = 0;
        }
    }
}

int PDGetKeyboardCharacter(void) {
    unsigned char down[NUM_KEYS];
    int c;

    scan_keys(down);
    if (char_count == 0) {
        return 0;
    }
    c = (unsigned char)char_buffer[0];
    char_count--;
    memmove(char_buffer, char_buffer + 1, char_count);
    return c;
}

void PDClearKeyboardBuffer(void) {
    char_count = 0;
}

int PDGetASCIIFromKey(int pKey) {
    if (PDKeyDown(0)) {
        return gASCII_shift_table[pKey];
    }
    return gASCII_table[pKey];
}

void PDGetMousePosition(int* pX, int* pY) {
    *pX = mouse_x;
    *pY = mouse_y;
}

void PDMouseButtons(int* pLeftButtonDown, int* pRightButtonDown) {
    *pLeftButtonDown = mouse_buttons & 1;
    if (pRightButtonDown != NULL) {
        *pRightButtonDown = (mouse_buttons >> 1) & 1;
    }
}

int PDGetMouseClickPosition(int* pX_coord, int* pY_coord) {
    (void)pX_coord;
    (void)pY_coord;
    return 0;
}

/*
 * The game's own joystick support (DirectInput in the original): none. The pad
 * arrives as keys, above.
 */
void PDReadJoysticks(void) {
}

int GetDirectInputJoy1X(void) {
    return -1;
}

int GetDirectInputJoy1Y(void) {
    return -1;
}

tU32 PDGetJoy1Button1(void) {
    return 0;
}

tU32 PDGetJoy1Button2(void) {
    return 0;
}

tU32 PDGetJoy1Button3(void) {
    return 0;
}

tU32 PDGetJoy1Button4(void) {
    return 0;
}

int PDGetJoy1X(void) {
    return -1;
}

int PDGetJoy1Y(void) {
    return -1;
}

tU32 PDGetJoy2Button1(void) {
    return 0;
}

tU32 PDGetJoy2Button2(void) {
    return 0;
}

tU32 PDGetJoy2Button3(void) {
    return 0;
}

tU32 PDGetJoy2Button4(void) {
    return 0;
}

int PDGetJoy2X(void) {
    return -1;
}

int PDGetJoy2Y(void) {
    return -1;
}

void PDInitJoysticks(void) {
}

void FUN_0045a0c0(void) {
}

void PDPlayFFBEffect(const char* effectName) {
    (void)effectName;
}

int SetJoystickFFBCollisionForce(long pMagnitude, long pDirection) {
    (void)pMagnitude;
    (void)pDirection;
    return 0;
}

int PDIsJoystickAvailable(int pIndex) {
    (void)pIndex;
    return 0;
}

int PDIsJoystickDPadEnabled(void) {
    return 0;
}

int ToggleJoystickYInvert(void) {
    return 0;
}

void SetAllFFBEffectsGain(int pGain) {
    (void)pGain;
}

int SetJoystickFFBForce(int pMagnitude) {
    (void)pMagnitude;
    return 0;
}

int SetJoystickFFBSteeringForce(int pMagnitude) {
    (void)pMagnitude;
    return 0;
}

int IncreaseJoystickFFBGain(void) {
    return 0;
}

int PDEnableJoysticks(void) {
    return 0;
}

tButtonJoystickInfo* PDGetCurrentJoystickData(void) {
    return NULL;
}

const char* GetCurrentJoystickName(void) {
    return "";
}

tU32 PDGetJoystickButtonStates(void) {
    return 0;
}

/*
 * Called at every poll after the game has reset its joystick array (SetJoystickArrays: all -1, no joystick). The
 * game's own analog steering reads entries 0 (left) and 1 (right), 0 .. 65535, and sets the wheels to the square
 * of that share of the full lock (ControlCar4), unless a steering key is down (PollCarControls): so the stick
 * steers by how far it is pushed and the d-pad still steers as keys. At rest both are 0: the wheels straight.
 */
void PDSetKeysFromJoystick(int* keys) {
    int amount;

    (void)keys;
    if (!racing() || !analog_steering() || !stick_seen) {
        return;
    }
    amount = stick_x < 0 ? -stick_x : stick_x;
    amount = amount <= STICK_DEAD ? 0 : (amount - STICK_DEAD) * 65535 / (127 - STICK_DEAD);
    if (amount > 65535) {
        amount = 65535;
    }
    gJoy_array[0] = stick_x < 0 ? amount : 0;
    gJoy_array[1] = stick_x > 0 ? amount : 0;
    /* C2_MISTER_STATS: what the stick gives and what the game made of it (the car's curvature of the last frame) */
    if (amount > 0) {
        static int stats = -1;
        static uint32_t last;
        uint32_t now = MiSTer_Millis();

        if (stats < 0) {
            stats = getenv("C2_MISTER_STATS") != NULL;
        }
        if (stats && now - last >= 500) {
            last = now;
            printf("mister: stick %d: left %d, right %d of 65535; the car's curvature %.4f of %.4f\n", stick_x, gJoy_array[0],
                gJoy_array[1], gProgram_state.current_car.curvature, gProgram_state.current_car.maxcurve);
        }
    }
}

// MiSTer (2026-11-19): the Game Controller Setup menu shared by the jfbuild ports. See
// misterpad.h. Modelled on EDuke32's Game Controller Setup (Jess: "make each core's in
// game menu include options for game controller setup ... similar to Age of Evil").
//
// "Build Engine & Tools" Copyright (c) 1993-1997 Ken Silverman
// Ken Silverman's official web site: "http://www.advsys.net/ken"
// See the included license file "BUILDLIC.TXT" for license info.
// This file has been modified from Ken Silverman's original release

#include "build.h"
#include "pragmas.h"
#include "misterpad.h"

#include <mister_hybrid.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char textfont[2048];

// ---- settings ----
enum { FN_NONE, FN_TURN, FN_LOOK, FN_STRAFE, FN_MOVE, FN_ACTION0 };   // FN_ACTION0 + n: digital action n
static struct {
    int use;                     // Use Controller
    int hsens, vsens;            // 25..1000 = 0.25..10.00, 500 = 5.00 = as the game has it
    int invert;                  // Inverted Aiming
    int aimweight, viewcenter;   // 0..8
    int aimassist;               // 0/1
    int button[MISTERPAD_NUMBUTTONS];      // physical button -> action 0..7, -1 none
    int axisfn[MISTERPAD_NUMAXES];         // FN_*
    int axisinv[MISTERPAD_NUMAXES];
} cfg;

static const char *const physname[MISTERPAD_NUMBUTTONS] = { "A", "B", "X", "Y", "L", "R", "Select", "Start", "L3", "R3" };
// core button i (SDL joystick button i, the J1 list) <-> physical name: jn "R,B,A,L,Y,X,Select,Start"
static const int corebutton_of_phys[8] = { 2, 1, 5, 4, 3, 0, 6, 7 };   // A=core 2, B=1, X=5, Y=4, L=3, R=0, Select=6, Start=7
static const char *actionname[MISTERPAD_NUMACTIONS] = { "Fire", "Open", "Jump", "Crouch", "Next Weapon", "Use Item", "Map", "Menu" };
static const char *const axisname[MISTERPAD_NUMAXES] = { "Left Stick X", "Left Stick Y", "Right Stick X", "Right Stick Y", "L2", "R2" };
static const char *const fnname[5] = { "-None-", "Turning", "Looking", "Strafing", "Moving" };

static void defaults(void)
{
    int i;
    memset(&cfg, 0, sizeof cfg);
    cfg.use = 1; cfg.hsens = 500; cfg.vsens = 500; cfg.invert = 0;
    cfg.aimweight = 8; cfg.viewcenter = 8; cfg.aimassist = 1;
    for (i = 0; i < 8; i++) cfg.button[i] = corebutton_of_phys[i];   // as the core maps them
    cfg.button[8] = cfg.button[9] = -1;
    cfg.axisfn[0] = FN_STRAFE; cfg.axisfn[1] = FN_MOVE; cfg.axisfn[2] = FN_TURN; cfg.axisfn[3] = FN_LOOK;
    cfg.axisfn[4] = FN_NONE; cfg.axisfn[5] = FN_NONE;
}

#define CFGFILE "misterpad.cfg"
static void save(void)
{
    FILE *f = fopen(CFGFILE, "w");
    int i;
    if (!f) return;
    fprintf(f, "; MiSTer Game Controller Setup (Select+Start in the game)\n");
    fprintf(f, "use %d\nhsens %d\nvsens %d\ninvert %d\naimweight %d\nviewcenter %d\naimassist %d\n",
            cfg.use, cfg.hsens, cfg.vsens, cfg.invert, cfg.aimweight, cfg.viewcenter, cfg.aimassist);
    for (i = 0; i < MISTERPAD_NUMBUTTONS; i++) fprintf(f, "button%d %d\n", i, cfg.button[i]);
    for (i = 0; i < MISTERPAD_NUMAXES; i++) fprintf(f, "axis%d %d %d\n", i, cfg.axisfn[i], cfg.axisinv[i]);
    fclose(f);
}

static void load(void)
{
    FILE *f = fopen(CFGFILE, "r");
    char line[128], key[32];
    int a, b, n;
    defaults();
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        if (line[0] == ';') continue;
        if (sscanf(line, "%31s %d %d", key, &a, &b) < 2) continue;
        if (!strcmp(key, "use")) cfg.use = !!a;
        else if (!strcmp(key, "hsens")) cfg.hsens = a < 25 ? 25 : a > 1000 ? 1000 : a;
        else if (!strcmp(key, "vsens")) cfg.vsens = a < 25 ? 25 : a > 1000 ? 1000 : a;
        else if (!strcmp(key, "invert")) cfg.invert = !!a;
        else if (!strcmp(key, "aimweight")) cfg.aimweight = a < 0 ? 0 : a > 8 ? 8 : a;
        else if (!strcmp(key, "viewcenter")) cfg.viewcenter = a < 0 ? 0 : a > 8 ? 8 : a;
        else if (!strcmp(key, "aimassist")) cfg.aimassist = !!a;
        else if (sscanf(key, "button%d", &n) == 1 && n >= 0 && n < MISTERPAD_NUMBUTTONS) cfg.button[n] = a < -1 || a >= 8 ? -1 : a;
        else if (sscanf(key, "axis%d", &n) == 1 && n >= 0 && n < MISTERPAD_NUMAXES) {
            cfg.axisfn[n] = a < 0 || a >= FN_ACTION0 + 8 ? FN_NONE : a;
            cfg.axisinv[n] = !!b;
        }
    }
    fclose(f);
}

void misterpad_setactions(const char *const names[MISTERPAD_NUMACTIONS])
{
    int i;
    if (!names) return;
    for (i = 0; i < MISTERPAD_NUMACTIONS; i++)
        if (names[i]) actionname[i] = names[i];
}

// ---- raw input ----
static int rawaxis[4];
static unsigned int rawbuttons;
static int rawhat;
static int viewx, viewy, viewang, viewhoriz = 100, viewvalid;

void misterpad_init(void) { load(); }
void misterpad_rawaxis(int axis, int value) { if (axis >= 0 && axis < 4) rawaxis[axis] = value; }
int misterpad_rawaxisvalue(int axis) { return (axis >= 0 && axis < 4) ? rawaxis[axis] : 0; }
void misterpad_rawbuttons(unsigned int buttons) { rawbuttons = buttons; }
void misterpad_rawhat(int hat) { rawhat = hat; }
void misterpad_view(int x, int y, int ang, int horiz) { viewx = x; viewy = y; viewang = ang; viewhoriz = horiz; viewvalid = 1; }

// physical button p down? core buttons 0..7 are SDL buttons 0..7; L3/R3 from the library
static int physdown(int p)
{
    int l = 0, r = 0;
    if (p < 8) return (rawbuttons >> corebutton_of_phys[p]) & 1;
    MH_ReadStickButtons(&l, &r);
    return p == 8 ? l : r;
}

static int triggers(int which)   // 0 L2, 1 R2: 0..255 -> 0..32767
{
    int l = 0, r = 0;
    MH_ReadTriggers(&l, &r);
    return ((which ? r : l) * 32767) / 255;
}

static int axisvalue(int i)   // the physical input i as -32768..32767 (triggers 0..32767)
{
    int v = i < 4 ? rawaxis[i] : triggers(i - 4);
    return cfg.axisinv[i] ? -v : v;
}

// ---- the menu ----
enum { PAGE_MAIN, PAGE_BUTTONS, PAGE_ADVANCED, PAGE_AXES, PAGE_AXIS };
static int menuopen, page, cursor[5], axispick;
static unsigned int lastbuttons; static int lasthat, combo;

int misterpad_menuopen(void) { return menuopen; }
int misterpad_blockdpad(void) { return menuopen; }
void misterpad_open(void) { menuopen = 1; page = PAGE_MAIN; memset(cursor, 0, sizeof cursor); }

static int pageitems(void)
{
    switch (page) {
    case PAGE_MAIN: return 6;
    case PAGE_BUTTONS: return MISTERPAD_NUMBUTTONS;
    case PAGE_ADVANCED: return 4;
    case PAGE_AXES: return MISTERPAD_NUMAXES;
    case PAGE_AXIS: return 2;
    }
    return 1;
}

static void change(int dir)   // left/right on the current item
{
    int *c = &cursor[page];
    switch (page) {
    case PAGE_MAIN:
        if (*c == 0) cfg.use = !cfg.use;
        else if (*c == 1) { cfg.hsens += 25 * dir; if (cfg.hsens < 25) cfg.hsens = 25; if (cfg.hsens > 1000) cfg.hsens = 1000; }
        else if (*c == 2) { cfg.vsens += 25 * dir; if (cfg.vsens < 25) cfg.vsens = 25; if (cfg.vsens > 1000) cfg.vsens = 1000; }
        else if (*c == 3) cfg.invert = !cfg.invert;
        break;
    case PAGE_BUTTONS:
        cfg.button[*c] += dir;
        if (cfg.button[*c] < -1) cfg.button[*c] = MISTERPAD_NUMACTIONS - 1;
        if (cfg.button[*c] >= MISTERPAD_NUMACTIONS) cfg.button[*c] = -1;
        break;
    case PAGE_ADVANCED:
        if (*c == 0) { cfg.aimweight += dir; if (cfg.aimweight < 0) cfg.aimweight = 0; if (cfg.aimweight > 8) cfg.aimweight = 8; }
        else if (*c == 1) { cfg.viewcenter += dir; if (cfg.viewcenter < 0) cfg.viewcenter = 0; if (cfg.viewcenter > 8) cfg.viewcenter = 8; }
        else if (*c == 2) cfg.aimassist = !cfg.aimassist;
        break;
    case PAGE_AXIS:
        if (*c == 0) {
            cfg.axisfn[axispick] += dir;
            if (cfg.axisfn[axispick] < 0) cfg.axisfn[axispick] = FN_ACTION0 + MISTERPAD_NUMACTIONS - 1;
            if (cfg.axisfn[axispick] >= FN_ACTION0 + MISTERPAD_NUMACTIONS) cfg.axisfn[axispick] = 0;
        } else cfg.axisinv[axispick] = !cfg.axisinv[axispick];
        break;
    }
}

static void enter(void)   // OK on the current item
{
    int c = cursor[page];
    if (page == PAGE_MAIN && c == 4) page = PAGE_BUTTONS;
    else if (page == PAGE_MAIN && c == 5) page = PAGE_ADVANCED;
    else if (page == PAGE_ADVANCED && c == 3) page = PAGE_AXES;
    else if (page == PAGE_AXES) { axispick = c; page = PAGE_AXIS; }
    else change(1);
}

static void back(void)
{
    if (page == PAGE_MAIN) { menuopen = 0; save(); }
    else if (page == PAGE_AXIS) page = PAGE_AXES;
    else if (page == PAGE_AXES) page = PAGE_ADVANCED;
    else page = PAGE_MAIN;
}

// the menu's own input, from the raw buttons and hat (edges); Select+Start toggles it
static void menuinput(void)
{
    unsigned int pressed = rawbuttons & ~lastbuttons;
    int hatpressed = rawhat & ~lasthat;
    int sel = physdown(6), sta = physdown(7);

    if (sel && sta) {
        if (!combo) { combo = 1; if (menuopen) back(), menuopen = 0, save(); else misterpad_open(); }
    } else combo = 0;
    if (menuopen && !combo) {
        // OK: the library's Menu OK (SDL button 28), the core's own Menu OK (button 8:
        // on a pad without a MiSTer mapping that is where the pad's A arrives; Jess,
        // 2026-11-19: "A on button assignment doesn't trigger any action") or the core's
        // "A"; Back likewise (29, 9, "B")
        int ok = (pressed >> 8) & 1, bk = (pressed >> 9) & 1, n = pageitems();
        // the library's bits only while no core button is down: on Jess's pad (no MiSTer
        // mapping) the A button is the core's "A" and, a frame later, the library's Back,
        // which left the page it had just entered (log, 2026-11-19)
        if (!(rawbuttons & 0xff)) { ok |= (pressed >> 28) & 1; bk |= (pressed >> 29) & 1; }
        if (pressed & (1u << corebutton_of_phys[0])) ok = 1;   // A
        if (pressed & (1u << corebutton_of_phys[1])) bk = 1;   // B
        if (hatpressed & 1) cursor[page] = (cursor[page] + n - 1) % n;          // SDL_HAT_UP
        if (hatpressed & 4) cursor[page] = (cursor[page] + 1) % n;              // SDL_HAT_DOWN
        if (hatpressed & 8) change(-1);                                         // SDL_HAT_LEFT
        if (hatpressed & 2) change(1);                                          // SDL_HAT_RIGHT
        if (ok) enter();
        if (bk) back();
    }
    lastbuttons = rawbuttons; lasthat = rawhat;
}

// ---- what the game gets ----
unsigned int misterpad_actions(void)
{
    unsigned int acts = 0;
    int p, i;
    menuinput();
    if (!cfg.use || menuopen) return 0;
    for (p = 0; p < MISTERPAD_NUMBUTTONS; p++)
        if (cfg.button[p] >= 0 && physdown(p)) acts |= 1u << cfg.button[p];
    for (i = 0; i < MISTERPAD_NUMAXES; i++)
        if (cfg.axisfn[i] >= FN_ACTION0 && axisvalue(i) > 16384) acts |= 1u << (cfg.axisfn[i] - FN_ACTION0);
    return acts;
}

static int clamp16(int v) { return v < -32767 ? -32767 : v > 32767 ? 32767 : v; }

void misterpad_axes(int out[4])
{
    int strafe = 0, move = 0, turn = 0, look = 0, i;
    if (!cfg.use || menuopen) { out[0] = out[1] = out[2] = out[3] = 0; return; }
    for (i = 0; i < MISTERPAD_NUMAXES; i++) {
        int v = axisvalue(i);
        switch (cfg.axisfn[i]) {
        case FN_STRAFE: strafe += v; break;
        case FN_MOVE: move += v; break;
        case FN_TURN: turn += v; break;
        case FN_LOOK: look += v; break;
        }
    }
    // weighted aiming: the right stick's minor axis is held back towards the major one
    if (cfg.aimweight && (turn || look)) {
        int at = abs(turn), al = abs(look);
        float w = cfg.aimweight / 8.0f;
        if (at > al) look = (int)(look * (1.0f - w * (1.0f - (float)al / at)));
        else if (al > at) turn = (int)(turn * (1.0f - w * (1.0f - (float)at / al)));
    }
    // sensitivities (5.00 = as the game has it) and inverted aiming
    turn = clamp16((int)((long long)turn * cfg.hsens / 500));
    look = clamp16((int)((long long)look * cfg.vsens / 500));
    if (cfg.invert) look = -look;
    // view centering: moving without looking brings the view back to level
    if (cfg.viewcenter && viewvalid && abs(move) > 8192 && look == 0 && viewhoriz != 100) {
        int d = viewhoriz - 100;                     // > 0: looking up; the games read look as "stick down = look down" (positive)
        look = clamp16(d * 160 * cfg.viewcenter / 8);
    }
    // aim assist: turning slows down while something stands near the crosshair
    if (cfg.aimassist && viewvalid && turn) {
        for (i = 0; i < MAXSPRITES; i++) {
            int dx, dy, dist, da;
            if (sprite[i].statnum >= MAXSTATUS || !(sprite[i].cstat & 1) || (sprite[i].cstat & 48)) continue;
            dx = sprite[i].x - viewx; dy = sprite[i].y - viewy;
            dist = klabs(dx) + klabs(dy);
            if (dist < 512 || dist > 8192) continue;
            da = ((getangle(dx, dy) - viewang + 1024) & 2047) - 1024;
            if (klabs(da) < 40) { turn = turn * 11 / 20; break; }
        }
    }
    out[0] = clamp16(strafe); out[1] = clamp16(move); out[2] = turn; out[3] = look;
}

// ---- drawing ----
static int nearest(int r, int g, int b)   // palette index nearest a 0..255 colour
{
    int i, best = 0, bestd = 1 << 30;
    for (i = 0; i < 256; i++) {
        int dr = (palette[i * 3] << 2) - r, dg = (palette[i * 3 + 1] << 2) - g, db = (palette[i * 3 + 2] << 2) - b;
        int d = dr * dr + dg * dg + db * db;
        if (d < bestd) { bestd = d; best = i; }
    }
    return best;
}

static void text(unsigned char *frame, int pitch, int w, int h, int x, int y, int sx, int sy, const char *s, int col)
{
    for (; *s; s++, x += 8 * sx) {
        int cx, cy;
        const unsigned char *g = textfont + ((unsigned char)*s << 3);
        for (cy = 0; cy < 8; cy++)
            for (cx = 0; cx < 8; cx++)
                if (g[cy] & (128 >> cx)) {
                    int px, py;
                    for (py = 0; py < sy; py++)
                        for (px = 0; px < sx; px++) {
                            int X = x + cx * sx + px, Y = y + cy * sy + py;
                            if (X >= 0 && X < w && Y >= 0 && Y < h) frame[Y * pitch + X] = col;
                        }
                }
    }
}

static void itemtext(int i, char *label, char *value)
{
    label[0] = value[0] = 0;
    switch (page) {
    case PAGE_MAIN:
        switch (i) {
        case 0: strcpy(label, "Use Controller:"); strcpy(value, cfg.use ? "Yes" : "No"); break;
        case 1: strcpy(label, "Horizontal Sensitivity:"); sprintf(value, "%d.%02d", cfg.hsens / 100, cfg.hsens % 100); break;
        case 2: strcpy(label, "Vertical Sensitivity:"); sprintf(value, "%d.%02d", cfg.vsens / 100, cfg.vsens % 100); break;
        case 3: strcpy(label, "Inverted Aiming:"); strcpy(value, cfg.invert ? "Yes" : "No"); break;
        case 4: strcpy(label, "Button Assignment"); break;
        case 5: strcpy(label, "Advanced"); break;
        }
        break;
    case PAGE_BUTTONS:
        sprintf(label, "%s:", physname[i]);
        strcpy(value, cfg.button[i] < 0 ? "-None-" : actionname[cfg.button[i]]);
        break;
    case PAGE_ADVANCED:
        switch (i) {
        case 0: strcpy(label, "Weighted Aiming:"); strcpy(value, cfg.aimweight == 8 ? "Maximum" : cfg.aimweight == 0 ? "Off" : ""); if (!value[0]) sprintf(value, "%d", cfg.aimweight); break;
        case 1: strcpy(label, "View Centering:"); strcpy(value, cfg.viewcenter == 8 ? "Maximum" : cfg.viewcenter == 0 ? "Off" : ""); if (!value[0]) sprintf(value, "%d", cfg.viewcenter); break;
        case 2: strcpy(label, "Aim Assist:"); strcpy(value, cfg.aimassist ? "On" : "Off"); break;
        case 3: strcpy(label, "Edit Analog Inputs"); break;
        }
        break;
    case PAGE_AXES:
        sprintf(label, "%s:", axisname[i]);
        strcpy(value, cfg.axisfn[i] < FN_ACTION0 ? fnname[cfg.axisfn[i]] : actionname[cfg.axisfn[i] - FN_ACTION0]);
        break;
    case PAGE_AXIS:
        if (i == 0) { strcpy(label, "Analog Function:"); strcpy(value, cfg.axisfn[axispick] < FN_ACTION0 ? fnname[cfg.axisfn[axispick]] : actionname[cfg.axisfn[axispick] - FN_ACTION0]); }
        else { strcpy(label, "Invert:"); strcpy(value, cfg.axisinv[axispick] ? "Yes" : "No"); }
        break;
    }
}

void misterpad_draw(unsigned char *frame, int pitch, int w, int h)
{
    static const char *const titles[5] = { "GAME CONTROLLER SETUP", "BUTTON ASSIGNMENT", "ADVANCED", "EDIT ANALOG INPUTS", "" };
    int sx = w >= 640 ? 2 : 1, sy = h >= 400 ? 2 : 1;
    int cw = 8 * sx, ch = 8 * sy, n = pageitems(), i;
    int boxw = 36 * cw, boxh = (n + 5) * (ch + 2), x0 = (w - boxw) / 2, y0 = (h - boxh) / 2;
    int black = nearest(0, 0, 0), white = nearest(255, 255, 255), yellow = nearest(255, 220, 60), gray = nearest(150, 150, 150), dark = nearest(40, 40, 60);
    char label[48], value[48], title[48];
    int X, Y;

    if (!menuopen) return;
    for (Y = y0 - 4; Y < y0 + boxh + 4; Y++)
        for (X = x0 - 4; X < x0 + boxw + 4; X++)
            if (X >= 0 && X < w && Y >= 0 && Y < h) frame[Y * pitch + X] = (X < x0 || X >= x0 + boxw || Y < y0 || Y >= y0 + boxh) ? white : dark;
    if (page == PAGE_AXIS) sprintf(title, "%s", axisname[axispick]); else strcpy(title, titles[page]);
    text(frame, pitch, w, h, x0 + (boxw - (int)strlen(title) * cw) / 2, y0 + 4, sx, sy, title, yellow);
    for (i = 0; i < n; i++) {
        int y = y0 + 4 + 2 * (ch + 2) + i * (ch + 2), sel = i == cursor[page];
        itemtext(i, label, value);
        text(frame, pitch, w, h, x0 + cw, y, sx, sy, sel ? ">" : " ", yellow);
        text(frame, pitch, w, h, x0 + 2 * cw, y, sx, sy, label, sel ? white : gray);
        text(frame, pitch, w, h, x0 + boxw - cw - (int)strlen(value) * cw, y, sx, sy, value, sel ? yellow : gray);
    }
    text(frame, pitch, w, h, x0 + cw, y0 + boxh - ch - 4, sx, sy, "A/Enter: change  B/Back: leave", gray);
    (void)black;
}

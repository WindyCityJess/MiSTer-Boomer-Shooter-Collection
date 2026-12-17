/* gfx_mister.cpp — Fast3D window manager for the MiSTer hybrid core (Turok: Dinosaur Hunter, turok-port).
 *
 * The MiSTer's ARM has no GPU and no display server. The hybrid SDL2 (ItsDanik/Hybrid_MiSTer, sdl2/)
 * gives a window whose surface is the core's frame (RGB565; the window size picks the core's video
 * mode, 320x240 here), presented once per video field when SDL_MISTER_VSYNC=1, and two virtual
 * joysticks (the core's buttons in its "J1" order, the sticks as axes 0..3, the triggers as axes
 * 4/5, the d-pad as hat 0), a keyboard and a mouse. This file is gfx_sdl2.cpp without the OpenGL
 * context: the software rasterizer (gfx_soft.cpp) draws the frame, swap_buffers_begin converts it
 * into the window surface and SDL_UpdateWindowSurface() hands it to the core.
 *
 * Input is the PC scheme of gfx_sdl2.cpp (the same rebindable keyboard/mouse tokens from config.c
 * and the same remappable pad actions from turok_padbinds.h), with the pad read through the SDL
 * joystick API instead of the game controller API: the hybrid SDL's joysticks carry no game
 * controller mapping. Button order follows the core's "jn" line: A, B, X, Y, L, R, Select, Start.
 *
 * MiSTer port, 2026-11-29 (WindyCityJess, written with AI assistance). GPL-2.0-or-later like the rest of port/fast3d. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include <unistd.h>
#include <time.h>

#include "platform.h"
#include "system.h"
#include "input.h"
#include "gfx_window_manager_api.h"
#include "gfx_screen_config.h"
#include "turok_binds.h"
#include "turok_padbinds.h"
#include "gfx_soft.h"

static SDL_Window *wnd = NULL;
static int window_width = 320;
static int window_height = 240;
static bool is_running = true;
static void (*on_fullscreen_changed_callback)(bool is_now_fullscreen);
static SDL_Joystick *g_joy = NULL;
static SDL_JoystickID g_joy_id = -1;
extern "C" uint64_t MH_OSDStatus(void);   /* the core's status bits 0..63 (the stick lines below, the cheats) */
static int target_fps = 0;             /* 0: the core's field rate paces us (SDL_MISTER_VSYNC) */
static uint64_t previous_time;
static uint64_t qpc_freq;
static long frames_presented = 0;
static int soft_stats = 0;

#define FRAME_INTERVAL_US_NUMERATOR 1000000
#define FRAME_INTERVAL_US_DENOMINATOR (target_fps)

/* saved PC settings (config.c) */
extern "C" { extern float g_cfg_mouse_sens; extern int g_cfg_mouse_invert, g_cfg_win_w, g_cfg_win_h, g_cfg_fullscreen; }
extern "C" { extern int g_turok_req_win_w, g_turok_req_win_h, g_turok_req_fullscreen, g_turok_req_dirty; }
extern "C" { extern int g_turok_internal_w, g_turok_internal_h; }
extern "C" { extern int g_turok_walk_mode; extern float g_look_yaw, g_look_pitch; extern int g_weapon_cycle;
             extern int g_quicksave_req, g_quickload_req; extern float g_turok_look_sens; }

/* ---- the joystick ------------------------------------------------------------------------------- */

static void open_joystick(void) {
    if (g_joy) return;
    const int n = SDL_NumJoysticks();
    for (int i = 0; i < n; i++) {
        g_joy = SDL_JoystickOpen(i);
        if (g_joy) {
            g_joy_id = SDL_JoystickInstanceID(g_joy);
            fprintf(stderr, "[mister] joystick %d open: %s, %d axes, %d buttons, %d hats, instance %d\n", i,
                    SDL_JoystickName(g_joy), SDL_JoystickNumAxes(g_joy), SDL_JoystickNumButtons(g_joy),
                    SDL_JoystickNumHats(g_joy), (int)g_joy_id);
            break;
        }
    }
}

static void close_joystick(void) {
    if (g_joy) { SDL_JoystickClose(g_joy); g_joy = NULL; g_joy_id = -1; }
}

/* ---- the window --------------------------------------------------------------------------------- */

static void map_jn(void);   /* below, with the input code */
extern "C" int MH_IsOpen(void);                                   /* the hybrid library (in the hybrid SDL) */
extern "C" int MH_GameLogo(const char *id, const char *title);

static void gfx_mister_init(const struct GfxWindowInitSettings *set) {
    window_width = (int)set->width > 0 ? (int)set->width : 320;
    window_height = (int)set->height > 0 ? (int)set->height : 240;
    { const char *m = getenv("TUROK_MISTER_MODE");   /* "320x240" (default), "320x200", "640x480" (interlaced) */
      int w = 0, h = 0;
      if (m && sscanf(m, "%dx%d", &w, &h) == 2 && w >= 256 && h >= 200 && w <= 640 && h <= 480) { window_width = w; window_height = h; } }

    const char *vs = getenv("TUROK_MISTER_VSYNC");
    SDL_SetHint("SDL_MISTER_VSYNC", vs && *vs ? vs : "1");
    SDL_SetHint("SDL_MISTER_DIRECT", "1");       /* every pixel of every frame is written: no copy */

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK) != 0) {
        sysFatalError("Could not init SDL:\n%s", SDL_GetError());
    }
    /* The game's logo on the purple screen (host version 17, Hybrid_MiSTer docs/game_logo.md): "Checking Game
     * Data...", "Game Data OK", then the logo, logos/TurokDinosaurHunter.mhl next to the program (package/logos/),
     * with "Loading Turok - Dinosaur Hunter..." under it. The launch script has checked the ROM already. The hybrid
     * SDL opened the core with the video (SDL_Init); without it (no core) this does nothing. 2026-12-08. */
    if (MH_IsOpen()) MH_GameLogo("TurokDinosaurHunter", "Turok - Dinosaur Hunter");
    SDL_JoystickEventState(SDL_ENABLE);

    wnd = SDL_CreateWindow(set->title ? set->title : "turok", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
                           window_width, window_height, SDL_WINDOW_SHOWN);
    if (!wnd) sysFatalError("Could not open the MiSTer window:\n%s", SDL_GetError());
    SDL_Surface *s = SDL_GetWindowSurface(wnd);
    if (!s) sysFatalError("No window surface:\n%s", SDL_GetError());
    fprintf(stderr, "[mister] window %dx%d, surface %dx%d %s pitch %d, vsync %s\n", window_width, window_height,
            s->w, s->h, SDL_GetPixelFormatName(s->format->format), s->pitch, vs && *vs ? vs : "1");

    g_turok_internal_w = g_turok_internal_h = 0;   /* 1:1, never an internal render scale */
    g_cfg_win_w = window_width;
    g_cfg_win_h = window_height;
    g_cfg_fullscreen = 0;

    { const char *fe = getenv("TUROK_FPS"); if (fe && *fe) target_fps = atoi(fe); }
    { const char *st = getenv("TUROK_SOFT_STATS"); soft_stats = st && atoi(st); }
    qpc_freq = SDL_GetPerformanceFrequency();
    map_jn();
    open_joystick();
}

static void gfx_mister_close(void) { is_running = false; }

static int gfx_mister_get_display_mode(int modenum, int *out_w, int *out_h) { (void)modenum; *out_w = window_width; *out_h = window_height; return 1; }
static int gfx_mister_get_current_display_mode(int *out_w, int *out_h) { *out_w = window_width; *out_h = window_height; return 1; }
static int gfx_mister_get_num_display_modes(void) { return 1; }
static int32_t gfx_mister_get_fullscreen_state(void) { return 1; }
static void gfx_mister_set_fullscreen_changed_callback(void (*cb)(bool)) { on_fullscreen_changed_callback = cb; }
static void gfx_mister_set_fullscreen(bool enable) { (void)enable; }
static void gfx_mister_set_fullscreen_exclusive(bool exc) { (void)exc; }
static void gfx_mister_set_fullscreen_flag(int32_t mode) { (void)mode; }
static int32_t gfx_mister_get_fullscreen_flag_mode(void) { return 0; }
static int32_t gfx_mister_get_maximized_state(void) { return 0; }
static void gfx_mister_set_maximize(bool enable) { (void)enable; }
static void gfx_mister_get_active_window_refresh_rate(uint32_t *refresh_rate) { *refresh_rate = 60; }
static void gfx_mister_set_cursor_visibility(bool visible) { SDL_ShowCursor(visible ? SDL_ENABLE : SDL_DISABLE); }
static void gfx_mister_set_closest_resolution(int32_t w, int32_t h, bool c) { (void)w; (void)h; (void)c; }
static void gfx_mister_set_dimensions(uint32_t w, uint32_t h, int32_t x, int32_t y) { (void)w; (void)h; (void)x; (void)y; }
static void gfx_mister_get_dimensions(uint32_t *width, uint32_t *height, int32_t *posX, int32_t *posY) {
    *width = (uint32_t)window_width; *height = (uint32_t)window_height;
    if (posX) *posX = 0;
    if (posY) *posY = 0;
}
static void gfx_mister_get_centered_positions(int32_t w, int32_t h, int32_t *posX, int32_t *posY) { (void)w; (void)h; *posX = 0; *posY = 0; }

/* ---- input: keyboard + mouse + the core's joystick -> the N64 pad ------------------------------- */

/* N64 controller bits (PR/os_cont.h) */
#define N64_A 0x8000u
#define N64_B 0x4000u
#define N64_Z 0x2000u
#define N64_START 0x1000u
#define N64_DU 0x0800u
#define N64_DD 0x0400u
#define N64_DL 0x0200u
#define N64_DR 0x0100u
#define N64_L  0x0020u
#define N64_R  0x0010u
#define N64_CU 0x0008u
#define N64_CD 0x0004u
#define N64_CL 0x0002u
#define N64_CR 0x0001u

static signed char axis_to_n64(int v) {            /* SDL axis -> N64 stick (-80..80) w/ deadzone */
    const int dz = 7000;
    if (v > -dz && v < dz) return 0;
    int s = (v * 80) / 32767;
    if (s > 80) s = 80; if (s < -80) s = -80;
    return (signed char)s;
}

static int mouse_invert(void) {
    static int v = -2;
    if (v == -2) { const char *e = getenv("TUROK_MOUSE_INVERT"); v = e ? atoi(e) : g_cfg_mouse_invert; }
    return v;
}
static float    g_mouse_dx = 0.0f, g_mouse_dy = 0.0f;
static unsigned g_mouse_buttons = 0;
static bool     g_relmouse_on = false;
static float mouse_sens(void) {
    static float s = -1.0f;
    if (s < 0.0f) { const char *e = getenv("TUROK_MOUSE_SENS"); s = e ? (float)atof(e) : g_cfg_mouse_sens;
                    if (s <= 0.0f) s = g_cfg_mouse_sens > 0.0f ? g_cfg_mouse_sens : 6.0f; }
    return s;
}
static int gamepad_on(void) {
    static int v = -2;
    if (v == -2) { extern int g_cfg_gamepad; const char *e = getenv("TUROK_GAMEPAD"); v = e ? atoi(e) : g_cfg_gamepad; }
    return v;
}

/* the rebindable keyboard/mouse bindings, resolved from config.c's tokens (as gfx_sdl2.cpp) */
enum { RB_NONE = 0, RB_KEY, RB_MBUTTON, RB_WHEELUP, RB_WHEELDOWN };
struct ResolvedBind { int kind; int code; };
static ResolvedBind s_bind[BIND_MAX][TUROK_BIND_SLOTS];
static bool s_bind_resolved = false;
static const unsigned s_held_bit[8] = { N64_CU, N64_CD, N64_CL, N64_CR, N64_Z, N64_R, N64_L, N64_START };

static void resolve_one_bind(const char *tok, ResolvedBind *rb) {
    rb->kind = RB_NONE; rb->code = 0;
    if (!tok || !tok[0] || !strcmp(tok, "none")) return;
    if (!strcmp(tok, "wheelup"))   { rb->kind = RB_WHEELUP;   return; }
    if (!strcmp(tok, "wheeldown")) { rb->kind = RB_WHEELDOWN; return; }
    if (!strncmp(tok, "mouse", 5) && tok[5] >= '1' && tok[5] <= '9') { rb->kind = RB_MBUTTON; rb->code = tok[5] - '0'; return; }
    if (!strncmp(tok, "key:", 4)) {
        const char *name = tok + 4;
        if (name[0] == '#') { rb->kind = RB_KEY; rb->code = atoi(name + 1); return; }
        char buf[TUROK_BIND_TOKLEN]; int i = 0;
        for (; name[i] && i < TUROK_BIND_TOKLEN - 1; i++) buf[i] = (name[i] == '_') ? ' ' : name[i];
        buf[i] = 0;
        SDL_Scancode sc = SDL_GetScancodeFromName(buf);
        if (sc != SDL_SCANCODE_UNKNOWN) { rb->kind = RB_KEY; rb->code = (int)sc; }
        return;
    }
}
static void resolve_all_binds(void) {
    for (int a = 0; a < BIND_MAX; a++)
        for (int s = 0; s < TUROK_BIND_SLOTS; s++)
            resolve_one_bind(g_cfg_bind[a][s], &s_bind[a][s]);
    s_bind_resolved = true;
}
static void fire_edge_bind(int action, int amount) {
    switch (action) {
        case BIND_WEAP_NEXT: g_weapon_cycle += amount; if (g_weapon_cycle >  12) g_weapon_cycle =  12; break;
        case BIND_WEAP_PREV: g_weapon_cycle -= amount; if (g_weapon_cycle < -12) g_weapon_cycle = -12; break;
        case BIND_WALK:      g_turok_walk_mode = !g_turok_walk_mode; break;
        case BIND_QUICKSAVE: g_quicksave_req = 1; break;
        case BIND_QUICKLOAD: g_quickload_req = 1; break;
    }
}
static void edge_from_key(SDL_Scancode sc) {
    for (int a = BIND_WEAP_NEXT; a < BIND_MAX; a++)
        for (int s = 0; s < TUROK_BIND_SLOTS; s++)
            if (s_bind[a][s].kind == RB_KEY && s_bind[a][s].code == (int)sc) fire_edge_bind(a, 1);
}
static void edge_from_mbutton(int btn) {
    for (int a = BIND_WEAP_NEXT; a < BIND_MAX; a++)
        for (int s = 0; s < TUROK_BIND_SLOTS; s++)
            if (s_bind[a][s].kind == RB_MBUTTON && s_bind[a][s].code == btn) fire_edge_bind(a, 1);
}
static void edge_from_wheel(int y) {
    int want = (y > 0) ? RB_WHEELUP : RB_WHEELDOWN, amount = (y > 0) ? y : -y;
    for (int a = BIND_WEAP_NEXT; a < BIND_MAX; a++)
        for (int s = 0; s < TUROK_BIND_SLOTS; s++)
            if (s_bind[a][s].kind == want) fire_edge_bind(a, amount);
}

/* the core's joystick: button i is the i-th entry of the core's "J1" list, and MISTER_HYBRID_JN (the
 * launcher, from the core's "jn" line) names the pad button each entry is on by default: so the index
 * of "A" in that list is the joystick button the pad's A reaches us as. Turok's own core: A,B,X,Y,L,R,
 * Select,Start; the jfSW core (a test set on it): R,B,A,L,Y,X,Select,Start. Triggers: axes 4/5; d-pad: hat 0 */
enum { JB_A = 0, JB_B, JB_X, JB_Y, JB_L, JB_R, JB_SELECT, JB_START, JB_COUNT };
static int jb_index[JB_COUNT] = { 0, 1, 2, 3, 4, 5, 6, 7 };
static void map_jn(void) {
    static const char *const names[JB_COUNT] = { "A", "B", "X", "Y", "L", "R", "Select", "Start" };
    const char *jn = getenv("MISTER_HYBRID_JN");
    if (!jn || !*jn) return;
    char buf[256]; strncpy(buf, jn, sizeof buf - 1); buf[sizeof buf - 1] = 0;
    int idx = 0;
    for (char *tok = strtok(buf, ","); tok && idx < 32; tok = strtok(NULL, ","), idx++)
        for (int b = 0; b < JB_COUNT; b++)
            if (!strcasecmp(tok, names[b])) jb_index[b] = idx;
    fprintf(stderr, "[mister] pad buttons from MISTER_HYBRID_JN=%s: A=%d B=%d X=%d Y=%d L=%d R=%d Select=%d Start=%d\n", jn,
            jb_index[JB_A], jb_index[JB_B], jb_index[JB_X], jb_index[JB_Y], jb_index[JB_L], jb_index[JB_R], jb_index[JB_SELECT], jb_index[JB_START]);
}
static int jbtn(int b) { return g_joy ? SDL_JoystickGetButton(g_joy, jb_index[b]) : 0; }
/* a button of the hybrid SDL joystick by its index: 28 and 29 are the MiSTer menu's Menu OK / Menu Back
 * (hybrid/README.md "Controls"), whatever those buttons do in the game */
static int jbtn_raw(int i) { return g_joy && i < SDL_JoystickNumButtons(g_joy) ? SDL_JoystickGetButton(g_joy, i) : 0; }
extern "C" int turokMenuInputWanted(void);   /* tengine.c: a menu is up or the game is not in play */
static int jaxis(int a) { return g_joy && a < SDL_JoystickNumAxes(g_joy) ? SDL_JoystickGetAxis(g_joy, a) : 0; }
static Uint8 jhat(void) { return g_joy && SDL_JoystickNumHats(g_joy) > 0 ? SDL_JoystickGetHat(g_joy, 0) : SDL_HAT_CENTERED; }
/* The d-pad in play without the directions the left stick points in: Main_MiSTer presses the d-pad along
 * with a stick pushed past its threshold, and here the d-pad is the N64 stick (Turok's look) and the digital
 * move, so the left stick moved and looked at once (Jess, 2026-12-02). The menus keep the whole d-pad: the
 * stick moves through them as the d-pad does. A quarter of the way out counts, as MH_StickDpad() has it. */
static Uint8 jhat_play(void) {
    Uint8 hat = jhat();
    if (hat != SDL_HAT_CENTERED && !turokMenuInputWanted()) {
        const int lx = jaxis(0), ly = jaxis(1);
        if (lx < -8192) hat &= ~SDL_HAT_LEFT;
        if (lx >  8192) hat &= ~SDL_HAT_RIGHT;
        if (ly < -8192) hat &= ~SDL_HAT_UP;
        if (ly >  8192) hat &= ~SDL_HAT_DOWN;
    }
    return hat;
}

static unsigned pad_held_mask(void) {
    unsigned m = 0;
    const Uint8 hat = jhat_play();
    #define PADSET(bit, cond) do { if (cond) m |= (1u << (bit)); } while (0)
    PADSET(PADBTN_A,      jbtn(JB_A));
    PADSET(PADBTN_B,      jbtn(JB_B));
    PADSET(PADBTN_X,      jbtn(JB_X));
    PADSET(PADBTN_Y,      jbtn(JB_Y));
    PADSET(PADBTN_L,      jbtn(JB_L));
    PADSET(PADBTN_R,      jbtn(JB_R));
    PADSET(PADBTN_ZL,     jaxis(4) > 16000);
    PADSET(PADBTN_ZR,     jaxis(5) > 16000);
    PADSET(PADBTN_START,  jbtn(JB_START));
    PADSET(PADBTN_SELECT, jbtn(JB_SELECT));
    PADSET(PADBTN_DUP,    (hat & SDL_HAT_UP) != 0);
    PADSET(PADBTN_DDOWN,  (hat & SDL_HAT_DOWN) != 0);
    PADSET(PADBTN_DLEFT,  (hat & SDL_HAT_LEFT) != 0);
    PADSET(PADBTN_DRIGHT, (hat & SDL_HAT_RIGHT) != 0);
    #undef PADSET
    return m;
}
/* PADACT_* -> the N64 pad bit it asserts while HELD (0 = an EDGE-only action: weapon cycle / walk toggle). */
static const unsigned s_padact_bit[PADACT_MAX] = {
    N64_CU, N64_CD, N64_CL, N64_CR,
    N64_Z,  N64_R,  N64_L,  0,
    0, 0
};

static void turok_mister_update_input(void) {
    unsigned short btn = 0;
    int sx = 0, sy = 0;
    const Uint8 *k = SDL_GetKeyboardState(NULL);

    { static bool once = false; if (!once) { SDL_SetRelativeMouseMode(SDL_TRUE); g_relmouse_on = true; once = true; } }

    if (g_bind_capture_action >= 0) { inputSetState(0, 0, 0); return; }

    if (g_padbind_capture_action >= 0) {
        if (k[SDL_SCANCODE_ESCAPE]) {
            g_padbind_capture_cancel = 1; g_padbind_capture_done = 1; g_padbind_capture_action = -1;
        } else if (k[SDL_SCANCODE_DELETE] || k[SDL_SCANCODE_BACKSPACE]) {
            g_padbind_capture_result = PADBTN_NONE; g_padbind_capture_done = 1; g_padbind_capture_action = -1;
        } else if (g_joy && gamepad_on()) {
            static unsigned s_cap_prev = 0;
            unsigned held = pad_held_mask();
            unsigned down = held & ~s_cap_prev; s_cap_prev = held;
            if (down) for (int b = 1; b < PADBTN_MAX; b++)
                if (b != PADBTN_START && (down & (1u << b))) { g_padbind_capture_result = b; g_padbind_capture_done = 1; g_padbind_capture_action = -1; break; }
        }
        inputSetState(0, 0, 0);
        return;
    }

    if (!s_bind_resolved) resolve_all_binds();

    for (int a = 0; a < 8; a++) {
        for (int s = 0; s < TUROK_BIND_SLOTS; s++) {
            const ResolvedBind &b = s_bind[a][s];
            if (b.kind == RB_KEY)          { if (k[b.code])                            btn |= s_held_bit[a]; }
            else if (b.kind == RB_MBUTTON) { if (g_mouse_buttons & SDL_BUTTON(b.code)) btn |= s_held_bit[a]; }
        }
    }
    if (k[SDL_SCANCODE_ESCAPE]) btn |= N64_START;

    { float s = mouse_sens() * 0.0005f;
      float pitch_sign = mouse_invert() ? 1.0f : -1.0f;
      g_look_yaw   += g_mouse_dx * s;
      g_look_pitch += g_mouse_dy * s * pitch_sign;
      g_mouse_dx = g_mouse_dy = 0.0f; }

    if (k[SDL_SCANCODE_LEFT])  sx -= 80;
    if (k[SDL_SCANCODE_RIGHT]) sx += 80;
    if (k[SDL_SCANCODE_UP])    sy += 80;
    if (k[SDL_SCANCODE_DOWN])  sy -= 80;

    { extern float g_turok_forward, g_turok_strafe; g_turok_forward = g_turok_strafe = 0.0f; }
    if (g_joy && gamepad_on()) {
        int lx = jaxis(0), ly = jaxis(1), rx = jaxis(2), ry = jaxis(3);
        const int DZ_CENTER = 7000;
        static bool lAct = false, rAct = false;
        #define ABSI(x) ((x) < 0 ? -(x) : (x))
        if (ABSI(lx) < DZ_CENTER && ABSI(ly) < DZ_CENTER) lAct = true;
        if (ABSI(rx) < DZ_CENTER && ABSI(ry) < DZ_CENTER) rAct = true;
        if (!lAct) { lx = ly = 0; }
        if (!rAct) { rx = ry = 0; }
        #undef ABSI
        /* QOL.txt C13 (WindyCityJess, 2026-12-17): the jfSW core's L. / R. Stick Sensitivity lines (status bits
         * 28:26 and 31:29, Turok's menu entry runs on that core): 100% 125% 150% 200% 300% 25% 50% 75%. The left
         * stick's walk and strafe are scaled (at most full speed), the right stick's turn rate below */
        static const float stick_pct[8] = { 1.0f, 1.25f, 1.5f, 2.0f, 3.0f, 0.25f, 0.5f, 0.75f };
        const uint64_t osd_s = MH_OSDStatus();
        const float l_sens = stick_pct[(osd_s >> 26) & 7], r_sens = stick_pct[(osd_s >> 29) & 7];
        { static float l_last = -1.0f, r_last = -1.0f;
          if (l_sens != l_last || r_sens != r_last) {
              fprintf(stderr, "[mister] stick sensitivity L %d%% R %d%% (OSD)\n", (int)(l_sens * 100.0f + 0.5f), (int)(r_sens * 100.0f + 0.5f));
              l_last = l_sens; r_last = r_sens; } }
        { extern float g_turok_forward, g_turok_strafe;
          float fw = -(float)axis_to_n64(ly) / 80.0f * l_sens, st = (float)axis_to_n64(lx) / 80.0f * l_sens;
          g_turok_forward = fw > 1.0f ? 1.0f : (fw < -1.0f ? -1.0f : fw);
          g_turok_strafe  = st > 1.0f ? 1.0f : (st < -1.0f ? -1.0f : st); }
        /* the stick is a RATE: full deflection turns 3.5 rad/s (about 200 deg/s) at look sensitivity 1,
         * by the time since the last update (the port draws few frames a second: a per-frame step of
         * axis * 0.00024 rad spun the view, 2026-12-01); 20% deadzone, squared response for fine aim */
        { static Uint32 s_lastticks = 0;
          Uint32 now = SDL_GetTicks();
          float dt = s_lastticks ? (float)(now - s_lastticks) / 1000.0f : 0.0f;
          s_lastticks = now;
          if (dt > 0.25f) dt = 0.25f;
          float rate = g_turok_look_sens * 3.5f * dt * r_sens;
          #define STICKCURVE(v) ((v) < -6554 || (v) > 6554 ? (((v) < 0 ? -1.0f : 1.0f) * (((float)(v) / 32767.0f) * ((float)(v) / 32767.0f))) : 0.0f)
          g_look_yaw   += STICKCURVE(rx) * rate;
          g_look_pitch += STICKCURVE(ry) * rate * (mouse_invert() ? 1.0f : -1.0f);
          #undef STICKCURVE
        }

        /* the menus want the N64 stick: the left stick doubles as it while the game is paused is not
         * known here, so the d-pad is the menu's stick too (the arrow keys above do the same) */
        const Uint8 hat = jhat_play();
        if (hat & SDL_HAT_LEFT)  sx -= 80;
        if (hat & SDL_HAT_RIGHT) sx += 80;
        if (hat & SDL_HAT_UP)    sy += 80;
        if (hat & SDL_HAT_DOWN)  sy -= 80;

        unsigned held = pad_held_mask();
        static unsigned s_pad_prev = 0;
        unsigned down = held & ~s_pad_prev;
        s_pad_prev = held;
        for (int a = 0; a < PADACT_MAX; a++) {
            int pb = g_cfg_padbind[a];
            if (pb <= PADBTN_NONE || pb >= PADBTN_MAX) continue;
            unsigned bitm = 1u << pb;
            if (s_padact_bit[a]) { if (held & bitm) btn |= s_padact_bit[a]; }
            else if (down & bitm) {
                if      (a == PADACT_WEAP_NEXT) { g_weapon_cycle += 1; if (g_weapon_cycle >  12) g_weapon_cycle =  12; }
                else if (a == PADACT_WEAP_PREV) { g_weapon_cycle -= 1; if (g_weapon_cycle < -12) g_weapon_cycle = -12; }
                else if (a == PADACT_WALK)      { g_turok_walk_mode = !g_turok_walk_mode; }
            }
        }
        /* Start + L3 is the quick save, Start + R3 the quick load (the port's F5 / F9 seams, loadsave.c); Start
         * alone pauses on its release, so the pause menu does not open first (WindyCityJess, 2026-12-03) */
        { static int startWas = 0, combo = 0, pulse = 0, l3Was = 0, r3Was = 0;
          const int start = jbtn(JB_START), l3 = jbtn_raw(30), r3 = jbtn_raw(31);
          extern int g_quicksave_req, g_quickload_req;
          if (start) {
              if (l3 && !l3Was) { g_quicksave_req = 1; combo = 1; }
              if (r3 && !r3Was) { g_quickload_req = 1; combo = 1; }
          } else {
              if (startWas && !combo) pulse = 2;
              combo = 0;
              /* R3 let go without Start centers the view, the house layout (patch_turok_centerview.py's
               * g_look_center; WindyCityJess, 2026-12-14) */
              if (r3Was && !r3) { extern int g_look_center; g_look_center = 1; }
          }
          if (pulse) { btn |= N64_START; pulse--; }
          startWas = start; l3Was = l3; r3Was = r3; }
        /* The raw N64 A and B only while a menu is up or the game is not in play (turokMenuInputWanted(),
         * tengine.c): the menus confirm with A (CTControl UseMenu) and the gamepak screen picks with A / B,
         * but in play Turok reads A and B as next / previous weapon (tcontrol.c), so a pad A bound to Jump
         * jumped and switched the weapon at once, and B cycled backwards (found 2026-12-02). The MiSTer
         * menu's own Menu OK / Menu Back (hybrid SDL buttons 28 / 29) confirm and back out too, and B or
         * Menu Back backs out of the pause and options screens through g_turok_menu_cancel, as on the 3DS:
         * set on the press, cleared on the release if no screen took it. */
        { extern int g_turok_menu_cancel;
          static int s_back_prev = 0;
          const int back = jbtn(JB_B) || jbtn_raw(29);
          if (turokMenuInputWanted()) {
              if (jbtn(JB_A) || jbtn_raw(28)) btn |= N64_A;
              if (jbtn(JB_B)) btn |= N64_B;
              if (back && !s_back_prev) g_turok_menu_cancel = 1;
          }
          if (!back && s_back_prev) g_turok_menu_cancel = 0;
          s_back_prev = back; }
    }

    if (sx > 80) sx = 80; if (sx < -80) sx = -80;
    if (sy > 80) sy = 80; if (sy < -80) sy = -80;
    inputSetState(btn, (signed char)sx, (signed char)sy);
}

/* where a frame's time goes (TUROK_SOFT_STATS): game + display-list build (from the previous present to
 * handle_events), the Fast3D interpreter and the rasterizer (handle_events to the present), the present */
static uint64_t ft_events = 0, ft_present_end = 0;
static double ft_logic = 0, ft_gfx = 0, ft_present = 0;

static void gfx_mister_handle_events(void) {
    {
        const uint64_t now = SDL_GetPerformanceCounter();
        if (ft_present_end) ft_logic += (double)(now - ft_present_end) / (double)qpc_freq;
        ft_events = now;
    }
    SDL_Event event;

    if (!s_bind_resolved || g_cfg_bind_dirty) { g_cfg_bind_dirty = 0; resolve_all_binds(); }
    if (g_turok_req_dirty) {   /* the options menu's resolution / fullscreen rows: the core has one mode */
        g_turok_req_dirty = 0;
        g_turok_req_fullscreen = -1;
        g_turok_req_win_w = g_turok_req_win_h = 0;
        g_cfg_win_w = window_width; g_cfg_win_h = window_height; g_cfg_fullscreen = 0;
    }
    if (!g_joy) open_joystick();

    while (SDL_PollEvent(&event)) {
        if (g_bind_capture_action >= 0) {
            if (event.type == SDL_KEYDOWN && !event.key.repeat) {
                if (event.key.keysym.sym == SDLK_ESCAPE) {
                    g_bind_capture_cancel = 1; g_bind_capture_done = 1; g_bind_capture_action = -1;
                } else {
                    SDL_Scancode sc = event.key.keysym.scancode;
                    const char *nm = SDL_GetScancodeName(sc);
                    char tok[TUROK_BIND_TOKLEN]; int o = 0;
                    if (nm && nm[0]) {
                        tok[o++]='k'; tok[o++]='e'; tok[o++]='y'; tok[o++]=':';
                        for (int i = 0; nm[i] && o < TUROK_BIND_TOKLEN - 1; i++) {
                            char c = nm[i]; if (c == ' ') c = '_'; else if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
                            tok[o++] = c;
                        }
                        tok[o] = 0;
                    } else {
                        snprintf(tok, sizeof tok, "key:#%d", (int)sc);
                    }
                    strncpy(g_bind_capture_result, tok, TUROK_BIND_TOKLEN - 1);
                    g_bind_capture_result[TUROK_BIND_TOKLEN - 1] = 0;
                    g_bind_capture_done = 1; g_bind_capture_action = -1;
                }
                continue;
            } else if (event.type == SDL_MOUSEBUTTONDOWN) {
                snprintf(g_bind_capture_result, TUROK_BIND_TOKLEN, "mouse%d", event.button.button);
                g_bind_capture_done = 1; g_bind_capture_action = -1;
                continue;
            } else if (event.type == SDL_MOUSEWHEEL) {
                strncpy(g_bind_capture_result, event.wheel.y >= 0 ? "wheelup" : "wheeldown", TUROK_BIND_TOKLEN - 1);
                g_bind_capture_result[TUROK_BIND_TOKLEN - 1] = 0;
                g_bind_capture_done = 1; g_bind_capture_action = -1;
                continue;
            }
        }
        switch (event.type) {
            case SDL_KEYDOWN:
                if (!event.key.repeat) edge_from_key(event.key.keysym.scancode);
                break;
            case SDL_MOUSEMOTION:
                if (g_relmouse_on) { g_mouse_dx += (float)event.motion.xrel; g_mouse_dy += (float)event.motion.yrel; }
                break;
            case SDL_MOUSEBUTTONDOWN:
                g_mouse_buttons |= SDL_BUTTON(event.button.button);
                edge_from_mbutton(event.button.button);
                break;
            case SDL_MOUSEBUTTONUP:
                g_mouse_buttons &= ~SDL_BUTTON(event.button.button);
                break;
            case SDL_MOUSEWHEEL:
                edge_from_wheel(event.wheel.y);
                break;
            case SDL_JOYDEVICEADDED:
                if (!g_joy) open_joystick();
                break;
            case SDL_JOYDEVICEREMOVED:
                if (g_joy && event.jdevice.which == g_joy_id) { fprintf(stderr, "[mister] joystick gone\n"); close_joystick(); }
                break;
            case SDL_QUIT:   /* the core was unloaded or reloaded: the launcher decides what comes next */
                fprintf(stderr, "[mister] SDL_QUIT after %ld frames\n", frames_presented);
                exit(0);
                break;
        }
    }
    turok_mister_update_input();
}

/* ---- frames -------------------------------------------------------------------------------------- */

/* the frame's split (TUROK_SOFT_STATS): handle_events -> start_frame is the game's own work (its logic, sound), start_frame ->
 * the present is the Fast3D interpreter with the recording, of which the rasterizer's part is timed in gfx_soft */
static uint64_t ft_start = 0;
static double ft_game = 0, ft_raster = 0;
static bool gfx_mister_start_frame(void) {
    const uint64_t now = SDL_GetPerformanceCounter();
    if (ft_events) ft_game += (double)(now - ft_events) / (double)qpc_freq;
    ft_start = now;
    return true;
}

static uint64_t qpc_to_100ns(uint64_t qpc) {
    return qpc / qpc_freq * 10000000 + qpc % qpc_freq * 10000000 / qpc_freq;
}

static inline void sync_framerate_with_timer(void) {
    uint64_t t = qpc_to_100ns(SDL_GetPerformanceCounter());
    const int64_t next = previous_time + 10 * FRAME_INTERVAL_US_NUMERATOR / FRAME_INTERVAL_US_DENOMINATOR;
    int64_t left = next - t;
    left -= 15000UL;
    if (left > 0) {
        struct timespec ts; ts.tv_sec = (time_t)(left / 10000000); ts.tv_nsec = (long)(left % 10000000) * 100;
        nanosleep(&ts, NULL);
    }
    do {
        t = qpc_to_100ns(SDL_GetPerformanceCounter());
    } while ((int64_t)t < next);
    if (left > 0 && t - next < 10000) t = next;
    previous_time = t;
}

/* MiSTer: the pad's motors (2026-12-02). The game asks for a burst (turok_rumble: strong and weak 0..255, for ms;
 * mister/patch_turok_rumble.py puts the calls in tmove.c, aiweap.c and ai.c); the hybrid library's MH_Rumble() is
 * fed at every frame presented while it lasts (the library stops the motors by itself two seconds after the last
 * call) and told 0 when it is over. The OSD's Rumble line scales it in the library, Off stops it. */
extern "C" int MH_Rumble(int strong, int weak);
static int rumble_strong, rumble_weak;
static Uint32 rumble_until;
extern "C" void turok_rumble(int strong, int weak, int ms) {
    Uint32 until = SDL_GetTicks() + (Uint32)ms;
    if (strong > rumble_strong) rumble_strong = strong;
    if (weak > rumble_weak) rumble_weak = weak;
    if (!rumble_until || (Sint32)(until - rumble_until) > 0) rumble_until = until;
    if (!rumble_until) rumble_until = 1;
    MH_Rumble(rumble_strong, rumble_weak);
}
static void turok_rumble_tick(void) {
    if (!rumble_until) return;
    if ((Sint32)(SDL_GetTicks() - rumble_until) >= 0) {
        rumble_strong = rumble_weak = 0;
        rumble_until = 0;
        MH_Rumble(0, 0);
    } else {
        MH_Rumble(rumble_strong, rumble_weak);
    }
}

/* MiSTer: the OSD's Cheats page (WindyCityJess, written with AI assistance, 2026-12-04; mister/patch_turok_cheats.py
 * puts the consumer in tengine.c). Bits 33 and 34 (God Mode, No Clipping) and the triggers 56 (Give) and 57 (Next
 * Level) are the jfSW core's Cheats page, which Turok runs on from its menu entry (dnk-Turok.mgl); Turok's own core
 * (core/Turok.sv) has the same and its extras on bits 35..44, read only there (/tmp/CORENAME says which core is
 * loaded). Returns bit i = switch i is on: 0 God Mode, 1 Fly Mode (the jfSW core's No Clipping), 2 Spirit Mode,
 * 3 Unlimited Ammo, 4 Infinite Lives, 5 Full Map, 6 Big Heads, 7 Tiny Enemies, 8 Pen and Ink, 9 Purdy Colors,
 * 10 Disco Mode, 11 Quack Mode; *triggers bit 0 = Give Weapons and Keys, bit 1 = Next Level (once each). The one
 * place MH_OSDTriggers() is called from, every frame. */
extern "C" uint64_t MH_OSDStatus(void);
extern "C" int MH_OSDTriggers(void);
extern "C" int MH_IsOpen(void);
extern "C" void MH_SetMenuMask(int mask);
extern "C" unsigned turok_osd_cheats(int *triggers) {
    /* the extras on 35..44 are on both cores now: the jfSW core shows its copies while menu-mask bit 1 is set
     * (its "h1" lines; WindyCityJess, 2026-12-04), so the game sets that bit once; the Turok core ignores it */
    static int mask_set = 0;
    *triggers = 0;
    if (!MH_IsOpen()) return 0;
    if (!mask_set) { MH_SetMenuMask(1 << 1); mask_set = 1; }
    uint64_t s = MH_OSDStatus();
    *triggers = MH_OSDTriggers() & 3;
    return (unsigned)((s >> 33) & 3) | ((unsigned)((s >> 35) & 0x3ff) << 2);
}


/* A sampling profiler of the program counter (TUROK_PCPROFILE=1; 2026-12-05, as EDuke32's patch_pcprofile.py): SIGPROF
 * every millisecond of the process's CPU, the PC into 128-byte buckets over the text segment, the top buckets printed
 * with the stats line every 300 frames, for addr2line against turok.sym. */
#include <signal.h>
#include <sys/time.h>
#include <ucontext.h>
static uint32_t *pcHist; static uintptr_t pcBase, pcEnd; static volatile uint32_t pcSamples, pcOutside; static int pcOn = -1;
extern "C" char __executable_start, etext;
static void pc_handler(int, siginfo_t *, void *ucv) {
    const uintptr_t pc = ((ucontext_t *)ucv)->uc_mcontext.arm_pc;
    if (pc >= pcBase && pc < pcEnd) pcHist[(pc - pcBase) >> 7]++; else pcOutside++;
    pcSamples++;
}
static void pc_profile_tick(void) {
    if (pcOn < 0) {
        const char *e = getenv("TUROK_PCPROFILE"); pcOn = (e && atoi(e)) ? 1 : 0;
        if (!pcOn) return;
        pcBase = (uintptr_t)&__executable_start; pcEnd = (uintptr_t)&etext;
        pcHist = (uint32_t *)calloc(((pcEnd - pcBase) >> 7) + 1, sizeof(uint32_t));
        struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_sigaction = pc_handler; sa.sa_flags = SA_SIGINFO | SA_RESTART;
        sigaction(SIGPROF, &sa, nullptr);
        struct itimerval it; it.it_interval.tv_sec = 0; it.it_interval.tv_usec = 1000; it.it_value = it.it_interval;
        setitimer(ITIMER_PROF, &it, nullptr);
        fprintf(stderr, "[pc] sampling the program counter, text %p..%p\n", (void *)pcBase, (void *)pcEnd);
        return;
    }
    if (!pcOn) return;
    const size_t n = ((pcEnd - pcBase) >> 7) + 1;
    fprintf(stderr, "[pc] %u samples (%u outside the text):", pcSamples, pcOutside);
    for (int k = 0; k < 64; k++) {   /* the top 64 buckets */
        size_t best = 0; uint32_t bv = 0;
        for (size_t i = 0; i < n; i++) if (pcHist[i] > bv) { bv = pcHist[i]; best = i; }
        if (!bv) break;
        fprintf(stderr, " %x:%u", (unsigned)(pcBase + (best << 7)), bv);
        pcHist[best] = 0;
    }
    fprintf(stderr, "\n");
    memset(pcHist, 0, n * sizeof(uint32_t)); pcSamples = pcOutside = 0;
}

static void gfx_mister_swap_buffers_begin(void) {
    const uint64_t t_begin = SDL_GetPerformanceCounter();
    if (ft_events) ft_gfx += (double)(t_begin - ft_events) / (double)qpc_freq;
    if (target_fps) sync_framerate_with_timer();
    SDL_Surface *s = SDL_GetWindowSurface(wnd);   /* SDL_MISTER_DIRECT: another buffer after every update */
    if (s && s->pixels) {
        int w = 0, h = 0;
        gfx_soft_color_buffer(&w, &h);
        if (w == s->w && h == s->h) {
            gfx_soft_present_rgb565((uint16_t *)s->pixels, s->pitch);
            /* The projected crosshair (WindyCityJess, 2026-12-04; Jess: "Give all games a projected crosshair"):
             * Turok's shots go along the middle of the view, so a small cross there is where a shot lands on the
             * screen; in play only (the menus and the title have none) */
            if (!turokMenuInputWanted()) {
                uint16_t *px = (uint16_t *)s->pixels;
                const int pitch = s->pitch / 2, cx = s->w / 2, cy = s->h / 2;
                for (int i = 4; i <= 10; i++) {
                    px[cy * pitch + cx - i] = 0xFFFF; px[cy * pitch + cx + i] = 0xFFFF;
                    px[(cy - i) * pitch + cx] = 0xFFFF; px[(cy + i) * pitch + cx] = 0xFFFF;
                }
            }
        } else {
            static int warned = 0;
            if (warned++ < 3) fprintf(stderr, "[mister] frame %dx%d does not fit the surface %dx%d\n", w, h, s->w, s->h);
        }
        SDL_UpdateWindowSurface(wnd);
    }
    frames_presented++;
    ft_raster += gfx_soft_stat_raster_us() / 1000.0;   /* ms */
    turok_rumble_tick();   /* the motors, every frame */
    {
        const uint64_t t_end = SDL_GetPerformanceCounter();
        ft_present += (double)(t_end - t_begin) / (double)qpc_freq;
        ft_present_end = t_end;
    }
    if (frames_presented == 1) pc_profile_tick();   /* starts the sampler when asked */
    if (soft_stats && (frames_presented % 300) == 0) {
        unsigned tris, pixels, uploads;
        gfx_soft_stats(&tris, &pixels, &uploads);
        fprintf(stderr, "[soft] frame %ld: %u triangles (%u fast), %u pixels walked, %u shaded, %u texture uploads; per frame: game %.1f ms, gfx %.1f ms (the game's own %.1f, the interpreter %.1f, the rasterizer %.1f), present %.1f ms\n",
                frames_presented, tris, gfx_soft_stat_fast(), gfx_soft_stat_span(), pixels, uploads,
                ft_logic * 1000.0 / 300.0, ft_gfx * 1000.0 / 300.0, ft_game * 1000.0 / 300.0,
                (ft_gfx - ft_game) * 1000.0 / 300.0 - ft_raster / 300.0, ft_raster / 300.0, ft_present * 1000.0 / 300.0);
        ft_game = 0; ft_raster = 0;
        pc_profile_tick();
        {
            unsigned px[3], us[3];
            gfx_soft_stat_paths(px, us);
            fprintf(stderr, "[soft]   last frame's paths (both threads): direct %u px %u us, shade() %u px %u us, generic %u px %u us\n",
                    px[0], us[0], px[1], us[1], px[2], us[2]);
        }
        ft_logic = ft_gfx = ft_present = 0;
    }
}

static void gfx_mister_swap_buffers_end(void) {}
static double gfx_mister_get_time(void) { return SDL_GetPerformanceCounter() / (double)qpc_freq; }
static int32_t gfx_mister_get_target_fps(void) { return target_fps; }
static void gfx_mister_set_target_fps(int fps) { target_fps = fps; }
static bool gfx_mister_can_disable_vsync(void) { return false; }
static void *gfx_mister_get_window_handle(void) { return (void *)wnd; }
static void gfx_mister_set_window_title(const char *title) { if (wnd) SDL_SetWindowTitle(wnd, title); }
static int gfx_mister_get_swap_interval(void) { return 1; }
static bool gfx_mister_set_swap_interval(int interval) { (void)interval; return true; }

extern "C" struct GfxWindowManagerAPI gfx_mister = {
    gfx_mister_init,
    gfx_mister_close,
    gfx_mister_get_display_mode,
    gfx_mister_get_current_display_mode,
    gfx_mister_get_num_display_modes,
    gfx_mister_get_fullscreen_state,
    gfx_mister_set_fullscreen_changed_callback,
    gfx_mister_set_fullscreen,
    gfx_mister_set_fullscreen_exclusive,
    gfx_mister_set_fullscreen_flag,
    gfx_mister_get_fullscreen_flag_mode,
    gfx_mister_get_maximized_state,
    gfx_mister_set_maximize,
    gfx_mister_get_active_window_refresh_rate,
    gfx_mister_set_cursor_visibility,
    gfx_mister_set_closest_resolution,
    gfx_mister_set_dimensions,
    gfx_mister_get_dimensions,
    gfx_mister_get_centered_positions,
    gfx_mister_handle_events,
    gfx_mister_start_frame,
    gfx_mister_swap_buffers_begin,
    gfx_mister_swap_buffers_end,
    gfx_mister_get_time,
    gfx_mister_get_target_fps,
    gfx_mister_set_target_fps,
    gfx_mister_can_disable_vsync,
    gfx_mister_get_window_handle,
    gfx_mister_set_window_title,
    gfx_mister_get_swap_interval,
    gfx_mister_set_swap_interval,
    NULL,   /* get_screen_framebuffer: no GL */
};

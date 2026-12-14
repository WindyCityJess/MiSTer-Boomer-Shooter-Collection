/* gfx_pinedra_wm.cpp — Fast3D window manager for the Pinedra GPU core on the MiSTer (Turok: Dinosaur Hunter).
 *
 * The Pinedra runtime's SDL2 (2.30.9 with Pinedra's "pinedra" video, input and "mraudio" sound drivers,
 * sdk/docs/04-sdl2.md) opens the GL context: a fullscreen window whose size is the framebuffer's (640x480 by
 * default, TUROK_PND_MODE=WxH; with PND_240P=1 in the environment the driver shows a 640x480 window as 240p
 * for 15 kHz CRTs). The renderer is gfx_pinedra.cpp.
 *
 * Input is gfx_mister.cpp's scheme (the rebindable keyboard/mouse tokens of config.c, the remappable pad
 * actions of turok_padbinds.h, the same pad layout), read through SDL's game controller API: Pinedra's SDL
 * shows MiSTer's pad as the game controller "MiSTer gamepad" (A, B, X, Y, L, R, Select, Start, L2, R2, L3, R3,
 * the d-pad, both sticks, as the player mapped them in MiSTer's menu); its driver already hides the d-pad
 * presses MiSTer makes from the left stick. Sound goes through the same SDL (port/src/audio.c, "mraudio").
 *
 * The hybrid framework's own features (the OSD's cheat lines, rumble, the FPS counter and messages drawn by
 * the hybrid library) come through libmister_hybrid's Pinedra backend (hps/mister_pinedra.h) when this file
 * is built with TUROK_PINEDRA_MH: the places are marked "MH:". Without it (the standalone build) rumble goes
 * to SDL (a stub on Pinedra so far) and the OSD cheats are off: the game's own cheat menu still works.
 *
 * MiSTer port, 2026-12-07 (WindyCityJess, written with AI assistance). GPL-2.0-or-later like the rest of
 * port/fast3d. */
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
#include "gfx_pinedra.h"

#ifdef TUROK_PINEDRA_MH
#include "mister_hybrid.h"
#include "mister_pinedra.h"
extern "C" void MH_PndOverlay(int width, int height);   /* Hybrid_MiSTer pinedra/mister_pinedra_gl.c */
#endif

/* The Pinedra driver's own calls (sdk/include/pinedra.h): 1 once the player loaded another core */
extern "C" int pnd_gl_core_gone(void);

static SDL_Window *wnd = NULL;
static SDL_GLContext glctx = NULL;
static int window_width = 640;
static int window_height = 480;
static void (*on_fullscreen_changed_callback)(bool is_now_fullscreen);
static SDL_GameController *g_pad = NULL;
static SDL_JoystickID g_pad_id = -1;
static int target_fps = 0;             /* 0: the swap interval paces us */
static int swap_interval = 1;
static uint64_t previous_time;
static uint64_t qpc_freq;
static long frames_presented = 0;
static int pnd_stats = 0;
static int crosshair = 1;

#define FRAME_INTERVAL_US_NUMERATOR 1000000
#define FRAME_INTERVAL_US_DENOMINATOR (target_fps)

/* saved PC settings (config.c) */
extern "C" { extern float g_cfg_mouse_sens; extern int g_cfg_mouse_invert, g_cfg_win_w, g_cfg_win_h, g_cfg_fullscreen; }
extern "C" { extern int g_turok_req_win_w, g_turok_req_win_h, g_turok_req_fullscreen, g_turok_req_dirty; }
extern "C" { extern int g_turok_internal_w, g_turok_internal_h; }
extern "C" { extern int g_turok_walk_mode; extern float g_look_yaw, g_look_pitch; extern int g_weapon_cycle;
             extern int g_quicksave_req, g_quickload_req; extern float g_turok_look_sens;
             extern int g_look_center; /* Center View (mister/patch_turok_centerview.py) */ }

/* ---- the pad --------------------------------------------------------------------------------------- */

static void open_pad(void) {
    if (g_pad) return;
    const int n = SDL_NumJoysticks();
    for (int i = 0; i < n; i++) {
        if (!SDL_IsGameController(i)) continue;
        g_pad = SDL_GameControllerOpen(i);
        if (g_pad) {
            g_pad_id = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(g_pad));
            fprintf(stderr, "[pnd] game controller %d open: %s, instance %d\n", i, SDL_GameControllerName(g_pad), (int)g_pad_id);
            break;
        }
    }
}

static void close_pad(void) {
    if (g_pad) { SDL_GameControllerClose(g_pad); g_pad = NULL; g_pad_id = -1; }
}

/* ---- the window ------------------------------------------------------------------------------------- */

static void gfx_pinedra_wm_init(const struct GfxWindowInitSettings *set) {
    (void)set;
    { const char *m = getenv("TUROK_PND_MODE");   /* "640x480" (default); any size the core shows, up to 1920x1080 */
      int w = 0, h = 0;
      if (m && sscanf(m, "%dx%d", &w, &h) == 2 && w >= 320 && h >= 200 && w <= 1920 && h <= 1080) { window_width = w; window_height = h; } }
    { const char *v = getenv("TUROK_PND_VSYNC"); if (v && *v) swap_interval = atoi(v); }
    { const char *c = getenv("TUROK_CROSSHAIR"); if (c && *c) crosshair = atoi(c); }

#ifdef TUROK_PINEDRA_MH
    /* MH: the hybrid library on the Pinedra core (OSD lines, rumble, messages); MISTER_HYBRID_PND_AUDIO=off
     * in run.sh, the game plays its own sound through SDL */
    if (MH_Open()) fprintf(stderr, "[pnd] hybrid library open on the Pinedra core\n");
    else fprintf(stderr, "[pnd] hybrid library not open (no Pinedra core, or built without its backend)\n");
#endif

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) {
        sysFatalError("Could not init SDL:\n%s", SDL_GetError());
    }
    SDL_GameControllerEventState(SDL_ENABLE);

    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    wnd = SDL_CreateWindow(set && set->title ? set->title : "turok", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
                           window_width, window_height, SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN | SDL_WINDOW_SHOWN);
    if (!wnd) sysFatalError("Could not open the Pinedra window:\n%s", SDL_GetError());
    glctx = SDL_GL_CreateContext(wnd);
    if (!glctx) sysFatalError("Could not create the GL context (is the Pinedra core loaded?):\n%s", SDL_GetError());
    SDL_GL_MakeCurrent(wnd, glctx);
    SDL_GL_SetSwapInterval(swap_interval);
    SDL_ShowCursor(SDL_DISABLE);
    {
        int w = 0, h = 0;
        SDL_GL_GetDrawableSize(wnd, &w, &h);
        if (w > 0 && h > 0) { window_width = w; window_height = h; }
    }
    gfx_pinedra_set_window_size(window_width, window_height);
    fprintf(stderr, "[pnd] window %dx%d, swap interval %d, PND_240P=%s\n", window_width, window_height, swap_interval,
            getenv("PND_240P") ? getenv("PND_240P") : "-");

    g_turok_internal_w = g_turok_internal_h = 0;   /* 1:1, never an internal render scale */
    g_cfg_win_w = window_width;
    g_cfg_win_h = window_height;
    g_cfg_fullscreen = 1;

    { const char *fe = getenv("TUROK_FPS"); if (fe && *fe) target_fps = atoi(fe); }
    { const char *st = getenv("TUROK_PND_STATS"); pnd_stats = st && atoi(st); }
    qpc_freq = SDL_GetPerformanceFrequency();
    open_pad();
}

static void gfx_pinedra_wm_close(void) {}

static int gfx_pinedra_wm_get_display_mode(int modenum, int *out_w, int *out_h) { (void)modenum; *out_w = window_width; *out_h = window_height; return 1; }
static int gfx_pinedra_wm_get_current_display_mode(int *out_w, int *out_h) { *out_w = window_width; *out_h = window_height; return 1; }
static int gfx_pinedra_wm_get_num_display_modes(void) { return 1; }
static int32_t gfx_pinedra_wm_get_fullscreen_state(void) { return 1; }
static void gfx_pinedra_wm_set_fullscreen_changed_callback(void (*cb)(bool)) { on_fullscreen_changed_callback = cb; }
static void gfx_pinedra_wm_set_fullscreen(bool enable) { (void)enable; }
static void gfx_pinedra_wm_set_fullscreen_exclusive(bool exc) { (void)exc; }
static void gfx_pinedra_wm_set_fullscreen_flag(int32_t mode) { (void)mode; }
static int32_t gfx_pinedra_wm_get_fullscreen_flag_mode(void) { return 0; }
static int32_t gfx_pinedra_wm_get_maximized_state(void) { return 0; }
static void gfx_pinedra_wm_set_maximize(bool enable) { (void)enable; }
static void gfx_pinedra_wm_get_active_window_refresh_rate(uint32_t *refresh_rate) { *refresh_rate = 60; }
static void gfx_pinedra_wm_set_cursor_visibility(bool visible) { (void)visible; }
static void gfx_pinedra_wm_set_closest_resolution(int32_t w, int32_t h, bool c) { (void)w; (void)h; (void)c; }
static void gfx_pinedra_wm_set_dimensions(uint32_t w, uint32_t h, int32_t x, int32_t y) { (void)w; (void)h; (void)x; (void)y; }
static void gfx_pinedra_wm_get_dimensions(uint32_t *width, uint32_t *height, int32_t *posX, int32_t *posY) {
    *width = (uint32_t)window_width; *height = (uint32_t)window_height;
    if (posX) *posX = 0;
    if (posY) *posY = 0;
}
static void gfx_pinedra_wm_get_centered_positions(int32_t w, int32_t h, int32_t *posX, int32_t *posY) { (void)w; (void)h; *posX = 0; *posY = 0; }

/* ---- input: keyboard + mouse + the game controller -> the N64 pad ----------------------------------- */

/* N64 controller bits (PR/os_cont.h) */
#define N64_A 0x8000u
#define N64_B 0x4000u
#define N64_Z 0x2000u
#define N64_START 0x1000u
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
    if (s > 80) s = 80;
    if (s < -80) s = -80;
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

static int pbtn(SDL_GameControllerButton b) { return g_pad ? SDL_GameControllerGetButton(g_pad, b) : 0; }
static int paxis(SDL_GameControllerAxis a) { return g_pad ? SDL_GameControllerGetAxis(g_pad, a) : 0; }
extern "C" int turokMenuInputWanted(void);   /* tengine.c: a menu is up or the game is not in play */

static unsigned pad_held_mask(void) {
    unsigned m = 0;
    #define PADSET(bit, cond) do { if (cond) m |= (1u << (bit)); } while (0)
    PADSET(PADBTN_A,      pbtn(SDL_CONTROLLER_BUTTON_A));
    PADSET(PADBTN_B,      pbtn(SDL_CONTROLLER_BUTTON_B));
    PADSET(PADBTN_X,      pbtn(SDL_CONTROLLER_BUTTON_X));
    PADSET(PADBTN_Y,      pbtn(SDL_CONTROLLER_BUTTON_Y));
    PADSET(PADBTN_L,      pbtn(SDL_CONTROLLER_BUTTON_LEFTSHOULDER));
    PADSET(PADBTN_R,      pbtn(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER));
    PADSET(PADBTN_ZL,     paxis(SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 16000);
    PADSET(PADBTN_ZR,     paxis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 16000);
    PADSET(PADBTN_START,  pbtn(SDL_CONTROLLER_BUTTON_START));
    PADSET(PADBTN_SELECT, pbtn(SDL_CONTROLLER_BUTTON_BACK));
    PADSET(PADBTN_DUP,    pbtn(SDL_CONTROLLER_BUTTON_DPAD_UP));
    PADSET(PADBTN_DDOWN,  pbtn(SDL_CONTROLLER_BUTTON_DPAD_DOWN));
    PADSET(PADBTN_DLEFT,  pbtn(SDL_CONTROLLER_BUTTON_DPAD_LEFT));
    PADSET(PADBTN_DRIGHT, pbtn(SDL_CONTROLLER_BUTTON_DPAD_RIGHT));
    #undef PADSET
    return m;
}
/* PADACT_* -> the N64 pad bit it asserts while HELD (0 = an EDGE-only action: weapon cycle / walk toggle). */
static const unsigned s_padact_bit[PADACT_MAX] = {
    N64_CU, N64_CD, N64_CL, N64_CR,
    N64_Z,  N64_R,  N64_L,  0,
    0, 0
};

static void turok_pinedra_update_input(void) {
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
        } else if (g_pad && gamepad_on()) {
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
    if (g_pad && gamepad_on()) {
        int lx = paxis(SDL_CONTROLLER_AXIS_LEFTX), ly = paxis(SDL_CONTROLLER_AXIS_LEFTY);
        int rx = paxis(SDL_CONTROLLER_AXIS_RIGHTX), ry = paxis(SDL_CONTROLLER_AXIS_RIGHTY);
#ifdef TUROK_PINEDRA_MH
        /* a right stick the core did not pass on (a pad Main_MiSTer made player 2 or later, or a pad without a map
         * for its right stick): read from Linux by the hybrid library, as the other Pinedra ports do (2026-12-13) */
        if (!rx && !ry && MH_IsOpen()) { int x = 0, y = 0; if (MH_ReadRightStick(&x, &y)) { rx = x >= 127 ? 32767 : x * 256; ry = y >= 127 ? 32767 : y * 256; } }
#endif
        const int DZ_CENTER = 7000;
        static bool lAct = false, rAct = false;
        #define ABSI(x) ((x) < 0 ? -(x) : (x))
        if (ABSI(lx) < DZ_CENTER && ABSI(ly) < DZ_CENTER) lAct = true;
        if (ABSI(rx) < DZ_CENTER && ABSI(ry) < DZ_CENTER) rAct = true;
        if (!lAct) { lx = ly = 0; }
        if (!rAct) { rx = ry = 0; }
        #undef ABSI
        { extern float g_turok_forward, g_turok_strafe;
          g_turok_forward = -(float)axis_to_n64(ly) / 80.0f;
          g_turok_strafe  =  (float)axis_to_n64(lx) / 80.0f; }
        /* the stick is a RATE (gfx_mister.cpp): full deflection turns 3.5 rad/s at look sensitivity 1 */
        { static Uint32 s_lastticks = 0;
          Uint32 now = SDL_GetTicks();
          float dt = s_lastticks ? (float)(now - s_lastticks) / 1000.0f : 0.0f;
          s_lastticks = now;
          if (dt > 0.25f) dt = 0.25f;
          float rate = g_turok_look_sens * 3.5f * dt;
          #define STICKCURVE(v) ((v) < -6554 || (v) > 6554 ? (((v) < 0 ? -1.0f : 1.0f) * (((float)(v) / 32767.0f) * ((float)(v) / 32767.0f))) : 0.0f)
          g_look_yaw   += STICKCURVE(rx) * rate;
          g_look_pitch += STICKCURVE(ry) * rate * (mouse_invert() ? 1.0f : -1.0f);
          #undef STICKCURVE
        }

        /* the d-pad is the menus' N64 stick (the arrow keys above do the same); Pinedra's driver keeps the
         * left stick's own d-pad presses out (PND_STICK_DPAD unset) */
        if (pbtn(SDL_CONTROLLER_BUTTON_DPAD_LEFT))  sx -= 80;
        if (pbtn(SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) sx += 80;
        if (pbtn(SDL_CONTROLLER_BUTTON_DPAD_UP))    sy += 80;
        if (pbtn(SDL_CONTROLLER_BUTTON_DPAD_DOWN))  sy -= 80;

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
        /* Start + L3 is the quick save, Start + R3 the quick load; Start alone pauses on its release (gfx_mister.cpp) */
        { static int startWas = 0, combo = 0, pulse = 0, l3Was = 0, r3Was = 0;
          int l3 = pbtn(SDL_CONTROLLER_BUTTON_LEFTSTICK), r3 = pbtn(SDL_CONTROLLER_BUTTON_RIGHTSTICK);
          const int start = pbtn(SDL_CONTROLLER_BUTTON_START);
#ifdef TUROK_PINEDRA_MH
          /* the stick clicks from Linux too (any pad), as L4 / R4 below */
          { int ml3 = 0, mr3 = 0; if (MH_IsOpen()) { MH_ReadStickButtons(&ml3, &mr3); l3 = l3 || ml3; r3 = r3 || mr3; } }
#endif
          if (start) {
              if (l3 && !l3Was) { g_quicksave_req = 1; combo = 1; }
              if (r3 && !r3Was) { g_quickload_req = 1; combo = 1; }
          } else {
              if (startWas && !combo) pulse = 2;
              combo = 0;
          }
          /* R3 alone: the view level again (the house layout's Center View, 2026-12-13): tengine.c's held pitch
           * is cleared (mister/patch_turok_centerview.py) */
          if (!start && r3 && !r3Was) { g_look_center = 1; if (getenv("TUROK_PADLOG")) fprintf(stderr, "[pnd] R3: center view\n"); }
          if (pulse) { btn |= N64_START; pulse--; }
          startWas = start; l3Was = l3; r3Was = r3; }
#ifdef TUROK_PINEDRA_MH
        /* L4 the quick save, R4 the quick load: an 8BitDo pad's back buttons, which Main_MiSTer does not pass on;
         * the hybrid library reads them from Linux (MH_ReadPaddles, 2026-12-13) */
        { static int l4Was = 0, r4Was = 0; int l4 = 0, r4 = 0;
          if (MH_IsOpen()) MH_ReadPaddles(&l4, &r4);
          if (l4 && !l4Was) { g_quicksave_req = 1; if (getenv("TUROK_PADLOG")) fprintf(stderr, "[pnd] L4: quick save\n"); }
          if (r4 && !r4Was) { g_quickload_req = 1; if (getenv("TUROK_PADLOG")) fprintf(stderr, "[pnd] R4: quick load\n"); }
          l4Was = l4; r4Was = r4; }
#endif
        /* the raw N64 A and B only while a menu is up or the game is not in play (gfx_mister.cpp: in play Turok
         * reads A / B as next / previous weapon); B backs out of the pause and options screens */
        { extern int g_turok_menu_cancel;
          static int s_back_prev = 0;
          const int back = pbtn(SDL_CONTROLLER_BUTTON_B);
          if (turokMenuInputWanted()) {
              if (pbtn(SDL_CONTROLLER_BUTTON_A)) btn |= N64_A;
              if (back) btn |= N64_B;
              if (back && !s_back_prev) g_turok_menu_cancel = 1;
          }
          if (!back && s_back_prev) g_turok_menu_cancel = 0;
          s_back_prev = back; }
    }

    if (sx > 80) sx = 80;
    if (sx < -80) sx = -80;
    if (sy > 80) sy = 80;
    if (sy < -80) sy = -80;
    inputSetState(btn, (signed char)sx, (signed char)sy);
}

/* the frame's split (TUROK_PND_STATS): the game's own work (present to handle_events, handle_events to
 * start_frame), the Fast3D interpreter with the backend (start_frame to the present), the present */
static uint64_t ft_events = 0, ft_present_end = 0, ft_start = 0;
static double ft_logic = 0, ft_gfx = 0, ft_present = 0, ft_game = 0;

static void leave(int status) {
    fprintf(stderr, "[pnd] leaving after %ld frames, status %d\n", frames_presented, status);
    exit(status);
}

static void gfx_pinedra_wm_handle_events(void) {
    {
        const uint64_t now = SDL_GetPerformanceCounter();
        if (ft_present_end) ft_logic += (double)(now - ft_present_end) / (double)qpc_freq;
        ft_events = now;
    }
    SDL_Event event;

    if (!s_bind_resolved || g_cfg_bind_dirty) { g_cfg_bind_dirty = 0; resolve_all_binds(); }
    if (g_turok_req_dirty) {   /* the options menu's resolution / fullscreen rows: one mode here */
        g_turok_req_dirty = 0;
        g_turok_req_fullscreen = -1;
        g_turok_req_win_w = g_turok_req_win_h = 0;
        g_cfg_win_w = window_width; g_cfg_win_h = window_height; g_cfg_fullscreen = 1;
    }
    if (!g_pad) open_pad();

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
            case SDL_CONTROLLERDEVICEADDED:
                if (!g_pad) open_pad();
                break;
            case SDL_CONTROLLERDEVICEREMOVED:
                if (g_pad && event.cdevice.which == g_pad_id) { fprintf(stderr, "[pnd] game controller gone\n"); close_pad(); }
                break;
            case SDL_QUIT:
                /* SIGTERM: the player loaded another core (status 75, the daemon leaves the screen alone), or
                 * the program was asked to end (0: the daemon brings MiSTer's menu back) */
                leave(pnd_gl_core_gone() ? 75 : 0);
                break;
        }
    }
    turok_pinedra_update_input();
}

/* ---- frames ------------------------------------------------------------------------------------------- */

static bool gfx_pinedra_wm_start_frame(void) {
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

/* The pad's motors. The game asks for a burst (turok_rumble: strong and weak 0..255, for ms; the calls come from
 * mister/patch_turok_rumble.py). MH: the hybrid library's MH_Rumble() with the OSD's Rumble strength, fed at
 * every frame while it lasts as gfx_mister.cpp does; standalone: SDL's (Pinedra's SDL has no rumble yet: a
 * no-op until it has). */
static int rumble_strong, rumble_weak;
static Uint32 rumble_until;
static void rumble_out(int strong, int weak, Uint32 ms) {
#ifdef TUROK_PINEDRA_MH
    (void)ms;
    MH_Rumble(strong, weak);
#else
    if (g_pad) SDL_GameControllerRumble(g_pad, (Uint16)(strong * 257), (Uint16)(weak * 257), ms);
#endif
}
extern "C" void turok_rumble(int strong, int weak, int ms) {
    Uint32 until = SDL_GetTicks() + (Uint32)ms;
    if (strong > rumble_strong) rumble_strong = strong;
    if (weak > rumble_weak) rumble_weak = weak;
    if (!rumble_until || (Sint32)(until - rumble_until) > 0) rumble_until = until;
    if (!rumble_until) rumble_until = 1;
    rumble_out(rumble_strong, rumble_weak, (Uint32)ms);
}
static void turok_rumble_tick(void) {
    if (!rumble_until) return;
    if ((Sint32)(SDL_GetTicks() - rumble_until) >= 0) {
        rumble_strong = rumble_weak = 0;
        rumble_until = 0;
        rumble_out(0, 0, 0);
    } else {
#ifdef TUROK_PINEDRA_MH
        MH_Rumble(rumble_strong, rumble_weak);
#endif
    }
}

/* The OSD's Cheats page (mister/patch_turok_cheats.py puts the consumer in tengine.c; the bits as in
 * gfx_mister.cpp). MH: from the hybrid library's status word, which its Pinedra backend rebuilds from Pinedra's
 * OSD options (MISTER_HYBRID_BITMAP). Standalone: no OSD cheats (Pinedra's string has no room for them yet). */
extern "C" unsigned turok_osd_cheats(int *triggers) {
    *triggers = 0;
#ifdef TUROK_PINEDRA_MH
    static int mask_set = 0;
    if (!MH_IsOpen()) return 0;
    if (!mask_set) { MH_SetMenuMask(1 << 1); mask_set = 1; }
    uint64_t s = MH_OSDStatus();
    *triggers = MH_OSDTriggers() & 3;
    return (unsigned)((s >> 33) & 3) | ((unsigned)((s >> 35) & 0x3ff) << 2);
#else
    return 0;
#endif
}

/* A sampling profiler of the game's thread (TUROK_PCPROFILE=1; 2026-12-08, as gfx_mister.cpp's): SIGPROF every
 * millisecond of the process's CPU; a sample on the game's thread counts its program counter in 128-byte buckets of
 * the program's text, or, outside it (libGL, libc, SDL...), by library and symbol (dladdr, after the fact); samples on
 * other threads (the driver's, the sound's) are only counted. Printed with the stats line every 300 frames:
 *   [pc] game thread N samples (M in libraries), other threads K: <addr>:<count> ...   (addr2line -f -e turok.sym)
 *   [pc] libraries: <library>:<symbol>:<count> ...
 *   [pc] callers: <library>:<symbol> <- <caller>:<count> ...  (the caller from the link register: a turok address for
 *        addr2line, or library:symbol; 2026-12-08, round 3, for the syscall samples) */
#include <signal.h>
#include <sys/time.h>
#include <sys/syscall.h>
#include <ucontext.h>
#include <dlfcn.h>
static uint32_t *pcHist; static uintptr_t pcBase, pcEnd; static int pcOn = -1;
static volatile uint32_t pcSamples, pcOther; static long pcTid;
static const int PC_LIBS = 32768;
static uintptr_t *pcLib, *pcLibLr; static volatile uint32_t pcLibN;
extern "C" char __executable_start, etext;
static void pc_handler(int, siginfo_t *, void *ucv) {
    if (syscall(SYS_gettid) != pcTid) { pcOther++; return; }
    const uintptr_t pc = ((ucontext_t *)ucv)->uc_mcontext.arm_pc;
    if (pc >= pcBase && pc < pcEnd) pcHist[(pc - pcBase) >> 7]++;
    else if (pcLibN < (uint32_t)PC_LIBS) { pcLib[pcLibN] = pc; pcLibLr[pcLibN] = ((ucontext_t *)ucv)->uc_mcontext.arm_lr; pcLibN++; }
    pcSamples++;
}
static void pc_profile_tick(void) {
    if (pcOn < 0) {
        const char *e = getenv("TUROK_PCPROFILE"); pcOn = (e && atoi(e)) ? 1 : 0;
        if (!pcOn) return;
        pcTid = syscall(SYS_gettid);
        pcBase = (uintptr_t)&__executable_start; pcEnd = (uintptr_t)&etext;
        pcHist = (uint32_t *)calloc(((pcEnd - pcBase) >> 7) + 1, sizeof(uint32_t));
        pcLib = (uintptr_t *)calloc(PC_LIBS, sizeof(uintptr_t));
        pcLibLr = (uintptr_t *)calloc(PC_LIBS, sizeof(uintptr_t));
        struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_sigaction = pc_handler; sa.sa_flags = SA_SIGINFO | SA_RESTART;
        sigaction(SIGPROF, &sa, nullptr);
        struct itimerval it; it.it_interval.tv_sec = 0; it.it_interval.tv_usec = 1000; it.it_value = it.it_interval;
        setitimer(ITIMER_PROF, &it, nullptr);
        fprintf(stderr, "[pc] sampling the game's thread, text %p..%p\n", (void *)pcBase, (void *)pcEnd);
        return;
    }
    if (!pcOn) return;
    const size_t n = ((pcEnd - pcBase) >> 7) + 1;
    const uint32_t nl = pcLibN;
    fprintf(stderr, "[pc] game thread %u samples (%u in libraries), other threads %u:", pcSamples, nl, pcOther);
    for (int k = 0; k < 64; k++) {   /* the top 64 buckets */
        size_t best = 0; uint32_t bv = 0;
        for (size_t i = 0; i < n; i++) if (pcHist[i] > bv) { bv = pcHist[i]; best = i; }
        if (!bv) break;
        fprintf(stderr, " %x:%u", (unsigned)(pcBase + (best << 7)), bv);
        pcHist[best] = 0;
    }
    fprintf(stderr, "\n");
    /* the library samples by library and symbol */
    struct Ent { const char *lib, *sym; uintptr_t off; uint32_t n; };
    static Ent ent[256]; int ne = 0;
    for (uint32_t i = 0; i < nl && i < (uint32_t)PC_LIBS; i++) {
        Dl_info di; memset(&di, 0, sizeof di);
        const char *lib = "?", *sym = "?"; uintptr_t off = pcLib[i];
        if (dladdr((void *)pcLib[i], &di)) {
            if (di.dli_fname) { lib = strrchr(di.dli_fname, '/'); lib = lib ? lib + 1 : di.dli_fname; }
            if (di.dli_sname) { sym = di.dli_sname; off = 0; } else if (di.dli_fbase) off = pcLib[i] - (uintptr_t)di.dli_fbase;
            if (!di.dli_sname) off &= ~(uintptr_t)0xff;    /* no symbol (a stripped library): 256-byte buckets of its offset */
        }
        int k = 0;
        for (; k < ne; k++) if (ent[k].lib == lib && ent[k].sym == sym && ent[k].off == off) break;
        if (k == ne) { if (ne == 256) continue; ent[ne++] = Ent{ lib, sym, off, 0 }; }
        ent[k].n++;
    }
    fprintf(stderr, "[pc] libraries:");
    for (int r = 0; r < 24; r++) {
        int best = -1;
        for (int k = 0; k < ne; k++) if (ent[k].n && (best < 0 || ent[k].n > ent[best].n)) best = k;
        if (best < 0) break;
        if (ent[best].off) fprintf(stderr, " %s+%lx:%u", ent[best].lib, (unsigned long)ent[best].off, ent[best].n);
        else fprintf(stderr, " %s:%s:%u", ent[best].lib, ent[best].sym, ent[best].n);
        ent[best].n = 0;
    }
    fprintf(stderr, "\n");
    /* the callers of the library samples: the symbol sampled and who called it (lr) */
    {
        struct Call { const char *lib, *sym; uintptr_t caller; const char *clib, *csym; uint32_t n; };
        static Call calls[256]; int nc = 0;
        for (uint32_t i = 0; i < nl && i < (uint32_t)PC_LIBS; i++) {
            Dl_info di; memset(&di, 0, sizeof di);
            const char *lib = "?", *sym = "?";
            if (dladdr((void *)pcLib[i], &di)) {
                if (di.dli_fname) { lib = strrchr(di.dli_fname, '/'); lib = lib ? lib + 1 : di.dli_fname; }
                if (di.dli_sname) sym = di.dli_sname;
            }
            const uintptr_t lr = pcLibLr[i] & ~(uintptr_t)1;
            uintptr_t caller = 0; const char *clib = nullptr, *csym = nullptr;
            if (lr >= pcBase && lr < pcEnd) caller = lr;
            else {
                Dl_info dc; memset(&dc, 0, sizeof dc);
                clib = "?"; csym = "?";
                if (dladdr((void *)lr, &dc)) {
                    if (dc.dli_fname) { clib = strrchr(dc.dli_fname, '/'); clib = clib ? clib + 1 : dc.dli_fname; }
                    if (dc.dli_sname) csym = dc.dli_sname;
                }
            }
            int k = 0;
            for (; k < nc; k++) if (calls[k].lib == lib && calls[k].sym == sym && calls[k].caller == caller && calls[k].clib == clib && calls[k].csym == csym) break;
            if (k == nc) { if (nc == 256) continue; calls[nc++] = Call{ lib, sym, caller, clib, csym, 0 }; }
            calls[k].n++;
        }
        fprintf(stderr, "[pc] callers:");
        for (int r = 0; r < 24; r++) {
            int best = -1;
            for (int k = 0; k < nc; k++) if (calls[k].n && (best < 0 || calls[k].n > calls[best].n)) best = k;
            if (best < 0) break;
            const Call &c = calls[best];
            if (c.caller) fprintf(stderr, " %s:%s<-%x:%u", c.lib, c.sym, (unsigned)c.caller, c.n);
            else fprintf(stderr, " %s:%s<-%s:%s:%u", c.lib, c.sym, c.clib, c.csym, c.n);
            calls[best].n = 0;
        }
        fprintf(stderr, "\n");
    }
    memset(pcHist, 0, n * sizeof(uint32_t)); pcSamples = 0; pcOther = 0; pcLibN = 0;
}

static void gfx_pinedra_wm_swap_buffers_begin(void) {
    const uint64_t t_begin = SDL_GetPerformanceCounter();
    if (ft_events) ft_gfx += (double)(t_begin - ft_events) / (double)qpc_freq;
    if (crosshair && !turokMenuInputWanted()) gfx_pinedra_draw_crosshair();
#ifdef TUROK_PINEDRA_MH
    /* MH: the library's FPS counter, info box and messages over the frame (it saves and restores GL state;
     * the backend forgets its shadow of it anyway) */
    MH_PndOverlay(window_width, window_height);
    gfx_pinedra_reset_state();
#endif
    if (target_fps) sync_framerate_with_timer();
    SDL_GL_SwapWindow(wnd);
    frames_presented++;
    turok_rumble_tick();
    {
        const uint64_t t_end = SDL_GetPerformanceCounter();
        ft_present += (double)(t_end - t_begin) / (double)qpc_freq;
        ft_present_end = t_end;
    }
    if (frames_presented == 1) pc_profile_tick();   /* starts the sampler when asked */
    if (pnd_stats && (frames_presented % 300) == 0) {
        pc_profile_tick();
        struct GfxPinedraStats s;
        gfx_pinedra_stats(&s);
        fprintf(stderr, "[pnd] frame %ld: %u draws from %u batches (%u merged), %u vertices, %u uploads, %u fog-coordinate draws, "
                "%u approximated batches, repack %.1f ms (%u distinct vertices), GL calls of the draws %.1f ms; per frame: game %.1f ms, gfx %.1f ms (the game's own %.1f, Fast3D + GL calls %.1f), "
                "swap %.1f ms\n",
                frames_presented, s.draws, s.batches, s.merged, s.vertices, s.uploads, s.fogcoord, s.approx, s.prep_us / 1000.0, s.unique, s.gl_us / 1000.0,
                ft_logic * 1000.0 / 300.0, ft_gfx * 1000.0 / 300.0, ft_game * 1000.0 / 300.0, (ft_gfx - ft_game) * 1000.0 / 300.0,
                ft_present * 1000.0 / 300.0);
        ft_logic = ft_gfx = ft_present = ft_game = 0;
    }
}

static void gfx_pinedra_wm_swap_buffers_end(void) {}
static double gfx_pinedra_wm_get_time(void) { return SDL_GetPerformanceCounter() / (double)qpc_freq; }
static int32_t gfx_pinedra_wm_get_target_fps(void) { return target_fps; }
static void gfx_pinedra_wm_set_target_fps(int fps) { target_fps = fps; }
static bool gfx_pinedra_wm_can_disable_vsync(void) { return true; }
static void *gfx_pinedra_wm_get_window_handle(void) { return (void *)wnd; }
static void gfx_pinedra_wm_set_window_title(const char *title) { if (wnd) SDL_SetWindowTitle(wnd, title); }
static int gfx_pinedra_wm_get_swap_interval(void) { return swap_interval; }
static bool gfx_pinedra_wm_set_swap_interval(int interval) {
    swap_interval = interval;
    return SDL_GL_SetSwapInterval(interval) == 0;
}
static uint32_t gfx_pinedra_wm_get_screen_framebuffer(void) { return 0; }

extern "C" struct GfxWindowManagerAPI gfx_pinedra_wm;
struct GfxWindowManagerAPI gfx_pinedra_wm = {
    gfx_pinedra_wm_init,
    gfx_pinedra_wm_close,
    gfx_pinedra_wm_get_display_mode,
    gfx_pinedra_wm_get_current_display_mode,
    gfx_pinedra_wm_get_num_display_modes,
    gfx_pinedra_wm_get_fullscreen_state,
    gfx_pinedra_wm_set_fullscreen_changed_callback,
    gfx_pinedra_wm_set_fullscreen,
    gfx_pinedra_wm_set_fullscreen_exclusive,
    gfx_pinedra_wm_set_fullscreen_flag,
    gfx_pinedra_wm_get_fullscreen_flag_mode,
    gfx_pinedra_wm_get_maximized_state,
    gfx_pinedra_wm_set_maximize,
    gfx_pinedra_wm_get_active_window_refresh_rate,
    gfx_pinedra_wm_set_cursor_visibility,
    gfx_pinedra_wm_set_closest_resolution,
    gfx_pinedra_wm_set_dimensions,
    gfx_pinedra_wm_get_dimensions,
    gfx_pinedra_wm_get_centered_positions,
    gfx_pinedra_wm_handle_events,
    gfx_pinedra_wm_start_frame,
    gfx_pinedra_wm_swap_buffers_begin,
    gfx_pinedra_wm_swap_buffers_end,
    gfx_pinedra_wm_get_time,
    gfx_pinedra_wm_get_target_fps,
    gfx_pinedra_wm_set_target_fps,
    gfx_pinedra_wm_can_disable_vsync,
    gfx_pinedra_wm_get_window_handle,
    gfx_pinedra_wm_set_window_title,
    gfx_pinedra_wm_get_swap_interval,
    gfx_pinedra_wm_set_swap_interval,
    gfx_pinedra_wm_get_screen_framebuffer,
};

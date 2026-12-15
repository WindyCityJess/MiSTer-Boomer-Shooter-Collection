// SPDX-License-Identifier: GPL-2.0-or-later
// Part of Hybrid_MiSTer (hps/LICENSE).
//
// The hybrid core's SDL2 drivers, answered on the Pinedra GPU core's SDL2:
// pinedra/mister_pinedra_sdl.h. Compiled without that header's macros (the
// real SDL calls are made here).
// WindyCityJess, 2026-12-14; written with the assistance of AI.

#define MISTER_PINEDRA_SDL_IMPLEMENTATION 1

#include <SDL.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mister_hybrid.h"
#include "mister_pinedra.h"

// The games get these through SDL's own headers, renamed by mister_pinedra_sdl.h
SDL_Window* MH_PndSDL_CreateWindow(const char* title, int x, int y, int w, int h, Uint32 flags);
void MH_PndSDL_DestroyWindow(SDL_Window* window);
SDL_Surface* MH_PndSDL_GetWindowSurface(SDL_Window* window);
int MH_PndSDL_UpdateWindowSurface(SDL_Window* window);
int MH_PndSDL_UpdateWindowSurfaceRects(SDL_Window* window, const SDL_Rect* rects, int numrects);
void MH_PndSDL_GetWindowSize(SDL_Window* window, int* w, int* h);
void MH_PndSDL_GetWindowSizeInPixels(SDL_Window* window, int* w, int* h);
void MH_PndSDL_SetWindowSize(SDL_Window* window, int w, int h);
SDL_Renderer* MH_PndSDL_Renderer(void);
void MH_PndSDL_LogicalSize(int* w, int* h);
SDL_Renderer* MH_PndSDL_CreateRenderer(SDL_Window* window, int index, Uint32 flags);
void MH_PndSDL_DestroyRenderer(SDL_Renderer* r);
int MH_PndSDL_RenderSetLogicalSize(SDL_Renderer* r, int w, int h);
void MH_PndSDL_RenderPresent(SDL_Renderer* r);
void MH_PndSDL_MixLibrary(Uint8* stream, int len, int rate, int channels, SDL_AudioFormat format);
int MH_PndSDL_NumJoysticks(void);
void MH_PndSDL_WarpMouseInWindow(SDL_Window* window, int x, int y);
SDL_Joystick* MH_PndSDL_JoystickOpen(int device_index);
const char* MH_PndSDL_JoystickNameForIndex(int device_index);
SDL_JoystickID MH_PndSDL_JoystickInstanceID(SDL_Joystick* joystick);
int MH_PndSDL_PollEvent(SDL_Event* event);
int MH_PndSDL_WaitEvent(SDL_Event* event);
int MH_PndSDL_WaitEventTimeout(SDL_Event* event, int timeout);
int MH_PndSDL_PeepEvents(SDL_Event* events, int numevents, SDL_eventaction action, Uint32 minType, Uint32 maxType);
SDL_GameController* MH_PndSDL_GameControllerOpen(int device_index);
SDL_JoystickGUID MH_PndSDL_JoystickGetDeviceGUID(int device_index);
SDL_bool MH_PndSDL_IsGameController(int device_index);
int MH_PndSDL_OpenAudio(SDL_AudioSpec* desired, SDL_AudioSpec* obtained);
SDL_AudioDeviceID MH_PndSDL_OpenAudioDevice(const char* device, int iscapture, const SDL_AudioSpec* desired,
                                            SDL_AudioSpec* obtained, int allowed_changes);

// ---- the window and its surface ----

static SDL_Window* real_window;
static SDL_Renderer* renderer;
static SDL_Texture* texture;
static SDL_Surface* surface;
static int logical_w = 320, logical_h = 240;
static int tex_w, tex_h;
static Uint32 tex_format;
static int surface_asked; // since the last present

static Uint32 hint_format(void) {
    const char* hint = SDL_GetHint("SDL_MISTER_VIDEO_FORMAT");

    return hint && SDL_strcasecmp(hint, "INDEX8") == 0 ? SDL_PIXELFORMAT_INDEX8 : SDL_PIXELFORMAT_RGB565;
}

static void free_surface(void) {
    if (surface) {
        SDL_FreeSurface(surface);
        surface = NULL;
    }
}

SDL_Window* MH_PndSDL_CreateWindow(const char* title, int x, int y, int w, int h, Uint32 flags) {
    (void)x;
    (void)y;
    (void)flags;
    if (w > 0 && h > 0) {
        logical_w = w;
        logical_h = h;
    }
    // The hybrid SDL's video driver attached to the core itself: a game whose launcher opened the library and
    // then started the game's program (Descent) never calls MH_Open(), and had no pad and no FM music here
    if (!MH_IsOpen()) {
        MH_Open();
    }
    free_surface();
    if (real_window) {
        return real_window; // the screen is one
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
    real_window =
        SDL_CreateWindow(title ? title : "", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, 640, 480, SDL_WINDOW_FULLSCREEN_DESKTOP);
    if (!real_window) {
        return NULL;
    }
    renderer = SDL_CreateRenderer(real_window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer) {
        fprintf(stderr, "mister pinedra sdl: no renderer: %s\n", SDL_GetError());
    }
    SDL_ShowCursor(SDL_DISABLE);
    return real_window;
}

void MH_PndSDL_DestroyWindow(SDL_Window* window) {
    if (window != real_window) {
        SDL_DestroyWindow(window);
        return;
    }
    // kept: the game's next window is the same screen (a change of its size goes through MH_PndSDL_CreateWindow())
    free_surface();
}

void MH_PndSDL_GetWindowSize(SDL_Window* window, int* w, int* h) {
    if (window != real_window) {
        SDL_GetWindowSize(window, w, h);
        return;
    }
    if (w) {
        *w = logical_w;
    }
    if (h) {
        *h = logical_h;
    }
}

void MH_PndSDL_GetWindowSizeInPixels(SDL_Window* window, int* w, int* h) {
    if (window != real_window) {
        SDL_GetWindowSizeInPixels(window, w, h);
        return;
    }
    MH_PndSDL_GetWindowSize(window, w, h);
}

void MH_PndSDL_SetWindowSize(SDL_Window* window, int w, int h) {
    if (window != real_window) {
        SDL_SetWindowSize(window, w, h);
        return;
    }
    if (w > 0 && h > 0 && (w != logical_w || h != logical_h)) {
        logical_w = w;
        logical_h = h;
        free_surface();
    }
}

SDL_Surface* MH_PndSDL_GetWindowSurface(SDL_Window* window) {
    Uint32 format = hint_format();

    if (window != real_window) {
        return SDL_GetWindowSurface(window);
    }
    if (surface && (surface->w != logical_w || surface->h != logical_h || surface->format->format != format)) {
        free_surface();
    }
    if (!surface) {
        surface = SDL_CreateRGBSurfaceWithFormat(0, logical_w, logical_h, 0, format);
    }
    surface_asked = 1;
    return surface;
}

int MH_PndSDL_UpdateWindowSurface(SDL_Window* window) {
    void* out = NULL;
    int out_pitch = 0, x, y;
    Uint32 want;

    if (window != real_window) {
        return SDL_UpdateWindowSurface(window);
    }
    if (!surface || !renderer) {
        return SDL_SetError("mister pinedra sdl: no surface for the window");
    }
    want = surface->format->format == SDL_PIXELFORMAT_INDEX8 ? SDL_PIXELFORMAT_ARGB8888 : SDL_PIXELFORMAT_RGB565;
    if (!texture || tex_w != surface->w || tex_h != surface->h || tex_format != want) {
        if (texture) {
            SDL_DestroyTexture(texture);
        }
        texture = SDL_CreateTexture(renderer, want, SDL_TEXTUREACCESS_STREAMING, surface->w, surface->h);
        tex_w = surface->w;
        tex_h = surface->h;
        tex_format = want;
        if (!texture) {
            return -1;
        }
    }
    if (SDL_LockTexture(texture, NULL, &out, &out_pitch) != 0) {
        return -1;
    }
    if (want == SDL_PIXELFORMAT_ARGB8888) {
        const SDL_Palette* palette = surface->format->palette;
        Uint32 lut[256];

        for (x = 0; x < 256; x++) {
            lut[x] = 0xff000000u;
            if (palette && x < palette->ncolors) {
                lut[x] |= ((Uint32)palette->colors[x].r << 16) | ((Uint32)palette->colors[x].g << 8) | palette->colors[x].b;
            }
        }
        for (y = 0; y < surface->h; y++) {
            const Uint8* src = (const Uint8*)surface->pixels + (size_t)y * (size_t)surface->pitch;
            Uint32* dst = (Uint32*)((Uint8*)out + (size_t)y * (size_t)out_pitch);

            for (x = 0; x < surface->w; x++) {
                dst[x] = lut[src[x]];
            }
        }
    } else {
        for (y = 0; y < surface->h; y++) {
            memcpy((Uint8*)out + (size_t)y * (size_t)out_pitch, (const Uint8*)surface->pixels + (size_t)y * (size_t)surface->pitch,
                   (size_t)surface->w * 2);
        }
    }
    SDL_UnlockTexture(texture);
    SDL_RenderCopy(renderer, texture, NULL, NULL);
    SDL_RenderPresent(renderer);
    return 0;
}

int MH_PndSDL_UpdateWindowSurfaceRects(SDL_Window* window, const SDL_Rect* rects, int numrects) {
    if (window != real_window) {
        return SDL_UpdateWindowSurfaceRects(window, rects, numrects);
    }
    return MH_PndSDL_UpdateWindowSurface(window);
}

// ---- for pinedra/mister_pinedra_present.c, when a game uses both (its window from SDL, its frames with MH_Present()):
// the one screen's renderer, and the size the game gave its window ----

SDL_Renderer* MH_PndSDL_Renderer(void) {
    if (!real_window) {
        MH_PndSDL_CreateWindow("", 0, 0, logical_w, logical_h, 0);
    }
    return renderer;
}

void MH_PndSDL_LogicalSize(int* w, int* h) {
    *w = logical_w;
    *h = logical_h;
}

// ---- a game that draws with SDL's renderer itself (the hybrid SDL had the software one only) ----

SDL_Renderer* MH_PndSDL_CreateRenderer(SDL_Window* window, int index, Uint32 flags) {
    if (window != real_window) {
        return SDL_CreateRenderer(window, index, flags);
    }
    return renderer; // the window's one renderer: the GPU's, a frame a refresh
}

void MH_PndSDL_DestroyRenderer(SDL_Renderer* r) {
    if (r != renderer) {
        SDL_DestroyRenderer(r);
    }
}

// A game that draws into the window surface and presents with the (software) renderer, which on the hybrid SDL
// handed that surface to the core (OpenDUNE's direct draw): the surface it asked for since the last present is shown
void MH_PndSDL_RenderPresent(SDL_Renderer* r) {
    if (r == renderer && surface_asked && surface) {
        surface_asked = 0;
        MH_PndSDL_UpdateWindowSurface(real_window);
        return;
    }
    SDL_RenderPresent(r);
}

// the game's picture over the whole 4:3 screen (SDL's logical size would keep 320x200 at 16:10, with bars)
int MH_PndSDL_RenderSetLogicalSize(SDL_Renderer* r, int w, int h) {
    int ow = 0, oh = 0;

    if (r != renderer) {
        return SDL_RenderSetLogicalSize(r, w, h);
    }
    if (w <= 0 || h <= 0 || SDL_GetRendererOutputSize(r, &ow, &oh) != 0 || ow <= 0 || oh <= 0) {
        return -1;
    }
    return SDL_RenderSetScale(r, (float)ow / (float)w, (float)oh / (float)h);
}

// ---- the joysticks: the library's players 1 and 2 (sdl2/SDL_mistervideo.c) ----

#define NUM_JOYSTICKS 2
#define NUM_BUTTONS 32
#define BUTTON_MENU_OK 28
#define BUTTON_MENU_BACK 29
#define BUTTON_L3 30
#define BUTTON_R3 31

static SDL_Joystick* joysticks[NUM_JOYSTICKS];
static int joystick_index[NUM_JOYSTICKS] = { -1, -1 };
static int joysticks_made;

static int any_pad(void) {
    static int known = -1;

    if (known < 0) {
        const char* e = getenv("MISTER_HYBRID_PND_ANYPAD");

        known = e && atoi(e) != 0;
    }
    return known;
}

static void SDLCALL joystick_update(void* userdata) {
    const int player = (int)(intptr_t)userdata;
    SDL_Joystick* joystick = joysticks[player];
    mh_input input;
    Uint32 joy;
    int menu_ok = 0, menu_back = 0, i;
    Uint8 hat = SDL_HAT_CENTERED;

    if (!joystick || !MH_IsOpen()) {
        return;
    }
    // at most every 2 ms: SDL updates its joysticks at every event poll, a game's waiting loop polls without end,
    // and the triggers, the right stick and the stick clicks are read from Linux with ioctl()
    {
        static Uint32 last[NUM_JOYSTICKS];
        Uint32 now = SDL_GetTicks();

        if (last[player] != 0 && (Uint32)(now - last[player]) < 2) {
            return;
        }
        last[player] = now ? now : 1;
    }
    MH_ReadInput(&input);
    joy = input.joystick[player];
    if (player == 0 && any_pad()) {
        // a game played alone (MISTER_HYBRID_PND_ANYPAD=1): player 2's pad as well (Main_MiSTer makes a pad
        // player 2 when another came first), each stick the one pushed further
        joy |= input.joystick[1];
        if (abs(input.analog_lx[1]) > abs(input.analog_lx[0])) input.analog_lx[0] = input.analog_lx[1];
        if (abs(input.analog_ly[1]) > abs(input.analog_ly[0])) input.analog_ly[0] = input.analog_ly[1];
        if (abs(input.analog_rx[1]) > abs(input.analog_rx[0])) input.analog_rx[0] = input.analog_rx[1];
        if (abs(input.analog_ry[1]) > abs(input.analog_ry[0])) input.analog_ry[0] = input.analog_ry[1];
    }
    SDL_JoystickSetVirtualAxis(joystick, 0, (Sint16)(input.analog_lx[player] * 256));
    SDL_JoystickSetVirtualAxis(joystick, 1, (Sint16)(input.analog_ly[player] * 256));
    if (player == 0) {
        int left = 0, right = 0, rx = 0, ry = 0;

        // the right stick from Linux when the core passes none (an 8BitDo pad in D-input)
        if (!MH_ReadRightStick(&rx, &ry) || (abs(input.analog_rx[0]) > abs(rx) || abs(input.analog_ry[0]) > abs(ry))) {
            rx = input.analog_rx[0];
            ry = input.analog_ry[0];
        }
        SDL_JoystickSetVirtualAxis(joystick, 2, (Sint16)(rx * 256));
        SDL_JoystickSetVirtualAxis(joystick, 3, (Sint16)(ry * 256));
        MH_ReadTriggers(&left, &right);
        SDL_JoystickSetVirtualAxis(joystick, 4, (Sint16)(left * 32767 / 255));
        SDL_JoystickSetVirtualAxis(joystick, 5, (Sint16)(right * 32767 / 255));
    } else {
        SDL_JoystickSetVirtualAxis(joystick, 2, (Sint16)(input.analog_rx[player] * 256));
        SDL_JoystickSetVirtualAxis(joystick, 3, (Sint16)(input.analog_ry[player] * 256));
    }
    if (joy & MH_JOY_UP) {
        hat |= SDL_HAT_UP;
    }
    if (joy & MH_JOY_DOWN) {
        hat |= SDL_HAT_DOWN;
    }
    if (joy & MH_JOY_LEFT) {
        hat |= SDL_HAT_LEFT;
    }
    if (joy & MH_JOY_RIGHT) {
        hat |= SDL_HAT_RIGHT;
    }
    SDL_JoystickSetVirtualHat(joystick, 0, hat);
    for (i = 0; i < BUTTON_MENU_OK; i++) {
        SDL_JoystickSetVirtualButton(joystick, i, (joy & MH_JOY_BUTTON(i)) ? SDL_PRESSED : SDL_RELEASED);
    }
    if (player == 0) {
        int l3 = 0, r3 = 0;

        MH_MenuButtonsPressed(input.osd_status, joy, &menu_ok, &menu_back);
        MH_ReadStickButtons(&l3, &r3);
        SDL_JoystickSetVirtualButton(joystick, BUTTON_L3, l3 ? SDL_PRESSED : SDL_RELEASED);
        SDL_JoystickSetVirtualButton(joystick, BUTTON_R3, r3 ? SDL_PRESSED : SDL_RELEASED);
    }
    SDL_JoystickSetVirtualButton(joystick, BUTTON_MENU_OK, menu_ok ? SDL_PRESSED : SDL_RELEASED);
    SDL_JoystickSetVirtualButton(joystick, BUTTON_MENU_BACK, menu_back ? SDL_PRESSED : SDL_RELEASED);
}

static int SDLCALL joystick_rumble(void* userdata, Uint16 low_frequency_rumble, Uint16 high_frequency_rumble) {
    if ((int)(intptr_t)userdata != 0) {
        return SDL_Unsupported();
    }
    MH_Rumble(low_frequency_rumble >> 8, high_frequency_rumble >> 8);
    return 0;
}

// Before main(): SDL is told to leave the real pads alone. A hybrid game knows two joysticks, the library's
// players, with the instance ids 0 and 1 (it may compare an event's `which` with them); the Linux pads SDL would
// find first would take those ids. The pad's own buttons still reach the game through the library.
__attribute__((constructor)) static void only_our_joysticks(void) {
    setenv("SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT", "0xffff/0xffff", 0);
    // and its joystick events are wanted whatever window SDL thinks has the keyboard: a press is dropped without
    // that focus, and the Pinedra screen is given none (OutRun and Dune II saw no button, 2026-12-14)
    setenv("SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS", "1", 0);
}

// A hybrid game knows its two joysticks by the instance ids 0 and 1 (Dune II drops a button event whose `which`
// is not 0). SDL gave ours later ids when the runtime's own pad device came first: the events of ours are
// renumbered before they are queued, and those of any other joystick are not queued at all.
static SDL_JoystickID our_id[NUM_JOYSTICKS] = { -1, -1 };

static int our_player(SDL_JoystickID id) {
    int i;

    for (i = 0; i < NUM_JOYSTICKS; i++) {
        if (joysticks[i] && our_id[i] == id) {
            return i;
        }
    }
    return -1;
}

// SDL's device index of player's joystick now, -1 without it
static int real_index(int player) {
    int n, i;

    if (player < 0 || player >= NUM_JOYSTICKS || !joysticks[player]) {
        return -1;
    }
    n = SDL_NumJoysticks();
    for (i = 0; i < n; i++) {
        if (SDL_JoystickGetDeviceInstanceID(i) == our_id[player]) {
            return i;
        }
    }
    return -1;
}

static int player_of_index(int index) {
    return our_player(SDL_JoystickGetDeviceInstanceID(index));
}

// Whether the event is one the game gets: those of other joysticks are not queued (SDL_SetEventFilter())
static int SDLCALL joystick_filter(void* userdata, SDL_Event* event) {
    (void)userdata;
    switch (event->type) {
    case SDL_JOYAXISMOTION:
        return our_player(event->jaxis.which) >= 0;
    case SDL_JOYBALLMOTION:
        return 0;
    case SDL_JOYHATMOTION:
        return our_player(event->jhat.which) >= 0;
    case SDL_JOYBUTTONDOWN:
    case SDL_JOYBUTTONUP:
        return our_player(event->jbutton.which) >= 0;
    case SDL_JOYDEVICEADDED: // a device index
        return player_of_index(event->jdevice.which) >= 0;
    case SDL_JOYDEVICEREMOVED:
        return our_player(event->jdevice.which) >= 0;
    // a game that gave the joysticks a controller mapping (Screamer: SDL_GameControllerAddMapping() for their GUID)
    case SDL_CONTROLLERAXISMOTION:
        return our_player(event->caxis.which) >= 0;
    case SDL_CONTROLLERBUTTONDOWN:
    case SDL_CONTROLLERBUTTONUP:
        return our_player(event->cbutton.which) >= 0;
    case SDL_CONTROLLERDEVICEADDED:
        return player_of_index(event->cdevice.which) >= 0;
    case SDL_CONTROLLERDEVICEREMOVED:
    case SDL_CONTROLLERDEVICEREMAPPED:
        return our_player(event->cdevice.which) >= 0;
    default:
        return 1;
    }
}

// The event as the game gets it: the player's number for SDL's instance id or device index. Done when the game
// takes the event, not in the filter: SDL's own watcher makes the controller events from the joystick's, by
// the real ids.
static void renumber(SDL_Event* event) {
    int player;

    switch (event->type) {
    case SDL_JOYAXISMOTION:
        if ((player = our_player(event->jaxis.which)) >= 0) event->jaxis.which = player;
        break;
    case SDL_JOYHATMOTION:
        if ((player = our_player(event->jhat.which)) >= 0) event->jhat.which = player;
        break;
    case SDL_JOYBUTTONDOWN:
    case SDL_JOYBUTTONUP:
        if ((player = our_player(event->jbutton.which)) >= 0) event->jbutton.which = player;
        break;
    case SDL_JOYDEVICEADDED: // the game opens it through the shim, by the player's number
        if ((player = player_of_index(event->jdevice.which)) >= 0) event->jdevice.which = player;
        break;
    case SDL_JOYDEVICEREMOVED:
        if ((player = our_player(event->jdevice.which)) >= 0) event->jdevice.which = player;
        break;
    case SDL_CONTROLLERAXISMOTION:
        if ((player = our_player(event->caxis.which)) >= 0) event->caxis.which = player;
        break;
    case SDL_CONTROLLERBUTTONDOWN:
    case SDL_CONTROLLERBUTTONUP:
        if ((player = our_player(event->cbutton.which)) >= 0) event->cbutton.which = player;
        break;
    case SDL_CONTROLLERDEVICEADDED:
        if ((player = player_of_index(event->cdevice.which)) >= 0) event->cdevice.which = player;
        break;
    case SDL_CONTROLLERDEVICEREMOVED:
    case SDL_CONTROLLERDEVICEREMAPPED:
        if ((player = our_player(event->cdevice.which)) >= 0) event->cdevice.which = player;
        break;
    default:
        break;
    }
}

int MH_PndSDL_PollEvent(SDL_Event* event) {
    int got = SDL_PollEvent(event);

    if (got && event) {
        renumber(event);
    }
    return got;
}

int MH_PndSDL_WaitEvent(SDL_Event* event) {
    int got = SDL_WaitEvent(event);

    if (got && event) {
        renumber(event);
    }
    return got;
}

int MH_PndSDL_WaitEventTimeout(SDL_Event* event, int timeout) {
    int got = SDL_WaitEventTimeout(event, timeout);

    if (got && event) {
        renumber(event);
    }
    return got;
}

int MH_PndSDL_PeepEvents(SDL_Event* events, int numevents, SDL_eventaction action, Uint32 minType, Uint32 maxType) {
    int got = SDL_PeepEvents(events, numevents, action, minType, maxType), i;

    if (events && action != SDL_ADDEVENT) {
        for (i = 0; i < got; i++) {
            renumber(&events[i]);
        }
    }
    return got;
}

SDL_JoystickID MH_PndSDL_JoystickInstanceID(SDL_Joystick* joystick) {
    SDL_JoystickID id = SDL_JoystickInstanceID(joystick);
    int player = our_player(id);

    return player >= 0 ? player : id;
}

static void make_joysticks(void) {
    static const char* const names[NUM_JOYSTICKS] = { "MiSTer Joystick 1", "MiSTer Joystick 2" };
    SDL_VirtualJoystickDesc desc;
    int i;

    if (joysticks_made) {
        return;
    }
    joysticks_made = 1;
    if (SDL_InitSubSystem(SDL_INIT_JOYSTICK) < 0) {
        return;
    }
    for (i = 0; i < NUM_JOYSTICKS; i++) {
        SDL_zero(desc);
        desc.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
        desc.type = SDL_JOYSTICK_TYPE_UNKNOWN;
        desc.vendor_id = 0xffff; // the one SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT leaves (only_our_joysticks())
        desc.product_id = 0xffff;
        desc.naxes = 6;
        desc.nbuttons = NUM_BUTTONS;
        desc.nhats = 1;
        desc.name = names[i];
        desc.userdata = (void*)(intptr_t)i;
        desc.Update = joystick_update;
        desc.Rumble = joystick_rumble;
        joystick_index[i] = SDL_JoystickAttachVirtualEx(&desc);
        if (joystick_index[i] >= 0) {
            // kept open: the virtual joystick is fed through this handle
            joysticks[i] = SDL_JoystickOpen(joystick_index[i]);
            if (joysticks[i]) {
                our_id[i] = SDL_JoystickInstanceID(joysticks[i]);
            }
        } else {
            fprintf(stderr, "mister pinedra sdl: no virtual joystick: %s\n", SDL_GetError());
        }
    }
    // SDL_SetEventFilter() empties the queue: what waits there (the joysticks' "added" events, the window's) is
    // taken out before and put back through the filter
    {
        SDL_Event waiting[64];
        int n, k;

        SDL_PumpEvents();
        n = SDL_PeepEvents(waiting, 64, SDL_GETEVENT, SDL_FIRSTEVENT, SDL_LASTEVENT);
        SDL_SetEventFilter(joystick_filter, NULL);
        for (k = 0; k < n; k++) {
            SDL_PushEvent(&waiting[k]);
        }
    }
}

// A game that warps the mouse to its own pointer's place (Need for Speed's menus: the pointer follows the
// selection, and A is a click where the pointer is) does so in the pixels of the hybrid SDL's picture-sized
// window. Pinedra's window is the screen: SDL's own warp came back as a motion event in other pixels, which put
// the pointer near the top left (Control Central never left the Player car, 2026-12-15); and with no event at
// all the page stood still. So the motion event the game expects is made here, with the place it asked for.
void MH_PndSDL_WarpMouseInWindow(SDL_Window* window, int x, int y) {
    SDL_Event event;

    SDL_zero(event);
    event.type = SDL_MOUSEMOTION;
    event.motion.windowID = window ? SDL_GetWindowID(window) : 0;
    event.motion.x = x;
    event.motion.y = y;
    SDL_PushEvent(&event);
}

int MH_PndSDL_NumJoysticks(void) {
    make_joysticks();
    return joysticks[1] ? 2 : joysticks[0] ? 1 : 0;
}

SDL_Joystick* MH_PndSDL_JoystickOpen(int device_index) {
    make_joysticks();
    if (device_index < 0 || device_index >= NUM_JOYSTICKS || !joysticks[device_index]) {
        SDL_SetError("mister pinedra sdl: no joystick %d", device_index);
        return NULL;
    }
    // the device's index may have moved (a pad plugged in): the handle kept open tells
    {
        int n = SDL_NumJoysticks(), i;
        SDL_JoystickID id = SDL_JoystickInstanceID(joysticks[device_index]);

        for (i = 0; i < n; i++) {
            if (SDL_JoystickGetDeviceInstanceID(i) == id) {
                return SDL_JoystickOpen(i);
            }
        }
    }
    return SDL_JoystickOpen(joystick_index[device_index]);
}

const char* MH_PndSDL_JoystickNameForIndex(int device_index) {
    make_joysticks();
    if (device_index < 0 || device_index >= NUM_JOYSTICKS || !joysticks[device_index]) {
        return NULL;
    }
    return SDL_JoystickName(joysticks[device_index]);
}

// A game controller only when the game gave the joystick a mapping itself (SDL has none for it)
SDL_bool MH_PndSDL_IsGameController(int device_index) {
    int index;

    make_joysticks();
    index = real_index(device_index);
    return index >= 0 ? SDL_IsGameController(index) : SDL_FALSE;
}

SDL_GameController* MH_PndSDL_GameControllerOpen(int device_index) {
    int index;

    make_joysticks();
    index = real_index(device_index);
    if (index < 0) {
        SDL_SetError("mister pinedra sdl: no joystick %d", device_index);
        return NULL;
    }
    return SDL_GameControllerOpen(index);
}

SDL_JoystickGUID MH_PndSDL_JoystickGetDeviceGUID(int device_index) {
    int index;

    make_joysticks();
    index = real_index(device_index);
    if (index < 0) {
        SDL_JoystickGUID none;

        SDL_zero(none);
        return none;
    }
    return SDL_JoystickGetDeviceGUID(index);
}

// ---- the audio callback: the library's sound added ----

static SDL_AudioCallback user_callback;
static void* user_data;
static int audio_rate = 48000, audio_channels = 2;
static SDL_AudioFormat audio_format = AUDIO_S16SYS;

// The library's sound added to a block of the game's (16-bit samples, one or two channels, any rate)
void MH_PndSDL_MixLibrary(Uint8* stream, int len, int rate, int channels, SDL_AudioFormat format) {
    static int16_t lib[2 * 4096];
    static unsigned rem;
    int16_t* out = (int16_t*)stream;
    int frames, want, got, i, c;

    if (format != AUDIO_S16SYS || channels < 1 || channels > 2 || rate <= 0) {
        return;
    }
    frames = len / (2 * channels);
    // as many of the library's 48 kHz frames as this block lasts, the fraction carried to the next
    want = (int)(((unsigned)frames * 48000u + rem) / (unsigned)rate);
    rem = ((unsigned)frames * 48000u + rem) % (unsigned)rate;
    if (want > 4096) {
        want = 4096;
    }
    if (frames <= 0 || want <= 0) {
        return;
    }
    got = MH_PndAudioPull(lib, want);
    if (got <= 0) {
        return;
    }
    for (i = 0; i < frames; i++) {
        int j = (int)((long long)i * got / frames);
        int l = lib[2 * j], r = lib[2 * j + 1];

        if (channels == 1) {
            c = out[i] + (l + r) / 2;
            out[i] = (int16_t)(c > 32767 ? 32767 : c < -32768 ? -32768 : c);
        } else {
            c = out[2 * i] + l;
            out[2 * i] = (int16_t)(c > 32767 ? 32767 : c < -32768 ? -32768 : c);
            c = out[2 * i + 1] + r;
            out[2 * i + 1] = (int16_t)(c > 32767 ? 32767 : c < -32768 ? -32768 : c);
        }
    }
}

static void SDLCALL audio_callback(void* userdata, Uint8* stream, int len) {
    (void)userdata;
    if (user_callback) {
        user_callback(user_data, stream, len);
    } else {
        memset(stream, 0, (size_t)len);
    }
    MH_PndSDL_MixLibrary(stream, len, audio_rate, audio_channels, audio_format);
}

static void audio_opened(const SDL_AudioSpec* desired, const SDL_AudioSpec* obtained) {
    const SDL_AudioSpec* spec = obtained ? obtained : desired;

    audio_rate = spec->freq;
    audio_channels = spec->channels;
    audio_format = spec->format;
}

int MH_PndSDL_OpenAudio(SDL_AudioSpec* desired, SDL_AudioSpec* obtained) {
    SDL_AudioSpec want = *desired;
    int r;

    if (!desired->callback) {
        return SDL_OpenAudio(desired, obtained); // queued audio: the game's alone
    }
    user_callback = desired->callback;
    user_data = desired->userdata;
    want.callback = audio_callback;
    want.userdata = NULL;
    r = SDL_OpenAudio(&want, obtained);
    if (r == 0) {
        if (obtained) {
            obtained->callback = desired->callback;
            obtained->userdata = desired->userdata;
        }
        audio_opened(&want, obtained);
    }
    return r;
}

SDL_AudioDeviceID MH_PndSDL_OpenAudioDevice(const char* device, int iscapture, const SDL_AudioSpec* desired, SDL_AudioSpec* obtained,
                                            int allowed_changes) {
    SDL_AudioSpec want = *desired;
    SDL_AudioDeviceID id;

    if (iscapture || !desired->callback) {
        return SDL_OpenAudioDevice(device, iscapture, desired, obtained, allowed_changes);
    }
    user_callback = desired->callback;
    user_data = desired->userdata;
    want.callback = audio_callback;
    want.userdata = NULL;
    id = SDL_OpenAudioDevice(device, 0, &want, obtained, allowed_changes);
    if (id) {
        if (obtained) {
            obtained->callback = desired->callback;
            obtained->userdata = desired->userdata;
        }
        audio_opened(&want, obtained);
    }
    return id;
}

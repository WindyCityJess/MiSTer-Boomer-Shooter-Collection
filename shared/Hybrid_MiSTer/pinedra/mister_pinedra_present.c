// SPDX-License-Identifier: GPL-2.0-or-later
// Part of Hybrid_MiSTer (hps/LICENSE).
//
// The frames of a game that draws with the library alone, on the Pinedra GPU
// core: pinedra/mister_pinedra_present.h. One SDL window (the screen), one
// streaming texture of the frame's size, a copy with the palette looked up
// here (the hybrid core did that), one present a frame (vsync).
// WindyCityJess, 2026-12-14; written with the assistance of AI.

#define MISTER_PINEDRA_PRESENT_API 1
#define MISTER_PINEDRA_PRESENT_IMPLEMENTATION 1
#include "mister_pinedra_present.h"

#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FORMAT_INDEX8 0
#define FORMAT_RGB565 1
#define FORMAT_ARGB8888 2 // 32-bit pixels as the renderer takes them: no conversion in SDL

static SDL_Window* window;
static SDL_Renderer* renderer;
static SDL_Texture* texture;
static int tex_w, tex_h, tex_format = -1;
static int frame_w = 320, frame_h = 240, frame_format = FORMAT_INDEX8;
static uint32_t palette[256];
static int failed;
static int shared_screen; // the window is the hybrid SDL shim's (pinedra/mister_pinedra_sdl.c, linked into the game too)
static int size_given;
static int size_from_env;

// the library's video mode (MH_SetMode()): a game that switches it (Alien Trilogy: 640 x 480 menus, 320 x 240 play)
// and names no size here gets the mode's
int MH_Width(void);
int MH_Height(void);

// the shim's, when the game is built with both
SDL_Renderer* MH_PndSDL_Renderer(void) __attribute__((weak));
void MH_PndSDL_LogicalSize(int* w, int* h) __attribute__((weak));

void MH_PndPresentSize(int width, int height) {
    if (width > 0 && height > 0) {
        frame_w = width;
        frame_h = height;
        size_given = 1;
    }
}

void MH_PndSetFormat(int format) {
    frame_format = format;
}

void MH_PndSetPalette(const uint32_t* rgb) {
    int i;

    for (i = 0; i < 256; i++) {
        palette[i] = 0xff000000u | (rgb[i] & 0x00ffffffu);
    }
}

static int open_screen(void) {
    if (MH_PndSDL_Renderer) {
        // the game has its window from SDL (the shim's): its renderer, and the frame is the window's size unless
        // the game or the environment said another
        renderer = MH_PndSDL_Renderer();
        shared_screen = 1;
        if (renderer && !size_given && MH_PndSDL_LogicalSize) {
            const char* e = getenv("MISTER_HYBRID_PND_FRAME");
            int w = 0, h = 0;

            if (e && sscanf(e, "%dx%d", &w, &h) == 2 && w > 0 && h > 0) {
                frame_w = w;
                frame_h = h;
            } else {
                MH_PndSDL_LogicalSize(&frame_w, &frame_h);
            }
        }
        return renderer != NULL;
    }
    if (window) {
        return 1;
    }
    if (failed) {
        return 0;
    }
    // MISTER_HYBRID_PND_FRAME=<width>x<height>: the frame's size, for a game built without a call of
    // MH_PndPresentSize() (its sources as they are, the header given with -include)
    {
        const char* e = getenv("MISTER_HYBRID_PND_FRAME");
        int w = 0, h = 0;

        if (e && sscanf(e, "%dx%d", &w, &h) == 2 && w > 0 && h > 0) {
            frame_w = w;
            frame_h = h;
            size_from_env = 1;
        }
    }
    if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "mister pinedra present: SDL video: %s\n", SDL_GetError());
        failed = 1;
        return 0;
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
    window = SDL_CreateWindow("", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, 640, 480, SDL_WINDOW_FULLSCREEN_DESKTOP);
    if (window) {
        // PND_VSYNC=0 (the launcher's Vertical sync row, or the run script of a game that needs more than a field
        // for a frame): no wait for the field at the present. With the wait a 34 ms frame takes three fields
        // (20 fps) instead of two (Alien Trilogy, 2026-12-15).
        const char* vs = getenv("PND_VSYNC");
        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | ((vs && vs[0] == '0') ? 0 : SDL_RENDERER_PRESENTVSYNC));
    }
    if (!window || !renderer) {
        fprintf(stderr, "mister pinedra present: no window or renderer: %s\n", SDL_GetError());
        failed = 1;
        return 0;
    }
    SDL_ShowCursor(SDL_DISABLE);
    {
        // once, for the log: the renderer and the texture formats it takes as they are (a frame in another format
        // is converted by SDL, pixel by pixel on the CPU, at every present)
        SDL_RendererInfo info;

        if (SDL_GetRendererInfo(renderer, &info) == 0) {
            Uint32 i;

            fprintf(stderr, "mister pinedra present: renderer %s, texture formats:", info.name);
            for (i = 0; i < info.num_texture_formats; i++) {
                fprintf(stderr, " %s", SDL_GetPixelFormatName(info.texture_formats[i]));
            }
            fprintf(stderr, ", largest texture %d x %d\n", info.max_texture_width, info.max_texture_height);
        }
    }
    return 1;
}

static int smooth = -1;     // -1: not said (PND_SMOOTH decides); 0 nearest; 1 linear

void MH_PndPresentSmooth(int on) {
    smooth = on ? 1 : 0;
    if (texture) {
        SDL_SetTextureScaleMode(texture, smooth ? SDL_ScaleModeLinear : SDL_ScaleModeNearest);
    }
}

void MH_PndPresent(const void* pixels, int pitch) {
    void* out = NULL;
    int out_pitch = 0, x, y;

    if (!pixels || !open_screen()) {
        return;
    }
    if (!size_given && !size_from_env && !shared_screen) {
        int w = MH_Width(), h = MH_Height();

        if (w > 0 && h > 0) {
            frame_w = w;
            frame_h = h;
        }
    }
    if (!texture || tex_w != frame_w || tex_h != frame_h || tex_format != frame_format) {
        if (texture) {
            SDL_DestroyTexture(texture);
        }
        texture = SDL_CreateTexture(renderer, frame_format == FORMAT_RGB565 ? SDL_PIXELFORMAT_RGB565 : SDL_PIXELFORMAT_ARGB8888,
                                    SDL_TEXTUREACCESS_STREAMING, frame_w, frame_h);
        tex_w = frame_w;
        tex_h = frame_h;
        tex_format = frame_format;
        if (!texture) {
            fprintf(stderr, "mister pinedra present: no texture: %s\n", SDL_GetError());
            return;
        }
        // 240p (the launcher's "640 x 240" for a 15 kHz CRT: the driver's PND_240P draws 240 lines): a frame of more
        // lines is halved, and with the nearest row every other line of a 640 x 480 menu was lost (Alien Trilogy's
        // small menu text, 2026-12-15); linear takes both rows of a pair
        {
            const char* p240 = getenv("PND_240P");
            const char* ps = getenv("PND_SMOOTH");

            if (smooth > 0 || (smooth < 0 && ps && *ps && *ps != '0')) {
                SDL_SetTextureScaleMode(texture, SDL_ScaleModeLinear);
            }
            if (p240 && *p240 && *p240 != '0' && frame_h > 240) {
                SDL_SetTextureScaleMode(texture, SDL_ScaleModeLinear);
            }
        }
    }
    if (SDL_LockTexture(texture, NULL, &out, &out_pitch) != 0) {
        return;
    }
    for (y = 0; y < frame_h; y++) {
        const uint8_t* src = (const uint8_t*)pixels + (size_t)y * (size_t)pitch;

        if (frame_format == FORMAT_RGB565) {
            memcpy((uint8_t*)out + (size_t)y * (size_t)out_pitch, src, (size_t)frame_w * 2);
        } else if (frame_format == FORMAT_ARGB8888) {
            memcpy((uint8_t*)out + (size_t)y * (size_t)out_pitch, src, (size_t)frame_w * 4);
        } else {
            uint32_t* dst = (uint32_t*)((uint8_t*)out + (size_t)y * (size_t)out_pitch);

            for (x = 0; x < frame_w; x++) {
                dst[x] = palette[src[x]];
            }
        }
    }
    SDL_UnlockTexture(texture);
    SDL_RenderCopy(renderer, texture, NULL, NULL);
    SDL_RenderPresent(renderer);
    if (!shared_screen) {
        // the driver's upkeep; the game takes its input from the library
        SDL_PumpEvents();
        SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
    }
}

// MH_PresentBuffer(): the game drew into the library's frame buffer (MH_FrameBuffer(), the video mode's size and
// the format given with MH_SetFormat())
void* MH_FrameBuffer(void);

void MH_PndPresentBuffer(void) {
    void* pixels = MH_FrameBuffer();
    int w = frame_w;

    if (!size_given && !size_from_env && !shared_screen && MH_Width() > 0) {
        w = MH_Width();
    }
    if (pixels) {
        MH_PndPresent(pixels, w * (frame_format == FORMAT_RGB565 ? 2 : frame_format == FORMAT_ARGB8888 ? 4 : 1));
    }
}

void MH_PndWaitFrame(unsigned field) {
    (void)field;
}

void MH_PndPresentClose(void) {
    if (texture) {
        SDL_DestroyTexture(texture);
    }
    if (renderer) {
        SDL_DestroyRenderer(renderer);
    }
    if (window) {
        SDL_DestroyWindow(window);
    }
    texture = NULL;
    renderer = NULL;
    window = NULL;
}

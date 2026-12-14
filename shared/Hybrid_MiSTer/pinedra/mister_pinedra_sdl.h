// SPDX-License-Identifier: GPL-2.0-or-later
// Part of Hybrid_MiSTer (hps/LICENSE).
//
// A game written for the hybrid core's SDL2 (sdl2/SDL_mistervideo.c: its
// "mister" video, joystick and audio drivers) on the Pinedra GPU core, with
// its sources as they are: built with -DMISTER_PINEDRA and
//     -include mister_pinedra_sdl.h
// against the Pinedra runtime's SDL2, the hybrid library on its Pinedra bridge
// (hps/*.c) and pinedra/mister_pinedra_sdl.c. The calls a hybrid game makes of
// that SDL then go to the shim, which answers as the hybrid drivers did:
//   - the window surface: 8-bit with the game's palette or RGB565
//     (SDL_MISTER_VIDEO_FORMAT), of the window's size; SDL_UpdateWindowSurface()
//     shows it through SDL's renderer, a streaming texture scaled by the GPU
//     over the whole 4:3 screen (one frame a refresh)
//   - joysticks 0 and 1: the library's players 1 and 2 (MH_ReadInput(): buttons
//     in the order of MISTER_HYBRID_JN, the d-pad as hat 0, the sticks as axes
//     0-3, the triggers as axes 4 and 5, Menu OK / Back as buttons 28 and 29,
//     the stick clicks as 30 and 31), rumble through MH_Rumble(); no other
//     joystick, no game controller
//   - an audio callback: the library's own sound (the FM chip, the MIDI
//     synthesizer, MH_AudioWrite()) is added to what the game mixes, so that
//     the runtime's SDL stays the one writer of /dev/MrAudio
// WindyCityJess, 2026-12-14; written with the assistance of AI.
#ifndef MISTER_PINEDRA_SDL_H
#define MISTER_PINEDRA_SDL_H

#if defined(MISTER_PINEDRA) && !defined(MISTER_PINEDRA_SDL_IMPLEMENTATION) && !defined(__ASSEMBLER__)

#include <SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

SDL_Window* MH_PndSDL_CreateWindow(const char* title, int x, int y, int w, int h, Uint32 flags);
void MH_PndSDL_DestroyWindow(SDL_Window* window);
SDL_Surface* MH_PndSDL_GetWindowSurface(SDL_Window* window);
int MH_PndSDL_UpdateWindowSurface(SDL_Window* window);
int MH_PndSDL_UpdateWindowSurfaceRects(SDL_Window* window, const SDL_Rect* rects, int numrects);
void MH_PndSDL_GetWindowSize(SDL_Window* window, int* w, int* h);
void MH_PndSDL_SetWindowSize(SDL_Window* window, int w, int h);
int MH_PndSDL_NumJoysticks(void);
SDL_Joystick* MH_PndSDL_JoystickOpen(int device_index);
const char* MH_PndSDL_JoystickNameForIndex(int device_index);
SDL_bool MH_PndSDL_IsGameController(int device_index);
int MH_PndSDL_OpenAudio(SDL_AudioSpec* desired, SDL_AudioSpec* obtained);
SDL_AudioDeviceID MH_PndSDL_OpenAudioDevice(const char* device, int iscapture, const SDL_AudioSpec* desired,
                                            SDL_AudioSpec* obtained, int allowed_changes);

#ifdef __cplusplus
}
#endif

#define SDL_CreateWindow(title, x, y, w, h, flags) MH_PndSDL_CreateWindow(title, x, y, w, h, flags)
#define SDL_DestroyWindow(window) MH_PndSDL_DestroyWindow(window)
#define SDL_GetWindowSurface(window) MH_PndSDL_GetWindowSurface(window)
#define SDL_UpdateWindowSurface(window) MH_PndSDL_UpdateWindowSurface(window)
#define SDL_UpdateWindowSurfaceRects(window, rects, n) MH_PndSDL_UpdateWindowSurfaceRects(window, rects, n)
#define SDL_GetWindowSize(window, w, h) MH_PndSDL_GetWindowSize(window, w, h)
#define SDL_GetWindowSizeInPixels(window, w, h) MH_PndSDL_GetWindowSize(window, w, h)
#define SDL_SetWindowSize(window, w, h) MH_PndSDL_SetWindowSize(window, w, h)
#define SDL_NumJoysticks() MH_PndSDL_NumJoysticks()
#define SDL_JoystickOpen(index) MH_PndSDL_JoystickOpen(index)
#define SDL_JoystickNameForIndex(index) MH_PndSDL_JoystickNameForIndex(index)
#define SDL_IsGameController(index) MH_PndSDL_IsGameController(index)
#define SDL_OpenAudio(desired, obtained) MH_PndSDL_OpenAudio(desired, obtained)
#define SDL_OpenAudioDevice(device, iscapture, desired, obtained, allowed) \
    MH_PndSDL_OpenAudioDevice(device, iscapture, desired, obtained, allowed)

#endif
#endif

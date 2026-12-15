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
//     joystick; a game controller only with a mapping the game added itself for the joystick's GUID; their
//     events carry the instance ids 0 and 1
//   - SDL's renderer, when the game draws with it itself: the window's one renderer (the GPU's), its logical size
//     stretched over the whole screen
//   - an audio callback: the library's own sound (the FM chip, the MIDI
//     synthesizer, MH_AudioWrite()) is added to what the game mixes, so that
//     the runtime's SDL stays the one writer of /dev/MrAudio
// The header only renames: it includes nothing, so a file that does not use
// SDL is as it was, and SDL's own headers declare the shim's functions (the
// same parameters) when a file includes them afterwards.
// WindyCityJess, 2026-12-14; written with the assistance of AI.
#ifndef MISTER_PINEDRA_SDL_H
#define MISTER_PINEDRA_SDL_H

#if defined(MISTER_PINEDRA) && !defined(MISTER_PINEDRA_SDL_IMPLEMENTATION)

#define SDL_CreateWindow MH_PndSDL_CreateWindow
#define SDL_DestroyWindow MH_PndSDL_DestroyWindow
#define SDL_GetWindowSurface MH_PndSDL_GetWindowSurface
#define SDL_UpdateWindowSurface MH_PndSDL_UpdateWindowSurface
#define SDL_UpdateWindowSurfaceRects MH_PndSDL_UpdateWindowSurfaceRects
#define SDL_GetWindowSize MH_PndSDL_GetWindowSize
#define SDL_GetWindowSizeInPixels MH_PndSDL_GetWindowSizeInPixels
#define SDL_SetWindowSize MH_PndSDL_SetWindowSize
#define SDL_CreateRenderer MH_PndSDL_CreateRenderer
#define SDL_DestroyRenderer MH_PndSDL_DestroyRenderer
#define SDL_RenderSetLogicalSize MH_PndSDL_RenderSetLogicalSize
#define SDL_RenderPresent MH_PndSDL_RenderPresent
#define SDL_NumJoysticks MH_PndSDL_NumJoysticks
#define SDL_WarpMouseInWindow MH_PndSDL_WarpMouseInWindow // nothing: see mister_pinedra_sdl.c
#define SDL_JoystickOpen MH_PndSDL_JoystickOpen
#define SDL_JoystickNameForIndex MH_PndSDL_JoystickNameForIndex
#define SDL_JoystickInstanceID MH_PndSDL_JoystickInstanceID
#define SDL_PollEvent MH_PndSDL_PollEvent
#define SDL_WaitEvent MH_PndSDL_WaitEvent
#define SDL_WaitEventTimeout MH_PndSDL_WaitEventTimeout
#define SDL_PeepEvents MH_PndSDL_PeepEvents
#define SDL_IsGameController MH_PndSDL_IsGameController
#define SDL_GameControllerOpen MH_PndSDL_GameControllerOpen
#define SDL_JoystickGetDeviceGUID MH_PndSDL_JoystickGetDeviceGUID
#define SDL_OpenAudio MH_PndSDL_OpenAudio
#define SDL_OpenAudioDevice MH_PndSDL_OpenAudioDevice
// SDL_mixer (pinedra/mister_pinedra_sdlmixer.c, for a game that links it): the library's sound added after its mix
#define Mix_OpenAudio MH_PndSDL_Mix_OpenAudio

#endif
#endif

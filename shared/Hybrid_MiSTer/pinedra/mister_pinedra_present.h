// SPDX-License-Identifier: GPL-2.0-or-later
// Part of Hybrid_MiSTer (hps/LICENSE).
//
// A game that shows its frames with the library itself (MH_SetFormat(),
// MH_SetPalette(), MH_Present(): no SDL, no OpenGL) on the Pinedra GPU core:
// the library's Pinedra bridge never writes Pinedra's framebuffers, so the
// frame goes to the screen through the Pinedra runtime's SDL2 (a streaming
// texture, scaled by the GPU over the whole 4:3 screen).
// pinedra/mister_pinedra_present.c, linked with the runtime's libSDL2.
//
// Given with the compiler's -include (or included before mister_hybrid.h) in a
// build with -DMISTER_PINEDRA: the three calls then go here. The header only
// renames and includes nothing (mister_hybrid.h declares the three, with the
// same parameters); MISTER_PINEDRA_PRESENT_API defined before it gives the
// declarations of the calls below too. The frame is 320 x 240 unless MH_PndPresentSize() said
// otherwise, or MISTER_HYBRID_PND_FRAME=320x200 in the environment (a 320 x 200
// game: its 200 rows fill the screen, as on a monitor). With the compiler's
// -include the game's sources stay as they are.
// WindyCityJess, 2026-12-14; written with the assistance of AI.
#ifndef MISTER_PINEDRA_PRESENT_H
#define MISTER_PINEDRA_PRESENT_H

#ifdef MISTER_PINEDRA_PRESENT_API
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void MH_PndPresentSize(int width, int height);
// 1: the GPU blends neighbouring pixels when it scales the frame (linear); 0: the nearest pixel (the default).
// PND_SMOOTH=1 in the environment is the same as a call with 1 before the first frame.
void MH_PndPresentSmooth(int on);
void MH_PndSetFormat(int format);              // MH_FORMAT_INDEX8, MH_FORMAT_RGB565, or 2: 32-bit ARGB8888 (the
                                               // GPU's own format: an RGB565 frame is converted by SDL on the CPU)
void MH_PndSetPalette(const uint32_t* rgb);    // 256 x 0x00RRGGBB, as MH_SetPalette()
void MH_PndPresent(const void* pixels, int pitch);
// MH_WaitFrame(): on the hybrid core the wait for the vblank in which the core takes the frame. Here the present
// itself hands the frame to the GPU (and waits for the field unless PND_VSYNC=0): a second wait cost a field in
// every frame (Alien Trilogy: 36 ms of work shown every 53 ms, 2026-12-15).
void MH_PndWaitFrame(unsigned field);
void MH_PndPresentBuffer(void);                 // MH_PresentBuffer(): the library's own frame buffer shown
void MH_PndPresentClose(void);

#ifdef __cplusplus
}
#endif
#endif

#if defined(MISTER_PINEDRA) && !defined(MISTER_PINEDRA_PRESENT_IMPLEMENTATION)
#define MH_SetFormat MH_PndSetFormat
#define MH_SetPalette MH_PndSetPalette
#define MH_Present MH_PndPresent
#define MH_WaitFrame MH_PndWaitFrame // no second wait after the present (below)
#define MH_PresentBuffer MH_PndPresentBuffer // the frame drawn into MH_FrameBuffer() (Alien Trilogy)
#endif

#endif

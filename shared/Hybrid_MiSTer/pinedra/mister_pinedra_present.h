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
// Include it after mister_hybrid.h in a build with -DMISTER_PINEDRA: the three
// calls then go here. The frame is 320 x 240 unless MH_PndPresentSize() said
// otherwise, or MISTER_HYBRID_PND_FRAME=320x200 in the environment (a 320 x 200
// game: its 200 rows fill the screen, as on a monitor). With the compiler's
// -include the game's sources stay as they are.
// WindyCityJess, 2026-12-14; written with the assistance of AI.
#ifndef MISTER_PINEDRA_PRESENT_H
#define MISTER_PINEDRA_PRESENT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void MH_PndPresentSize(int width, int height);
void MH_PndSetFormat(int format);              // MH_FORMAT_INDEX8, MH_FORMAT_RGB565
void MH_PndSetPalette(const uint32_t* rgb);    // 256 x 0x00RRGGBB, as MH_SetPalette()
void MH_PndPresent(const void* pixels, int pitch);
void MH_PndPresentClose(void);

#ifdef __cplusplus
}
#endif

#ifdef MISTER_PINEDRA
#define MH_SetFormat(f) MH_PndSetFormat(f)
#define MH_SetPalette(p) MH_PndSetPalette(p)
#define MH_Present(p, pitch) MH_PndPresent(p, pitch)
#endif

#endif

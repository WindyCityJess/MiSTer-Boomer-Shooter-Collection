// SPDX-License-Identifier: GPL-2.0-or-later
// Part of Hybrid_MiSTer (hps/LICENSE).
#ifndef MISTER_PINEDRA_H
#define MISTER_PINEDRA_H

// The library on the Pinedra GPU core (docs/PINEDRA.md): a game built for
// Pinedra (the fixed-function GPU core on the MiSTer; its GL 1.x driver draws
// the game) keeps the hybrid framework's features through the same MH_* API
// (mister_hybrid.h): the pad, the OSD's lines and triggers, the reset, the
// diagnostic report, rumble, FM and MIDI music made on the ARM, messages and
// the FPS counter.
//
// How: built with -DMISTER_PINEDRA, MH_Open() finds a running Pinedra core
// (its identity "PNDR" at 0x3100_0010 and its refresh count at 0x3100_2008
// moving) and starts a "bridge" in the program (hps/mister_pinedra.c): a
// model of the hybrid core in the program's own memory, which mister_hybrid.c
// then uses as it uses a hybrid core's (as with tools/fakecore.c). The bridge
// fills its status block from Pinedra's control block (the input ring at
// 0x3100_2800, the OSD's options at 0x3100_2010 and their pulses at
// 0x3100_2018, remapped to the hybrid bit positions) and plays its audio ring,
// FM chip (Nuked OPL3) and MIDI synthesizer (its C model) through /dev/MrAudio.
// It never writes Pinedra's framebuffers, and of the control block only the
// word at 0x60 (the OSD's hidden lines, MH_SetMenuMask()).
//
// Without -DMISTER_PINEDRA (every hybrid build) MH_Open() refuses on a Pinedra
// core and the game runs headless: the hybrid layout at 0x3000_0000 is
// Pinedra's framebuffer 0, and 0x3100_0000 its control block.
//
// Environment:
//   MISTER_HYBRID_BITMAP   where the hybrid OSD bits are on the Pinedra string:
//                          "h:p[t],..." hybrid bit h (0..127) is Pinedra
//                          option bit p (0..63), with t a pulsed line (R or T:
//                          taken from the pulse word 0x2018). The tool
//                          pinedra/hybrid2pinedra.py writes it with the string.
//                          Default: MH_PND_DEFAULT_BITMAP.
//   MISTER_HYBRID_INFO     the texts of MH_OSDInfo() 24 and up, "|" between
//                          them (the hybrid core's I line has no place in a
//                          1,024-byte Pinedra string)
//   MISTER_HYBRID_PND_AUDIO  "pull": the game's own audio callback takes the
//                          library's sound with MH_PndAudioPull() (one writer
//                          of /dev/MrAudio); "off": no sound from the library
//   MISTER_HYBRID_PND_MEM  development: a file standing for the 64 KB at
//                          0x3100_0000 (a Pinedra control block), instead of
//                          /dev/mem (pinedra/guard_test.c)
//   MISTER_HYBRID_PND_LOG  1: the bridge logs every OSD change and input event

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// The framework's lines on every Pinedra string the tool makes: Reset (R0),
// FPS Counter (O[15]), Save Diagnostic Report (T[16]), Rumble (O[109:107]),
// Stereo Mix (O[6:5]). Pinedra uses bits 1..24 and 63 itself.
#define MH_PND_DEFAULT_BITMAP "0:0t,15:25,16:26t,107:27,108:28,109:29,5:30,6:31"
// The first Pinedra bit the tool gives a game's own options
#define MH_PND_FIRST_GAME_BIT 32

// 1 if a Pinedra core is loaded and running (mister_hybrid.c; any build)
int mh_pinedra_loaded(void);

// 1 while MH_Open() runs on a Pinedra core through the bridge
int MH_PndActive(void);
// The core's version "MAJOR.MINOR.PATCH" ("" before core 1.1.0) and identity
// level (0 without the bridge)
int MH_PndCoreVersion(char* buf, int size);

// The library's sound (MH_AudioWrite()'s ring, the FM chip, the MIDI
// synthesizer) as `frames` stereo frames at 48 kHz {L, R} into `out`, for a
// game whose own audio callback is the one writer of /dev/MrAudio (the
// runtime's SDL "mraudio"): it adds them to its own. The first call stops the
// library's own writer for good. Returns the frames made, 0 while the audio
// is off (MH_AudioEnable(0)).
int MH_PndAudioPull(int16_t* out, int frames);
// The OSD's Stereo Mix (hybrid bits 6:5: None, 25 %, 50 %, 100 % of the way
// to mono), which the hybrid core's sys/ applies to everything it plays, on
// `frames` stereo frames {L, R} of a game that writes its own sound (the
// runtime's SDL audio): its audio callback calls it on what it made. The
// library's own sound has it already. Nothing without the bridge.
void MH_PndStereoMix(int16_t* frames, int count);

// What the GL helper (pinedra/mister_pinedra_gl.c) draws, as the hybrid core
// draws it on its own picture
typedef struct mh_pnd_screen {
    int message;            // a message or list is shown (MH_ShowMessage(), MH_ShowList())
    int error, list, selected;
    char lines[4][72];      // its 4 lines of 71 characters
    int game;               // the game has the screen (no message, control block valid)
    int fps_on;             // the OSD's FPS Counter
    char toast[96];         // MH_OSDInfo()'s text while it is shown ("" none), lines split by '\n'
} mh_pnd_screen;
// 0 without the bridge
int MH_PndScreen(mh_pnd_screen* s);

// The GL helper (pinedra/mister_pinedra_gl.c, linked by a GL game with -lGL;
// not in hps/, so that no hybrid build needs GL). Both draw with OpenGL 1.x
// on the current context, from the thread that draws, and leave the GL state
// as they found it (attribute groups, client arrays, the three matrices; no
// buffer object may be bound). `width` x `height` is the window's size.
// MH_PndOverlay(): over the game's finished frame, right before its swap:
// the FPS counter (the OSD's FPS Counter line), MH_OSDInfo()'s text for 2
// seconds, and a message or list (MH_ShowMessage(), MH_ShowList(),
// MH_UI_Menu()) in a box, as the hybrid core shows them on its own picture.
void MH_PndOverlay(int width, int height);
// The hybrid core's own picture instead of a game's frame: the purple screen
// with its title and the message or list. For a program before its first
// frame (a launcher's list, a message that waits), then its swap.
void MH_PndDrawScreen(int width, int height);
// After the program made a new GL context: the helper's texture is made again
void MH_PndOverlayReset(void);

// mister_hybrid.c, built with MISTER_PINEDRA: starts the bridge once and
// returns the file mister_hybrid.c maps as the hybrid core's memory; NULL when
// it cannot
const char* mh_pnd_attach(void);

#ifdef __cplusplus
}
#endif

#endif

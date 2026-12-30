/*
 * The MiSTer platform of Carpocalypse2 (games/Carmageddon2/PINEDRA.md): an SDL2
 * OpenGL window (on the MiSTer the Pinedra GPU core's runtime, on a PC Mesa),
 * BRender's glrend, and the collection's hybrid library (MH_*, on its Pinedra
 * bridge) for the pad, the keyboard, the OSD and the sound.
 * Modeled on Dethrace's src/harness/platforms/mister.c (games/Carmageddon).
 * WindyCityJess, 2026-12-29.
 *
 * Environment (all optional):
 *   C2_MISTER_VSYNC=0        swap without waiting for the screen (default 1)
 *   C2_MISTER_FPS=n          frame limit (default 60; 0: none)
 *   C2_MISTER_SCRIPT=file    timed input for tests (mister_input.c, load_script)
 *   C2_MISTER_OUT=dir        where the script's screenshots go (default ".")
 *   C2_MISTER_STATS=1        a line with the frame rate every 2 s
 *   C2_MISTER_NOSOUND=1      no sound device
 *   C2_MISTER_HEADLESS=1     do not look for the Pinedra core
 */
#ifndef CARPOCALYPSE2_MISTER_H
#define CARPOCALYPSE2_MISTER_H

#include "carpocalypse2_types.h"

#include <stdint.h>

/* mister_main.c */
extern void* gHWnd;
extern char gPathNetworkIni[256];
/* SIGTERM, SIGINT or the window's close: leave through the game's own exit (QuitGame: options and saves written).
 * Checked wherever the game services the system or polls its keys. */
void MiSTer_RequestQuit(void);
int MiSTer_QuitRequested(void);
void MiSTer_CheckQuit(void);
uint32_t MiSTer_Millis(void);
uint64_t MiSTer_Micros(void);
void MiSTer_SleepUs(uint64_t microseconds);

/* mister_video.c */
int MiSTer_VideoInit(void);            /* SDL2, the window and its OpenGL context */
void MiSTer_VideoShutdown(void);
void MiSTer_PumpEvents(void);          /* SDL events (the window's close; on a PC the keyboard and mouse) */
void MiSTer_WriteScreenshot(void);     /* the script's "shot": the frame as a PPM, by glReadPixels */
unsigned MiSTer_FrameCount(void);      /* frames swapped so far */
int MiSTer_UseGL(void);

/* mister_input.c */
void MiSTer_InputInit(void);
void MiSTer_InputFrame(void);          /* once a frame, after the swap */
void MiSTer_HostKey(int sdl_scancode, int down);
void MiSTer_HostMouse(int x, int y, int buttons, int have_buttons);

/* mister_audio.c */
void MiSTer_AudioShutdown(void);

#endif

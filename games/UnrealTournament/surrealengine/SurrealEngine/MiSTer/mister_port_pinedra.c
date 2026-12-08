// mister_port.h for the Pinedra GPU core (MISTER_PINEDRA), in place of
// mister_port.c: the hybrid library (libmister_hybrid, MH_*) is not linked, so
// nothing here touches the hybrid core's memory, which on Pinedra is its
// framebuffer 0 and control block. Frames are paced by the GL swap interval,
// input and sound go through the Pinedra runtime's SDL2. When the hybrid
// library has a Pinedra backend, this file can give way to mister_port.c again.

#include "mister_port.h"

#include <stdio.h>

void MiSTer_SetDrawAhead(int on)
{
    (void)on;
}

void MiSTer_ResetFrames(void)
{
}

unsigned MiSTer_WaitFrame(void)
{
    // the software device on Pinedra (SURREAL_RENDER=software): no field counter
    return 0;
}

void MiSTer_HudRows(int height, int *top, int *bottom)
{
    *top = 0;
    *bottom = height;
}

int MiSTer_PickGame(const struct mh_game *games, int count)
{
    (void)games;
    return count > 0 ? 0 : -1;
}

void MiSTer_GameLogo(const char *id, const char *title)
{
    (void)id;
    (void)title;
}

void MiSTer_ShowError(const char *message)
{
    // the launch script's log; the screen is the core's (no message overlay on Pinedra yet)
    fprintf(stderr, "SurrealEngine: %s\n", message);
}

int MiSTer_ExitCode(void)
{
    return 0; // back to the MiSTer's menu
}

// MiSTer hybrid core support for Rock'n Shaolin, see mister_port.h. After jfSW_MiSTer's
// jfsw/src/mister_port.c (ItsDanik) and the Witchaven port's copy: one game of loose files.
// Without MISTER_HYBRID (the x86 test build) everything is a no-op.
#include "mister_port.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// The engine of the MiSTer branch has no voxels; the engine still refers to this
int nextvoxid = 0;

#ifdef MISTER_HYBRID
#include <mister_hybrid.h>

#define EXIT_TO_MENU 0
#define EXIT_RESTART 42 // danik_hybrid_launch.sh starts the game again
#define EXIT_RELOADED 43 // the same, after the core has settled

static const char *const TITLE = "jfSW";

// Resolution: the video mode of the core (OSD status bits 24..25); 320x200 without a core
static int ScreenMode(void)
{
    static const int option[4] = { MH_MODE_320x200, MH_MODE_640x200, MH_MODE_320x240, MH_MODE_640x240 };
    int mode;

    if (!MH_IsOpen())
        return MH_MODE_320x200;
    mode = option[MH_OSD_GAME_BITS(MH_OSDStatus(), 24, 2)];
    if (!MH_ModeAvailable(mode))
        mode = MH_ModeWidth(mode) == 640 ? MH_MODE_640x200 : MH_MODE_320x200;
    return mode;
}

int MiSTer_ScreenWidth(void) { return MH_ModeWidth(ScreenMode()); }
int MiSTer_ScreenHeight(void) { return MH_ModeHeight(ScreenMode()); }

static int PickedFromList = 0;

void MiSTer_ShowError(const char *message)
{
    if (MH_Open())
        MH_UI_Message(TITLE, message, MH_UI_WAIT | MH_UI_ERROR);
}

void MiSTer_Loading(void)
{
    MH_Open();
}

// The game of the menu entry (set name jfSW_SHAOLIN): known by the files of the game's folder
static const char *const GameFiles[] = { "L0ART000.DAT", "L1ART000.DAT", "LVART000.DAT", "LMART000.DAT", "PALETTE.DAT", NULL };
#define NO_GAME "Rock'n Shaolin was not found. Copy everything in the game's folder (the one with L1ART000.DAT, LVART000.DAT, LMART000.DAT and PALETTE.DAT) to %s/."

void MiSTer_PickGame(void)
{
    mh_game games[1];
    int listed = 0, pick;

    games[0].id = "SHAOLIN";
    games[0].name = "Rock'n Shaolin";
    games[0].files = GameFiles;
    games[0].shareware_of = NULL;
    games[0].missing = NO_GAME;
    pick = MH_PickGame(games, 1, NULL, NO_GAME, &listed);
    if (pick < 0)
        exit(0);
    PickedFromList = listed;
}

static void ExitWithCode(void)
{
    _exit(MiSTer_ExitCode());
}

void MiSTer_Init(void)
{
    atexit(ExitWithCode);
}

int MiSTer_ExitCode(void)
{
    if (MH_CoreReloaded())
        return EXIT_RELOADED;
    if (PickedFromList && MH_Open())
        return EXIT_RESTART;
    return EXIT_TO_MENU;
}

// the jfSW core's View Bob line, bit 61: 1 = Off (motion comfort; WindyCityJess, 2026-12-16)
int MiSTer_ViewBobOff(void)
{
    return MH_IsOpen() && MH_OSD_GAME_BITS(MH_OSDStatus(), 61, 1);
}

#else

// the desktop SDL layer wants a window icon
const unsigned char appicon_bmp[1] = { 0 };
const int appicon_bmp_size = 0;

int MiSTer_ScreenWidth(void) { return 0; }
int MiSTer_ViewBobOff(void) { return 0; }
int MiSTer_ScreenHeight(void) { return 0; }
void MiSTer_Init(void) {}
void MiSTer_Loading(void) {}
void MiSTer_PickGame(void) {}
void MiSTer_ShowError(const char *message) { fprintf(stderr, "%s\n", message); }
int MiSTer_ExitCode(void) { return 0; }

#endif

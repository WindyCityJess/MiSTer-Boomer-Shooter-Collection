"""EC7Wolf (Corridor 7 on ECWolf) for the MiSTer hybrid ECWolf core, part 2
(2026-11-17 evening): the game's own MiSTer module, after ItsDanik's ecwolf
src/mister/mister.cpp (GPL-2.0-or-later), trimmed (no FM chip, frame pacing,
240-line HUD margin or OSD cheats). It brings:
- the OSD Resolution option (320/640 x 200/240), read at start and followed
  while the game runs (Jess found the OSD switch did nothing: the game kept
  its ec7wolf.cfg 640x200);
- the game's logo and "Loading ..." on the core's loader screen through
  MH_PickGame() (the purple screen showed no title);
- the core's Menu OK / Back buttons in the game's menus;
- the launcher's exit codes and an on-screen message for a fatal error.
Run after patch_ec7mister.py. usage: patch_ec7module.py <EC7Wolf tree> (idempotent)"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel); s = open(p, encoding='utf-8', errors='replace', newline='').read(); crlf = '\r\n' in s
    for old, new in pairs:
        if crlf: old, new = old.replace('\n', '\r\n'), new.replace('\n', '\r\n')
        if new in s: continue
        assert s.count(old) == 1, f'{rel}: {old[:60]!r} x{s.count(old)}'
        s = s.replace(old, new)
    open(p, 'w', encoding='utf-8', newline='').write(s); print('patched', rel)

def put(rel, text):
    p = os.path.join(root, rel); os.makedirs(os.path.dirname(p), exist_ok=True)
    if os.path.exists(p) and open(p, encoding='utf-8', newline='').read() == text: return
    open(p, 'w', encoding='utf-8', newline='').write(text); print('wrote', rel)

put('src/mister/mister.h', '''#ifndef __MISTER_H__
#define __MISTER_H__

// MiSTer hybrid core: the game runs on the ARM, the ECWolf FPGA core shows
// the picture at 15kHz and provides audio and input. SDL's "mister" drivers
// (hybrid/sdl2 in the ECWolf_MiSTer repository) do most of the work; this is
// what is specific to the game. After ItsDanik's ecwolf src/mister/mister.cpp
// (GPL-2.0-or-later), trimmed for EC7Wolf.

struct WadStuff;

// Joystick buttons as SDL sees them: the buttons of the core's "J1," list
// (ECWolf.sv) in order, then the buttons the SDL driver adds
enum
{
	MISTER_JOY_CORE_OK = 8,
	MISTER_JOY_CORE_BACK = 9,
	MISTER_JOY_MENU_OK = 28,
	MISTER_JOY_MENU_BACK = 29
};
#define MISTER_JOY_OK_MASK ((1 << MISTER_JOY_CORE_OK) | (1 << MISTER_JOY_MENU_OK))
#define MISTER_JOY_BACK_MASK ((1 << MISTER_JOY_CORE_BACK) | (1 << MISTER_JOY_MENU_BACK))

// OSD option Resolution: the size of the screen the core is to show, 320 or
// 640 pixels in each of 200 or 240 lines. The picture is 4:3 at every size
void MiSTer_Resolution(unsigned &width, unsigned &height);
// Follows the Resolution option: true if the size of the screen has just
// changed and what is on it has to be drawn again
bool MiSTer_UpdateResolution();

// The game to start (MH_PickGame()) of the ones ECWolf found, by their
// iwadinfo Autoname: the menu entry's, or the player's pick from a list.
// Returns the index, -1 to quit (after a message when none is there)
int MiSTer_PickIWad(WadStuff *wads, const char *const *autonames, int numwads);
// Shows the error on the screen until the player leaves the core
void MiSTer_ShowError(const char *message);
// Exit code of the process after the player quit: the launcher starts the
// game again (back to the game list) or returns to the MiSTer menu
int MiSTer_ExitCode();

#endif
''')

put('src/mister/mister.cpp', '''// MiSTer hybrid core support, see mister.h

#include "mister.h"
#include "wl_def.h"
#include "c_cvars.h"
#include "id_vl.h"
#include "id_vh.h"
#include "wl_main.h"
#include "wl_play.h"
#include "wl_iwad.h"
#include "tarray.h"
#include "zstring.h"

#include <mister_hybrid.h>
#include <string.h>

#define EXIT_TO_MENU 0
#define EXIT_RESTART 42 // danik_hybrid_launch.sh starts the game again
#define EXIT_RELOADED 43 // the same, after the core has settled

static const char* const TITLE = "Corridor 7";

// The player came through the game list: quitting a game goes back to it
static bool PickedFromList = false;

void MiSTer_Resolution(unsigned &width, unsigned &height)
{
	// 320x200, 640x200, 320x240, 640x240 (OSD status bits 32-33, as in the
	// ECWolf core). 320x200 as well when there is no core to ask; 200 lines
	// when the core is an older one without the mode
	static const int modes[4] = { MH_MODE_320x200, MH_MODE_640x200, MH_MODE_320x240, MH_MODE_640x240 };
	int mode = MH_Open() ? modes[MH_OSD_GAME_BITS(MH_OSDStatus(), 32, 2)] : MH_MODE_320x200;
	if(!MH_ModeAvailable(mode))
		mode = MH_ModeWidth(mode) == 640 ? MH_MODE_640x200 : MH_MODE_320x200;
	width = MH_ModeWidth(mode);
	height = MH_ModeHeight(mode);
}

bool MiSTer_UpdateResolution()
{
	unsigned width, height;
	MiSTer_Resolution(width, height);
	if(width == windowWidth && height == windowHeight)
		return false;

	// EC7Wolf draws at windowWidth/Height divided by vid_renderscale
	// (VL_UpdateRenderSize); the core scans out the window's size
	windowWidth = fullScreenWidth = windowedScreenWidth = width;
	windowHeight = fullScreenHeight = windowedScreenHeight = height;
	VL_UpdateRenderSize();
	r_ratio = static_cast<Aspect>(CheckRatio(windowWidth, windowHeight));
	VH_Startup(); // Recalculate fizzlefade stuff.
	VL_SetVGAPlaneMode();
	return true;
}

// The games with a menu entry of their own (package/games.txt): ECWolf's
// game (iwadinfo.txt, Autoname) as the core's set name ECWolf_<id>.
struct MiSTerGame
{
	const char *autoname;
	const char *id;
	const char *name;
	const char *shareware_of;
	const char *pattern; // its files, for a game that was not found
	const char *missing;
};
static const MiSTerGame Games[] =
{
	{ "Corridor7.CD", "CORR7", "Corridor 7: Alien Invasion", NULL, "*.CO7",
		"Corridor 7 was not found. Copy the files of the CD version (*.CO7) "
		"to %s/." },
};
#define NO_GAME "No game data found. Copy the files of Corridor 7 (*.CO7) to %s/."

// A file ECWolf found in the game's folder ("./VSWAP.CO7"): its name there,
// else NULL
static const char *InGameFolder(const FString &path)
{
	const char *p = path.GetChars();
	return strncmp(p, "./", 2) == 0 && p[2] != 0 && strchr(p + 2, '/') == NULL ? p + 2 : NULL;
}

int MiSTer_PickIWad(WadStuff *wads, const char *const *autonames, int numwads)
{
	// The games ECWolf found, each with its files, which MH_PickGame() looks
	// for again for the lines under the game's logo ("Checking Game Data...",
	// "Game Data OK"); one found outside the game's folder with none to look
	// for. Then the games of a menu entry ECWolf did not find, with their
	// message. A game found twice has the menu entry the first time only.
	TArray<mh_game> games;
	TArray<int> wad;
	TArray<FString> ids;
	TArray<const char*> files;
	TArray<unsigned> filesAt;
	static const char *const none[] = { NULL };
	bool seen[countof(Games)] = {};
	for(int i = 0;i < numwads;++i)
	{
		ids.Push(autonames[i]);
		unsigned j = 0;
		while(j < wads[i].Path.Size() && InGameFolder(wads[i].Path[j]))
			++j;
		if(j == 0 || j < wads[i].Path.Size())
		{
			filesAt.Push(~0u);
			continue;
		}
		filesAt.Push(files.Size());
		for(j = 0;j < wads[i].Path.Size();++j)
			files.Push(InGameFolder(wads[i].Path[j]));
		files.Push(NULL);
	}
	for(int i = 0;i < numwads;++i)
	{
		mh_game game = { ids[i].GetChars(), wads[i].Name.GetChars(),
			filesAt[i] != ~0u ? &files[filesAt[i]] : none, NULL, NULL };
		for(unsigned g = 0;g < countof(Games);++g)
		{
			if(strcmp(autonames[i], Games[g].autoname) == 0 && !seen[g])
			{
				seen[g] = true;
				game.id = Games[g].id;
				game.name = Games[g].name;
				game.shareware_of = Games[g].shareware_of;
			}
		}
		games.Push(game);
		wad.Push(i);
	}
	static const char *patterns[countof(Games)][2];
	for(unsigned g = 0;g < countof(Games);++g)
	{
		if(seen[g] || Games[g].pattern == NULL)
			continue;
		patterns[g][0] = Games[g].pattern;
		patterns[g][1] = NULL;
		mh_game game = { Games[g].id, Games[g].name, patterns[g], NULL, Games[g].missing };
		games.Push(game);
		wad.Push(-1);
	}

	int listed = 0;
	int pick = MH_PickGame(games.Size() ? &games[0] : NULL, games.Size(), NULL, NO_GAME, &listed);
	if(pick < 0)
		return -1;
	if(wad[pick] < 0)
	{
		// some of its files are there, not all of them
		FString text;
		text.Format(games[pick].missing, MH_GamePath());
		MiSTer_ShowError(text);
		return -1;
	}
	// the game's logo and "Loading <name>..." came with the pick (host
	// version 17)
	PickedFromList = listed != 0;
	return wad[pick];
}

void MiSTer_ShowError(const char *message)
{
	if(MH_Open())
		MH_UI_Message(TITLE, message, MH_UI_WAIT|MH_UI_ERROR);
}

int MiSTer_ExitCode()
{
	// The player loaded the core again while the game ran
	if(MH_CoreReloaded())
		return EXIT_RELOADED;
	// Not if we are quitting because another core was loaded
	if(PickedFromList && MH_Open())
		return EXIT_RESTART;
	return EXIT_TO_MENU;
}
''')

edit('src/CMakeLists.txt', [
    ('''if(NO_GTK)
	target_compile_definitions(engine PRIVATE -DNO_GTK=1)
endif()
''', '''if(NO_GTK)
	target_compile_definitions(engine PRIVATE -DNO_GTK=1)
endif()

option(MISTER_HYBRID "Build for the MiSTer hybrid core (needs SDL2 with the MiSTer drivers)" OFF)
if(MISTER_HYBRID)
	target_compile_definitions(engine PRIVATE -DMISTER_HYBRID=1)
	target_sources(engine PRIVATE mister/mister.cpp)
endif()
'''),
])

edit('src/wl_main.cpp', [
    ('''#include <clocale>
''', '''#include <clocale>

#ifdef MISTER_HYBRID
#include "mister/mister.h"
#endif
'''),
    ('''	r_ratio = static_cast<Aspect>(CheckRatio(windowWidth, windowHeight));

	if(sampleRateGiven && !audioBufferGiven)
''', '''	r_ratio = static_cast<Aspect>(CheckRatio(windowWidth, windowHeight));

#ifdef MISTER_HYBRID
	// The core scans out the size picked in its menu (OSD Resolution) at
	// 15kHz, which is 4:3 on the screen whatever the size
	{
		unsigned w, h;
		MiSTer_Resolution(w, h);
		fullscreen = true;
		windowWidth = fullScreenWidth = windowedScreenWidth = w;
		windowHeight = fullScreenHeight = windowedScreenHeight = h;
		vid_aspect = ASPECT_4_3;
		r_ratio = static_cast<Aspect>(CheckRatio(windowWidth, windowHeight));
	}
#endif

	if(sampleRateGiven && !audioBufferGiven)
'''),
    ('''		EditorLink::SessionResult("exit");
		CallTerminateFunctions();
		return 0;
	}
''', '''		EditorLink::SessionResult("exit");
		CallTerminateFunctions();
#ifdef MISTER_HYBRID
		return MiSTer_ExitCode();
#else
		return 0;
#endif
	}
'''),
    ('''		EditorLink::Fatal(error.GetMessage());
		EditorLink::SessionResult("error");
		CallTerminateFunctions();
''', '''		EditorLink::Fatal(error.GetMessage());
		EditorLink::SessionResult("error");
		CallTerminateFunctions();
#ifdef MISTER_HYBRID
		MiSTer_ShowError(error.GetMessage());
#endif
'''),
])

edit('src/wl_iwad.cpp', [
    ('''#include "zstring.h"
''', '''#include "zstring.h"
#ifdef MISTER_HYBRID
#include "mister/mister.h"
#endif
'''),
    ('''	if(basefiles.Size() == 0)
	{
		I_Error("Can not find base game data. (*.wl6, *.wl1, *.sdm, *.sod, *.n3d)");
	}

	int pick = -1;
''', '''#ifdef MISTER_HYBRID
	// The game of the core's menu entry, or the one the player picks from a
	// list through the core; a message when it is not there
	TArray<const char*> autonames;
	for(unsigned int i = 0;i < basefiles.Size();++i)
		autonames.Push(iwadTypes[basefiles[i].Type].Autoname.GetChars());
	int pick = MiSTer_PickIWad(basefiles.Size() ? &basefiles[0] : NULL,
		basefiles.Size() ? &autonames[0] : NULL, basefiles.Size());
	if(pick < 0)
		Quit();
#else
	if(basefiles.Size() == 0)
	{
		I_Error("Can not find base game data. (*.wl6, *.wl1, *.sdm, *.sod, *.n3d)");
	}

	int pick = -1;
'''),
    ('''	if(pick < 0)
		Quit();

	config.GetSetting("DefaultIWad")->SetValue(pick);
''', '''	if(pick < 0)
		Quit();
#endif

	config.GetSetting("DefaultIWad")->SetValue(pick);
'''),
])

edit('src/m_classes.cpp', [
    ('''#include "wl_play.h"
''', '''#include "wl_play.h"
#ifdef MISTER_HYBRID
#include "mister/mister.h"
#endif
'''),
    ('''		//
		// GET INPUT
		//
		ReadAnyControl (&ci);
''', '''#ifdef MISTER_HYBRID
		// Resolution from the core's menu
		if(MiSTer_UpdateResolution())
			draw();
#endif

		//
		// GET INPUT
		//
		ReadAnyControl (&ci);
'''),
])

edit('src/g_intermission.cpp', [
    ('''#include "thingdef/thingdef.h"
''', '''#include "thingdef/thingdef.h"
#ifdef MISTER_HYBRID
#include "mister/mister.h"
#endif
'''),
    ('''static bool ShowImage(IntermissionAction *image, bool drawonly)
{
	if(!image->Music.IsEmpty())
''', '''static bool ShowImage(IntermissionAction *image, bool drawonly)
{
#ifdef MISTER_HYBRID
	// Resolution from the core's menu: the title pages follow it page by page
	if(!drawonly)
		MiSTer_UpdateResolution();
#endif

	if(!image->Music.IsEmpty())
'''),
])

edit('src/wl_play.cpp', [
    ('''#include "wl_menu.h"
''', '''#include "wl_menu.h"
#ifdef MISTER_HYBRID
#include "mister/mister.h"
#endif
'''),
    ('''	if (screenfaded || demoplayback)    // don't do anything with a faded screen
		return;
''', '''#ifdef MISTER_HYBRID
	// Resolution from the core's menu
	if (!screenfaded && MiSTer_UpdateResolution())
		DrawPlayScreen();
#endif

	if (screenfaded || demoplayback)    // don't do anything with a faded screen
		return;
'''),
])

edit('src/wl_menu.cpp', [
    ('''#include "wl_menu.h"
''', '''#include "wl_menu.h"
#ifdef MISTER_HYBRID
#include "mister/mister.h"
#endif
'''),
    ('''	displayMenu.addItem(new MenuSwitcherMenuItem(language["STR_SELECTRES"], resolutionMenu, EnterResolutionSelection));
''', '''#ifndef MISTER_HYBRID
	// The resolution is an option in the core's menu
	displayMenu.addItem(new MenuSwitcherMenuItem(language["STR_SELECTRES"], resolutionMenu, EnterResolutionSelection));
#endif
'''),
    ('''		jb = IN_JoyButtons ();
		if (jb)
		{
			ci->button0 = !!(jb & 1);
			ci->button1 = !!(jb & 2);
			ci->button2 = !!(jb & 4);
			ci->button3 = !!(jb & 8);
		}
''', '''		jb = IN_JoyButtons ();
#ifdef MISTER_HYBRID
		// The buttons picked as Menu OK and Menu Back in the core's menu,
		// whatever they do in the game
		if (jb & (MISTER_JOY_OK_MASK | MISTER_JOY_BACK_MASK))
		{
			ci->button0 = !!(jb & MISTER_JOY_OK_MASK);
			ci->button1 = !!(jb & MISTER_JOY_BACK_MASK);
		}
#else
		if (jb)
		{
			ci->button0 = !!(jb & 1);
			ci->button1 = !!(jb & 2);
			ci->button2 = !!(jb & 4);
			ci->button3 = !!(jb & 8);
		}
#endif
'''),
])
print('mister module OK')

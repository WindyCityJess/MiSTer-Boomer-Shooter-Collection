// MiSTer hybrid core, see misterTfe.h
#include "misterTfe.h"
#include "mister_port.h"
#include <TFE_Settings/settings.h>
#include <TFE_FileSystem/fileutil.h>
#include <TFE_FileSystem/paths.h>
#include <TFE_System/system.h>
#include <TFE_System/profiler.h>
#include <TFE_RenderBackend/renderBackend.h>
#include <mister_hybrid.h>
#include <cstring>
#include <cstdio>
#include <cstdlib>

namespace TFE_MiSTer
{
	// Every file Dark Forces opens (hybrid/CLAUDE.md, "players copy whole
	// folders"): the four GOBs, and the LFDs of the menus and of the
	// cutscenes in CUTSCENE.LST.
	static const char* const c_darkForcesFiles[] =
	{
		"DARK.GOB", "SOUNDS.GOB", "SPRITES.GOB", "TEXTURES.GOB",
		"LFD/MENU.LFD", "LFD/AGENTMNU.LFD", "LFD/JEDISFX.LFD", "LFD/DFBRIEF.LFD",
		"LFD/1E.LFD", "LFD/ARCEXT.LFD", "LFD/ARCFLY.LFD", "LFD/AWARD1.LFD", "LFD/AWARD2.LFD",
		"LFD/AWARD3.LFD", "LFD/AWARD4.LFD", "LFD/BOBA.LFD", "LFD/BRIEF1.LFD", "LFD/BRIEF2.LFD",
		"LFD/CARGO1.LFD", "LFD/CARGO3.LFD", "LFD/DARKLOGO.LFD", "LFD/ENDFLY.LFD", "LFD/EXECCOMP.LFD",
		"LFD/EXECX.LFD", "LFD/EXITNEB.LFD", "LFD/EXP1XX.LFD", "LFD/EXP2X.LFD", "LFD/EXP3XX.LFD",
		"LFD/FTEXTCRA.LFD", "LFD/FULLCRED.LFD", "LFD/GROMAS1.LFD", "LFD/GROMASX.LFD", "LFD/HOLOCU.LFD",
		"LFD/JABBA1.LFD", "LFD/JABBA2.LFD", "LFD/JABBA3.LFD", "LFD/JABESCP.LFD", "LFD/KFLYBY.LFD",
		"LFD/LOGO.LFD", "LFD/MADINE1.LFD", "LFD/NEB1.LFD", "LFD/PIT.LFD", "LFD/ROB1.LFD",
		"LFD/ROBOTX.LFD", "LFD/SUCCES.LFD", "LFD/SWLOGO.LFD", "LFD/TUBECOMP.LFD",
		nullptr
	};

	static const mh_game c_games[] =
	{
		{ "DF", "Dark Forces", c_darkForcesFiles, nullptr,
		  "Dark Forces' files are missing. Copy everything in the game's folder, with DARK.GOB, "
		  "SOUNDS.GOB, SPRITES.GOB, TEXTURES.GOB and the folder LFD, to %s/." },
	};

	static bool s_open = false;
	static bool s_profile = false;	// MISTER_TFE_PROFILE=1: TFE's profiler zones in the log
	static u32 s_frameCount = 0;
	static char s_dataPath[TFE_MAX_PATH];

	bool startup()
	{
		s_open = MH_Open() != 0;
		const char* profile = getenv("MISTER_TFE_PROFILE");
		s_profile = profile && profile[0] == '1';
		FileUtil::getCurrentDirectory(s_dataPath);
		size_t len = strlen(s_dataPath);
		if (len && s_dataPath[len - 1] != '/') { strcat(s_dataPath, "/"); }
		if (!s_open)
		{
			// A PC build without the core: the data is where TFE's settings say.
			s_dataPath[0] = 0;
			return true;
		}
		return MiSTer_PickGame(c_games, (int)(sizeof(c_games) / sizeof(c_games[0]))) >= 0;
	}

	void applySettings()
	{
		TFE_Settings_Graphics* graphics = TFE_Settings::getGraphicsSettings();
		graphics->rendererIndex = 0;	// the classic software renderer
		graphics->colorMode = COLORMODE_8BIT;
		graphics->gameResolution = { 320, 200 };
		graphics->widescreen = false;
		graphics->asyncFramebuffer = false;
		graphics->gpuColorConvert = false;
		graphics->colorCorrection = false;
		graphics->bloomEnabled = false;
		graphics->vsync = true;
		graphics->frameRateLimit = 0;
		graphics->showFps = false;	// the core has its own FPS counter

		// Quitting the game quits the program (back to the MiSTer menu), not
		// to TFE's own menu, which is not drawn here.
		TFE_Settings::getSystemSettings()->gameQuitExitsToMenu = false;

		TFE_Settings_Window* window = TFE_Settings::getWindowSettings();
		window->fullscreen = false;

		if (s_dataPath[0])
		{
			TFE_GameHeader* header = TFE_Settings::getGameHeader(TFE_Settings::getGame()->game);
			if (header) { strcpy(header->sourcePath, s_dataPath); }
		}
	}

	static void printProfile()
	{
		const u32 count = TFE_Profiler::getZoneCount();
		for (u32 i = 0; i < count; i++)
		{
			TFE_ZoneInfo info;
			TFE_Profiler::getZoneInfo(i, &info);
			printf("profile: %*s%-28s %6.2fms\n", info.level * 2, "", info.name, info.timeInZoneAve * 1000.0);
		}
		fflush(stdout);
	}

	void endFrame()
	{
		if (!s_open) { return; }
		s_frameCount++;
		rumbleUpdate();
		if (s_profile && s_frameCount % 300 == 0) { printProfile(); }
		{
			TFE_ZONE("Wait Field");
			// Drawn a field ahead in the 640-wide modes only: their frames
			// are late without (CLAUDE.md, "Video, pacing").
			DisplayInfo display;
			TFE_RenderBackend::getDisplayInfo(&display);
			MiSTer_SetDrawAhead(display.width == 640);
			MiSTer_WaitFrame();
		}
		if (!MH_CheckAlive())
		{
			// Another core was loaded, or this one again: leave.
			TFE_System::postQuitMessage();
		}
	}

	void hudRows(s32* top, s32* bottom)
	{
		int t = 0, b = 240;
		if (s_open) { MiSTer_HudRows(240, &t, &b); }
		*top = t;
		*bottom = b;
	}

	bool active()
	{
		return s_open;
	}

	s32 exitCode()
	{
		return MiSTer_ExitCode();
	}
}

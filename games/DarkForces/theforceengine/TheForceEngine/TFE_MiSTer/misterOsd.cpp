// MiSTer hybrid core: the OSD's options, see misterTfe.h and the CONF_STR of
// core/TheForceEngine.sv, whose bits these are.
#include "misterTfe.h"
#include <TFE_Audio/audioSystem.h>
#include <TFE_Audio/midiPlayer.h>
#include <TFE_Input/inputMapping.h>
#include <TFE_Settings/settings.h>
#include <TFE_DarkForces/cheats.h>
#include <TFE_DarkForces/hud.h>
#include <TFE_DarkForces/mission.h>
#include <TFE_DarkForces/player.h>
#include <TFE_Jedi/Renderer/rcommon.h>
#include <TFE_System/tfeMessage.h>
#include <mister_hybrid.h>

namespace TFE_DarkForces
{
	s32 mister_uiState();
	void executeCheat(CheatID cheatID);
	s32 automap_misterSectorMode();
	void automap_misterSetSectorMode(s32 mode);
}

using namespace TFE_Input;
using namespace TFE_DarkForces;

namespace TFE_MiSTer
{
	enum
	{
		OSD_TRIGGER_QUICK_SAVE = 1 << 0,	// T[56]
		OSD_TRIGGER_QUICK_LOAD = 1 << 1,	// T[57]
		OSD_TRIGGER_CHEAT      = 1 << 2,	// T[58], Use Cheat
	};
	// The cheat switches, bits 32..41 (the Map two of them)
	enum
	{
		SW_GOD, SW_FREEZE, SW_MAP, SW_BUG = SW_MAP + 2, SW_CLIMB, SW_NOCLIP, SW_FLY, SW_ONE_HIT, SW_BRIGHT,
		SW_BITS
	};
	// Use Cheat's choice, bits 44..42
	static const CheatID c_useCheats[] = { CHEAT_LAPOSTAL, CHEAT_LAUNLOCK, CHEAT_LAMAXOUT, CHEAT_LARANDY, CHEAT_LASKIP };
	static const f32 c_lookSensitivity[8] = { 1.0f, 1.25f, 1.5f, 2.0f, 3.0f, 0.5f, 0.75f, 1.0f };

	static u64  s_status = 0;
	static bool s_haveStatus = false;
	static bool s_useCheat = false;
	static u32  s_switches = 0;			// as the OSD has them
	static u32  s_lastSwitches = 0;		// as they were the last frame of a mission

	static u32 bits(u64 status, s32 first, s32 count)
	{
		return u32(status >> first) & ((1u << count) - 1);
	}

	// A volume's entry, 100% down to 0% in steps of 10: 1.0 .. 0.0
	static f32 volume(u64 status, s32 first)
	{
		const u32 entry = bits(status, first, 4);
		return entry >= 10 ? 0.0f : f32(10 - entry) / 10.0f;
	}

	void updateOsd()
	{
		const s32 triggers = MH_OSDTriggers();
		if (triggers & OSD_TRIGGER_QUICK_SAVE) { inputMapping_setStatePress(IAS_QUICK_SAVE); }
		if (triggers & OSD_TRIGGER_QUICK_LOAD) { inputMapping_setStatePress(IAS_QUICK_LOAD); }
		if (triggers & OSD_TRIGGER_CHEAT) { s_useCheat = true; }
		// A cheat for the mission, the OSD opened over it (or its escape menu).
		const s32 ui = mister_uiState();
		if (ui != 0 && ui != 2) { s_useCheat = false; }

		const u64 status = MH_OSDStatus();
		if (s_haveStatus && status == s_status) { return; }
		s_haveStatus = true;
		s_status = status;

		// TFE's own levels are 0.75 for the sound, 1.0 for the music, and in
		// cutscenes 0.9 and 1.0 (which they set when they start).
		TFE_Settings_Sound* sound = TFE_Settings::getSoundSettings();
		sound->masterVolume = 1.0f;
		sound->soundFxVolume = 0.75f * volume(status, 7);
		sound->musicVolume = volume(status, 11);
		sound->cutsceneSoundFxVolume = 0.9f * volume(status, 7);
		sound->cutsceneMusicVolume = sound->musicVolume;
		TFE_Audio::setVolume(sound->soundFxVolume);
		TFE_MidiPlayer::setVolume(sound->musicVolume);

		// Resolution: 320x200, 640x200, 320x240, 640x240. The mission's
		// renderer follows it every frame (render_setResolution()).
		const u32 res = bits(status, 30, 2);
		const bool res240 = res >= 2;
		TFE_Settings::getGraphicsSettings()->gameResolution = { (res & 1) ? 640 : 320, res240 ? 240 : 200 };
		// The HUD lines are greyed out in 200 lines (the "D0" in front).
		MH_SetMenuMask(res240 ? 0 : 1);

		InputConfig* config = inputMapping_get();
		config->ctrlSensitivity[1] = c_lookSensitivity[bits(status, 25, 3)];
		if (bits(status, 28, 1)) { config->controllerFlags |= CFLAG_INVERT_RIGHT_VERT; }
		else { config->controllerFlags &= ~CFLAG_INVERT_RIGHT_VERT; }
		TFE_Settings::getGameSettings()->df_crouchToggle = bits(status, 29, 1) != 0;

		s_switches = bits(status, 32, SW_BITS);
	}

	// One cheat switch: the game's state as the OSD has it. A switch the
	// player changed says so, as the cheat does (Dark Forces' message msgId,
	// or TFE's tfeMsg); the game's own reset (a new mission, a saved game) is
	// put right silently.
	static void cheatSwitch(s32 sw, JBool* state, bool inverted, s32 msgId, s32 tfeMsg = -1)
	{
		const bool want = (s_switches >> sw) & 1;
		const bool changed = want != (((s_lastSwitches >> sw) & 1) != 0);
		const bool on = (*state != JFALSE) != inverted;
		if (on == want) { return; }
		*state = (want != inverted) ? JTRUE : JFALSE;
		if (!changed) { return; }
		if (msgId) { hud_sendTextMessage(msgId); }
		const char* msg = tfeMsg >= 0 ? TFE_System::getMessage(TFE_Message(tfeMsg)) : nullptr;
		if (msg) { hud_sendTextMessage(msg, 1); }
	}

	void missionCheats()
	{
		// God mode: the cheat's -2; a shield picked up (-1) is left alone.
		const bool god = (s_switches >> SW_GOD) & 1;
		if (god && s_invincibility != -2)
		{
			s_invincibility = -2;
			if (!((s_lastSwitches >> SW_GOD) & 1)) { hud_sendTextMessage(702); }
		}
		else if (!god && s_invincibility == -2)
		{
			s_invincibility = 0;
			if ((s_lastSwitches >> SW_GOD) & 1) { hud_sendTextMessage(702); }
		}
		cheatSwitch(SW_FREEZE, &s_aiActive, true, 706);
		cheatSwitch(SW_BUG, &s_smallModeEnabled, false, 705);
		cheatSwitch(SW_CLIMB, &s_limitStepHeight, true, 700);
		cheatSwitch(SW_NOCLIP, &s_noclip, false, 0, TFE_MSG_NOCLIP);
		cheatSwitch(SW_FLY, &s_flyMode, false, 0, TFE_MSG_FLYMODE);
		cheatSwitch(SW_ONE_HIT, &s_oneHitKillEnabled, false, 0, TFE_MSG_ONEHITKILL);
		cheatSwitch(SW_BRIGHT, &TFE_Jedi::s_fullBright, false, 0, TFE_MSG_FULLBRIGHT);
		const s32 mapMode = s32((s_switches >> SW_MAP) & 3);
		if (automap_misterSectorMode() != mapMode) { automap_misterSetSectorMode(mapMode); }
		s_lastSwitches = s_switches;

		if (s_useCheat)
		{
			s_useCheat = false;
			const u32 choice = bits(s_status, 42, 3);
			if (choice < sizeof(c_useCheats) / sizeof(c_useCheats[0])) { executeCheat(c_useCheats[choice]); }
		}
	}
}

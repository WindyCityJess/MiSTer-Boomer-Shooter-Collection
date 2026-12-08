#pragma once
//////////////////////////////////////////////////////////////////////
// MiSTer hybrid core (ItsDanik/TheForceEngine_MiSTer): what TFE does
// differently on the MiSTer. The game runs on the ARM; the FPGA core
// shows its picture at 15kHz and provides audio and input. Without
// the core (a PC build) all of it does nothing.
//////////////////////////////////////////////////////////////////////
#include <TFE_System/types.h>

namespace TFE_Audio { class MidiDevice; }

namespace TFE_MiSTer
{
	// Before anything else: attach to the core and find the game's data
	// (the current folder). false: it is not there, the player was told
	// which files go where, and the program ends with exitCode().
	bool startup();
	// After the settings were read: what the MiSTer needs of them (the
	// software renderer, the game's data in the current folder, no first
	// run dialog), and the OSD options.
	void applySettings();
	// Once a frame, after it was handed to the core: wait for the core's
	// next field, read the OSD.
	void endFrame();
	// The pad (misterInput.cpp). After TFE's input mapping started: the
	// pad's binds.
	void inputStartup();
	// Every frame, after SDL's events: the pad into TFE's input.
	void updateInput();
	// In the menus, where they see the mouse: the cursor the pad moves (and
	// the mouse, by dx, dy).
	void menuCursor(s32 dx, s32 dy, s32* mouseX, s32* mouseY);
	// The OSD (misterOsd.cpp). Every frame, before the input is mapped: its
	// options and triggers.
	void updateOsd();
	// In the mission, every frame it runs: the cheats as the OSD has them.
	void missionCheats();
	// The music (misterMusic.cpp): the MIDI device that plays it on the core.
	TFE_Audio::MidiDevice* createMusicDevice();
	// Every block of `frames` audio frames, in the audio thread, before the
	// sequencer steps: the frames it waits at the start of the block.
	u32 musicBlock(u32 frames);
	// The frame of the block the events the sequencer makes now are made at.
	void setMusicFrame(s32 frame);
	// The rows of the HUD on a 240-line screen (MiSTer_HudRows()): the top
	// HUD's first, the row under the bottom HUD's last.
	void hudRows(s32* top, s32* bottom);
	// The controller's rumble (misterRumble.cpp), as the OSD's Rumble says: a
	// jolt of the heavy and the light motor (0..255), fading out over `ms`.
	void rumble(s32 strong, s32 weak, s32 ms);
	// The player hit, by health and shield damage together (units).
	void rumbleHit(s32 damage);
	// The player landing at `speed` units a second.
	void rumbleLand(s32 speed);
	// An explosion `distance` units from the player, hurting within `range`.
	void rumbleExplosion(s32 distance, s32 range);
	// Every frame: the motors as the jolts have them, in the mission only.
	void rumbleUpdate();
	// The core is there (false in a PC build).
	bool active();
	// The process's exit code (back to the list, reloaded, the menu).
	s32 exitCode();
}

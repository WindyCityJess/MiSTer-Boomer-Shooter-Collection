"""Dark Forces on the MiSTer (The Force Engine, ItsDanik's mister branch), WindyCityJess with AI assistance,
2026-12-08: the pad on the ports' house layout, a dead zone for the sticks, quick save and quick load on the pad.

1. The house layout (tools/MiSTer_Tools/tools/mappings/Gamepad_Mapping.py, "PROPOSED HOUSE LAYOUT", and its
   Recommendations item 6; docs/USAGE.md), approved by Jess 2026-12-08:
     R and R2 Fire; L2 Alt Fire; A Jump; B Use; L Crouch; Y Next weapon; X Previous weapon (Dark Forces has no
     item to use); L3 Always run on/off; R3 Center view; Select Automap (held + d-pad Up: PDA, Down: ice
     cleats); Start Menu; Menu OK / Menu Back in every menu.
   Dark Forces' own: d-pad Up head lamp, Down night vision, Right gas mask, Left the quick thermal detonator
   (patch_tfe_quickdet.py; it was on L2, which the house layout gives to Alt Fire; d-pad Left was Previous
   weapon, now on X).
   The engine sees the core's J1 slots (core/TheForceEngine.sv "J1,Fire,Alt Fire,Use,Jump,Crouch,Next Weapon,
   Automap,Menu" on "jn,R,L,A,B,Y,X,Select,Start"), so the binds here are by slot, under its default button.
   The OSD's "Define TheForceEngine buttons" page keeps Danik's names until the core's J1 line is changed too.
2. The sticks' dead zone: in play the port handed TFE the raw sticks, and TFE's own dead zone (0.1 per axis,
   from config/tfe_input_remapping.bin, where it can be anything) let a stick that rests off center creep the
   view (pitch is a rate: any rest value past the dead zone moves it every frame). Now a round dead zone of 0.2
   of the throw, rescaled so the edge is still full speed, as the port's own menus (0.2) and Turok (20%) have
   it, a little beyond the 24 of 128 the hybrid library treats as a stick at rest (STICK_REST). TFE's own is set
   to 0 in memory, so the two do not add up; the file is not written.
3. Quick save / quick load on the pad, the house layout (docs/USAGE.md): Start + L3 saves, Start + R3 loads;
   L4 alone saves, R4 alone loads (the back buttons of an 8BitDo pad, MH_ReadPaddles(), press edge). Through
   TFE's own quick save (IAS_QUICK_SAVE / IAS_QUICK_LOAD, as the OSD's Quick Save / Quick Load triggers do):
   the "Game Saved." message, two alternating slots (quicksave.tfe, quicksave2.tfe in config/Saves/Dark
   Forces/), the newer one loaded, "No Quicksave Found" when there is none. Only in play: never in a menu,
   the escape menu, the PDA or a cutscene (the pad code's own UI state; TFE also saves only in a mission).
   While Start is held it does not reach the game: let go without L3 / R3 it opens the menu then; after a
   combo not at all. L3 / R3 pressed with Start held do not toggle always run or center the view.

Run after patch_tfe_quickdet.py (it replaces that patch's L2 line). Idempotent ("already" by a marker line).
usage: patch_tfe_house.py [--strip] <theforceengine/TheForceEngine>
  --strip takes the edit out again, exactly, so the older patch, whose "already applied" check looks for its
  own text whole, finds it as it left it (tfe_build.sh: --strip, the older patches, this one)."""
import os, sys

args = [a for a in sys.argv[1:] if a != '--strip']
STRIP = '--strip' in sys.argv
root = args[0]
REL = 'TFE_MiSTer/misterInput.cpp'
MARK = '// WindyCityJess 2026-12-08 (patch_tfe_house.py)'

PAIRS = [
    # 1. the binds
    ('''		{ IADF_PRIMARY_FIRE,     ITYPE_CONTROLLER, CONTROLLER_BUTTON_RIGHTSHOULDER },
		{ IADF_SECONDARY_FIRE,   ITYPE_CONTROLLER, CONTROLLER_BUTTON_LEFTSHOULDER },
		{ IADF_USE,              ITYPE_CONTROLLER, CONTROLLER_BUTTON_A },
		{ IADF_JUMP,             ITYPE_CONTROLLER, CONTROLLER_BUTTON_B },
		{ IADF_CROUCH,           ITYPE_CONTROLLER, CONTROLLER_BUTTON_Y },
		{ IADF_CYCLEWPN_NEXT,    ITYPE_CONTROLLER, CONTROLLER_BUTTON_X },
		{ IADF_AUTOMAP,          ITYPE_CONTROLLER, CONTROLLER_BUTTON_BACK },
		{ IADF_MENU_TOGGLE,      ITYPE_CONTROLLER, CONTROLLER_BUTTON_START },
		{ IADF_CENTER_VIEW,      ITYPE_CONTROLLER, CONTROLLER_BUTTON_RIGHTSTICK },
		{ IADF_HEAD_LAMP_TOGGLE, ITYPE_CONTROLLER, CONTROLLER_BUTTON_DPAD_UP },
		{ IADF_NIGHT_VISION_TOG, ITYPE_CONTROLLER, CONTROLLER_BUTTON_DPAD_DOWN },
		{ IADF_CYCLEWPN_PREV,    ITYPE_CONTROLLER, CONTROLLER_BUTTON_DPAD_LEFT },
		{ IADF_GAS_MASK_TOGGLE,  ITYPE_CONTROLLER, CONTROLLER_BUTTON_DPAD_RIGHT },
		{ IADF_PRIMARY_FIRE,     ITYPE_CONTROLLER_AXIS, AXIS_RIGHT_TRIGGER },
		{ IADF_QUICK_DET,        ITYPE_CONTROLLER_AXIS, AXIS_LEFT_TRIGGER },	// L2: the quick thermal detonator (Jess, 2026-11-24); Alt Fire stays on L1
	};
''',
     '''		// The ports' house layout ''' + MARK + ''': R / R2 Fire, L2 Alt Fire, A Jump, B Use,
		// L Crouch, Y Next Weapon, X Previous Weapon, L3 always run, R3 center view, Select Automap, Start Menu
		// (tools/MiSTer_Tools/tools/mappings/Gamepad_Mapping.py, "PROPOSED HOUSE LAYOUT"). The buttons here are
		// the core's J1 slots under their default buttons (jn: R, L, A, B, Y, X, Select, Start); the J1 names
		// in brackets are Danik's, which the OSD shows until the core's line is changed too.
		{ IADF_PRIMARY_FIRE,     ITYPE_CONTROLLER, CONTROLLER_BUTTON_RIGHTSHOULDER },	// R  (J1 "Fire")
		{ IADF_CROUCH,           ITYPE_CONTROLLER, CONTROLLER_BUTTON_LEFTSHOULDER },	// L  (J1 "Alt Fire")
		{ IADF_JUMP,             ITYPE_CONTROLLER, CONTROLLER_BUTTON_A },				// A  (J1 "Use")
		{ IADF_USE,              ITYPE_CONTROLLER, CONTROLLER_BUTTON_B },				// B  (J1 "Jump")
		{ IADF_CYCLEWPN_NEXT,    ITYPE_CONTROLLER, CONTROLLER_BUTTON_Y },				// Y  (J1 "Crouch")
		{ IADF_CYCLEWPN_PREV,    ITYPE_CONTROLLER, CONTROLLER_BUTTON_X },				// X  (J1 "Next Weapon")
		{ IADF_AUTOMAP,          ITYPE_CONTROLLER, CONTROLLER_BUTTON_BACK },
		{ IADF_MENU_TOGGLE,      ITYPE_CONTROLLER, CONTROLLER_BUTTON_START },
		{ IADF_CENTER_VIEW,      ITYPE_CONTROLLER, CONTROLLER_BUTTON_RIGHTSTICK },
		// Dark Forces' own, on the d-pad: head lamp, night vision, the quick thermal detonator (from L2, which
		// the house layout gives to Alt Fire), gas mask
		{ IADF_HEAD_LAMP_TOGGLE, ITYPE_CONTROLLER, CONTROLLER_BUTTON_DPAD_UP },
		{ IADF_NIGHT_VISION_TOG, ITYPE_CONTROLLER, CONTROLLER_BUTTON_DPAD_DOWN },
		{ IADF_QUICK_DET,        ITYPE_CONTROLLER, CONTROLLER_BUTTON_DPAD_LEFT },
		{ IADF_GAS_MASK_TOGGLE,  ITYPE_CONTROLLER, CONTROLLER_BUTTON_DPAD_RIGHT },
		{ IADF_PRIMARY_FIRE,     ITYPE_CONTROLLER_AXIS, AXIS_RIGHT_TRIGGER },
		{ IADF_SECONDARY_FIRE,   ITYPE_CONTROLLER_AXIS, AXIS_LEFT_TRIGGER },
	};
'''),
    # state for Start and the paddles
    ('''	static bool s_automapHeld = false, s_automapCombo = false;
''',
     '''	static bool s_automapHeld = false, s_automapCombo = false;
	static bool s_startHeld = false, s_startCombo = false;	// Start + L3 / R3: quick save / load (patch_tfe_house.py)
	static int  s_l4Was = 0, s_r4Was = 0;					// the back paddles L4 / R4
'''),
    ('''		for (s32 a = 0; a < AXIS_COUNT; a++) { setAxis(Axis(a), 0.0f); }
		s_automapHeld = false;
	}
''',
     '''		for (s32 a = 0; a < AXIS_COUNT; a++) { setAxis(Axis(a), 0.0f); }
		s_automapHeld = false;
		s_startHeld = false;
		s_startCombo = false;
	}

	// Quick save / quick load through TFE's own (the OSD's triggers do the same): its message, its two slots.
	static void quickSave(bool load)
	{
		inputMapping_setStatePress(load ? IAS_QUICK_LOAD : IAS_QUICK_SAVE);
	}

	// L4 alone is the quick save, R4 the quick load: the back buttons of an 8BitDo pad (MH_ReadPaddles; the
	// library holds them back while the OSD is open). Read every frame for the press edge; acted on in play only.
	static void misterPaddles(bool play)
	{
		int l4 = 0, r4 = 0;
		MH_ReadPaddles(&l4, &r4);
		if (play && l4 && !s_l4Was) { quickSave(false); }
		if (play && r4 && !s_r4Was) { quickSave(true); }
		s_l4Was = l4;
		s_r4Was = r4;
	}

	// The sticks in play: a round dead zone of DEADZONE of the throw, the rest rescaled so the edge is still 1
	// (the view crept upward with the stick let go: pitch is a rate, and TFE's 0.1 per axis was all there was).
	static void stickDeadzone(s32 x, s32 y, f32* outX, f32* outY)
	{
		const f32 DEADZONE = 0.2f;	// 26 of 128: past the library's STICK_REST (24), as the menus' stickValue()
		f32 fx = f32(x) / 32768.0f, fy = f32(y) / 32768.0f;
		f32 len = sqrtf(fx * fx + fy * fy);
		if (len <= DEADZONE) { *outX = 0.0f; *outY = 0.0f; return; }
		const f32 scale = (fminf(len, 1.0f) - DEADZONE) / (1.0f - DEADZONE) / len;
		*outX = fx * scale;
		*outY = fy * scale;
	}
'''),
    # TFE's own dead zone off (in memory only: the file is written only when it is missing)
    ('''		config->axis[AA_MOVE] = AXIS_LEFT_Y;
	}
''',
     '''		config->axis[AA_MOVE] = AXIS_LEFT_Y;
		// the sticks' dead zone is the port's, round (stickDeadzone()): TFE's own per axis would add to it
		config->ctrlDeadzone[0] = 0.0f;
		config->ctrlDeadzone[1] = 0.0f;
	}
'''),
    # 2. the sticks in play
    ('''		setAxis(AXIS_LEFT_X, f32(axes[0]) / 32768.0f);
		setAxis(AXIS_LEFT_Y, -f32(axes[1]) / 32768.0f);
		setAxis(AXIS_RIGHT_X, f32(axes[2]) / 32768.0f);
		setAxis(AXIS_RIGHT_Y, -f32(axes[3]) / 32768.0f);
''',
     '''		f32 lx, ly, rx, ry;
		stickDeadzone(axes[0], axes[1], &lx, &ly);
		stickDeadzone(axes[2], axes[3], &rx, &ry);
		setAxis(AXIS_LEFT_X, lx);
		setAxis(AXIS_LEFT_Y, -ly);
		setAxis(AXIS_RIGHT_X, rx);
		setAxis(AXIS_RIGHT_Y, -ry);
'''),
    # 3. Start + L3 / R3, Start on release
    ('''		for (s32 b = 0; b < (s32)(sizeof(c_playButtons) / sizeof(c_playButtons[0])); b++)
		{
			if (c_playButtons[b] == CONTROLLER_BUTTON_COUNT) { continue; }
			if (buttons[b]) { setButtonDown(c_playButtons[b]); }
			else { setButtonUp(c_playButtons[b]); }
		}
		if (buttons[MISTER_JOY_R3]) { setButtonDown(CONTROLLER_BUTTON_RIGHTSTICK); }
''',
     '''		// Start + L3 quick save, Start + R3 quick load (the house layout, docs/USAGE.md). While Start is held it
		// does not reach the game; let go it opens the menu (a press of one frame, as Automap below), unless
		// L3 or R3 was pressed with it.
		const bool start = buttons[MISTER_JOY_MENU] != 0;
		setButtonUp(CONTROLLER_BUTTON_START);
		if (start && !s_startHeld) { s_startCombo = false; }
		if (start && buttons[MISTER_JOY_L3] && !s_lastButtons[MISTER_JOY_L3]) { quickSave(false); s_startCombo = true; }
		if (start && buttons[MISTER_JOY_R3] && !s_lastButtons[MISTER_JOY_R3]) { quickSave(true); s_startCombo = true; }
		if (!start && s_startHeld && !s_startCombo) { setButtonDown(CONTROLLER_BUTTON_START); }
		s_startHeld = start;

		for (s32 b = 0; b < (s32)(sizeof(c_playButtons) / sizeof(c_playButtons[0])); b++)
		{
			if (c_playButtons[b] == CONTROLLER_BUTTON_COUNT || c_playButtons[b] == CONTROLLER_BUTTON_START) { continue; }
			if (buttons[b]) { setButtonDown(c_playButtons[b]); }
			else { setButtonUp(c_playButtons[b]); }
		}
		if (buttons[MISTER_JOY_R3] && !start) { setButtonDown(CONTROLLER_BUTTON_RIGHTSTICK); }
'''),
    ('''		if (buttons[MISTER_JOY_L3] && !s_lastButtons[MISTER_JOY_L3])
		{''',
     '''		if (buttons[MISTER_JOY_L3] && !s_lastButtons[MISTER_JOY_L3] && !start)
		{'''),
    # the paddles, every frame
    ('''		if (s_playMode) { updatePlay(buttons, dpad, axes); }
''',
     '''		misterPaddles(s_playMode);
		if (s_playMode) { updatePlay(buttons, dpad, axes); }
'''),
]

p = os.path.join(root, REL)
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
nl = '\r\n' if s.count('\r\n') > s.count('\n') // 2 else '\n'
pairs = [(o.replace('\n', nl), n.replace('\n', nl)) for o, n in PAIRS]
if STRIP:
    if MARK not in s:
        print(REL, 'not applied'); sys.exit(0)
    for old, new in reversed(pairs):
        assert s.count(new) == 1, (REL, 'strip: not as put in', new[:70])
        s = s.replace(new, old)
    assert MARK not in s, (REL, 'strip: left over')
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(REL, 'stripped'); sys.exit(0)
if MARK in s:
    print(REL, 'already'); sys.exit(0)
for old, new in pairs:
    assert s.count(old) == 1, (REL, 'anchor', s.count(old), old[:70])
    s = s.replace(old, new)
open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
print(REL, 'patched')

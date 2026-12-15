// MiSTer hybrid core: the pad, see misterTfe.h
//
// In play the core's buttons become the controller buttons TFE binds, the
// sticks and the triggers its axes. Dark Forces' menus are made for the mouse:
// there the sticks move its cursor, Menu OK clicks, Menu Back is Escape, Start
// Enter (Escape over a mission), and the d-pad gives the arrow keys (the lists
// of the agent menu, the briefing's text, the PDA's map, a name), or moves the
// cursor from button to button where a menu has no use for them.
#include "misterTfe.h"
#include "mister_port.h"
#include <TFE_Input/input.h>
#include <TFE_Input/inputMapping.h>
#include <TFE_RenderBackend/renderBackend.h>
#include <TFE_Jedi/Renderer/virtualFramebuffer.h>
#include <TFE_Settings/settings.h>
#include <TFE_DarkForces/hud.h>
#include <TFE_DarkForces/GameUI/escapeMenu.h>
#include <mister_hybrid.h>
#include <SDL.h>
#include <cmath>

namespace TFE_DarkForces
{
	s32 mister_uiState();
	s32 escapeMenu_misterButtons(Vec2i* centers, s32* start);
	s32 agentMenu_misterButtons(Vec2i* centers, s32* start, JBool* arrows);
}

using namespace TFE_Input;

namespace TFE_MiSTer
{
	enum UiState
	{
		UI_PLAY = 0,	// TFE_DarkForces::mister_uiState()
		UI_CUTSCENE,
		UI_GAME_MENU,	// the escape menu or the PDA over the mission
		UI_MENU,
	};

	// The core's buttons in play (the J1 list of core/TheForceEngine.sv), as
	// the controller buttons of c_binds. Automap is handled apart: with the
	// d-pad it makes the PDA and the ice cleats.
	static const Button c_playButtons[] =
	{
		CONTROLLER_BUTTON_RIGHTSHOULDER,	// Fire
		CONTROLLER_BUTTON_LEFTSHOULDER,		// Alt Fire
		CONTROLLER_BUTTON_A,				// Use
		CONTROLLER_BUTTON_B,				// Jump
		CONTROLLER_BUTTON_Y,				// Crouch
		CONTROLLER_BUTTON_X,				// Next Weapon
		CONTROLLER_BUTTON_COUNT,			// Automap
		CONTROLLER_BUTTON_START,			// Menu
	};
	static const InputBinding c_binds[] =
	{
		{ IADF_PRIMARY_FIRE,     ITYPE_CONTROLLER, CONTROLLER_BUTTON_RIGHTSHOULDER },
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
		{ IADF_SECONDARY_FIRE,   ITYPE_CONTROLLER_AXIS, AXIS_LEFT_TRIGGER },
	};

	// The d-pad as SDL's hat bits, in the order of these tables.
	static const u8 c_hatBits[4] = { SDL_HAT_UP, SDL_HAT_DOWN, SDL_HAT_LEFT, SDL_HAT_RIGHT };
	static const u32 c_stickBits[4] = { MH_JOY_UP, MH_JOY_DOWN, MH_JOY_LEFT, MH_JOY_RIGHT };
	static const Button c_dpadButtons[4] = { CONTROLLER_BUTTON_DPAD_UP, CONTROLLER_BUTTON_DPAD_DOWN, CONTROLLER_BUTTON_DPAD_LEFT, CONTROLLER_BUTTON_DPAD_RIGHT };

	// The keys the pad gives in menus; each one that goes down comes up again.
	enum PadKey { PK_UP, PK_DOWN, PK_LEFT, PK_RIGHT, PK_ESCAPE, PK_RETURN, PK_SPACE, PK_COUNT };
	static const KeyboardCode c_padKeys[PK_COUNT] = { KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_ESCAPE, KEY_RETURN, KEY_SPACE };

	enum
	{
		REPEAT_DELAY = 24,	// frames before a held d-pad direction repeats
		REPEAT_RATE  = 6,	// and between repeats
		MAX_BUTTONS  = 8,
	};

	static SDL_Joystick* s_joystick = nullptr;
	static s32  s_lastUi = -1;
	static bool s_playMode = false;
	static bool s_blocked[32];
	static u8   s_dpadBlocked = 0;
	static bool s_keyHeld[PK_COUNT];
	static bool s_mouseHeld = false;
	static u8   s_lastButtons[32];
	static u8   s_lastDpad = 0;	// d-pad directions held, bit n for c_hatBits[n]
	static s32  s_repeatCount[4];
	static bool s_automapHeld = false, s_automapCombo = false;

	// The menus' cursor, in pixels of the frame, and the buttons it jumps between.
	static f32  s_cursorX = 160.0f, s_cursorY = 100.0f;
	static s32  s_lastButtonState = -1;
	// The cursor was moved by a stick, or from button to button, since this screen came up: Menu OK then clicks at
	// the cursor. Until then it is Enter, the highlighted choice, as Start is: the cursor of a screen without
	// buttons of its own (the agent menu, a briefing) starts anywhere, and a click there did nothing (2026-12-15).
	static bool s_cursorMoved = false;
	static bool s_okWasDown = false;
	static Vec2i s_lastFirstButton = { 0 };

	static void setPadKey(s32 key, bool down)
	{
		if (down && !s_keyHeld[key])
		{
			setKeyDown(c_padKeys[key], false);
			setBufferedKey(c_padKeys[key]);
		}
		else if (!down && s_keyHeld[key])
		{
			setKeyUp(c_padKeys[key]);
		}
		s_keyHeld[key] = down;
	}

	static void setMouseButton(bool down)
	{
		if (down && !s_mouseHeld) { setMouseButtonDown(MBUTTON_LEFT); }
		else if (!down && s_mouseHeld) { setMouseButtonUp(MBUTTON_LEFT); }
		s_mouseHeld = down;
	}

	// Everything the pad holds goes up: between play and the menus.
	static void releaseAll()
	{
		for (s32 k = 0; k < PK_COUNT; k++) { setPadKey(k, false); }
		setMouseButton(false);
		for (s32 b = 0; b < CONTROLLER_BUTTON_COUNT; b++) { setButtonUp(Button(b)); }
		for (s32 a = 0; a < AXIS_COUNT; a++) { setAxis(Axis(a), 0.0f); }
		s_automapHeld = false;
	}

	void inputStartup()
	{
		if (!SDL_WasInit(SDL_INIT_JOYSTICK)) { SDL_InitSubSystem(SDL_INIT_JOYSTICK); }
		if (SDL_NumJoysticks() > 0) { s_joystick = SDL_JoystickOpen(0); }

		// The pad's binds are ours; the keyboard's and the mouse's stay the
		// player's. TFE's console and system menu are drawn with the GPU, which
		// the MiSTer has not: they have no keys.
		InputConfig* config = inputMapping_get();
		for (s32 i = (s32)config->bindCount - 1; i >= 0; i--)
		{
			const InputBinding* bind = &config->binds[i];
			if (bind->type == ITYPE_CONTROLLER || bind->type == ITYPE_CONTROLLER_AXIS ||
				bind->action == IAS_CONSOLE || bind->action == IAS_SYSTEM_MENU)
			{
				inputMapping_removeBinding(i);
			}
		}
		for (size_t i = 0; i < sizeof(c_binds) / sizeof(c_binds[0]); i++)
		{
			InputBinding bind = c_binds[i];
			inputMapping_addBinding(&bind);
		}
		config->controllerFlags = CFLAG_ENABLE;
		config->axis[AA_LOOK_HORZ] = AXIS_RIGHT_X;
		config->axis[AA_LOOK_VERT] = AXIS_RIGHT_Y;
		config->axis[AA_STRAFE] = AXIS_LEFT_X;
		config->axis[AA_MOVE] = AXIS_LEFT_Y;
	}

	// Which d-pad directions are held, without those that are the left stick
	// tilted (MiSTer passes a stick pushed far as the d-pad too; hybrid/CLAUDE.md,
	// "in a first-person game the left stick only moves and strafes").
	static u8 readDpad(s32 x, s32 y)
	{
		const u8 hat = SDL_JoystickGetHat(s_joystick, 0);
		const u32 stick = MH_StickDpad(x >> 8, y >> 8);
		u8 dpad = 0;
		for (s32 d = 0; d < 4; d++)
		{
			if ((hat & c_hatBits[d]) && !(stick & c_stickBits[d])) { dpad |= 1 << d; }
		}
		return dpad;
	}

	static f32 stickValue(s32 v)
	{
		f32 f = f32(v) / 32768.0f;
		const f32 deadzone = 0.2f;
		if (fabsf(f) < deadzone) { return 0.0f; }
		f = (f - (f > 0.0f ? deadzone : -deadzone)) / (1.0f - deadzone);
		return f * fabsf(f);
	}

	static void updatePlay(const u8* buttons, u8 dpad, const s32* axes)
	{
		setAxis(AXIS_LEFT_X, f32(axes[0]) / 32768.0f);
		setAxis(AXIS_LEFT_Y, -f32(axes[1]) / 32768.0f);
		setAxis(AXIS_RIGHT_X, f32(axes[2]) / 32768.0f);
		setAxis(AXIS_RIGHT_Y, -f32(axes[3]) / 32768.0f);
		setAxis(AXIS_LEFT_TRIGGER, axes[4] > 3200 ? f32(axes[4]) / 32768.0f : 0.0f);
		setAxis(AXIS_RIGHT_TRIGGER, axes[5] > 3200 ? f32(axes[5]) / 32768.0f : 0.0f);

		for (s32 b = 0; b < (s32)(sizeof(c_playButtons) / sizeof(c_playButtons[0])); b++)
		{
			if (c_playButtons[b] == CONTROLLER_BUTTON_COUNT) { continue; }
			if (buttons[b]) { setButtonDown(c_playButtons[b]); }
			else { setButtonUp(c_playButtons[b]); }
		}
		if (buttons[MISTER_JOY_R3]) { setButtonDown(CONTROLLER_BUTTON_RIGHTSTICK); }
		else { setButtonUp(CONTROLLER_BUTTON_RIGHTSTICK); }

		// Automap on its own, when it comes up; with the d-pad held down meanwhile
		// up the PDA, down the ice cleats.
		setButtonUp(CONTROLLER_BUTTON_BACK);
		const bool automap = buttons[MISTER_JOY_AUTOMAP] != 0;
		const u8 newDpad = dpad & ~s_lastDpad;
		if (automap && !s_automapHeld) { s_automapCombo = false; }
		if (automap)
		{
			if (newDpad & 1) { inputMapping_setStatePress(IADF_PDA_TOGGLE); }
			if (newDpad & 2) { inputMapping_setStatePress(IADF_CLEATS_TOGGLE); }
			if (newDpad) { s_automapCombo = true; }
		}
		else if (s_automapHeld && !s_automapCombo)
		{
			setButtonDown(CONTROLLER_BUTTON_BACK);
		}
		s_automapHeld = automap;

		for (s32 d = 0; d < 4; d++)
		{
			if ((dpad & (1 << d)) && !automap) { setButtonDown(c_dpadButtons[d]); }
			else { setButtonUp(c_dpadButtons[d]); }
		}

		// L3: always run, on or off.
		if (buttons[MISTER_JOY_L3] && !s_lastButtons[MISTER_JOY_L3])
		{
			TFE_Settings_Game* game = TFE_Settings::getGameSettings();
			game->df_autorun = !game->df_autorun;
			TFE_DarkForces::hud_sendTextMessage(game->df_autorun ? "Always run on" : "Always run off", 1, false);
		}
	}

	// Where the menus see the mouse for a cursor at (x, y) in pixels of the
	// frame: the escape menu scales it to the frame, the others to 4:3 (menu.cpp).
	static void cursorToMouse(s32* mx, s32* my, bool escapeMenu)
	{
		DisplayInfo display;
		TFE_RenderBackend::getDisplayInfo(&display);
		u32 width, height;
		vfb_getResolution(&width, &height);
		if (!height || !display.height) { *mx = 0; *my = 0; return; }
		const f32 scale = f32(display.height) / f32(height);
		*mx = s32((escapeMenu ? s_cursorX : s_cursorX * 10.0f / 12.0f) * scale + 0.5f);
		*my = s32(s_cursorY * scale + 0.5f);
	}

	static void updateMenus(s32 ui, const u8* buttons, u8 dpad, const s32* axes)
	{
		u32 width, height;
		vfb_getResolution(&width, &height);

		// The buttons the d-pad moves the cursor between, if the menu has them.
		Vec2i centers[MAX_BUTTONS];
		s32 count = 0, start = 0;
		JBool arrows = JTRUE;
		const bool escapeMenu = ui == UI_GAME_MENU && TFE_DarkForces::escapeMenu_isOpen();
		if (escapeMenu)
		{
			count = TFE_DarkForces::escapeMenu_misterButtons(centers, &start);
			arrows = JFALSE;
		}
		else if (ui == UI_MENU)
		{
			count = TFE_DarkForces::agentMenu_misterButtons(centers, &start, &arrows);
		}
		const s32 buttonState = count ? (escapeMenu ? 100 : 200) + count : -1;
		if (count && (buttonState != s_lastButtonState || centers[0].x != s_lastFirstButton.x || centers[0].z != s_lastFirstButton.z))
		{
			// A menu or a question came up: the cursor goes to its first choice.
			s_cursorX = f32(centers[start].x);
			s_cursorY = f32(centers[start].z);
			s_cursorMoved = false;
		}
		if (buttonState != s_lastButtonState) { s_cursorMoved = false; }
		s_lastButtonState = buttonState;
		if (count) { s_lastFirstButton = centers[0]; }

		// The sticks move the cursor, as fast on the screen in every mode.
		s_cursorX += (stickValue(axes[0]) + stickValue(axes[2])) * 5.0f * f32(width) / 320.0f;
		s_cursorY += (stickValue(axes[1]) + stickValue(axes[3])) * 5.0f * f32(height) / 200.0f;
		if (stickValue(axes[0]) + stickValue(axes[2]) != 0.0f || stickValue(axes[1]) + stickValue(axes[3]) != 0.0f) { s_cursorMoved = true; }

		// The d-pad: arrow keys, or from button to button.
		for (s32 d = 0; d < 4; d++)
		{
			const bool held = (dpad & (1 << d)) != 0;
			bool step = false;
			if (!held) { s_repeatCount[d] = 0; }
			else
			{
				step = s_repeatCount[d] == 0 || (s_repeatCount[d] >= REPEAT_DELAY && (s_repeatCount[d] - REPEAT_DELAY) % REPEAT_RATE == 0);
				s_repeatCount[d]++;
			}

			if (arrows)
			{
				const bool wasHeld = s_keyHeld[PK_UP + d];
				setPadKey(PK_UP + d, held);
				if (held && wasHeld && step)
				{
					setKeyDown(c_padKeys[PK_UP + d], true);
					setBufferedKey(c_padKeys[PK_UP + d]);
				}
			}
			else
			{
				setPadKey(PK_UP + d, false);
				if (step && count)
				{
					// The nearest button that way.
					const f32 dirX = d == 2 ? -1.0f : (d == 3 ? 1.0f : 0.0f);
					const f32 dirY = d == 0 ? -1.0f : (d == 1 ? 1.0f : 0.0f);
					s32 best = -1;
					f32 bestScore = 0.0f;
					for (s32 i = 0; i < count; i++)
					{
						const f32 dx = f32(centers[i].x) - s_cursorX, dy = f32(centers[i].z) - s_cursorY;
						const f32 along = dx * dirX + dy * dirY;
						if (along < 2.0f) { continue; }
						const f32 score = along + 2.0f * fabsf(dx * dirY - dy * dirX);
						if (best < 0 || score < bestScore) { best = i; bestScore = score; }
					}
					if (best >= 0)
					{
						s_cursorX = f32(centers[best].x);
						s_cursorY = f32(centers[best].z);
					}
				}
			}
		}
		if (s_cursorX < 0.0f) { s_cursorX = 0.0f; }
		if (s_cursorY < 0.0f) { s_cursorY = 0.0f; }
		if (s_cursorX > f32(width - 1)) { s_cursorX = f32(width - 1); }
		if (s_cursorY > f32(height - 1)) { s_cursorY = f32(height - 1); }

		const u32 okMask = MISTER_JOY_OK_MASK, backMask = MISTER_JOY_BACK_MASK;
		bool ok = false, back = false;
		for (s32 b = 0; b < 32; b++)
		{
			if (buttons[b] && (okMask & (1u << b))) { ok = true; }
			if (buttons[b] && (backMask & (1u << b))) { back = true; }
		}
		const bool start_ = buttons[MISTER_JOY_MENU] != 0;
		if (ui == UI_CUTSCENE)
		{
			// Menu OK the next scene, Menu Back and Start to the end.
			setMouseButton(false);
			setPadKey(PK_SPACE, ok);
			setPadKey(PK_ESCAPE, back);
			setPadKey(PK_RETURN, start_);
		}
		else
		{
			// a screen without buttons to walk (count 0) and a cursor nobody moved: Menu OK is Enter, not a click
			static bool okIsEnter = false;
			if (!ok) { okIsEnter = false; }
			else if (!s_okWasDown) { okIsEnter = !count && !s_cursorMoved && ui != UI_GAME_MENU; }
			s_okWasDown = ok;
			setPadKey(PK_SPACE, false);
			setMouseButton(ok && !okIsEnter);
			setPadKey(PK_ESCAPE, back || (start_ && ui == UI_GAME_MENU));
			setPadKey(PK_RETURN, (start_ && ui != UI_GAME_MENU) || (ok && okIsEnter));
		}
	}

	void updateInput()
	{
		if (!active()) { return; }
		updateOsd();
		if (!s_joystick) { return; }

		u8 buttons[32] = { 0 };
		const s32 buttonCount = SDL_JoystickNumButtons(s_joystick);
		for (s32 b = 0; b < 32 && b < buttonCount; b++) { buttons[b] = SDL_JoystickGetButton(s_joystick, b); }
		s32 axes[6] = { 0 };
		const s32 axisCount = SDL_JoystickNumAxes(s_joystick);
		for (s32 a = 0; a < 6 && a < axisCount; a++) { axes[a] = SDL_JoystickGetAxis(s_joystick, a); }
		u8 dpad = readDpad(axes[0], axes[1]);
#ifdef MISTER_PINEDRA // MISTER-PINEDRA pad
		// Pinedra: the runtime's SDL gamepad has Pinedra's button order (A, B, X, Y, L, R...) and no Menu OK / Back
		// buttons, so A fired instead of confirming and the menus' OK was L2. The pad is read from the hybrid
		// library's bridge instead: the core's eight buttons in this game's order (MISTER_HYBRID_JN), Menu OK and
		// Back as the MiSTer menu has them (A and B without a mapping), the sticks, L2 / R2, L3 / R3. 2026-12-15
		{
			mh_input in;
			MH_ReadInput(&in);
			const u32 j = in.joystick[0];
			int ok = 0, back = 0, l2 = 0, r2 = 0, l3 = 0, r3 = 0, rx = in.analog_rx[0], ry = in.analog_ry[0];
			memset(buttons, 0, sizeof(buttons));
			for (s32 b = 0; b < 8; b++) { buttons[b] = (j & MH_JOY_BUTTON(b)) ? 1 : 0; }
			MH_MenuButtonsPressed(in.osd_status, j, &ok, &back);
			MH_ReadTriggerButtons(&l2, &r2);
			MH_ReadStickButtons(&l3, &r3);
			if (!rx && !ry) { MH_ReadRightStick(&rx, &ry); }
			buttons[MISTER_JOY_MENU_OK] = ok ? 1 : 0;
			buttons[MISTER_JOY_MENU_BACK] = back ? 1 : 0;
			buttons[MISTER_JOY_L3] = l3 ? 1 : 0;
			buttons[MISTER_JOY_R3] = r3 ? 1 : 0;
			axes[0] = s32(in.analog_lx[0]) * 258;
			axes[1] = s32(in.analog_ly[0]) * 258;
			axes[2] = s32(s8(rx)) * 258;
			axes[3] = s32(s8(ry)) * 258;
			axes[4] = l2 ? 32767 : 0;
			axes[5] = r2 ? 32767 : 0;
			const u32 stick = MH_StickDpad(in.analog_lx[0], in.analog_ly[0]);
			const u32 held = j & ~stick;
			dpad = ((held & MH_JOY_UP) ? 1 : 0) | ((held & MH_JOY_DOWN) ? 2 : 0) | ((held & MH_JOY_LEFT) ? 4 : 0) | ((held & MH_JOY_RIGHT) ? 8 : 0);
		}
#endif

		const s32 ui = TFE_DarkForces::mister_uiState();
		if (ui != s_lastUi)
		{
			// Into play, a menu, a cutscene: what is held now acts once it is
			// let go and pressed again (Start opens the escape menu and would
			// close it again).
			releaseAll();
			s_cursorMoved = false;
			s_lastUi = ui;
			s_playMode = ui == UI_PLAY;
			for (s32 b = 0; b < 32; b++) { s_blocked[b] = buttons[b] != 0; }
			s_dpadBlocked = dpad;
		}
		for (s32 b = 0; b < 32; b++)
		{
			if (!buttons[b]) { s_blocked[b] = false; }
			else if (s_blocked[b]) { buttons[b] = 0; }
		}
		s_dpadBlocked &= dpad;
		dpad &= ~s_dpadBlocked;

		if (s_playMode) { updatePlay(buttons, dpad, axes); }
		else { updateMenus(ui, buttons, dpad, axes); }
		memcpy(s_lastButtons, buttons, sizeof(buttons));
		s_lastDpad = dpad;
	}

	void menuCursor(s32 dx, s32 dy, s32* mouseX, s32* mouseY)
	{
		if (!s_joystick || s_playMode) { return; }
		// A mouse moves the same cursor.
		DisplayInfo display;
		TFE_RenderBackend::getDisplayInfo(&display);
		u32 width, height;
		vfb_getResolution(&width, &height);
		if (display.height)
		{
			s_cursorX += f32(dx) * f32(height) / f32(display.height);
			s_cursorY += f32(dy) * f32(height) / f32(display.height);
		}
		const bool escapeMenu = TFE_DarkForces::mister_uiState() == UI_GAME_MENU && TFE_DarkForces::escapeMenu_isOpen();
		cursorToMouse(mouseX, mouseY, escapeMenu);
	}
}

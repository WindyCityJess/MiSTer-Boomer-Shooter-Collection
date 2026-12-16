#!/usr/bin/env python3
"""Unreal Tournament on Pinedra (games/UnrealTournament/PINEDRA.md): the pad through the hybrid library's Pinedra
bridge, L4/R4 (previous / next weapon), rumble watched from the player's state, R3 Center View (the house layout).
Edits SurrealEngine/MiSTer/MisterGamepad.cpp in place; idempotent (each edit checks its marker).
WindyCityJess, 2026-12-13; written with the assistance of AI."""
import pathlib, sys

p = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "surrealengine/SurrealEngine/MiSTer/MisterGamepad.cpp")
t = p.read_text()
bad = 0


def rep(marker, old, new):
    global t, bad
    if marker in t:
        return
    if t.count(old) != 1:
        print(f"MISSING ({t.count(old)}x): {old[:70]!r}")
        bad += 1
        return
    t = t.replace(old, new)
    print("ok:", marker)


rep("#include <mister_hybrid.h>", "#include <SDL2/SDL.h>\n",
    "#include <SDL2/SDL.h>\n#ifdef MISTER_PINEDRA\n#include <mister_hybrid.h>\n#endif\n")

rep("l4Key = IK_Joy15",
    "\tconst EInputKey walkKey = IK_Joy9, r3Key = IK_Joy10;",
    "\tconst EInputKey walkKey = IK_Joy9, r3Key = IK_Joy10;\n"
    "\t// L4 and R4, the back buttons of an 8BitDo pad (read from Linux by the hybrid library: MH_ReadPaddles): UT has no\n"
    "\t// saved games, so they take the weapons, previous and next (WindyCityJess, 2026-12-13)\n"
    "\tconst EInputKey l4Key = IK_Joy15, r4Key = IK_Joy16;\n"
    "\tbool l4Down, r4Down;")

rep("bool l4 = false, r4 = false;",
    "\t\tbool l3 = false, r3 = false;\n\t\tbool hat[4] = {}; // up, down, left, right",
    "\t\tbool l3 = false, r3 = false;\n\t\tbool l4 = false, r4 = false;\n\t\tbool hat[4] = {}; // up, down, left, right")

rep("SetKey(engine, l4Down, pad.l4, l4Key);",
    "\t\tSetKey(engine, r3Down, pad.r3, r3Key);\n\n\t\t// L3: running",
    "\t\tSetKey(engine, r3Down, pad.r3, r3Key);\n"
    "\t\tSetKey(engine, l4Down, pad.l4, l4Key);\n"
    "\t\tSetKey(engine, r4Down, pad.r4, r4Key);\n\n\t\t// L3: running")

RUMBLE = r'''#ifdef MISTER_PINEDRA
	// Rumble (the Pinedra build, through the hybrid library's MH_Rumble on its bridge; the OSD's Rumble line scales
	// it): UT's scripts have no rumble of their own, so the player's state is watched every frame. A shot (the
	// weapon's ammo went down) a short pulse, stronger for a bigger step; damage (health went down) a heavy one,
	// longer and stronger with the damage. The motors are told again while a pulse lasts and stopped after it
	// (MH_Rumble wants a call every second or two).
	int rumbleStrong, rumbleWeak;
	uint32_t rumbleUntil;
	bool rumbleOn;
	float lastHealth = -1.0f, lastAmmo = -1.0f;
	UObject* lastWeapon = nullptr;
	bool rumbleLog = std::getenv("MISTER_HYBRID_RUMBLELOG") != nullptr;

	void RumblePulse(int strong, int weak, uint32_t ms)
	{
		uint32_t now = SDL_GetTicks();
		if (rumbleOn && (int32_t)(rumbleUntil - now) > 0)
		{
			strong = std::max(strong, rumbleStrong);
			weak = std::max(weak, rumbleWeak);
			ms = std::max(ms, rumbleUntil - now);
		}
		rumbleStrong = strong;
		rumbleWeak = weak;
		rumbleUntil = now + ms;
		rumbleOn = true;
		int any = MH_Rumble(strong, weak);
		if (rumbleLog)
			std::fprintf(stderr, "mister: rumble %d/%d for %u ms: %s\n", strong, weak, ms, any ? "a pad with rumble" : "no pad with rumble");
	}

	void RumbleTick(Engine* engine)
	{
		UPlayerPawn* player = engine->viewport ? engine->viewport->Actor() : nullptr;
		if (player)
		{
			float health = Num(player, "Health");
			UObject* weapon = player->Weapon();
			float ammo = Num(Obj(weapon, "AmmoType"), "AmmoAmount");
			if (lastHealth > 0.0f && health < lastHealth)
			{
				float damage = lastHealth - health;
				int strength = std::min(255, 120 + (int)(damage * 3.0f));
				RumblePulse(strength, strength, std::min(600u, 150u + (uint32_t)(damage * 6.0f)));
			}
			if (weapon && weapon == lastWeapon && lastAmmo >= 0.0f && ammo < lastAmmo)
			{
				bool big = lastAmmo - ammo >= 2.0f;
				RumblePulse(big ? 200 : 110, big ? 140 : 70, big ? 140 : 70);
			}
			lastHealth = health;
			lastAmmo = ammo;
			lastWeapon = weapon;
		}
		if (rumbleOn)
		{
			if ((int32_t)(rumbleUntil - SDL_GetTicks()) > 0)
				MH_Rumble(rumbleStrong, rumbleWeak);
			else
			{
				MH_Rumble(0, 0);
				rumbleOn = false;
			}
		}
	}
#endif

	void GamePoll(Engine* engine, const PadState& pad)
	{
#ifdef MISTER_PINEDRA
		RumbleTick(engine);
#endif'''
rep("void RumbleTick(Engine* engine)",
    "\tvoid GamePoll(Engine* engine, const PadState& pad)\n\t{", RUMBLE)

rep("l4Down = pad.l4;",
    "\t\t\tr3Down = pad.r3;\n\t\t\tl3Was = pad.l3;",
    "\t\t\tr3Down = pad.r3;\n\t\t\tl4Down = pad.l4;\n\t\t\tr4Down = pad.r4;\n\t\t\tl3Was = pad.l3;")

OLD_POLL = '''		if (!joystick)
		{
			if (SDL_NumJoysticks() < 1)
				return;
			joystick = SDL_JoystickOpen(0);
			if (!joystick)
				return;
		}'''
NEW_POLL = r'''#ifdef MISTER_PINEDRA
		// The Pinedra GPU core: the pad from the hybrid library's input words (its Pinedra bridge), in Pinedra
		// Collection's J order: A, B, X, Y, L, R, Select, Start, L2, R2, L3, R3; either player's pad (Main_MiSTer
		// makes a pad player 2 or later when another came first; MISTER_HYBRID_PND_ANYPAD folds in 3 to 6). The
		// triggers, the stick clicks, L4/R4 and a right stick Main does not pass on are read from Linux.
		static int mhOpen = -1;
		if (mhOpen < 0)
			mhOpen = MH_Open();
		if (mhOpen)
		{
			mh_input in;
			MH_ReadInput(&in);
			uint32_t joy = in.joystick[0] | in.joystick[1];
			auto b = [joy](int n) { return (joy & MH_JOY_BUTTON(n)) != 0; };
			// the slots by name: R, L, B, A, X, Y, Select, Start
			static const int pndIndex[NumButtons] = { 5, 4, 1, 0, 2, 3, 6, 7 };
			for (int i = 0; i < NumButtons; i++)
				pad.button[i] = b(pndIndex[i]);
			pad.menuOK = b(0);
			pad.menuBack = b(1);
			int l3 = 0, r3 = 0, l4 = 0, r4 = 0, lt = 0, rt = 0;
			MH_ReadStickButtons(&l3, &r3);
			pad.l3 = b(10) || l3;
			pad.r3 = b(11) || r3;
			MH_ReadPaddles(&l4, &r4);
			pad.l4 = l4 != 0;
			pad.r4 = r4 != 0;
			pad.hat[0] = (joy & MH_JOY_UP) != 0;
			pad.hat[1] = (joy & MH_JOY_DOWN) != 0;
			pad.hat[2] = (joy & MH_JOY_LEFT) != 0;
			pad.hat[3] = (joy & MH_JOY_RIGHT) != 0;
			auto further = [](int a, int c) { return std::abs(c) > std::abs(a) ? c : a; };
			int lx = further(in.analog_lx[0], in.analog_lx[1]), ly = further(in.analog_ly[0], in.analog_ly[1]);
			int rx = further(in.analog_rx[0], in.analog_rx[1]), ry = further(in.analog_ry[0], in.analog_ry[1]);
			if (!rx && !ry)
			{
				int x, y;
				if (MH_ReadRightStick(&x, &y))
					rx = x, ry = y;
			}
			auto axis = [](int v) { return v >= 127 ? 32767 : v * 256; };
			pad.axis[AxisLeftX] = axis(lx);
			pad.axis[AxisLeftY] = axis(ly);
			pad.axis[AxisRightX] = axis(rx);
			pad.axis[AxisRightY] = axis(ry);
			if (!MH_ReadTriggers(&lt, &rt))
				lt = rt = 0;
			if (b(8)) lt = 255;
			if (b(9)) rt = 255;
			pad.axis[AxisL2] = lt * 32767 / 255;
			pad.axis[AxisR2] = rt * 32767 / 255;
			if (padLog)
			{
				static uint32_t joyWas;
				static int extraWas;
				int extra = (int)pad.l3 | (int)pad.r3 << 1 | (int)pad.l4 << 2 | (int)pad.r4 << 3 | (lt > 128) << 4 | (rt > 128) << 5;
				if (joy != joyWas || extra != extraWas)
					std::fprintf(stderr, "padraw: pinedra 0x%08x L3 %d R3 %d L4 %d R4 %d L2 %d R2 %d\n", joy, (int)pad.l3, (int)pad.r3, (int)pad.l4, (int)pad.r4, lt, rt);
				joyWas = joy;
				extraWas = extra;
			}
		}
		else
#endif
		{
		if (!joystick)
		{
			if (SDL_NumJoysticks() < 1)
				return;
			joystick = SDL_JoystickOpen(0);
			if (!joystick)
				return;
		}'''
rep("static int mhOpen = -1;", OLD_POLL, NEW_POLL)

rep("// the Pinedra reader's block closed",
    "\t\tfor (int i = 0; i < 6; i++)\n\t\t\tpad.axis[i] = i < numAxes ? (int)SDL_JoystickGetAxis(joystick, i) : 0;\n\t}",
    "\t\tfor (int i = 0; i < 6; i++)\n\t\t\tpad.axis[i] = i < numAxes ? (int)SDL_JoystickGetAxis(joystick, i) : 0;\n\t\t} // the Pinedra reader's block closed\n\t}")

rep('keybindings["Joy10"] = "CenterView";',
    '\tkeybindings["Joy10"] = "PrevWeapon";                       // R3',
    '\tkeybindings["Joy10"] = "CenterView";                       // R3: the view level (the house layout, 2026-12-13; was PrevWeapon)')

rep('keybindings["Joy15"]',
    '\tkeybindings["Joy14"] = "Axis aStrafe Speed=+300.0";',
    '\tkeybindings["Joy14"] = "Axis aStrafe Speed=+300.0";\n'
    '\tkeybindings["Joy15"] = "PrevWeapon";                       // L4 (UT has no saved games for a quick save / load)\n'
    '\tkeybindings["Joy16"] = "NextWeapon";                       // R4')

# QOL.txt, L. / R. Stick Sensitivity in the OSD (2026-12-16): the lines' fields (status 28:26 and 31:29: 100, 125, 150,
# 200, 300, 25, 50, 75 %; pinedra_run.sh sends the Pinedra core's lines there) scale the sticks before they become axes
rep("OSD stick sensitivity",
    "\t\t\tauto axis = [](int v) { return v >= 127 ? 32767 : v * 256; };\n",
    "\t\t\t{\t// OSD stick sensitivity: the left stick reaches full speed sooner or later, the right stick's rate scales\n"
    "\t\t\t\tstatic const int pct[8] = { 100, 125, 150, 200, 300, 25, 50, 75 };\n"
    "\t\t\t\tconst int l = pct[(in.osd_status >> 26) & 7], r = pct[(in.osd_status >> 29) & 7];\n"
    "\t\t\t\tauto scale = [](int v, int p) { v = v * p / 100; return v > 127 ? 127 : v < -127 ? -127 : v; };\n"
    "\t\t\t\tlx = scale(lx, l); ly = scale(ly, l); rx = scale(rx, r); ry = scale(ry, r);\n"
    "\t\t\t}\n"
    "\t\t\tauto axis = [](int v) { return v >= 127 ? 32767 : v * 256; };\n")

p.write_bytes(t.replace("\r\n", "\n").encode())
sys.exit(1 if bad else 0)

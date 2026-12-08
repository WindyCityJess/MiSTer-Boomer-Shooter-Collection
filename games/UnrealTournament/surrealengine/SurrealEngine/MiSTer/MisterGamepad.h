#pragma once

// The MiSTer's gamepad (MiSTer hybrid core): joystick 1 as SDL's "mister"
// driver presents it, whatever the pad is, since Main_MiSTer has already
// mapped it to the core's button list ("J1" in core/SurrealEngine.sv):
//   buttons 0..7: the core's eight (by default R, L, B, A, X, Y, Select,
//                 Start: the "jn" list); 28 / 29: the MiSTer menu's OK /
//                 Back; 30 / 31: L3 / R3
//   hat 0: the d-pad; axes 0..3: the two sticks; axes 4 / 5: L2 / R2
// In play (as the collection's other shooters, 2026-12-07): R and R2 Fire,
// B and L2 Alt Fire, A Jump, L Duck, Y Next Weapon, X Use Item, Select
// Scores, Start the menu, L3 walk / run, R3 Prev Weapon, d-pad walk and
// strafe. The MiSTer menu's OK / Back do nothing in play, only in the menus.

#include <map>
#include <string>

class Engine;

class MisterGamepad
{
public:
	// The engine's bindings for the pad's buttons and sticks (Engine::keybindings)
	static void SetBindings(std::map<std::string, std::string>& keybindings);
	// Once a frame, after the window's events: what changed goes to the engine
	static void Poll(Engine* engine);
};

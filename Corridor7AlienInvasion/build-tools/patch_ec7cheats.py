"""EC7Wolf (Corridor 7 on ECWolf) for the MiSTer: the ECWolf core's OSD Cheats page (2026-11-25, Jess: "wire
them into the core's own OSD cheat entries"). Runs after the other patch_ec7*.py; idempotent.

The core's page (core/ECWolf.sv): God Mode (status bit 35), T56 "Give Weapons/Ammo/Keys", T57 "Next Level".
Danik's ecwolf has the block in wl_debug.cpp (MiSTerCheats) and the two readers in src/mister/mister.cpp;
EC7Wolf's trimmed mister.cpp lacked them. Here: God Mode -> godmode; Give Weapons/Ammo/Keys -> every weapon
with ammo (GiveAllWeaponsAndAmmo) and Corridor 7's two keys (GiveCorridor7Cheat); Next Level -> the level is
completed. Once a frame from CheckDebugKeys(), not with a faded screen or in a demo.
usage: patch_ec7cheats.py <EC7Wolf tree>"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel); s = open(p, encoding='utf-8', errors='replace', newline='').read(); crlf = '\r\n' in s
    if crlf: s = s.replace('\r\n', '\n')
    n = 0
    for old, new in pairs:
        if new in s: continue
        assert s.count(old) == 1, (rel, old[:60], s.count(old))
        s = s.replace(old, new); n += 1
    if n:
        if crlf: s = s.replace('\n', '\r\n')
        open(p, 'w', encoding='utf-8', newline='').write(s)
    print(rel, 'patched' if n else 'already')

edit('src/mister/mister.h', [
    ('int MiSTer_ExitCode();\n\n#endif\n',
     'int MiSTer_ExitCode();\n\n'
     '// The OSD\'s Cheats page (core/ECWolf.sv): God Mode (bit 35), and the triggers "Give Weapons/Ammo/Keys" (T56) and\n'
     '// "Next Level" (T57), bits of MiSTer_CheatTriggers() set once each time the player selects them\n'
     'int MiSTer_GodMode();\n'
     'enum { MISTER_CHEAT_GIVEALL = 1, MISTER_CHEAT_NEXTLEVEL = 2 };\n'
     'int MiSTer_CheatTriggers();\n\n#endif\n'),
])
edit('src/mister/mister.cpp', [
    ('int MiSTer_ExitCode()\n{',
     'int MiSTer_GodMode()\n{\n\treturn MH_OSD_GAME_BITS(MH_OSDStatus(), 35, 1);\n}\n\n'
     'int MiSTer_CheatTriggers()\n{\n\treturn MH_OSDTriggers();\n}\n\n'
     'int MiSTer_ExitCode()\n{'),
])
CHEATS = r'''
#ifdef MISTER_HYBRID
#include "mister/mister.h"
// The Cheats page of the core's OSD (core/ECWolf.sv), as Danik's ecwolf has it: God Mode is followed when it
// changes (the game's own cheat keys can still switch it between), the triggers do their thing once each time.
static void MiSTerCheats()
{
	static int lastGodMode = -1;
	const int god = MiSTer_GodMode();
	if(god != lastGodMode)
	{
		lastGodMode = god;
		godmode = god;
		printf("mister: god mode %s\n", god ? "on" : "off");
	}

	const int triggers = MiSTer_CheatTriggers();
	if(triggers & MISTER_CHEAT_GIVEALL)
	{
		player_t &player = players[ConsolePlayer];
		GiveAllWeaponsAndAmmo(player);
		GiveCorridor7Cheat(player);
		StatusBar->DrawStatusBar();
		printf("mister: weapons, ammo and keys given\n");
	}
	if(triggers & MISTER_CHEAT_NEXTLEVEL)
	{
		playstate = ex_completed;
		printf("mister: next level\n");
	}
}
#endif

void CheckDebugKeys()
{
	static bool DebugOk = false;
	static bool corridor7CheatHeld = false;
	if (screenfaded || demoplayback) // don't do anything with a faded screen
		return;
#ifdef MISTER_HYBRID
	MiSTerCheats();
#endif
'''
edit('src/wl_debug.cpp', [
    ('void CheckDebugKeys()\n{\n\tstatic bool DebugOk = false;\n\tstatic bool corridor7CheatHeld = false;\n'
     '\tif (screenfaded || demoplayback) // don\'t do anything with a faded screen\n\t\treturn;\n', CHEATS),
])

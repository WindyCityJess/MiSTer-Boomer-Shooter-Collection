"""OpenDUNE on the MiSTer, third patch (2026-11-25, Jess: "wire all of these into the built in MiSTer FPGA OSD
Cheat Menu, not a custom interface"). Runs after patch_opendune_perf.py; idempotent.

The ECWolf core's OSD page "Cheats" has three entries, fixed in the core (ECWolf.sv): God Mode (status bit 35,
on/off), T56 "Give Weapons/Ammo/Keys" and T57 "Next Level" (triggers, once per selection; MH_OSDTriggers()). The
OSD settings are per game, so Dune II's choices are its own. Dune II gets:
  God Mode                 the player's units and structures take no damage (Unit_Damage / Structure_Damage)
  Give Weapons/Ammo/Keys   5000 credits (to 65000), and the no-silo floor raised to them so the silo cap does not
                           take them away ("INSUFFICIENT SPICE STORAGE")
  Next Level               the mission is won (s_debugForceWin, OpenDUNE's own debug flag)
The game's status line says what happened (GUI_DisplayText). The ini switches debug_game / debug_scenario /
debug_skip_dialogs / dune2_enhanced stay in opendune.ini: the core has no further OSD entries for them.
usage: patch_opendune_cheats.py <OpenDUNE tree>"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, 'src', rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
    for old, new in pairs:
        if new in s: continue
        assert s.count(old) == 1, (rel, old[:70], s.count(old))
        s = s.replace(old, new); n += 1
    if n: open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched' if n else 'already')

TICK = r'''
/* MiSTer (patch_opendune_cheats.py): the ECWolf core's OSD Cheats page. God Mode (bit 35): the player's units and
 * structures take no damage. T56 "Give Weapons/Ammo/Keys": 5000 credits. T57 "Next Level": the mission is won. */
bool g_mh_god = false;
bool g_mh_nofog = false;   /* bit 37: the fog of war lifted (map.c, gui/viewport.c) */
static void MiSTer_CheatsTick(void)
{
	uint64_t s = MH_OSDStatus();
	bool god = ((s >> 35) & 1) != 0;
	bool ctrl = ((s >> 36) & 1) != 0;    /* bits 36 and 37: entries the ECWolf core does not have yet (always 0 with it);
	                                        the lines for a core build are in Corridor7AlienInvasion\build-tools\ECWolf.sv.cheats */
	bool nofog = ((s >> 37) & 1) != 0;
	int trig = MH_OSDTriggers();

	if (god != g_mh_god) {
		g_mh_god = god;
		GUI_DisplayText(god ? "GOD MODE ON" : "GOD MODE OFF", 2);
	}
	if (ctrl != g_debugGame) {
		g_debugGame = ctrl;      /* opendune.ini's debug_game at run time: the enemy's units can be selected and ordered */
		GUI_DisplayText(ctrl ? "CONTROL OF ENEMY UNITS ON" : "CONTROL OF ENEMY UNITS OFF", 2);
	}
	if (nofog != g_mh_nofog) {
		g_mh_nofog = nofog;
		GUI_DisplayText(nofog ? "FOG OFF" : "FOG ON", 2);
	}
	if ((trig & 1) != 0 && g_playerHouse != NULL) {
		uint32 c = (uint32)g_playerHouse->credits + 5000;
		if (c > 65000) c = 65000;
		g_playerHouse->credits = (uint16)c;
		if (g_playerCreditsNoSilo < g_playerHouse->credits) g_playerCreditsNoSilo = g_playerHouse->credits;
		GUI_DisplayText("5000 CREDITS", 2);
	}
	if ((trig & 2) != 0) {
		s_debugForceWin = true;
		GUI_DisplayText("MISSION WON", 2);
	}
}

/**
 * Main game loop.
 */
static void GameLoop_Main(void)
{'''
edit('opendune.c', [
    ('#include "video/video.h"\n', '#include "video/video.h"\n#include <mister_hybrid.h>   /* MiSTer: hybrid/hps/mister_hybrid.h, copied into include/ by opendune_build.sh */\n'),
    ('\n/**\n * Main game loop.\n */\nstatic void GameLoop_Main(void)\n{', TICK),
    ('\t\t\tGUI_DrawCredits(g_playerHouseID, 0);\n\n\t\t\tGameLoop_Team();\n',
     '\t\t\tGUI_DrawCredits(g_playerHouseID, 0);\n\n\t\t\tMiSTer_CheatsTick();\n\t\t\tGameLoop_Team();\n'),
])
edit('unit.c', [
    ('\tif (!ui->flags.isNormalUnit && unit->o.type != UNIT_SANDWORM) return false;\n\n\tif (unit->o.hitpoints != 0) alive = true;\n',
     '\tif (!ui->flags.isNormalUnit && unit->o.type != UNIT_SANDWORM) return false;\n'
     '\t{ extern bool g_mh_god; if (g_mh_god && unit->o.houseID == g_playerHouseID) return false; }   /* MiSTer: the OSD\'s God Mode */\n\n'
     '\tif (unit->o.hitpoints != 0) alive = true;\n'),
])
# the fog lifted (bit 37): the places that treat every tile as unveiled under debug_scenario, without the frozen game
edit('map.c', [
    ('#include "map.h"\n', '#include "map.h"\nextern bool g_mh_nofog;   /* MiSTer: the OSD\'s fog switch (opendune.c) */\n'),
    ('\tif ((packed != 0xFFFF && g_map[packed].overlayTileID != g_veiledTileID) || g_debugScenario) {\n',
     '\tif ((packed != 0xFFFF && g_map[packed].overlayTileID != g_veiledTileID) || g_debugScenario || g_mh_nofog) {\n'),
    ('\tif (g_debugScenario) return true;\n\n\tt = &g_map[position];\n',
     '\tif (g_debugScenario || g_mh_nofog) return true;   /* MiSTer: the OSD\'s fog switch */\n\n\tt = &g_map[position];\n'),
])
edit('gui/viewport.c', [
    ('\t\t\t\tif (!g_debugScenario && g_veiledTileID == t->overlayTileID) {\n',
     '\t\t\t\textern bool g_mh_nofog;   /* MiSTer: the OSD\'s fog switch */\n\t\t\t\tif (!g_debugScenario && !g_mh_nofog && g_veiledTileID == t->overlayTileID) {\n'),
    ('\t\t\t\tif (t->overlayTileID != 0 && !g_debugScenario) {\n',
     '\t\t\t\tif (t->overlayTileID != 0 && !g_debugScenario && !g_mh_nofog) {\n'),
    ('\t\tif (!g_map[Tile_PackTile(u->o.position)].isUnveiled && !g_debugScenario) continue;\n',
     '\t\t{ extern bool g_mh_nofog; if (!g_map[Tile_PackTile(u->o.position)].isUnveiled && !g_debugScenario && !g_mh_nofog) continue; }\n'),
])
edit('structure.c', [
    ('\tif (s->o.script.variables[0] == 1) return false;\n\n\tsi = &g_table_structureInfo[s->o.type];\n',
     '\tif (s->o.script.variables[0] == 1) return false;\n'
     '\t{ extern bool g_mh_god; if (g_mh_god && s->o.houseID == g_playerHouseID) return false; }   /* MiSTer: the OSD\'s God Mode */\n\n'
     '\tsi = &g_table_structureInfo[s->o.type];\n'),
])

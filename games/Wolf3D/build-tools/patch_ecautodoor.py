"""ECWolf (Wolfenstein 3D, Spear of Destiny and their mission packs) on the MiSTer: walking into a closed door opens
it, as Use would (QOL.txt "Auto-open doors / auto-use keys", one of Jess's priority items, 2026-12-16). In ClipMove,
when the player's move is blocked, the tile the player faces (Cmd_Use's choice of tile) is checked: only a door
trigger (Door_Open, Door_Elevator) the player may use, and only while that door is closed (no thinker on its spot),
so a door already opening is never closed again and switches and secret walls still need Use. A locked door asks
for its key as with Use. WindyCityJess, written with AI assistance, 2026-12-16.
Idempotent. usage: patch_ecautodoor.py <ecwolf tree>"""
import os, sys
p = os.path.join(sys.argv[1], 'src', 'wl_agent.cpp')
TAG = 'patch_ecautodoor.py'
s = open(p, encoding='utf-8', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
if TAG in s:
    print('wl_agent.cpp already'); sys.exit(0)

fn = '''// MiSTer (''' + TAG + '''): walking into a closed door opens it, as Use would
static void AutoOpenDoor (AActor *ob)
{
	if (!ob->player)
		return;
	int checkx, checky;
	MapTrigger::Side direction;
	if (ob->angle < ANGLE_45 || ob->angle > 7*ANGLE_45)
	{
		checkx = ob->tilex + 1; checky = ob->tiley; direction = MapTrigger::West;
	}
	else if (ob->angle < 3*ANGLE_45)
	{
		checkx = ob->tilex; checky = ob->tiley - 1; direction = MapTrigger::South;
	}
	else if (ob->angle < 5*ANGLE_45)
	{
		checkx = ob->tilex - 1; checky = ob->tiley; direction = MapTrigger::East;
	}
	else
	{
		checkx = ob->tilex; checky = ob->tiley + 1; direction = MapTrigger::North;
	}
	if (!map->IsValidTileCoordinate(checkx, checky, 0))
		return;
	MapSpot spot = map->GetSpot(checkx, checky, 0);
	if (!spot || spot->thinker)       // a door that moves (or stays open) is left alone
		return;
	for (unsigned int i = 0; i < spot->triggers.Size(); ++i)
	{
		MapTrigger &trig = spot->triggers[i];
		if (trig.activate[direction] && trig.playerUse
			&& (trig.action == Specials::Door_Open || trig.action == Specials::Door_Elevator))
		{
			map->ActivateTrigger(trig, direction, ob);
			return;
		}
	}
}

void ClipMove (AActor *ob, int32_t xmove, int32_t ymove)
{'''
old = 'void ClipMove (AActor *ob, int32_t xmove, int32_t ymove)\n{'.replace('\n', nl)
assert s.count(old) == 1, s.count(old)
s = s.replace(old, fn.replace('\n', nl))
# after the bump sound's statement (ECWolf: "if (!SD_SoundPlaying())"; EC7Wolf's Corridor 7 has its own condition)
old2 = '\t\tPlaySoundLocActor ("world/hitwall", ob);\n'.replace('\n', nl)
assert s.count(old2) == 1, s.count(old2)
s = s.replace(old2, old2 + ('\tAutoOpenDoor(ob);   // ' + TAG + '\n').replace('\n', nl))
if '#include "lnspec.h"' not in s:
    inc = '#include "wl_agent.h"'
    assert inc in s
    s = s.replace(inc, inc + nl + '#include "lnspec.h"   // ' + TAG, 1)
open(p, 'w', encoding='utf-8', newline='').write(s)
print('wl_agent.cpp patched')

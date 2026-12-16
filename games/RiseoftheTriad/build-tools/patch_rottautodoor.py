"""Rise of the Triad (taradino and rottexpr) on the MiSTer: walking into a closed door opens it, as Use would (QOL.txt
"Auto-open doors / auto-use keys", one of Jess's priority items, 2026-12-16). In PlayerMove, after the movement:
when the local player moves and stands right at the tile it faces (Use's choice of tile), and that tile is a door
(not a push wall, switch or elevator door) that is closed and not locked for the player's keys, OperateDoor opens it.
A locked door stays quiet (no key message every tic: Use still says which key). WindyCityJess, written with AI
assistance, 2026-12-16. Idempotent. usage: patch_rottautodoor.py <rt_playr.c>"""
import re, sys
p = sys.argv[1]
TAG = 'patch_rottautodoor.py'
s = open(p, encoding='latin1', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
if TAG in s:
    print('rt_playr.c already'); sys.exit(0)

fn = '''// MiSTer (''' + TAG + '''): walking into a closed door opens it, as Use would
static void AutoOpenDoor(objtype *ob, playertype *pstate)
{
	int checkx, checky, doorn, near;
	doorobj_t *dptr;

	if (ob != player || (!ob->momentumx && !ob->momentumy))
		return;
	if (ob->angle < FINEANGLES / 8 || ob->angle > 7 * FINEANGLES / 8)
	{ checkx = ob->tilex + 1; checky = ob->tiley; near = (checkx << TILESHIFT) - ob->x; }
	else if (ob->angle < 3 * FINEANGLES / 8)
	{ checkx = ob->tilex; checky = ob->tiley - 1; near = ob->y - ((checky + 1) << TILESHIFT); }
	else if (ob->angle < 5 * FINEANGLES / 8)
	{ checkx = ob->tilex - 1; checky = ob->tiley; near = ob->x - ((checkx + 1) << TILESHIFT); }
	else
	{ checkx = ob->tilex; checky = ob->tiley + 1; near = (checky << TILESHIFT) - ob->y; }
	if (checkx < 0 || checky < 0 || checkx >= MAPSIZE || checky >= MAPSIZE || near > 0x6000)
		return;
	doorn = tilemap[checkx][checky] & ~0x2000;
	if (!(doorn & 0x8000) || (doorn & 0x4000))
		return;                       // not a door
	dptr = doorobjlist[doorn & 0x3ff];
	if (!dptr || dptr->action != dr_closed || dptr->eindex != -1)
		return;                       // moving or open already, or an elevator's
	if (dptr->lock && !(pstate->keys & (1 << (dptr->lock - 1))))
		return;                       // locked: Use tells which key
	OperateDoor(pstate->keys, doorn & 0x3ff, true);
}

'''
m = re.search(r'void PlayerMove ?\( ?objtype ?\* ?ob ?\)', s)
assert m, 'PlayerMove'
s = s[:m.start()] + fn.replace('\n', nl) + s[m.start():]
i = s.index('ActorMovement(ob);', m.start() + len(fn))
j = s.index(nl, i) + len(nl)
indent = s[s.rindex(nl, 0, i) + len(nl):i]
s = s[:j] + indent + 'AutoOpenDoor(ob, pstate);   // ' + TAG + nl + s[j:]
open(p, 'w', encoding='latin1', newline='').write(s)
print('rt_playr.c patched')

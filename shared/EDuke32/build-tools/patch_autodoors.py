"""EDuke32 on the MiSTer: doors open when walked into (QOL.txt "Auto-open doors", one of Jess's priority items, I1).
A player walking forward, not pressing Open, with a door sector right ahead (within 640 units): the door is operated
as Open would operate it, at most once a second. A ceiling, floor or splitting door only when shut (its ceiling and
floor less than 16 units apart); a sliding, swinging or splitting-sliding door (no height to tell shut from open)
only when the player has been held up in front of it for four game tics while pushing forward (12/17 evening: the
first levels of NAM, WWII GI, AWOL, Paintbrawl and Plunder have only those kinds). Left as they were: elevators and
platforms, a door a switch or a key opens (an ACTIVATOR or MASTERSWITCH in it, or the 16384 bit, the same tests as
Open). Every EDuke32 game of the collection shares the binary (Duke Nukem 3D and add-ons, NAM, WWII GI, AWOL, Age of
Evil and the others; Ion Fury has its own build). MISTER_AUTODOORS=0 in a set's eduke32_env.sh turns it off. Each
door opened this way is logged ("mister: door opened by walking into it, sector N (kind K)"). Test switch
MISTER_AUTODOOR_TEST=1: the player put in front of the first door of these kinds, and what the check sees logged.
  sector.cpp  MiSTer_AutoDoor, called from P_CheckSectors after its dead / typing test
By WindyCityJess, written with AI assistance, 2026-12-17. Idempotent.
usage: patch_autodoors.py <eduke32 tree>"""
import os, sys

TAG = 'patch_autodoors.py'
p = os.path.join(sys.argv[1], 'source', 'duke3d', 'src', 'sector.cpp')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
if TAG in s:
    print('sector.cpp already'); sys.exit(0)
nl = '\r\n' if '\r\n' in s else '\n'

func = '''// MiSTer: doors open when walked into (%s)
static void MiSTer_AutoDoor(int playerNum, DukePlayer_t *pPlayer)
{
    static int32_t nextTry[MAXPLAYERS];
    static int off = -1;
    if (off < 0) { const char *v = getenv("MISTER_AUTODOORS"); off = (v && v[0] == '0'); }
    if (off || pPlayer->newowner >= 0 || pPlayer->cursectnum < 0 || playerNum < 0 || playerNum >= MAXPLAYERS)
        return;
    // stuck: walking forward without moving (a sliding or swinging door has no height to tell shut from open, so a
    // door of those kinds is operated only when the player is held up in front of it)
    static vec2_t lastPos[MAXPLAYERS];
    static int stuck[MAXPLAYERS];
    int const moved = klabs(pPlayer->pos.x - lastPos[playerNum].x) + klabs(pPlayer->pos.y - lastPos[playerNum].y);
    lastPos[playerNum].x = pPlayer->pos.x;
    lastPos[playerNum].y = pPlayer->pos.y;
    {   // test switch MISTER_AUTODOOR_TEST=1: once, the player put 300 units in front of the first shut ceiling, floor or splitting door
        // no switch or key opens, facing it (for checking this on the SS1 without a person)
        static int tested = 0;
        const char *t = getenv("MISTER_AUTODOOR_TEST");
        if (!tested && t && t[0] == '1')
        {
            tested = 1;
            for (int sec = 0; sec < numsectors && tested == 1; sec++)
            {
                int const st = sector[sec].lotag & 0xff;
                int const lifting = st == ST_20_CEILING_DOOR || st == ST_21_FLOOR_DOOR || st == ST_22_SPLITTING_DOOR;
                int const sliding = st == ST_9_SLIDING_ST_DOOR || st == ST_23_SWINGING_DOOR || st == ST_25_SLIDING_DOOR ||
                                    st == ST_26_SPLITTING_ST_DOOR;
                if ((!lifting && !sliding) || (sector[sec].lotag & 16384) ||
                    (lifting && sector[sec].floorz - sector[sec].ceilingz > (16 << 8)))
                    continue;
                int blocked = 0;
                for (bssize_t SPRITES_OF_SECT(sec, spriteNum))
                    if (PN(spriteNum) == ACTIVATOR || PN(spriteNum) == MASTERSWITCH) blocked = 1;
                if (blocked) continue;
                for (int w = sector[sec].wallptr; w < sector[sec].wallptr + sector[sec].wallnum && tested == 1; w++)
                {
                    int ns = wall[w].nextsector;
                    if (ns < 0 || sector[ns].floorz - sector[ns].ceilingz < (48 << 8)) continue;
                    int32_t mx = (wall[w].x + wall[wall[w].point2].x) / 2, my = (wall[w].y + wall[wall[w].point2].y) / 2;
                    int32_t dx = wall[wall[w].point2].x - wall[w].x, dy = wall[wall[w].point2].y - wall[w].y;
                    int32_t len = ksqrt(dx * dx + dy * dy);
                    if (len < 64) continue;
                    for (int side = -1; side <= 1 && tested == 1; side += 2)
                    {
                        vec3_t p = { mx + side * (-dy) * 300 / len, my + side * dx * 300 / len, 0 };
                        int16_t ps = ns;
                        updatesector(p.x, p.y, &ps);
                        if (ps != ns) continue;
                        p.z = sector[ns].floorz - PHEIGHT;
                        pPlayer->pos = pPlayer->opos = p;
                        pPlayer->cursectnum = ns;
                        pPlayer->q16ang = pPlayer->oq16ang = fix16_from_int(getangle(mx - p.x, my - p.y));
                        vec3_t sp = { p.x, p.y, p.z + PHEIGHT };
                        setsprite(pPlayer->i, &sp);
                        LOG_F(INFO, "mister: autodoor test: player put in front of door sector %%d, kind %%d (from sector %%d)", sec, st, ns);
                        tested = 2;
                    }
                }
            }
            if (tested == 1) LOG_F(INFO, "mister: autodoor test: no door to test");
        }
    }
    if (TEST_SYNC_KEY(g_player[playerNum].input.bits, SK_OPEN))
        return;
    {   // walking forward: input.fvel / svel are the move's world x / y (P_ProcessInput adds them to vel), so the
        // move is projected on the facing direction
        int const a = fix16_to_int(pPlayer->q16ang) & 2047;
        int64_t ahead = (int64_t) g_player[playerNum].input.fvel * sintable[(a + 512) & 2047]
                      + (int64_t) g_player[playerNum].input.svel * sintable[a];
        static int32_t dbgAt = 0;
        static const int dbg = getenv("MISTER_AUTODOOR_TEST") != NULL;
        if (dbg && (int32_t) totalclock >= dbgAt)
        {   // with the test switch: what the check sees, once a second
            int16_t ds, dw, dsp;
            int32_t dd;
            dbgAt = (int32_t) totalclock + 120;
            neartag(pPlayer->pos.x, pPlayer->pos.y, pPlayer->pos.z, sprite[pPlayer->i].sectnum, a, &ds, &dw, &dsp, &dd,
                    640, 1, our_neartag_blacklist);
            LOG_F(INFO, "mister: autodoor check: fvel %%d svel %%d ang %%d ahead %%lld in sector %%d; near sector %%d wall %%d "
                  "lotag %%d gap %%d", g_player[playerNum].input.fvel, g_player[playerNum].input.svel, a, (long long) ahead,
                  pPlayer->cursectnum, ds, dw, ds >= 0 ? sector[ds].lotag : -1,
                  ds >= 0 ? (sector[ds].floorz - sector[ds].ceilingz) >> 8 : -1);
        }
        if (ahead <= 0)
        {
            stuck[playerNum] = 0;
            return;
        }
        stuck[playerNum] = moved < 16 ? stuck[playerNum] + 1 : 0;
    }
    if ((int32_t) totalclock < nextTry[playerNum])
        return;

    int16_t nearSector, nearWall, nearSprite;
    int32_t nearDist;
    neartag(pPlayer->pos.x, pPlayer->pos.y, pPlayer->pos.z, sprite[pPlayer->i].sectnum, fix16_to_int(pPlayer->q16ang),
            &nearSector, &nearWall, &nearSprite, &nearDist, 640, 1, our_neartag_blacklist);
    if (nearSector < 0 || nearSector == pPlayer->cursectnum || (sector[nearSector].lotag & 16384))
        return;
    int const kind = sector[nearSector].lotag & 0xff;
    switch (kind)
    {
        case ST_20_CEILING_DOOR:
        case ST_21_FLOOR_DOOR:
        case ST_22_SPLITTING_DOOR:
            if (sector[nearSector].floorz - sector[nearSector].ceilingz > (16 << 8))
                return;   // open, or opening
            break;
        case ST_9_SLIDING_ST_DOOR:
        case ST_23_SWINGING_DOOR:
        case ST_25_SLIDING_DOOR:
        case ST_26_SPLITTING_ST_DOOR:
            if (stuck[playerNum] < 4)
                return;   // not held up by it: open, or the player is not pushing against it
            break;
        default:
            return;
    }
    for (bssize_t SPRITES_OF_SECT(nearSector, spriteNum))
        if (PN(spriteNum) == ACTIVATOR || PN(spriteNum) == MASTERSWITCH)
            return;   // a switch or a key opens this one

    nextTry[playerNum] = (int32_t) totalclock + 120;
    stuck[playerNum] = 0;
    LOG_F(INFO, "mister: door opened by walking into it, sector %%d (kind %%d)", nearSector, kind);
    G_OperateSectors(nearSector, pPlayer->i);
}

''' % TAG
anchor = 'void P_CheckSectors(int playerNum)\n'
assert s.count(anchor.replace('\n', nl)) == 1, 'P_CheckSectors'
s = s.replace(anchor.replace('\n', nl), func.replace('\n', nl) + anchor.replace('\n', nl))

call_old = '    if (pPlayer->gm &MODE_TYPE || sprite[pPlayer->i].extra <= 0)\n        return;\n'
assert s.count(call_old.replace('\n', nl)) == 1, 'MODE_TYPE test'
s = s.replace(call_old.replace('\n', nl), (call_old + '\n    MiSTer_AutoDoor(playerNum, pPlayer);   // ' + TAG + '\n').replace('\n', nl))
open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
print('sector.cpp patched')

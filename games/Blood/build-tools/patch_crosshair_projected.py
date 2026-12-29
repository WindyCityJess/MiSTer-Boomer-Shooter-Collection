"""NBlood, Rednukem and PCExhumed on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-04; Jess: "Give
all games a projected crosshair"): the crosshair sits where the player's shot would land, like Crispy Doom's
projected crosshair. Each frame the shot is traced as the game aims it and the point it hits is projected to the
screen with the renderer's arithmetic (the lateral and the depth of the point in the camera's frame, halfxdimen
and xdimenscale); with nothing to show the crosshair stays where it was.
- Redneck Rampage (rr): as EDuke32/build-tools/patch_crosshair_projected.py, the hitscan aimed like
  P_PreFireHitscan (the auto aim, no spread), in player.cpp and screens.cpp.
- Blood: the player's aim vector (pPlayer->aim, the auto aim already in it) through HitScan, in viewDrawScreen
  next to the aim reticle.
- PowerSlave (exhumed): the player's angle and the pitch his bullets get (gun.cpp: (horizon - 92) << 2, bullet.cpp:
  times -512) through hitscan, in DrawView next to the crosshair tile.
Under MISTER_HYBRID. Idempotent. usage: patch_crosshair_projected.py <nblood tree>"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
    nl = '\r\n' if '\r\n' in s else '\n'
    for old, new in pairs:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        # the mark of an applied edit: the first line of the new text that is not in the old one and is not a bare
        # directive or brace
        marker = next((l for l in new.splitlines() if l.strip() and l not in old and not l.strip().startswith('#')
                       and l.strip().strip('{}();') != ''), None)
        if new in s or (marker and marker in s):
            continue
        assert s.count(old) == 1, (rel, old[:60], s.count(old))
        s = s.replace(old, new); n += 1
    if n:
        open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched' if n else 'already')

# the projection of a world point to the crosshair's 320x200 coordinates, shared by the three games
PROJECT = '''// The projected crosshair (WindyCityJess, written with AI assistance, 2026-12-04): a world point on the screen in
// 320x200 units, as the renderer projects it for the camera at (camx, camy, camz), angle q16ang, horizon q16horiz.
// 1 with *outx / *outy set, 0 when the point is behind the camera or off the view
static int MiSTer_ProjectPoint(int px, int py, int pz, int camx, int camy, int camz, fix16_t q16ang, fix16_t q16horiz, int *outx, int *outy)
{
    int const xdimen = windowxy2.x - windowxy1.x + 1, ydimen = windowxy2.y - windowxy1.y + 1, halfx = xdimen >> 1;
    int const xdsc = scale(xdimen, yxaspect, 320);
    int const ang = fix16_to_int(q16ang);
    int const cosang = sintable[(ang + 512) & 2047], sinang = sintable[ang & 2047];
    int const cvr = mulscale16(cosang, viewingrange), svr = mulscale16(sinang, viewingrange);
    int const dx = px - camx, dy = py - camy;
    int const depth = dmulscale14(dx, cvr, dy, svr);
    if (depth <= 64)
        return 0;
    int const lat = dmulscale14(dy, cosang, -dx, sinang);
    int const horizpix = fix16_to_int(mulscale16(q16horiz - F16(100), divscale16(xdsc, viewingrange))) + (ydimen >> 1);
    int const sx = windowxy1.x + halfx + scale(lat, halfx, depth);
    int const sy = windowxy1.y + horizpix + (scale(pz - camz, xdsc, depth) >> 13);
    if (sx < windowxy1.x || sx > windowxy2.x || sy < windowxy1.y || sy > windowxy2.y)
        return 0;
    *outx = scale(sx, 320 << 16, xdim);
    *outy = scale(sy, 200 << 16, ydim);
    return 1;
}
'''

# ---------------------------------------------------------------- Redneck Rampage
edit('source/rr/src/player.cpp', [
    ('static int Proj_DoHitscan(int spriteNum, int32_t const cstatmask, const vec3_t * const srcVect, int zvel, int const shootAng, hitdata_t * const hitData)\n{\n',
     '''#ifdef MISTER_HYBRID
// The projected crosshair (WindyCityJess, written with AI assistance, 2026-12-04): the point the player's hitscan
// would hit, aimed as P_PreFireHitscan aims a shot (the auto aim, no spread), from the eye at his angle and
// pitch. 1 with the point in *out, 0 with nothing to show.
int MiSTer_AimPoint(int playerNum, vec3_t *out)
{
    auto const pPlayer = g_player[playerNum].ps;
    int const spriteNum = pPlayer->i;

    if ((unsigned)spriteNum >= MAXSPRITES || (unsigned)pPlayer->cursectnum >= MAXSECTORS || sprite[spriteNum].sectnum < 0)
        return 0;

    // from the camera of the frame (the view between two tics), not the tic's position: traced from the
    // latter the point jumped between two spots every frame ("Duke Nukem was drawing 2 crosshairs", Jess)
    vec3_t startPos = CAMERA(pos);
    startPos.z += ZOFFSET6;
    int shootAng = fix16_to_int(CAMERA(q16ang));
    int32_t zvel = fix16_to_int(F16(100) - CAMERA(q16horiz)) << 5;

    if (pPlayer->auto_aim)
        GetAutoAimAng(spriteNum, playerNum, SHOTSPARK1, 5 << 8, 0 + 1, &startPos, 256, &zvel, &shootAng);

    hitdata_t hitData;
    auto const pSprite = &sprite[spriteNum];
    int16_t sectnum = pSprite->sectnum;
    pSprite->cstat &= ~(256 + 1);
    updatesector(startPos.x, startPos.y, &sectnum);
    if (sectnum >= 0)
        hitscan(&startPos, sectnum, sintable[(shootAng + 512) & 2047], sintable[shootAng & 2047], zvel << 6, &hitData, CLIPMASK1);
    pSprite->cstat |= 256 + 1;
    if (sectnum < 0 || hitData.sect < 0)
        return 0;
    *out = hitData.xyz;
    return 1;
}
#endif

static int Proj_DoHitscan(int spriteNum, int32_t const cstatmask, const vec3_t * const srcVect, int zvel, int const shootAng, hitdata_t * const hitData)
{
'''),
])
edit('source/rr/src/screens.cpp', [
    ('int32_t g_crosshairSum = -1;\n', 'int32_t g_crosshairSum = -1;\n#ifdef MISTER_HYBRID\n' + PROJECT + '#endif\n'),
    ('''            vec2_t crosshairpos = { (160<<16) - (g_player[myconnectindex].ps->look_ang<<15), 100<<16 };
            uint8_t crosshair_pal = CROSSHAIR_PAL;
''', '''            vec2_t crosshairpos = { (160<<16) - (g_player[myconnectindex].ps->look_ang<<15), 100<<16 };
#ifdef MISTER_HYBRID
            // the projected crosshair: where the shot would land (MiSTer_AimPoint, player.cpp)
            {
                extern int MiSTer_AimPoint(int playerNum, vec3_t *out);
                vec3_t aim;
                if (MiSTer_AimPoint(screenpeek, &aim))
                    MiSTer_ProjectPoint(aim.x, aim.y, aim.z, CAMERA(pos.x), CAMERA(pos.y), CAMERA(pos.z), CAMERA(q16ang), CAMERA(q16horiz), &crosshairpos.x, &crosshairpos.y);
            }
#endif
            uint8_t crosshair_pal = CROSSHAIR_PAL;
'''),
])

# ---------------------------------------------------------------- Blood
edit('source/blood/src/view.cpp', [
    ('void viewDrawScreen(void)\n{\n', '#ifdef MISTER_HYBRID\n' + PROJECT + '#endif\n\nvoid viewDrawScreen(void)\n{\n'),
    ('''            if (gAimReticle)
            {
                rotatesprite(160<<16, defaultHoriz<<16, 65536, 0, kCrosshairTile, 0, g_isAlterDefaultCrosshair ? CROSSHAIR_PAL : 0, 2, gViewX0, gViewY0, gViewX1, gViewY1);
            }
''', '''            if (gAimReticle)
            {
                int chx = 160<<16, chy = defaultHoriz<<16;
#ifdef MISTER_HYBRID
                // the projected crosshair: where the player's aim vector (the auto aim in it) lands
                // (WindyCityJess, 2026-12-04). Not before the first tic of a level has made the aim vector: it is
                // zero then, and HitScan asserts on that (the crash when a level restarted after dying, 2026-12-29)
                if (gView->pSprite && gView->pSprite->sectnum >= 0 && (gView->aim.dx != 0 || gView->aim.dy != 0))
                {
                    // from the camera of the frame (cX, cY, cZ: the view between two tics), not the sprite's
                    // tic position, or the point jumps between two spots every frame; HitScan reads the
                    // position from the sprite, so it is moved there for the call
                    spritetype *const pS = gView->pSprite;
                    int const sx = pS->x, sy = pS->y;
                    pS->x = cX; pS->y = cY;
                    int const hit = HitScan(pS, cZ, gView->aim.dx, gView->aim.dy, gView->aim.dz, CLIPMASK1, 0);
                    pS->x = sx; pS->y = sy;
                    if (hit >= 0)
                        MiSTer_ProjectPoint(gHitInfo.hitx, gHitInfo.hity, gHitInfo.hitz, cX, cY, cZ, cA, q16horiz + fix16_from_int(defaultHoriz) + deliriumPitchI, &chx, &chy);
                }
#endif
                rotatesprite(chx, chy, 65536, 0, kCrosshairTile, 0, g_isAlterDefaultCrosshair ? CROSSHAIR_PAL : 0, 2, gViewX0, gViewY0, gViewX1, gViewY1);
            }
'''),
])

# ---------------------------------------------------------------- PowerSlave
edit('source/exhumed/src/view.cpp', [
    ('#include "player.h"\n', '#include "player.h"\n#include "input.h"   // sPlayerInput: the player\'s pitch for the projected crosshair\n'),
    ('void DrawView(int smoothRatio)\n', '#ifdef MISTER_HYBRID\n' + PROJECT + '#endif\n\nvoid DrawView(int smoothRatio)\n'),
    ('''                if (gShowCrosshair) {
                    if (!waloff[kTile1579]) tileLoad(kTile1579);
                    rotatesprite(160<<16, 92<<16, 65536, 0, kTile1579, 0, 0, 1+2, windowxy1.x, windowxy1.y, windowxy2.x, windowxy2.y);
                }
''', '''                if (gShowCrosshair) {
                    int chx = 160<<16, chy = 92<<16;
#ifdef MISTER_HYBRID
                    // the projected crosshair: where a bullet of the player would land, from the eye at his angle
                    // and the pitch his bullets get (gun.cpp, bullet.cpp) (WindyCityJess, 2026-12-04)
                    {
                        int const nPlayerSprite = PlayerList[nLocalPlayer].nSprite;
                        if (nPlayerSprite >= 0 && sprite[nPlayerSprite].sectnum >= 0 && nSector >= 0)
                        {
                            vec3_t startPos = { nCamerax, nCameray, viewz };
                            hitdata_t hitData;
                            int const ang = fix16_to_int(nCameraa) & kAngleMask;
                            int const dz = -((fix16_to_int(sPlayerInput[nLocalPlayer].horizon) - 92) << 2) * 512;
                            short const cstat = sprite[nPlayerSprite].cstat;
                            sprite[nPlayerSprite].cstat &= ~257;
                            hitscan(&startPos, nSector, Cos(ang), Sin(ang), dz, &hitData, CLIPMASK1);
                            sprite[nPlayerSprite].cstat = cstat;
                            if (hitData.sect >= 0)
                                MiSTer_ProjectPoint(hitData.x, hitData.y, hitData.z, nCamerax, nCameray, viewz, nCameraa, nCamerapan, &chx, &chy);
                        }
                    }
#endif
                    if (!waloff[kTile1579]) tileLoad(kTile1579);
                    rotatesprite(chx, chy, 65536, 0, kTile1579, 0, 0, 1+2, windowxy1.x, windowxy1.y, windowxy2.x, windowxy2.y);
                }
'''),
])

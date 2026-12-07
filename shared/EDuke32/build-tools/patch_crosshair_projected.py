"""EDuke32 on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-04; Jess: "Give all games a projected
crosshair"): the crosshair sits where the player's shot would land, like Crispy Doom's projected crosshair. Each
frame the hitscan of a player's gun is traced the way P_PreFireHitscan aims it (the auto aim, no spread), from
the player's eye at his angle and pitch, and the point it hits is projected to the screen with the renderer's
arithmetic (the lateral and the depth of the point in the camera's frame, halfxdimen and xdimenscale). With no
point to show (a camera view, nothing hit) the crosshair stays in the middle. CON scripts keep the last word:
EVENT_DISPLAYCROSSHAIR runs after the position is set and may move or hide it as before. Duke Nukem 3D and its
mods, Ion Fury, NAM and WWII GI share this code. Under MISTER_HYBRID. Idempotent.
usage: patch_crosshair_projected.py <eduke32 tree>"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
    nl = '\r\n' if '\r\n' in s else '\n'
    for old, new in pairs:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        # the mark of an applied edit: the first line of the new text that is not in the old one and is not a bare
        # directive or brace ("#ifdef MISTER_HYBRID" or "{" are everywhere: such a mark skipped the edit, 2026-12-04)
        marker = next((l for l in new.splitlines() if l.strip() and l not in old and not l.strip().startswith('#')
                       and l.strip().strip('{}();') != ''), None)
        if new in s or (marker and marker in s):
            continue
        assert s.count(old) == 1, (rel, old[:60], s.count(old))
        s = s.replace(old, new); n += 1
    if n:
        open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched' if n else 'already')

# the aim trace: next to the weapons' own aiming code, which it reuses
edit('source/duke3d/src/player.cpp', [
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

# the projection and the crosshair's place: before the CON event that may still move or hide it
edit('source/duke3d/src/screens.cpp', [
    ('''        ud.returnvar[0] = (160<<16) - (g_player[myconnectindex].ps->look_ang<<15);
        ud.returnvar[1] = 100<<16;
        int32_t a = VM_OnEventWithReturn(EVENT_DISPLAYCROSSHAIR, g_player[screenpeek].ps->i, screenpeek, CROSSHAIR);
''', '''        ud.returnvar[0] = (160<<16) - (g_player[myconnectindex].ps->look_ang<<15);
        ud.returnvar[1] = 100<<16;
#ifdef MISTER_HYBRID
        // the projected crosshair: where the shot would land (MiSTer_AimPoint, player.cpp), on the screen in
        // 320x200 units, as the renderer projects a point (WindyCityJess, 2026-12-04)
        {
            extern int MiSTer_AimPoint(int playerNum, vec3_t *out);
            vec3_t aim;
            if (ud.camerasprite == -1 && MiSTer_AimPoint(screenpeek, &aim))
            {
                int const xdimen = windowxy2.x - windowxy1.x + 1, ydimen = windowxy2.y - windowxy1.y + 1, halfx = xdimen >> 1;
                int const xdsc = scale(xdimen, yxaspect, 320);
                int const ang = fix16_to_int(CAMERA(q16ang));
                int const cosang = sintable[(ang + 512) & 2047], sinang = sintable[ang & 2047];
                int const cvr = mulscale16(cosang, viewingrange), svr = mulscale16(sinang, viewingrange);
                int const dx = aim.x - CAMERA(pos.x), dy = aim.y - CAMERA(pos.y);
                int const depth = dmulscale14(dx, cvr, dy, svr);
                if (depth > 64)
                {
                    int const lat = dmulscale14(dy, cosang, -dx, sinang);
                    int const horizpix = fix16_to_int(mulscale16(CAMERA(q16horiz) - F16(100), divscale16(xdsc, viewingrange))) + (ydimen >> 1);
                    int const sx = windowxy1.x + halfx + scale(lat, halfx, depth);
                    int const sy = windowxy1.y + horizpix + (scale(aim.z - CAMERA(pos.z), xdsc, depth) >> 13);
                    if (sx >= windowxy1.x && sx <= windowxy2.x && sy >= windowxy1.y && sy <= windowxy2.y)
                    {
                        ud.returnvar[0] = scale(sx, 320 << 16, xdim);
                        ud.returnvar[1] = scale(sy, 200 << 16, ydim);
                    }
                }
            }
        }
#endif
        int32_t a = VM_OnEventWithReturn(EVENT_DISPLAYCROSSHAIR, g_player[screenpeek].ps->i, screenpeek, CROSSHAIR);
'''),
])

"""Shadow Warrior on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-04; Jess: "Give all games a
projected crosshair"): the crosshair sits where the player's shot would land, like Crispy Doom's projected
crosshair. Each frame the hitscan of the Uzi is traced the way InitUzi aims it (the auto aim's target through
DoPickTarget, no spread) and the point it hits is projected to the screen with the renderer's arithmetic (the
lateral and the depth of the point in the camera's frame of drawscreen, halfxdimen and xdimenscale), in the
320x200 units SetCrosshair uses. With nothing to show the crosshair stays in the middle. Under MISTER_HYBRID.
Idempotent. usage: patch_swcrosshair.py <jfsw tree>"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
    nl = '\r\n' if '\r\n' in s else '\n'
    for old, new in pairs:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        marker = next((l for l in new.splitlines() if l.strip() and l not in old and not l.strip().startswith('#')
                       and l.strip().strip('{}();') != ''), None)
        if new in s or (marker and marker in s):
            continue
        assert s.count(old) == 1, (rel, old[:60], s.count(old))
        s = s.replace(old, new); n += 1
    if n:
        open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched' if n else 'already')

# the aim trace, next to the weapons' auto aim it reuses
edit('src/weapon.c', [
    ('VOID\nWeaponHitscanShootFeet(SPRITEp sp, SPRITEp hp, int *zvect)\n',
     '''#ifdef MISTER_HYBRID
// The projected crosshair (WindyCityJess, written with AI assistance, 2026-12-04): where the player's hitscan
// would land, aimed as InitUzi aims a shot (the auto aim's target through DoPickTarget, no spread, no flags set
// on the target). TRUE with the point.
BOOL
MiSTer_AimPoint(PLAYERp pp, int camx, int camy, int camz, short camang, int camhoriz, int *hx, int *hy, int *hz)
    {
    // from the camera of the frame (drawscreen's view between two tics), not the tic's position: traced from
    // the latter the point jumped between two spots every frame ("Duke Nukem was drawing 2 crosshairs", Jess)
    SPRITEp sp = pp->SpriteP;
    int daz, nz, xvect, yvect, zvect, hitx, hity, hitz;
    short daang, hitsect, hitwall, hitsprite, camsect;
    int target = -1;

    if (!sp || pp->cursectnum < 0)
        return FALSE;
    camsect = pp->cursectnum;
    updatesector(camx, camy, &camsect);
    if (camsect < 0)
        return FALSE;
    nz = daz = camz;
    if (TEST(pp->Flags, PF_AUTO_AIM))
        target = DoPickTarget(sp, 32, FALSE);
    if (target != -1)
        {
        SPRITEp hp = &sprite[target];
        int zh = SPRITEp_TOS(hp) + DIV4(SPRITEp_SIZE_Z(hp));
        daang = NORM_ANGLE(getangle(hp->x - camx, hp->y - camy));
        xvect = sintable[NORM_ANGLE(daang + 512)];
        yvect = sintable[NORM_ANGLE(daang)];
        if (hp->x - camx != 0)
            daz = scale(xvect, zh - daz, hp->x - camx);
        else if (hp->y - camy != 0)
            daz = scale(yvect, zh - daz, hp->y - camy);
        else
            daz = 0;
        }
    else
        {
        daang = NORM_ANGLE(camang);
        daz = (100 - camhoriz) * 2000;
        }
    xvect = sintable[NORM_ANGLE(daang + 512)];
    yvect = sintable[NORM_ANGLE(daang)];
    zvect = daz;
    FAFhitscan(camx, camy, nz, camsect, xvect, yvect, zvect,
        &hitsect, &hitwall, &hitsprite, &hitx, &hity, &hitz, CLIPMASK_MISSILE);
    if (hitsect < 0)
        return FALSE;
    *hx = hitx; *hy = hity; *hz = hitz;
    return TRUE;
    }
#endif

VOID
WeaponHitscanShootFeet(SPRITEp sp, SPRITEp hp, int *zvect)
'''),
])

# the camera of the frame, kept for the crosshair, and the projection
edit('src/draw.c', [
    ('VOID DrawCrosshair(PLAYERp pp)\n    {\n',
     '''#ifdef MISTER_HYBRID
// the camera of the frame drawn (drawscreen), for the projected crosshair (WindyCityJess, 2026-12-04)
static int MiSTer_CamX, MiSTer_CamY, MiSTer_CamZ, MiSTer_CamHoriz;
static short MiSTer_CamAng;
extern BOOL MiSTer_AimPoint(PLAYERp pp, int camx, int camy, int camz, short camang, int camhoriz, int *hx, int *hy, int *hz);

// The projected crosshair: the point the shot would hit, on the screen in SetCrosshair's 320x200 units (the
// renderer's projection: the lateral and the depth of the point in the camera's frame). TRUE with *cx, *cy set.
static BOOL MiSTer_ProjectCrosshair(PLAYERp pp, int *cx, int *cy)
    {
    int hx, hy, hz, xdimen, ydimen, halfx, xdsc, cosang, sinang, cvr, svr, dx, dy, depth, lat, horizpix, sx, sy;

    if (!MiSTer_AimPoint(pp, MiSTer_CamX, MiSTer_CamY, MiSTer_CamZ, MiSTer_CamAng, MiSTer_CamHoriz, &hx, &hy, &hz))
        return FALSE;
    xdimen = windowx2 - windowx1 + 1; ydimen = windowy2 - windowy1 + 1; halfx = xdimen >> 1;
    xdsc = scale(xdimen, yxaspect, 320);
    cosang = sintable[(MiSTer_CamAng + 512) & 2047]; sinang = sintable[MiSTer_CamAng & 2047];
    cvr = mulscale16(cosang, viewingrange); svr = mulscale16(sinang, viewingrange);
    dx = hx - MiSTer_CamX; dy = hy - MiSTer_CamY;
    depth = dmulscale14(dx, cvr, dy, svr);
    if (depth <= 64)
        return FALSE;
    lat = dmulscale14(dy, cosang, -dx, sinang);
    horizpix = scale(MiSTer_CamHoriz - 100, xdsc, viewingrange) + (ydimen >> 1);
    sx = windowx1 + halfx + scale(lat, halfx, depth);
    sy = windowy1 + horizpix + (scale(hz - MiSTer_CamZ, xdsc, depth) >> 13);
    if (sx < windowx1 || sx > windowx2 || sy < windowy1 || sy > windowy2)
        return FALSE;
    // SetCrosshair's units: 320 across, the 200 lines of the 2D art in the middle of the screen
    *cx = scale(sx, 320, xdim) << 16;
    *cy = (sy - (ydim - 200) / 2) << 16;
    return TRUE;
    }
#endif

VOID DrawCrosshair(PLAYERp pp)
    {
'''),
    ('''//NORMALXHAIR:
        rotatesprite(CrosshairX, CrosshairY, (1 << 16), 0,
            2326, 10, 0,
            //ROTATE_SPRITE_VIEW_CLIP|ROTATE_SPRITE_CORNER, 0, 0, xdim - 1, ydim - 1);
            ROTATE_SPRITE_SCREEN_CLIP|ROTATE_SPRITE_CORNER, 0, 0, xdim - 1, ydim - 1);
''', '''//NORMALXHAIR:
        int chx = CrosshairX, chy = CrosshairY;
#ifdef MISTER_HYBRID
        MiSTer_ProjectCrosshair(pp, &chx, &chy);   // the projected crosshair: where the shot would land
#endif
        rotatesprite(chx, chy, (1 << 16), 0,
            2326, 10, 0,
            //ROTATE_SPRITE_VIEW_CLIP|ROTATE_SPRITE_CORNER, 0, 0, xdim - 1, ydim - 1);
            ROTATE_SPRITE_SCREEN_CLIP|ROTATE_SPRITE_CORNER, 0, 0, xdim - 1, ydim - 1);
'''),
    ('    DrawCrosshair(pp);\n', '''#ifdef MISTER_HYBRID
    MiSTer_CamX = tx; MiSTer_CamY = ty; MiSTer_CamZ = tz; MiSTer_CamAng = tang; MiSTer_CamHoriz = thoriz;   // for the projected crosshair
#endif
    DrawCrosshair(pp);
'''),
])

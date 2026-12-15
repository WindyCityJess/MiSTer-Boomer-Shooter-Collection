"""EDuke32 on the MiSTer: damage direction indicators (QOL.txt, Navigation & Information; Jess's /goal 2026-12-14).
When the player is hurt by another sprite (a monster, its projectile's owner, another player), a red arrowhead
is drawn around the middle of the view for about 0.75 s, pointing to where the attacker stood: ahead is up,
behind is down. Up to four at once. Self-inflicted damage (the player's own explosives) shows none.
Console variable cl_damageindicator (1 on, the default; 0 off). Every EDuke32 game of the collection shares the
binary: Duke Nukem 3D and add-ons, NAM, WWII GI, Zombie Crisis, AWOL, Age of Evil and the others.
  actors.cpp   A_IncurDamage: the hit on a player notes its attacker (MiSTer_NoteDamage)
  screens.cpp  the note and the drawing (before the crosshair in G_DisplayRest)
  osdcmds.cpp  the cvar
By WindyCityJess, written with AI assistance, 2026-12-15. Idempotent.
usage: patch_damagedir.py <eduke32 tree>"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs, tag):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    if tag in s:
        print(rel, 'already')
        return
    for old, new in pairs:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        assert s.count(old) == 1, (rel, old[:70], s.count(old))
        s = s.replace(old, new)
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched')

TAG = 'patch_damagedir.py'

# the arrowhead: tip at radius 68, base corners at 50 and +-112 build angle units (about 20 degrees), six nested
# strokes (2026-12-15 12:0x: the first one, 46 / 36 / +-64 and three strokes, was too small to notice on the SS1)
GEOMETRY = (
    '        for (int w = 0; w < 6; w++)   // six nested strokes: a bold arrowhead at 320 and 640 wide\n'
    '        {\n'
    '            at(rel - 112, 50 + w, &lx, &ly);\n'
    '            at(rel + 112, 50 + w, &rx, &ry);\n'
    '            at(rel, 68 - w, &tx, &ty);\n')
GEOMETRY_V1 = (
    '        at(rel, 46, &tx, &ty);\n'
    '        for (int w = 0; w < 3; w++)   // three nested strokes: an arrowhead thick enough to see at 320 wide\n'
    '        {\n'
    '            at(rel - 64, 36 + w, &lx, &ly);\n'
    '            at(rel + 64, 36 + w, &rx, &ry);\n'
    '            at(rel, 46 - w, &tx, &ty);\n')

edit('source/duke3d/src/actors.cpp', [(
    '#endif\n'
    '        pSprite->extra -= pActor->htextra;\n'
    '\n'
    '        if (pActor->htowner >= 0 && pSprite->extra <= 0 && STANDALONE_EVAL(true, pActor->htpicnum != FREEZEBLAST))\n',
    '#endif\n'
    '        pSprite->extra -= pActor->htextra;\n'
    '#ifdef MISTER_HYBRID\n'
    '        if (pActor->htextra > 0)   // the damage direction indicator (' + TAG + ')\n'
    '        {\n'
    '            extern void MiSTer_NoteDamage(int playerNum, int attacker);\n'
    '            MiSTer_NoteDamage(playerNum, pActor->htowner);\n'
    '        }\n'
    '#endif\n'
    '\n'
    '        if (pActor->htowner >= 0 && pSprite->extra <= 0 && STANDALONE_EVAL(true, pActor->htpicnum != FREEZEBLAST))\n')], TAG)

edit('source/duke3d/src/screens.cpp', [(
    'void G_DisplayRest(int32_t smoothratio)\n',
    '#ifdef MISTER_HYBRID\n'
    '// Damage direction indicators (' + TAG + ', 2026-12-15): where the last hits came from, as red arrowheads\n'
    '// around the middle of the view, ahead up and behind down, for 90 tics (0.75 s).\n'
    'int32_t mister_damageindicator = 1;\n'
    'static struct { int32_t x, y, until; } mister_dmg[4];\n'
    'static int mister_dmg_next;\n'
    '\n'
    'void MiSTer_NoteDamage(int playerNum, int attacker)\n'
    '{\n'
    '    if (playerNum != screenpeek || (unsigned)attacker >= MAXSPRITES)\n'
    '        return;\n'
    '    auto const ps = g_player[playerNum].ps;\n'
    '    if (attacker == ps->i || sprite[attacker].statnum >= MAXSTATUS)\n'
    '        return;\n'
    '    int const dx = sprite[attacker].x - ps->pos.x, dy = sprite[attacker].y - ps->pos.y;\n'
    '    if (dx == 0 && dy == 0)\n'
    '        return;\n'
    '    // the same attacker again: its arrow is renewed, not doubled\n'
    '    int slot = -1;\n'
    '    for (int i = 0; i < 4; i++)\n'
    '        if (mister_dmg[i].until > (int32_t) totalclock && mister_dmg[i].x == sprite[attacker].x && mister_dmg[i].y == sprite[attacker].y)\n'
    '            slot = i;\n'
    '    if (slot < 0)\n'
    '        slot = mister_dmg_next++ & 3;\n'
    '    mister_dmg[slot].x = sprite[attacker].x;\n'
    '    mister_dmg[slot].y = sprite[attacker].y;\n'
    '    mister_dmg[slot].until = (int32_t) totalclock + 90;\n'
    '}\n'
    '\n'
    'static void MiSTer_DrawDamageDirections(void)\n'
    '{\n'
    '    static int32_t red = -1;\n'
    '    if (!mister_damageindicator || ud.overhead_on || ud.camerasprite != -1 || g_player[screenpeek].ps->newowner != -1)\n'
    '        return;\n'
    '    if (red < 0)\n'
    '        red = paletteGetClosestColor(255, 32, 32);\n'
    '    auto const ps = g_player[screenpeek].ps;\n'
    '    int const cx = (windowxy1.x + windowxy2.x + 1) >> 1, cy = (windowxy1.y + windowxy2.y + 1) >> 1;\n'
    '    int const ang = fix16_to_int(ps->q16ang);\n'
    '    for (auto &d : mister_dmg)\n'
    '    {\n'
    '        if (d.until <= (int32_t) totalclock)\n'
    '            continue;\n'
    '        int const rel = (getangle(d.x - ps->pos.x, d.y - ps->pos.y) - ang) & 2047;\n'
    '        // a point at angle a and radius r (320x200 units) on the screen, in renderDrawLine\'s 20.12\n'
    '        auto const at = [&](int a, int r, int32_t *sx, int32_t *sy) {\n'
    '            *sx = (cx << 12) + scale(mulscale14(sintable[a & 2047], r), xdim << 12, 320);\n'
    '            *sy = (cy << 12) - scale(mulscale14(sintable[(a + 512) & 2047], r), ydim << 12, 200);\n'
    '        };\n'
    '        int32_t tx, ty, lx, ly, rx, ry;\n'
    + GEOMETRY +
    '            renderDrawLine(lx, ly, tx, ty, red);\n'
    '            renderDrawLine(tx, ty, rx, ry, red);\n'
    '        }\n'
    '    }\n'
    '}\n'
    '#endif\n'
    '\n'
    'void G_DisplayRest(int32_t smoothratio)\n'), (
    '    if (g_player[myconnectindex].ps->newowner == -1 && ud.overhead_on == 0 && ud.crosshair && ud.camerasprite == -1)\n'
    '    {\n'
    '        ud.returnvar[0] = (160<<16) - (g_player[myconnectindex].ps->look_ang<<15);\n',
    '#ifdef MISTER_HYBRID\n'
    '    MiSTer_DrawDamageDirections();\n'
    '#endif\n'
    '    if (g_player[myconnectindex].ps->newowner == -1 && ud.overhead_on == 0 && ud.crosshair && ud.camerasprite == -1)\n'
    '    {\n'
    '        ud.returnvar[0] = (160<<16) - (g_player[myconnectindex].ps->look_ang<<15);\n')], TAG)

# a tree patched with the first arrowhead gets the bolder one
edit('source/duke3d/src/screens.cpp', [(GEOMETRY_V1, GEOMETRY)], 'six nested strokes')

# tests only, a step of its own (so a tree patched before it gets it too)
edit('source/duke3d/src/screens.cpp', [(
    '    auto const ps = g_player[screenpeek].ps;\n'
    '    int const cx = (windowxy1.x + windowxy2.x + 1) >> 1, cy = (windowxy1.y + windowxy2.y + 1) >> 1;\n',
    '    auto const ps = g_player[screenpeek].ps;\n'
    '    {   // tests only: MISTER_DMGTEST=1, the nearest monster "hits" the player every second (no damage done)\n'
    '        static int test = -1;\n'
    '        static int32_t nexttest;\n'
    '        if (test < 0)\n'
    '            test = getenv("MISTER_DMGTEST") != NULL;\n'
    '        if (test && (int32_t) totalclock >= nexttest)\n'
    '        {\n'
    '            int best = -1, bestdist = INT32_MAX;\n'
    '            for (int i = headspritestat[STAT_ACTOR]; i >= 0; i = nextspritestat[i])\n'
    '            {\n'
    '                int const dist = klabs(sprite[i].x - ps->pos.x) + klabs(sprite[i].y - ps->pos.y);\n'
    '                if (dist < bestdist)\n'
    '                    best = i, bestdist = dist;\n'
    '            }\n'
    '            nexttest = (int32_t) totalclock + 120;\n'
    '            if (best >= 0)\n'
    '            {\n'
    '                MiSTer_NoteDamage(screenpeek, best);\n'
    '                OSD_Printf("mister dmgtest: sprite %d (tile %d) at rel angle %d, dist %d\\n", best, sprite[best].picnum,\n'
    '                           (getangle(sprite[best].x - ps->pos.x, sprite[best].y - ps->pos.y) - fix16_to_int(ps->q16ang)) & 2047, bestdist);\n'
    '            }\n'
    '        }\n'
    '    }\n'
    '    int const cx = (windowxy1.x + windowxy2.x + 1) >> 1, cy = (windowxy1.y + windowxy2.y + 1) >> 1;\n')], 'MISTER_DMGTEST')

edit('source/duke3d/src/osdcmds.cpp', [(
    '        { "crosshairscale","crosshair size", (void *)&ud.crosshairscale, CVAR_INT, 10, 100 },\n',
    '        { "crosshairscale","crosshair size", (void *)&ud.crosshairscale, CVAR_INT, 10, 100 },\n'
    '#ifdef MISTER_HYBRID\n'
    '        { "cl_damageindicator", "damage direction indicators: 0 off, 1 on (' + TAG + ')", (void *)&mister_damageindicator, CVAR_INT, 0, 1 },\n'
    '#endif\n')], TAG)

p = os.path.join(root, 'source/duke3d/src/osdcmds.cpp')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
decl = '#ifdef MISTER_HYBRID\nextern int32_t mister_damageindicator;   // ' + TAG + '\n#endif\n'
if 'extern int32_t mister_damageindicator' not in s:
    anchor = '#include "osdcmds.h"\n'
    assert s.count(anchor) == 1
    s = s.replace(anchor, anchor + decl)
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print('osdcmds.cpp declaration added')

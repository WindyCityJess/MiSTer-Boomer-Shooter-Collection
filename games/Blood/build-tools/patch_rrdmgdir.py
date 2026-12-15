"""Redneck Rampage (NBlood's rednukem) on the MiSTer: damage direction indicators (QOL.txt; the same as EDuke32's
patch_damagedir.py and Blood's patch_blooddmgdir.py, 2026-12-15). When the player is hurt by another sprite, a red
arrowhead around the middle of the view points for 90 tics to where the attacker stood (ahead up, behind down);
up to four at once; none for self-inflicted damage. Console variable cl_damageindicator (1 on, 0 off).
MISTER_DMGTEST=1 (tests only): the nearest actor "hits" the player every second, without damage, logged.
  actors.cpp   A_IncurDamage: the hit on a player notes its owner (MiSTer_NoteDamage)
  screens.cpp  the note and the drawing (before the crosshair in G_DisplayRest)
  osdcmds.cpp  the cvar
By WindyCityJess, written with AI assistance, 2026-12-15. Idempotent. usage: patch_rrdmgdir.py <nblood tree>"""
import os, sys
root = sys.argv[1]
TAG = 'patch_rrdmgdir.py'

def edit(rel, pairs):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    if TAG in s:
        print(rel, 'already')
        return
    for old, new in pairs:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        assert s.count(old) == 1, (rel, old[:70], s.count(old))
        s = s.replace(old, new)
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched')

edit('source/rr/src/actors.cpp', [(
    '        pSprite->extra -= pActor->extra;\n'
    '\n'
    '        if (pActor->owner >= 0 && pSprite->extra <= 0 && (REALITY || pActor->picnum != FREEZEBLAST))\n',
    '        pSprite->extra -= pActor->extra;\n'
    '#ifdef MISTER_HYBRID\n'
    '        if (pActor->extra > 0)   // the damage direction indicator (' + TAG + ')\n'
    '        {\n'
    '            extern void MiSTer_NoteDamage(int playerNum, int attacker);\n'
    '            MiSTer_NoteDamage(playerNum, pActor->owner);\n'
    '        }\n'
    '#endif\n'
    '\n'
    '        if (pActor->owner >= 0 && pSprite->extra <= 0 && (REALITY || pActor->picnum != FREEZEBLAST))\n')])

edit('source/rr/src/screens.cpp', [(
    'void G_DisplayRest(int32_t smoothratio)\n',
    '#ifdef MISTER_HYBRID\n'
    '// Damage direction indicators (' + TAG + ', 2026-12-15)\n'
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
    '    if (sprite[attacker].x == ps->pos.x && sprite[attacker].y == ps->pos.y)\n'
    '        return;\n'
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
    '    {   // tests only: MISTER_DMGTEST=1, the nearest actor "hits" the player every second (no damage done)\n'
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
    '                OSD_Printf("mister dmgtest: sprite %d at rel angle %d, dist %d\\n", best,\n'
    '                           (getangle(sprite[best].x - ps->pos.x, sprite[best].y - ps->pos.y) - fix16_to_int(ps->q16ang)) & 2047, bestdist);\n'
    '            }\n'
    '        }\n'
    '    }\n'
    '    int const cx = (windowxy1.x + windowxy2.x + 1) >> 1, cy = (windowxy1.y + windowxy2.y + 1) >> 1;\n'
    '    int const ang = fix16_to_int(ps->q16ang);\n'
    '    for (auto &d : mister_dmg)\n'
    '    {\n'
    '        if (d.until <= (int32_t) totalclock)\n'
    '            continue;\n'
    '        int const rel = (getangle(d.x - ps->pos.x, d.y - ps->pos.y) - ang) & 2047;\n'
    '        auto const at = [&](int a, int r, int32_t *sx, int32_t *sy) {\n'
    '            *sx = (cx << 12) + scale(mulscale14(sintable[a & 2047], r), xdim << 12, 320);\n'
    '            *sy = (cy << 12) - scale(mulscale14(sintable[(a + 512) & 2047], r), ydim << 12, 200);\n'
    '        };\n'
    '        int32_t tx, ty, lx, ly, rx, ry;\n'
    '        for (int w = 0; w < 6; w++)   // six nested strokes: a bold arrowhead at 320 and 640 wide\n'
    '        {\n'
    '            at(rel - 112, 50 + w, &lx, &ly);\n'
    '            at(rel + 112, 50 + w, &rx, &ry);\n'
    '            at(rel, 68 - w, &tx, &ty);\n'
    '            renderDrawLine(lx, ly, tx, ty, red);\n'
    '            renderDrawLine(tx, ty, rx, ry, red);\n'
    '        }\n'
    '    }\n'
    '}\n'
    '#endif\n'
    '\n'
    'void G_DisplayRest(int32_t smoothratio)\n'), (
    '    if (!DEER && g_player[myconnectindex].ps->newowner == -1 && ud.overhead_on == 0 && ud.crosshair && ud.camerasprite == -1)\n',
    '#ifdef MISTER_HYBRID\n'
    '    if (!DEER)\n'
    '        MiSTer_DrawDamageDirections();\n'
    '#endif\n'
    '    if (!DEER && g_player[myconnectindex].ps->newowner == -1 && ud.overhead_on == 0 && ud.crosshair && ud.camerasprite == -1)\n')])

edit('source/rr/src/osdcmds.cpp', [(
    '        { "crosshairscale","changes the size of the crosshair", (void *)&ud.crosshairscale, CVAR_INT, 10, 100 },\n',
    '        { "crosshairscale","changes the size of the crosshair", (void *)&ud.crosshairscale, CVAR_INT, 10, 100 },\n'
    '#ifdef MISTER_HYBRID\n'
    '        { "cl_damageindicator", "damage direction indicators: 0 off, 1 on (' + TAG + ')", (void *)&mister_damageindicator, CVAR_INT, 0, 1 },\n'
    '#endif\n'), (
    '#include "osdcmds.h"\n',
    '#include "osdcmds.h"\n'
    '#ifdef MISTER_HYBRID\n'
    'extern int32_t mister_damageindicator;\n'
    '#endif\n')])

"""Blood (NBlood) on the MiSTer: damage direction indicators (QOL.txt; the same as EDuke32's patch_damagedir.py,
2026-12-15). When the viewed player is hurt by another sprite, a red arrowhead is drawn around the middle of the
view for 90 tics (0.75 s), pointing to where the attacker stood (ahead up, behind down); up to four at once.
Self-inflicted damage (falling, the player's own dynamite) shows none. MISTER_DMGTEST=1 (tests only): the nearest
enemy "hits" the player every second, without damage, and the log gets the angle.
  player.cpp  playerDamageSprite: the hit notes its source (MiSTer_NoteDamage)
  view.cpp    the note and the drawing (before the crosshair in viewDrawScreen)
By WindyCityJess, written with AI assistance, 2026-12-15. Idempotent. usage: patch_blooddmgdir.py <nblood tree>"""
import os, sys
root = sys.argv[1]
TAG = 'patch_blooddmgdir.py'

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

edit('source/blood/src/player.cpp', [(
    '    pPlayer->painEffect = ClipHigh(pPlayer->painEffect+(nDamage>>3), 600);\n',
    '    pPlayer->painEffect = ClipHigh(pPlayer->painEffect+(nDamage>>3), 600);\n'
    '#ifdef MISTER_HYBRID\n'
    '    if (nDamage > 0 && nSource >= 0 && nSource != pPlayer->pSprite->index)   // the damage direction (' + TAG + ')\n'
    '    {\n'
    '        extern void MiSTer_NoteDamage(PLAYER *pPlayer, int nSource);\n'
    '        MiSTer_NoteDamage(pPlayer, nSource);\n'
    '    }\n'
    '#endif\n')])

edit('source/blood/src/view.cpp', [(
    'void viewDrawScreen(void)\n',
    '#ifdef MISTER_HYBRID\n'
    '// Damage direction indicators (' + TAG + ', 2026-12-15): where the last hits came from, as red arrowheads\n'
    '// around the middle of the view, ahead up and behind down, for 90 tics.\n'
    'static struct { int32_t x, y, until; } mister_dmg[4];\n'
    'static int mister_dmg_next;\n'
    '\n'
    'void MiSTer_NoteDamage(PLAYER *pPlayer, int nSource)\n'
    '{\n'
    '    if (pPlayer != gView || (unsigned)nSource >= kMaxSprites || !pPlayer->pSprite)\n'
    '        return;\n'
    '    spritetype const *const pSrc = &sprite[nSource];\n'
    '    if (pSrc->statnum >= kMaxStatus || (pSrc->x == pPlayer->pSprite->x && pSrc->y == pPlayer->pSprite->y))\n'
    '        return;\n'
    '    int slot = -1;\n'
    '    for (int i = 0; i < 4; i++)\n'
    '        if (mister_dmg[i].until > (int32_t) totalclock && mister_dmg[i].x == pSrc->x && mister_dmg[i].y == pSrc->y)\n'
    '            slot = i;\n'
    '    if (slot < 0)\n'
    '        slot = mister_dmg_next++ & 3;\n'
    '    mister_dmg[slot].x = pSrc->x;\n'
    '    mister_dmg[slot].y = pSrc->y;\n'
    '    mister_dmg[slot].until = (int32_t) totalclock + 90;\n'
    '}\n'
    '\n'
    'static void MiSTer_DrawDamageDirections(void)\n'
    '{\n'
    '    static int32_t red = -1;\n'
    '    if (!gView || !gView->pSprite)\n'
    '        return;\n'
    '    if (red < 0)\n'
    '        red = paletteGetClosestColor(255, 32, 32);\n'
    '    spritetype const *const pS = gView->pSprite;\n'
    '    {   // tests only: MISTER_DMGTEST=1, the nearest enemy "hits" the player every second (no damage done)\n'
    '        static int test = -1;\n'
    '        static int32_t nexttest;\n'
    '        if (test < 0)\n'
    '            test = getenv("MISTER_DMGTEST") != NULL;\n'
    '        if (test && (int32_t) totalclock >= nexttest)\n'
    '        {\n'
    '            int best = -1, bestdist = INT32_MAX;\n'
    '            for (int i = headspritestat[kStatDude]; i >= 0; i = nextspritestat[i])\n'
    '            {\n'
    '                if (i == pS->index)\n'
    '                    continue;\n'
    '                int const dist = klabs(sprite[i].x - pS->x) + klabs(sprite[i].y - pS->y);\n'
    '                if (dist < bestdist)\n'
    '                    best = i, bestdist = dist;\n'
    '            }\n'
    '            nexttest = (int32_t) totalclock + 120;\n'
    '            if (best >= 0)\n'
    '            {\n'
    '                MiSTer_NoteDamage(gView, best);\n'
    '                OSD_Printf("mister dmgtest: sprite %d at rel angle %d, dist %d\\n", best,\n'
    '                           (getangle(sprite[best].x - pS->x, sprite[best].y - pS->y) - fix16_to_int(gView->q16ang)) & 2047, bestdist);\n'
    '            }\n'
    '        }\n'
    '    }\n'
    '    int const cx = (gViewX0 + gViewX1 + 1) >> 1, cy = (gViewY0 + gViewY1 + 1) >> 1;\n'
    '    int const ang = fix16_to_int(gView->q16ang);\n'
    '    for (auto &d : mister_dmg)\n'
    '    {\n'
    '        if (d.until <= (int32_t) totalclock)\n'
    '            continue;\n'
    '        int const rel = (getangle(d.x - pS->x, d.y - pS->y) - ang) & 2047;\n'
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
    'void viewDrawScreen(void)\n'), (
    '        if (gViewPos == VIEWPOS_0)\n'
    '        {\n'
    '            if (gAimReticle)\n',
    '        if (gViewPos == VIEWPOS_0)\n'
    '        {\n'
    '#ifdef MISTER_HYBRID\n'
    '            MiSTer_DrawDamageDirections();\n'
    '#endif\n'
    '            if (gAimReticle)\n')])

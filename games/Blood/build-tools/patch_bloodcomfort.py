"""Blood (NBlood) on the MiSTer: Options > Game Setup gets "SCREEN SHAKE:" and "SCREEN FLASHES:" under STRICT VANILLA MODE
(QOL.txt "Motion-comfort toggles", one of Jess's priority items, 2026-12-16; VIEW BOBBING / VIEW SWAYING were there).
cl_screenshake off keeps the player's own view still in an earthquake (quakeEffect); cl_screenflashes off leaves out
the full-screen gold of a pickup and red of a hit (pickupEffect, painEffect). Blindness and choking stay: they are
the game's, not a flash. Both saved in the cfg, on by default. WindyCityJess, written with AI assistance, 2026-12-16.
Idempotent. usage: patch_bloodcomfort.py <nblood tree>"""
import os, sys
TAG = 'patch_bloodcomfort.py'
SRC = os.path.join(sys.argv[1], 'source', 'blood', 'src')

def patch(rel, edits):
    p = os.path.join(SRC, rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    n = 0
    for old, new, done in edits:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        if done in s:
            continue
        assert s.count(old) == 1, (rel, old[:60], s.count(old))
        s = s.replace(old, new)
        n += 1
    if n:
        open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched' if n else 'already')

patch('config.cpp', [
    ('int32_t gViewVBobbing;\n',
     'int32_t gViewVBobbing;\nint32_t gMisterShake = 1, gMisterFlashes = 1;   // cl_screenshake, cl_screenflashes (' + TAG + ')\n',
     'int32_t gMisterShake = 1')])
patch('config.h', [
    ('extern int32_t gViewVBobbing;\n',
     'extern int32_t gViewVBobbing;\nextern int32_t gMisterShake, gMisterFlashes;   // ' + TAG + '\n',
     'extern int32_t gMisterShake')])
CV = '        { "cl_viewvbob", "enable/disable view vertical bobbing", (void *)&gViewVBobbing, CVAR_BOOL, 0, 1 },\n'
patch('osdcmd.cpp', [
    (CV, CV +
     '        { "cl_screenshake", "enable/disable the view shaking in an earthquake", (void *)&gMisterShake, CVAR_BOOL, 0, 1 },\n'
     '        { "cl_screenflashes", "enable/disable the full-screen tints of pickups and hits", (void *)&gMisterFlashes, CVAR_BOOL, 0, 1 },\n',
     '"cl_screenshake"')])
patch('view.cpp', [
    ('    if (gView->quakeEffect)\n    {\n        int nValue = ClipHigh(gView->quakeEffect * 8, 2000);\n',
     '    if (gView->quakeEffect && gMisterShake)   // cl_screenshake (' + TAG + ')\n    {\n        int nValue = ClipHigh(gView->quakeEffect * 8, 2000);\n',
     'gView->quakeEffect && gMisterShake'),
    ('            nRed += gView->pickupEffect;\n            nGreen += gView->pickupEffect;\n            nBlue -= gView->pickupEffect;\n\n'
     '            nRed += ClipHigh(gView->painEffect, 85)*2;\n            nGreen -= ClipHigh(gView->painEffect, 85)*3;\n'
     '            nBlue -= ClipHigh(gView->painEffect, 85)*3;\n',
     '            if (gMisterFlashes)   // cl_screenflashes (' + TAG + ')\n            {\n'
     '            nRed += gView->pickupEffect;\n            nGreen += gView->pickupEffect;\n            nBlue -= gView->pickupEffect;\n\n'
     '            nRed += ClipHigh(gView->painEffect, 85)*2;\n            nGreen -= ClipHigh(gView->painEffect, 85)*3;\n'
     '            nBlue -= ClipHigh(gView->painEffect, 85)*3;\n            }\n',
     'if (gMisterFlashes)')])
patch('menu.cpp', [
    ('CGameMenuItemZBool itemOptionsGameBoolVanillaMode("STRICT VANILLA MODE:", 3, 66, 150, 180, gVanilla, SetVanillaMode, NULL, NULL);\n',
     'CGameMenuItemZBool itemOptionsGameBoolVanillaMode("STRICT VANILLA MODE:", 3, 66, 150, 180, gVanilla, SetVanillaMode, NULL, NULL);\n'
     '// MiSTer: the motion-comfort lines (' + TAG + ')\n'
     'static void SetMisterShake(CGameMenuItemZBool *pItem) { gMisterShake = pItem->at20; }\n'
     'static void SetMisterFlashes(CGameMenuItemZBool *pItem) { gMisterFlashes = pItem->at20; }\n'
     'CGameMenuItemZBool itemOptionsGameBoolMisterShake("SCREEN SHAKE:", 3, 66, 160, 180, gMisterShake, SetMisterShake, NULL, NULL);\n'
     'CGameMenuItemZBool itemOptionsGameBoolMisterFlashes("SCREEN FLASHES:", 3, 66, 170, 180, gMisterFlashes, SetMisterFlashes, NULL, NULL);\n',
     'itemOptionsGameBoolMisterShake('),
    ('    menuOptionsGame.Add(&itemOptionsGameBoolVanillaMode, false);\n',
     '    menuOptionsGame.Add(&itemOptionsGameBoolVanillaMode, false);\n'
     '    menuOptionsGame.Add(&itemOptionsGameBoolMisterShake, false);   // ' + TAG + '\n'
     '    menuOptionsGame.Add(&itemOptionsGameBoolMisterFlashes, false);\n',
     'Add(&itemOptionsGameBoolMisterShake'),
    ('    itemOptionsGameBoolViewSwaying.at20 = gViewHBobbing;\n    itemOptionsGameCycleAutoAim',
     '    itemOptionsGameBoolViewSwaying.at20 = gViewHBobbing;\n'
     '    itemOptionsGameBoolMisterShake.at20 = gMisterShake;   // ' + TAG + '\n'
     '    itemOptionsGameBoolMisterFlashes.at20 = gMisterFlashes;\n    itemOptionsGameCycleAutoAim',
     'itemOptionsGameBoolMisterShake.at20 = gMisterShake;')])

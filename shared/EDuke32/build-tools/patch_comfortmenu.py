"""EDuke32 on the MiSTer: Display Setup gets "View bob:", "Weapon sway:", "Screen shake:" and "Screen flashes:" (QOL.txt
"Motion-comfort toggles", one of Jess's priority items, 2026-12-16), under FOV. View bob and Weapon sway are EDuke32's
own settings (ud.viewbob, ud.weaponsway: cl_viewbob, cl_weaponsway), which had no menu line. Screen shake and Screen
flashes are new console variables, saved in the cfg as the others: cl_screenshake off keeps the camera still in an
earthquake (the rumble stays), cl_screenflashes off leaves out the full-screen tint of a hit, a pickup or a CON
script's palfrom. Every game of the EDuke32 core (Duke and its add-ons, NAM, WWII GI, Ion Fury, ...).
WindyCityJess, written with AI assistance, 2026-12-16. Idempotent. usage: patch_comfortmenu.py <eduke32 tree>"""
import os, sys
TAG = 'patch_comfortmenu.py'
SRC = os.path.join(sys.argv[1], 'source', 'duke3d', 'src')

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

FOV = 'static MenuEntry_t ME_DISPLAYSETUP_FOV = MAKE_MENUENTRY( "FOV:", &MF_Redfont, &MEF_BigOptionsRt, &MEO_DISPLAYSETUP_FOV, RangeInt32 );\n'
BOB = ('// MiSTer: the motion-comfort settings, EDuke32\'s cl_viewbob and cl_weaponsway (' + TAG + ')\n'
       'static MenuOption_t MEO_DISPLAYSETUP_VIEWBOB = MAKE_MENUOPTION( &MF_Redfont, &MEOS_OffOn, &ud.viewbob );\n'
       'static MenuEntry_t ME_DISPLAYSETUP_VIEWBOB = MAKE_MENUENTRY( "View bob:", &MF_Redfont, &MEF_BigOptionsRt, &MEO_DISPLAYSETUP_VIEWBOB, Option );\n'
       'static MenuOption_t MEO_DISPLAYSETUP_WEAPONSWAY = MAKE_MENUOPTION( &MF_Redfont, &MEOS_OffOn, &ud.weaponsway );\n'
       'static MenuEntry_t ME_DISPLAYSETUP_WEAPONSWAY = MAKE_MENUENTRY( "Weapon sway:", &MF_Redfont, &MEF_BigOptionsRt, &MEO_DISPLAYSETUP_WEAPONSWAY, Option );\n')
SHAKE = ('// MiSTer: cl_screenshake and cl_screenflashes (osdcmds.cpp, ' + TAG + ')\n'
         'extern int32_t mister_screenshake, mister_screenflashes;\n'
         'static MenuOption_t MEO_DISPLAYSETUP_SHAKE = MAKE_MENUOPTION( &MF_Redfont, &MEOS_OffOn, &mister_screenshake );\n'
         'static MenuEntry_t ME_DISPLAYSETUP_SHAKE = MAKE_MENUENTRY( "Screen shake:", &MF_Redfont, &MEF_BigOptionsRt, &MEO_DISPLAYSETUP_SHAKE, Option );\n'
         'static MenuOption_t MEO_DISPLAYSETUP_FLASHES = MAKE_MENUOPTION( &MF_Redfont, &MEOS_OffOn, &mister_screenflashes );\n'
         'static MenuEntry_t ME_DISPLAYSETUP_FLASHES = MAKE_MENUENTRY( "Screen flashes:", &MF_Redfont, &MEF_BigOptionsRt, &MEO_DISPLAYSETUP_FLASHES, Option );\n')
patch('menus.cpp', [
    (FOV, FOV + BOB, 'ME_DISPLAYSETUP_VIEWBOB = MAKE_MENUENTRY'),
    (BOB, BOB + SHAKE, 'ME_DISPLAYSETUP_SHAKE = MAKE_MENUENTRY'),
    ('    &ME_DISPLAYSETUP_FOV,\n    &ME_DISPLAYSETUP_VOXELS,\n',
     '    &ME_DISPLAYSETUP_FOV,\n    &ME_DISPLAYSETUP_VIEWBOB,\n    &ME_DISPLAYSETUP_WEAPONSWAY,\n    &ME_DISPLAYSETUP_VOXELS,\n',
     '    &ME_DISPLAYSETUP_VIEWBOB,\n'),
    ('    &ME_DISPLAYSETUP_WEAPONSWAY,\n',
     '    &ME_DISPLAYSETUP_WEAPONSWAY,\n    &ME_DISPLAYSETUP_SHAKE,\n    &ME_DISPLAYSETUP_FLASHES,\n',
     '    &ME_DISPLAYSETUP_SHAKE,\n')])

QUAKE = ('            CAMERA(pos.z) += 256 - (((g_earthquakeTime)&1) << 9);\n'
         '            CAMERA(q16ang)   += fix16_from_int((2 - ((g_earthquakeTime)&2)) << 2);\n')
patch('game.cpp', [
    ('        if (g_earthquakeTime > 0 && pPlayer->on_ground == 1)\n        {\n' + QUAKE,
     '        if (g_earthquakeTime > 0 && pPlayer->on_ground == 1)\n        {\n'
     '            extern int32_t mister_screenshake;   // cl_screenshake (osdcmds.cpp, ' + TAG + ')\n'
     '            if (mister_screenshake)\n            {\n'
     '    ' + QUAKE.replace('\n            ', '\n                ') + '            }\n',
     'if (mister_screenshake)')])

patch('screens.cpp', [
    ('    palaccum_add(&tint, &pp->pals, pp->pals.f);\n',
     '    extern int32_t mister_screenflashes;   // cl_screenflashes off: no full-screen tint (' + TAG + ')\n'
     '    palaccum_add(&tint, &pp->pals, mister_screenflashes ? pp->pals.f : 0);\n',
     'mister_screenflashes ? pp->pals.f : 0')])

CV = '        { "cl_weaponsway", "weapon sways when moving" CVAR_BOOL_OPTSTR, (void *)&ud.weaponsway, CVAR_BOOL, 0, 1 },\n'
patch('osdcmds.cpp', [
    (CV, CV +
     '        { "cl_screenshake", "the camera shakes in an earthquake (' + TAG + ')" CVAR_BOOL_OPTSTR, (void *)&mister_screenshake, CVAR_BOOL, 0, 1 },\n'
     '        { "cl_screenflashes", "full-screen tints of hits and pickups (' + TAG + ')" CVAR_BOOL_OPTSTR, (void *)&mister_screenflashes, CVAR_BOOL, 0, 1 },\n',
     '"cl_screenshake"'),
    ('int32_t r_pr_defaultlights = 1;\n',
     'int32_t r_pr_defaultlights = 1;\n'
     'int32_t mister_screenshake = 1, mister_screenflashes = 1;   // cl_screenshake, cl_screenflashes (' + TAG + ')\n',
     'int32_t mister_screenshake = 1, mister_screenflashes = 1;')])

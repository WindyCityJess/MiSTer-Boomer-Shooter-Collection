"""Redneck Rampage (NBlood's rr, an EDuke32 derivative) on the MiSTer: Display Setup gets "View bob:", "Weapon sway:",
"Screen shake:" and "Screen flashes:" under FOV (QOL.txt "Motion-comfort toggles", one of Jess's priority items,
2026-12-16; the same four as EDuke32's shared/EDuke32/build-tools/patch_comfortmenu.py). View bob and Weapon sway are
the game's own ud.viewbob / ud.weaponsway (cl_viewbob, cl_weaponsway), which had no menu line; Screen shake
(cl_screenshake: the camera still in an earthquake) and Screen flashes (cl_screenflashes: no full-screen tint of a
hit or a pickup) are new console variables, saved in the cfg as the others. WindyCityJess, written with AI
assistance, 2026-12-16. Idempotent. usage: patch_rrcomfort.py <nblood tree>"""
import os, sys
TAG = 'patch_rrcomfort.py'
SRC = os.path.join(sys.argv[1], 'source', 'rr', 'src')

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
ENTRIES = ('// MiSTer: the motion-comfort settings (' + TAG + '): cl_viewbob, cl_weaponsway, cl_screenshake, cl_screenflashes\n'
           'extern int32_t mister_screenshake, mister_screenflashes;\n'
           'static MenuOption_t MEO_DISPLAYSETUP_VIEWBOB = MAKE_MENUOPTION( &MF_Redfont, &MEOS_OffOn, &ud.viewbob );\n'
           'static MenuEntry_t ME_DISPLAYSETUP_VIEWBOB = MAKE_MENUENTRY( "View bob:", &MF_Redfont, &MEF_BigOptionsRt, &MEO_DISPLAYSETUP_VIEWBOB, Option );\n'
           'static MenuOption_t MEO_DISPLAYSETUP_WEAPONSWAY = MAKE_MENUOPTION( &MF_Redfont, &MEOS_OffOn, &ud.weaponsway );\n'
           'static MenuEntry_t ME_DISPLAYSETUP_WEAPONSWAY = MAKE_MENUENTRY( "Weapon sway:", &MF_Redfont, &MEF_BigOptionsRt, &MEO_DISPLAYSETUP_WEAPONSWAY, Option );\n'
           'static MenuOption_t MEO_DISPLAYSETUP_SHAKE = MAKE_MENUOPTION( &MF_Redfont, &MEOS_OffOn, &mister_screenshake );\n'
           'static MenuEntry_t ME_DISPLAYSETUP_SHAKE = MAKE_MENUENTRY( "Screen shake:", &MF_Redfont, &MEF_BigOptionsRt, &MEO_DISPLAYSETUP_SHAKE, Option );\n'
           'static MenuOption_t MEO_DISPLAYSETUP_FLASHES = MAKE_MENUOPTION( &MF_Redfont, &MEOS_OffOn, &mister_screenflashes );\n'
           'static MenuEntry_t ME_DISPLAYSETUP_FLASHES = MAKE_MENUENTRY( "Screen flashes:", &MF_Redfont, &MEF_BigOptionsRt, &MEO_DISPLAYSETUP_FLASHES, Option );\n')
LINES = '    &ME_DISPLAYSETUP_VIEWBOB,\n    &ME_DISPLAYSETUP_WEAPONSWAY,\n    &ME_DISPLAYSETUP_SHAKE,\n    &ME_DISPLAYSETUP_FLASHES,\n'
LIST = '    &ME_DISPLAYSETUP_ASPECTRATIO,\n    &ME_DISPLAYSETUP_FOV,\n#endif\n    &ME_DISPLAYSETUP_UPSCALING,\n'
patch('menus.cpp', [
    (FOV, FOV + ENTRIES, 'ME_DISPLAYSETUP_VIEWBOB = MAKE_MENUENTRY'),
    (LIST, '    &ME_DISPLAYSETUP_ASPECTRATIO,\n    &ME_DISPLAYSETUP_FOV,\n' + LINES + '#endif\n    &ME_DISPLAYSETUP_UPSCALING,\n',
     '    &ME_DISPLAYSETUP_FLASHES,\n')])

QUAKE = ('            CAMERA(pos.z) += 256 - (((g_earthquakeTime)&1) << 9);\n'
         '            CAMERA(q16ang)   += fix16_from_int((2 - ((g_earthquakeTime)&2)) << 2);\n')
patch('game.cpp', [
    ('        if (g_earthquakeTime > 0 && (REALITY || pPlayer->on_ground == 1))\n        {\n' + QUAKE + '        }\n',
     '        extern int32_t mister_screenshake;   // cl_screenshake (osdcmds.cpp, ' + TAG + ')\n'
     '        if (g_earthquakeTime > 0 && (REALITY || pPlayer->on_ground == 1) && mister_screenshake)\n        {\n' + QUAKE + '        }\n',
     '&& mister_screenshake)')])

patch('screens.cpp', [
    ('    if (!REALITY)\n        palaccum_add(&tint, &pp->pals, pp->pals.f);\n',
     '    extern int32_t mister_screenflashes;   // cl_screenflashes off: no full-screen tint (' + TAG + ')\n'
     '    if (!REALITY)\n        palaccum_add(&tint, &pp->pals, mister_screenflashes ? pp->pals.f : 0);\n',
     'mister_screenflashes ? pp->pals.f : 0')])

CV = '        { "cl_weaponsway", "enable/disable player weapon swaying", (void *)&ud.weaponsway, CVAR_BOOL, 0, 1 },\n'
patch('osdcmds.cpp', [
    ('static int osdcmd_changelevel(osdcmdptr_t parm)\n',
     'int32_t mister_screenshake = 1, mister_screenflashes = 1;   // cl_screenshake, cl_screenflashes (' + TAG + ')\n\n'
     'static int osdcmd_changelevel(osdcmdptr_t parm)\n',
     'int32_t mister_screenshake = 1, mister_screenflashes = 1;'),
    (CV, CV +
     '        { "cl_screenshake", "enable/disable the camera shaking in an earthquake", (void *)&mister_screenshake, CVAR_BOOL, 0, 1 },\n'
     '        { "cl_screenflashes", "enable/disable full-screen tints of hits and pickups", (void *)&mister_screenflashes, CVAR_BOOL, 0, 1 },\n',
     '"cl_screenshake"')])

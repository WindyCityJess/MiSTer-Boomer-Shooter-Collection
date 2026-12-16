"""EDuke32 on the MiSTer: Display Setup gets "View bob:" and "Weapon sway:" (QOL.txt "Motion-comfort toggles", one of
Jess's priority items, 2026-12-16). Both are EDuke32's own settings (ud.viewbob, ud.weaponsway: the cl_viewbob and
cl_weaponsway console variables, saved in the game's cfg), which had no menu line; they go under FOV. Every game of
the EDuke32 core (Duke and its add-ons, NAM, WWII GI, Ion Fury, ...). WindyCityJess, written with AI assistance,
2026-12-16. Idempotent. usage: patch_comfortmenu.py <eduke32 tree>"""
import os, sys
TAG = 'patch_comfortmenu.py'
p = os.path.join(sys.argv[1], 'source', 'duke3d', 'src', 'menus.cpp')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
if TAG in s:
    print('menus.cpp already'); sys.exit(0)

old = 'static MenuEntry_t ME_DISPLAYSETUP_FOV = MAKE_MENUENTRY( "FOV:", &MF_Redfont, &MEF_BigOptionsRt, &MEO_DISPLAYSETUP_FOV, RangeInt32 );\n'
new = (old +
       '// MiSTer: the motion-comfort settings, EDuke32\'s cl_viewbob and cl_weaponsway (' + TAG + ')\n'
       'static MenuOption_t MEO_DISPLAYSETUP_VIEWBOB = MAKE_MENUOPTION( &MF_Redfont, &MEOS_OffOn, &ud.viewbob );\n'
       'static MenuEntry_t ME_DISPLAYSETUP_VIEWBOB = MAKE_MENUENTRY( "View bob:", &MF_Redfont, &MEF_BigOptionsRt, &MEO_DISPLAYSETUP_VIEWBOB, Option );\n'
       'static MenuOption_t MEO_DISPLAYSETUP_WEAPONSWAY = MAKE_MENUOPTION( &MF_Redfont, &MEOS_OffOn, &ud.weaponsway );\n'
       'static MenuEntry_t ME_DISPLAYSETUP_WEAPONSWAY = MAKE_MENUENTRY( "Weapon sway:", &MF_Redfont, &MEF_BigOptionsRt, &MEO_DISPLAYSETUP_WEAPONSWAY, Option );\n')
assert s.count(old.replace('\n', nl)) == 1, 'FOV entry'
s = s.replace(old.replace('\n', nl), new.replace('\n', nl))

old = '    &ME_DISPLAYSETUP_FOV,\n    &ME_DISPLAYSETUP_VOXELS,\n'
new = '    &ME_DISPLAYSETUP_FOV,\n    &ME_DISPLAYSETUP_VIEWBOB,\n    &ME_DISPLAYSETUP_WEAPONSWAY,\n    &ME_DISPLAYSETUP_VOXELS,\n'
assert s.count(old.replace('\n', nl)) == 1, 'display list'
s = s.replace(old.replace('\n', nl), new.replace('\n', nl))
open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
print('menus.cpp patched')

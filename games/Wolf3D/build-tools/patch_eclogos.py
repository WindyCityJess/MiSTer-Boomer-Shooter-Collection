"""ECWolf (Wolfenstein 3D, Spear of Destiny) on the MiSTer: the publisher's screens at start are skipped, the title and the
demo loop stay (QOL.txt "Auto skip all game Manufacturer, Developer or Publisher startup animations, keep all game
story start up animations", Jess, 2026-12-16). Left out: NonShareware (id's "not shareware, do not distribute"
notice) and PG13 (the "voluntarily rated PC-13 by id Software" screen). ECWOLF_LOGO=1 in the game's environment
brings them back. WindyCityJess, written with AI assistance, 2026-12-16. Idempotent. usage: patch_eclogos.py <tree>"""
import os, sys
TAG = 'patch_eclogos.py'
p = os.path.join(sys.argv[1], 'src', 'wl_main.cpp')
s = open(p, encoding='utf-8', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
if TAG in s:
    print('wl_main.cpp already'); sys.exit(0)

def rep(old, new):
    global s
    old, new = old.replace('\n', nl), new.replace('\n', nl)
    assert s.count(old) == 1, (old[:60], s.count(old))
    s = s.replace(old, new)

rep('\tif (!param_nowait && (IWad::GetGame().Flags & IWad::REGISTERED))\n\t\tNonShareware();\n',
    '#ifdef MISTER_HYBRID\n'
    '\t// the publisher\'s notice and rating screens skipped; ECWOLF_LOGO=1 brings them back (' + TAG + ')\n'
    '\tconst char *misterLogoEnv = getenv("ECWOLF_LOGO");\n'
    '\tconst bool misterLogos = misterLogoEnv && atoi(misterLogoEnv);\n'
    '#else\n'
    '\tconst bool misterLogos = true;\n'
    '#endif\n'
    '\tif (!param_nowait && misterLogos && (IWad::GetGame().Flags & IWad::REGISTERED))\n\t\tNonShareware();\n')
rep('\tif (!param_nowait)\n\t\tPG13 ();\n', '\tif (!param_nowait && misterLogos)\n\t\tPG13 ();\n')
open(p, 'w', encoding='utf-8', newline='').write(s)
print('wl_main.cpp patched')

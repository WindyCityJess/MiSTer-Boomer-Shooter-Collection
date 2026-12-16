"""EDuke32 on the MiSTer: the company logos at start are skipped, the game's own title and story stay (QOL.txt "Auto skip
all game Manufacturer, Developer or Publisher startup animations, keep all game story start up animations", Jess,
2026-12-16). G_DisplayLogo leaves out logo.anm (the 3D Realms film in Duke, its counterpart in the add-ons) and the
3D Realms screen; the game's title screen and its music, the episodes' story films and the CON scripts' own start
(EVENT_MAINMENUSCREEN, Ion Fury and the add-ons) stay. EDUKE32_LOGO=1 in the game's environment (the set's
eduke32_env.sh) brings the logos back. Every game of the EDuke32 core. WindyCityJess, written with AI assistance,
2026-12-16. Idempotent. usage: patch_skiplogos.py <eduke32 tree>"""
import os, sys
TAG = 'patch_skiplogos.py'
p = os.path.join(sys.argv[1], 'source', 'duke3d', 'src', 'screens.cpp')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
if TAG in s:
    print('screens.cpp already'); sys.exit(0)

def rep(old, new):
    global s
    old, new = old.replace('\n', nl), new.replace('\n', nl)
    assert s.count(old) == 1, (old[:60], s.count(old))
    s = s.replace(old, new)

rep('void G_DisplayLogo(void)\n{\n    int32_t const logoflags = G_GetLogoFlags();\n',
    'void G_DisplayLogo(void)\n{\n    int32_t const logoflags = G_GetLogoFlags();\n'
    '#ifdef MISTER_HYBRID\n'
    '    // the company logos skipped, the title and story kept; EDUKE32_LOGO=1 brings them back (' + TAG + ')\n'
    '    char const *logoEnv = getenv("EDUKE32_LOGO");\n'
    '    int const companyLogos = logoEnv && atoi(logoEnv);\n'
    '#else\n'
    '    int const companyLogos = 1;\n'
    '#endif\n')
rep('            if (!I_GeneralTrigger() && g_noLogoAnim == 0)\n            {\n                Net_GetPackets();\n                Anim_Play("logo.anm");\n',
    '            if (!I_GeneralTrigger() && g_noLogoAnim == 0 && companyLogos)\n            {\n                Net_GetPackets();\n                Anim_Play("logo.anm");\n')
rep('            if (logoflags & LOGO_3DRSCREEN)\n            {\n                gameDisplay3DRScreen();\n',
    '            if ((logoflags & LOGO_3DRSCREEN) && companyLogos)\n            {\n                gameDisplay3DRScreen();\n')
open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
print('screens.cpp patched')

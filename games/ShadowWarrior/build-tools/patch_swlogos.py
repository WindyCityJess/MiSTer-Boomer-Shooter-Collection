"""Shadow Warrior (jfSW) on the MiSTer: the 3D Realms logo at start is skipped, the game's intro film stays (QOL.txt "Auto
skip all game Manufacturer, Developer or Publisher startup animations, keep all game story start up animations",
Jess, 2026-12-16). LogoLevel (3drealms.pal and its picture) is left out; IntroAnimLevel (the intro film) and the menu
stay. JFSW_LOGO=1 in the game's environment brings the logo back. WindyCityJess, written with AI assistance,
2026-12-16. Idempotent. usage: patch_swlogos.py <jfsw tree>"""
import os, sys
TAG = 'patch_swlogos.py'
p = os.path.join(sys.argv[1], 'src', 'game.c')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
if TAG in s:
    print('game.c already'); sys.exit(0)
old = '    if (!AutoNet)\n        {\n        LogoLevel();\n'
new = ('    if (!AutoNet)\n        {\n'
       '#ifdef MISTER_HYBRID\n'
       '        {   // the 3D Realms logo skipped, the intro film kept; JFSW_LOGO=1 brings it back (' + TAG + ')\n'
       '        const char *e = getenv("JFSW_LOGO");\n'
       '        if (e && atoi(e))\n'
       '            LogoLevel();\n'
       '        }\n'
       '#else\n'
       '        LogoLevel();\n'
       '#endif\n')
old, new = old.replace('\n', nl), new.replace('\n', nl)
assert s.count(old) == 1, s.count(old)
open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s.replace(old, new))
print('game.c patched')

"""Dune II (OpenDUNE) on the MiSTer: the Westwood Studios logo at start is skipped, the story intro stays (QOL.txt
"Auto skip all game Manufacturer, Developer or Publisher startup animations, keep all game story start up
animations", Jess, 2026-12-16). Gameloop_Logos (WESTWOOD.WSA) is left out of GameLoop_GameIntroAnimation; the title
and the intro animation that follow it play as before. DUNE_LOGO=1 in the game's environment brings the logo back.
The tree is the MiSTer build alone (no MISTER_HYBRID define), so the change is unconditional. WindyCityJess, written
with AI assistance, 2026-12-16. Idempotent. usage: patch_dunelogos.py <opendune tree>"""
import os, sys
TAG = 'patch_dunelogos.py'
p = os.path.join(sys.argv[1], 'src', 'cutscene.c')
s = open(p, encoding='utf-8', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
if TAG in s:
    print('cutscene.c already'); sys.exit(0)
old = '\tGUI_ChangeSelectionType(SELECTIONTYPE_INTRO);\n\n\tGameloop_Logos();\n'.replace('\n', nl)
new = ('\tGUI_ChangeSelectionType(SELECTIONTYPE_INTRO);\n\n'
       '\t{\t/* the Westwood logo skipped; DUNE_LOGO=1 brings it back (' + TAG + ') */\n'
       '\t\tconst char *logo = getenv("DUNE_LOGO");\n'
       '\t\tif (logo && atoi(logo))\n'
       '\t\t\tGameloop_Logos();\n'
       '\t}\n').replace('\n', nl)
assert s.count(old) == 1, s.count(old)
s = s.replace(old, new)
if '#include <stdlib.h>' not in s:
    s = '#include <stdlib.h>' + nl + s
open(p, 'w', encoding='utf-8', newline='').write(s)
print('cutscene.c patched')

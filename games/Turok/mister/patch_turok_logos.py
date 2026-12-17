"""Turok on the MiSTer: the Acclaim legal screen, the Acclaim logo and the Iguana logo at start are skipped, the bow
intro (Turok drawing his bow) and the title stay (QOL.txt "Auto skip all game Manufacturer, Developer or Publisher
startup animations, keep all game story start up animations", Jess, 2026-12-16). The legal screen ends at its first
update and warps to INTRO_TUROK_DRAWING_BOW_WARP_ID in place of INTRO_ACCLAIM_LOGO_WARP_ID (which went on to
INTRO_IGGY). TUROK_LOGO=1 in the game's environment brings all three back. WindyCityJess, written with AI assistance,
2026-12-16. Idempotent. usage: patch_turok_logos.py <turok-port tree>"""
import os, sys
TAG = 'patch_turok_logos.py'
p = os.path.join(sys.argv[1], 'src', 'PR', 'tengine', 'frontend.c')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
if TAG in s:
    print('frontend.c already'); sys.exit(0)
old = ('\tif (LegalScreen.m_Time)\n\t{\n\t\tif (GetApp()->m_bPause == FALSE)\n\t\t{\n'
       '\t \t\tLegalScreen.m_Time -= frame_increment ;\n').replace('\n', nl)
new = ('\tif (LegalScreen.m_Time)\n\t{\n\t\tif (GetApp()->m_bPause == FALSE)\n\t\t{\n'
       '#ifdef TUROK_MISTER\n'
       '\t\t\t{\t/* the legal screen and the company logos skipped; TUROK_LOGO=1 keeps them (' + TAG + ') */\n'
       '\t\t\t\tconst char *logo = getenv("TUROK_LOGO");\n'
       '\t\t\t\tif (!(logo && atoi(logo)))\n'
       '\t\t\t\t{\n'
       '\t\t\t\t\tLegalScreen.m_Time = 0 ;\n'
       '\t\t\t\t\tGetApp()->m_WarpID = INTRO_TUROK_DRAWING_BOW_WARP_ID ;\n'
       '\t\t\t\t\tCEngineApp__SetupFadeTo(GetApp(), MODE_RESETLEVEL) ;\n'
       '\t\t\t\t\tGetApp()->m_LegalBypass = TRUE;\n'
       '\t\t\t\t\treturn ;\n'
       '\t\t\t\t}\n'
       '\t\t\t}\n'
       '#endif\n'
       '\t \t\tLegalScreen.m_Time -= frame_increment ;\n').replace('\n', nl)
assert s.count(old) == 1, s.count(old)
s = s.replace(old, new)
if '#include <stdlib.h>' not in s:
    s = '#include <stdlib.h>' + nl + s
open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
print('frontend.c patched')

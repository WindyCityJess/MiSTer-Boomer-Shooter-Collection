"""Quake II (YQuake2) on the MiSTer: the id Software logo film at start is skipped, the story intro stays (QOL.txt "Auto
skip all game Manufacturer, Developer or Publisher startup animations, keep all game story start up animations", Jess,
2026-12-16). Quake II's demo loop starts with d1, which in the base game plays idlog.cin (the id logo) and then d2,
ntro.cin (the story intro). With no + commands on the command line the base game (game cvar empty or baseq2) starts
at d2; the mission packs keep their own d1, which is their intro. Q2_LOGO=1 in the game's environment brings the logo
back. WindyCityJess, written with AI assistance, 2026-12-16. Idempotent. usage: patch_q2logo.py <yquake2 tree>"""
import os, sys
TAG = 'patch_q2logo.py'
p = os.path.join(sys.argv[1], 'src', 'common', 'frame.c')
s = open(p, encoding='utf-8', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
if TAG in s:
    print('frame.c already'); sys.exit(0)
old = ('\t\t\t// Start demo loop...\n\t\t\tCbuf_AddText("d1\\n");\n')
new = ('\t\t\t// Start demo loop...\n'
       '#ifdef MISTER_HYBRID\n'
       '\t\t\t{\t// the base game\'s id logo (d1, idlog.cin) skipped: straight to the intro, d2 (' + TAG + ')\n'
       '\t\t\t\tconst char *logo = getenv("Q2_LOGO");\n'
       '\t\t\t\tconst char *game = Cvar_VariableString("game");\n'
       '\t\t\t\tif (!(logo && atoi(logo)) && (!game[0] || !Q_stricmp(game, BASEDIRNAME)))\n'
       '\t\t\t\t\tCbuf_AddText("d2\\n");\n'
       '\t\t\t\telse\n'
       '\t\t\t\t\tCbuf_AddText("d1\\n");\n'
       '\t\t\t}\n'
       '#else\n'
       '\t\t\tCbuf_AddText("d1\\n");\n'
       '#endif\n')
old, new = old.replace('\n', nl), new.replace('\n', nl)
assert s.count(old) == 1, s.count(old)
open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new))
print('frame.c patched')

"""Dark Forces (The Force Engine) on the MiSTer: the LucasArts logo at start is skipped, the opening crawl stays
(QOL.txt "Auto skip all game Manufacturer, Developer or Publisher startup animations, keep all game story start up
animations", Jess, 2026-12-16). The startup plays CUTSCENE.LST's scene 10 (logo.lfd, the LucasArts logo), which
chains to the crawl; it now plays scene 10's next scene in its place (as found in the list, so another data set
keeps working; with no next scene, scene 10 as before). TFE_LOGO=1 in the game's environment brings the logo back.
WindyCityJess, written with AI assistance, 2026-12-16. Idempotent. usage: patch_tfelogos.py <theforceengine tree>"""
import os, sys
TAG = 'patch_tfelogos.py'
p = os.path.join(sys.argv[1], 'TheForceEngine', 'TFE_DarkForces', 'darkForcesMain.cpp')
s = open(p, encoding='utf-8', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
if TAG in s:
    print('darkForcesMain.cpp already'); sys.exit(0)
old = ('\t\t\tif (s_runGameState.cutscenesEnabled && !s_runGameState.startLevel)\n'
       '\t\t\t{\n'
       '\t\t\t\tcutscene_play(10);\n'
       '\t\t\t}\n').replace('\n', nl)
new = ('\t\t\tif (s_runGameState.cutscenesEnabled && !s_runGameState.startLevel)\n'
       '\t\t\t{\n'
       '#ifdef MISTER_HYBRID\n'
       '\t\t\t\t// the LucasArts logo (scene 10) skipped: its next scene, the crawl; TFE_LOGO=1 keeps it (' + TAG + ')\n'
       '\t\t\t\ts32 misterScene = 10;\n'
       '\t\t\t\tconst char* misterLogo = getenv("TFE_LOGO");\n'
       '\t\t\t\tif (!(misterLogo && atoi(misterLogo)) && s_sharedState.cutsceneList)\n'
       '\t\t\t\t{\n'
       '\t\t\t\t\tfor (CutsceneState* c = s_sharedState.cutsceneList; c->id; c++)\n'
       '\t\t\t\t\t{\n'
       '\t\t\t\t\t\tif (c->id == 10) { if (c->nextId > 0) { misterScene = c->nextId; } break; }\n'
       '\t\t\t\t\t}\n'
       '\t\t\t\t}\n'
       '\t\t\t\tcutscene_play(misterScene);\n'
       '#else\n'
       '\t\t\t\tcutscene_play(10);\n'
       '#endif\n'
       '\t\t\t}\n').replace('\n', nl)
assert s.count(old) == 1, s.count(old)
open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new))
print('darkForcesMain.cpp patched')

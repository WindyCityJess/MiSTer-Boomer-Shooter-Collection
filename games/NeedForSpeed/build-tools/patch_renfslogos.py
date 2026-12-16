"""Need for Speed (ReNFS) on the MiSTer: the EA logo film is skipped, the attract and title films stay (QOL.txt "Auto
skip all game Manufacturer, Developer or Publisher startup animations, keep all game story start up animations",
Jess, 2026-12-16). The front end's attract round plays EA.TGV, then ATTRACTn.TGV (the intro film) and TITLE.TGV;
EA.TGV is left out. NFS_LOGO=1 in the game's environment brings it back. WindyCityJess, written with AI assistance,
2026-12-16. Idempotent. usage: patch_renfslogos.py <renfs tree>"""
import os, sys
TAG = 'patch_renfslogos.py'
p = os.path.join(sys.argv[1], 'port', 'src', 'fe.c')
s = open(p, encoding='utf-8', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
if TAG in s:
    print('fe.c already'); sys.exit(0)
old = '    if (!stopped && !g_quit)\n        stopped = movie_play("EA.TGV") > 0;\n'.replace('\n', nl)
new = ('#ifdef MISTER_HYBRID\n'
       '    /* the EA logo film skipped; NFS_LOGO=1 brings it back (' + TAG + ') */\n'
       '    if (!stopped && !g_quit && getenv("NFS_LOGO") && atoi(getenv("NFS_LOGO")))\n'
       '#else\n'
       '    if (!stopped && !g_quit)\n'
       '#endif\n'
       '        stopped = movie_play("EA.TGV") > 0;\n').replace('\n', nl)
assert s.count(old) == 1, s.count(old)
if '#include <stdlib.h>' not in s:
    s = '#include <stdlib.h>' + nl + s
open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new))
print('fe.c patched')

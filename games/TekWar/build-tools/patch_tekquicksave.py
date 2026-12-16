"""TekWar on the MiSTer: L4 = quick save, R4 = quick load (QOL.txt "Quick save / load (L4 / R4)", one of Jess's priority
items, 2026-12-16; the game had only its menu's five slots). The 8BitDo's back buttons (MH_ReadPaddles), on the press,
in the game loop next to the OSD's cheats: the menu's own savegame() / loadgame() on slot 5, named QUICK SAVE, with the
menu's guard (no menu open, option[4] == 0); R4 loads only a slot that exists. WindyCityJess, written with AI
assistance, 2026-12-16. Idempotent. usage: patch_tekquicksave.py <jftekwar tree>"""
import os, sys
p = os.path.join(sys.argv[1], 'src', 'tekgame.c')
TAG = 'patch_tekquicksave.py'
s = open(p, encoding='latin1', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
if TAG in s:
    print('tekgame.c already'); sys.exit(0)
old = '        mistercheats(activemenu == 0 && option[4] == 0);\n'
new = ('        mistercheats(activemenu == 0 && option[4] == 0);\n'
       '        {   // L4 = quick save, R4 = quick load on slot 5, on the press (' + TAG + ')\n'
       '            extern int MH_ReadPaddles(int *left, int *right);\n'
       '            static int lastl4, lastr4;\n'
       '            int l4 = 0, r4 = 0;\n'
       '            MH_ReadPaddles(&l4, &r4);\n'
       '            if (activemenu == 0 && option[4] == 0) {\n'
       '                if (l4 && !lastl4) {\n'
       '                    strncpy(loadsavenames[MAXLOADSAVEOPTS-1], "QUICK SAVE", MAXLOADSAVESIZE-1);\n'
       '                    savegame(MAXLOADSAVEOPTS);\n'
       '                }\n'
       '                if (r4 && !lastr4) {\n'
       '                    FILE *qf;\n'
       '                    sprintf((char *)tempbuf, "savegam%d.tek", MAXLOADSAVEOPTS);\n'
       '                    if ((qf = fopen((char *)tempbuf, "rb")) != NULL) {\n'
       '                        fclose(qf);\n'
       '                        stopallsounds();\n'
       '                        loadgame(MAXLOADSAVEOPTS);\n'
       '                    }\n'
       '                }\n'
       '            }\n'
       '            lastl4 = l4;\n'
       '            lastr4 = r4;\n'
       '        }\n')
old, new = old.replace('\n', nl), new.replace('\n', nl)
assert s.count(old) == 1, s.count(old)
open(p, 'w', encoding='latin1', newline='').write(s.replace(old, new))
print('tekgame.c patched')

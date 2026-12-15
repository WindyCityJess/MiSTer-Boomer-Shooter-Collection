"""Need for Speed SE (ReNFS) on the MiSTer, tests only: RENFS_PADLOG=1 also logs the keys Control Central reads (Jess,
2026-12-15). On the SS1 and on Pinedra the d-pad does not move Control Central's frame (it stays on the player car),
while it moves the other pages; the pad log shows no d-pad in the button word (the d-pad comes through the axes).
This prints each key the page reads, whether it was ready for one, and the selection, to find where it is lost.
By WindyCityJess, written with AI assistance, 2026-12-15. Idempotent.
usage: patch_renfs_menulog.py <ReNFS_MiSTer tree>"""
import os, sys
p = os.path.join(sys.argv[1], 'renfs', 'port', 'src', 'mainmenu.c')
s = open(p, encoding='utf-8', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
old = ('        k = fe_read_keys();\n'
       '\n'
       '        if (k == 0x20 || k == 0x0d || (g_mouse_buttons == 1 && released)) {\n')
new = ('        k = fe_read_keys();\n'
       '        {   /* MiSTer (patch_renfs_menulog.py, 2026-12-15): tests only, RENFS_PADLOG=1 */\n'
       '            static int logk = -1, lastk = -1, lasty = -1;\n'
       '            if (logk < 0)\n'
       '                logk = getenv("RENFS_PADLOG") != NULL;\n'
       '            if (logk && (k != lastk || g_joy.y != lasty))\n'
       '                printf("control central: key %04x ready %d sel %d, joy on %d y %d (lo %d hi %d) x %d\\n", k, ready, sel,\n'
       '                       g_joy.on, g_joy.y, g_joy.cal[JC_Y_LO], g_joy.cal[JC_Y_HI], g_joy.x);\n'
       '            lastk = k;\n'
       '            lasty = g_joy.y;\n'
       '        }\n'
       '\n'
       '        if (k == 0x20 || k == 0x0d || (g_mouse_buttons == 1 && released)) {\n')
old, new = old.replace('\n', nl), new.replace('\n', nl)
if '#include "joystick.h"' not in s:
    s = '#include "joystick.h"' + nl + s
if new in s:
    print('mainmenu.c already')
else:
    assert s.count(old) == 1, 'anchor not found: %d' % s.count(old)
    if '#include <stdlib.h>' not in s:
        s = '#include <stdlib.h>' + nl + s
    if '#include <stdio.h>' not in s:
        s = '#include <stdio.h>' + nl + s
    open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new))
    print('mainmenu.c patched')

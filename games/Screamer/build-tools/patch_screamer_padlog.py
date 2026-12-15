"""Screamer (OpenScreamer) on the MiSTer, tests only: SCREAMER_PADLOG=1 logs each pad button the game reads, with
the key it becomes and whether a menu is up (Jess, 2026-12-15: A on the Enter Your Name page went back to the main
menu, where Start confirmed). By WindyCityJess, written with AI assistance, 2026-12-15. Idempotent.
usage: patch_screamer_padlog.py <OpenScreamer_MiSTer tree>"""
import os, sys
p = os.path.join(sys.argv[1], 'openscreamer', 'port', 'src', 'controls.c')
s = open(p, encoding='utf-8', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
old = ('            const SDL_Keycode k = down ? button_key(b) : down_key[b];\n')
new = ('            const SDL_Keycode k = down ? button_key(b) : down_key[b];\n'
       '            {   /* MiSTer (patch_screamer_padlog.py): tests only, SCREAMER_PADLOG=1 */\n'
       '                static int logp = -1;\n'
       '                if (logp < 0)\n'
       '                    logp = getenv("SCREAMER_PADLOG") != NULL;\n'
       '                if (logp)\n'
       '                    printf("screamer pad: button %d %s -> key %d, menu %d\\n", b, down ? "down" : "up", (int)k, g_menu);\n'
       '            }\n')
old, new = old.replace('\n', nl), new.replace('\n', nl)
if 'patch_screamer_padlog.py' in s:
    print('controls.c already')
else:
    assert s.count(old) == 1, s.count(old)
    for inc in ('#include <stdio.h>', '#include <stdlib.h>'):
        if inc not in s:
            s = inc + nl + s
    open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new))
    print('controls.c patched')

"""Moto Racer (OpenMotoRacer) on the MiSTer, tests only: MOTORACER_KEYLOG=1 logs each key a menu page gets, with
the selection and the button it presses (Jess, 2026-12-15: A on the main menu, before the d-pad moved the
selection, quit the game to the MiSTer menu). By WindyCityJess, written with AI assistance, 2026-12-15.
Idempotent. usage: patch_motoracer_keylog.py <OpenMotoRacer_MiSTer tree>"""
import os, sys
p = os.path.join(sys.argv[1], 'openmotoracer', 'port', 'src', 'menu.c')
s = open(p, encoding='utf-8', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
old = ('void menu_key(int vk)\n'
       '{\n'
       '    int i;\n'
       '    if (!g_menu.active)\n'
       '        return;\n')
new = ('void menu_key(int vk)\n'
       '{\n'
       '    int i;\n'
       '    {   /* MiSTer (patch_motoracer_keylog.py): tests only, MOTORACER_KEYLOG=1 */\n'
       '        static int logk = -1;\n'
       '        if (logk < 0)\n'
       '            logk = getenv("MOTORACER_KEYLOG") != NULL;\n'
       '        if (logk)\n'
       '            printf("motoracer key: vk %#x, menu %d, sel %d, pressed %d, buttons %d\\n", vk, g_menu.active,\n'
       '                   g_menu.sel, g_menu.pressed, g_menu.nbuttons);\n'
       '    }\n'
       '    if (!g_menu.active)\n'
       '        return;\n')
old, new = old.replace('\n', nl), new.replace('\n', nl)
if 'patch_motoracer_keylog.py' in s:
    print('menu.c already')
else:
    assert s.count(old) == 1, s.count(old)
    for inc in ('#include <stdio.h>', '#include <stdlib.h>'):
        if inc not in s:
            s = inc + nl + s
    open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new))
    print('menu.c patched')

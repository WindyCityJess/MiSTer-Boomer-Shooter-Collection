"""Moto Racer (OpenMotoRacer) on the MiSTer: Start no longer presses the highlighted menu button; A alone confirms
in the menus (Jess, 2026-12-15: "On many screens, the start button activates the highlighted button"). Start still
pauses a race (Escape). By WindyCityJess, written with AI assistance, 2026-12-15.
Idempotent. usage: patch_motoracer_startmenu.py <OpenMotoRacer_MiSTer tree>"""
import os, sys
p = os.path.join(sys.argv[1], 'openmotoracer', 'port', 'src', 'pad.c')
s = open(p, encoding='utf-8', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
old = '            if ((hit & 1u << PAD_A) || (!g_racing && (hit & 1u << PAD_START)))\n                press(1);\n'
new = ('            if (hit & 1u << PAD_A)     /* A alone confirms (patch_motoracer_startmenu.py) */\n'
       '                press(1);\n')
old2 = '        if (!(b & (1u << PAD_A | 1u << PAD_START)))\n'
new2 = '        if (!(b & 1u << PAD_A))\n'
old, new, old2, new2 = (x.replace('\n', nl) for x in (old, new, old2, new2))
if 'patch_motoracer_startmenu.py' in s:
    print('pad.c already')
else:
    assert s.count(old) == 1 and s.count(old2) == 1, (s.count(old), s.count(old2))
    open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new).replace(old2, new2))
    print('pad.c patched')

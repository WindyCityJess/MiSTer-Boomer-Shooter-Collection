"""Moto Racer (OpenMotoRacer) on the MiSTer: a menu page shows its first button highlighted once the pad is in use,
so the first A chooses it (SS1 test, 2026-12-15: the main menu opens with nothing highlighted and Return, the pad's
A, presses only a highlighted button, so A did nothing until the d-pad had moved). The first button that is not a
Back / Exit / Cancel one (hotkey Escape) is taken, else the first. Not on the name page (A types a letter there)
and not while the stick drives the pointer (mouse mode). By WindyCityJess, written with AI assistance, 2026-12-15.
Idempotent. usage: patch_motoracer_padfocus.py <OpenMotoRacer_MiSTer tree>"""
import os, sys
p = os.path.join(sys.argv[1], 'openmotoracer', 'port', 'src', 'pad.c')
s = open(p, encoding='utf-8', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
old = '        if (menus) {\n'
new = ('        if (menus) {\n'
       '            /* MiSTer (patch_motoracer_padfocus.py): nothing highlighted, the first button that is not Back */\n'
       '            if (g_menu.active && g_menu.sel == -1 && !g_menu.mouse_mode && !g_menu.tr_running\n'
       '                && g_menu.nbuttons > 0 && !page_name_picks()) {\n'
       '                int i, f = 0;\n'
       '                for (i = g_menu.nbuttons - 1; i >= 0; i--)\n'
       '                    if (g_menu.b[i].hotkey != VK_ESCAPE)\n'
       '                        f = i;\n'
       '                g_menu.sel = f;\n'
       '            }\n')
old, new = old.replace('\n', nl), new.replace('\n', nl)
if 'patch_motoracer_padfocus.py' in s:
    print('pad.c already')
else:
    assert s.count(old) == 1, s.count(old)
    open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new))
    print('pad.c patched')

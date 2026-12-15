"""Descent (DXX-Rebirth) on the MiSTer, tests only: DXX_PADLOG=1 logs each key a menu gets (Jess, 2026-12-15).
On the SS1 the pad reaches New Game's Select Starting Level page, but no button confirms its level slider. This
prints each key command a menu reads, the menu's current item and its type, to see whether the pad's Enter arrives.
By WindyCityJess, written with AI assistance, 2026-12-15. Idempotent.
usage: patch_dxx_menulog.py <DXXRebirth_MiSTer tree>"""
import os, sys
p = os.path.join(sys.argv[1], 'dxxrebirth', 'similar', 'main', 'newmenu.cpp')
s = open(p, encoding='utf-8', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
old = ('static window_event_result newmenu_key_command(const d_event &event, newmenu *const menu)\n'
       '{\n'
       '\tint k = event_key_get(event);\n')
new = old + ('\tif (getenv("DXX_PADLOG"))\t// MiSTer (patch_dxx_menulog.py, 2026-12-15): tests only\n'
             '\t\tfprintf(stderr, "dxx menu: key %#x source %d citem %d of %d\\n", k, static_cast<int>(event_key_get_source(event)), menu->citem, static_cast<int>(menu->items.size()));\n')
old, new = old.replace('\n', nl), new.replace('\n', nl)
if new in s:
    print('newmenu.cpp already')
else:
    assert s.count(old) == 1, 'anchor not found'
    if '#include <cstdlib>' not in s:
        s = '#include <cstdlib>' + nl + '#include <cstdio>' + nl + s
    open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new))
    print('newmenu.cpp patched')

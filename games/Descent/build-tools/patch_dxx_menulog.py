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

def edit(path, pairs, tag):
    """each (old, new): new replaces old once, unless the file has tag already"""
    s = open(path, encoding='utf-8', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    if tag in s:
        print(os.path.basename(path), 'already', tag)
        return
    for o, n in pairs:
        o, n = o.replace('\n', nl), n.replace('\n', nl)
        assert s.count(o) == 1, (path, o[:60], s.count(o))
        s = s.replace(o, n)
    open(path, 'w', encoding='utf-8', newline='').write(s)
    print(os.path.basename(path), 'patched', tag)

# 2026-12-15, second pass: Enter reaches the Select Starting Level page (citem 1 of 2) but the page stays. Log what
# the page's own handler answers, whether the menu closes, and what do_new_game_menu gets back.
edit(p, [(
    '\t\t\t\tif (const auto r{menu->event_handler(d_select_event{menu->citem, event_key_get_source(event)})}; r == window_event_result::handled)\n'
    '\t\t\t\t\treturn r;\n',
    '\t\t\t\tif (const auto r{menu->event_handler(d_select_event{menu->citem, event_key_get_source(event)})}; '
    '(getenv("DXX_PADLOG") && fprintf(stderr, "dxx menu: select -> %d, rval %d\\n", static_cast<int>(r), menu->rval ? 1 : 0)), '
    'r == window_event_result::handled)\t// MiSTer menulog 2\n'
    '\t\t\t\t\treturn r;\n')], 'MiSTer menulog 2')
pm = os.path.join(sys.argv[1], 'dxxrebirth', 'similar', 'main', 'menu.cpp')
edit(pm, [(
    '\t\t\tconst int choice = run_blocking_newmenu<select_start_level_menu>(',
    '\t\t\tif (getenv("DXX_PADLOG")) fprintf(stderr, "dxx menu: start level page, last level %d\\n", static_cast<int>(last_level));\t// MiSTer menulog 2\n'
    '\t\t\tconst int choice = run_blocking_newmenu<select_start_level_menu>('), (
    '\t\t\tif (choice == -1 || new_level_num == -1)\n',
    '\t\t\tif (getenv("DXX_PADLOG")) fprintf(stderr, "dxx menu: start level page closed, choice %d level %d\\n", choice, new_level_num);\n'
    '\t\t\tif (choice == -1 || new_level_num == -1)\n'), (
    '\tif (!do_difficulty_menu())\n'
    '\t\treturn window_event_result::handled;\n',
    '\tif (!do_difficulty_menu())\n'
    '\t{\n'
    '\t\tif (getenv("DXX_PADLOG")) fprintf(stderr, "dxx menu: difficulty menu closed without a choice\\n");\n'
    '\t\treturn window_event_result::handled;\n'
    '\t}\n'
    '\tif (getenv("DXX_PADLOG")) fprintf(stderr, "dxx menu: new game at level %d\\n", new_level_num);\n')], 'MiSTer menulog 2')
# third pass: the page opens again without the "closed" line, so something calls do_new_game_menu while the page's
# own loop runs. The call stack at each opening (addresses; addr2line on the unstripped, non-PIE binary).
edit(pm, [(
    '\t\t\tif (getenv("DXX_PADLOG")) fprintf(stderr, "dxx menu: start level page, last level %d\\n", static_cast<int>(last_level));\t// MiSTer menulog 2\n',
    '\t\t\tif (getenv("DXX_PADLOG")) {\t// MiSTer menulog 3: who opens the page\n'
    '\t\t\t\tfprintf(stderr, "dxx menu: start level page, last level %d\\n", static_cast<int>(last_level));\n'
    '\t\t\t\tvoid *bt[24];\n'
    '\t\t\t\tconst int n = backtrace(bt, 24);\n'
    '\t\t\t\tfor (int i = 0; i < n; ++i) fprintf(stderr, "dxx bt %d %p\\n", i, bt[i]);\n'
    '\t\t\t}\n')], 'MiSTer menulog 3')
s3 = open(pm, encoding='utf-8', newline='').read()
if '#include <execinfo.h>' not in s3:
    open(pm, 'w', encoding='utf-8', newline='').write('#include <execinfo.h>\n' + s3)
if '#include <cstdio>' not in open(pm, encoding='utf-8').read():
    s = open(pm, encoding='utf-8', newline='').read()
    open(pm, 'w', encoding='utf-8', newline='').write('#include <cstdio>\n#include <cstdlib>\n' + s)

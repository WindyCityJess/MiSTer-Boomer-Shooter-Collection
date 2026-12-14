# Skilander's menu lettering larger (menu.lua of the set's folder; the old file kept as menu.lua.b1214). Idempotent.
import os, shutil, sys
p = sys.argv[1]
t = open(p, newline='').read()
if 'MiSTer (2026-12-14)' in t:
    print('already'); sys.exit(0)
subs = [('\trotatesprite(110, menutop+30, 0.6, 0,   19,   31,0, 3,    0,0,1,1);',
         "\t-- MiSTer (2026-12-14): the menu's lettering larger (0.4 -> 0.55, rows 11 apart) and its dark panel with it: at\n\t-- 320 x 200 the entries were about 5 pixels tall\n\trotatesprite(130, menutop+48, 0.85, 0,   19,   31,0, 3,    0,0,1,1);"),
        ('\tdrawtext("SELECT:", 40, menutop    , 0.4, 0.0, 16.0, 0)', '\tdrawtext("SELECT:", 30, menutop    , 0.55, 0.0, 16.0, 0)'),
        ('\t\tdrawtext(v.text,   40, menutop+10+i*8, 0.4, 0.0, 16.0, cc)', '\t\tdrawtext(v.text,   30, menutop+6+i*11, 0.55, 0.0, 16.0, cc)')]
for a, b in subs:
    assert t.count(a) == 1, a[:40]
    t = t.replace(a, b)
if not os.path.exists(p + '.b1214'):
    shutil.copy2(p, p + '.b1214')
open(p, 'w', newline='').write(t)
print('patched', p)

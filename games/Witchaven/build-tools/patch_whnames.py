"""Witchaven (2026-11-19): the names of the pad's actions for the shared Game Controller
Setup menu (misterpad.c), in the core's button order R B A L Y X Select Start.
usage: patch_whnames.py <jfwhaven tree>  (idempotent)"""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'src/whaven.c'); s = open(p, encoding='utf-8', errors='replace').read()
old = '    MiSTer_Init(); // the launcher keeps what the game prints\n'
new = old + '''    {   // the Game Controller Setup menu's names of the pad's actions (misterpad.c)
        static const char *const names[8] = { "Fire", "Use", "Jump", "Run", "Cast Spell", "Use Potion", "Map", "Menu" };
        misterpad_setactions(names);
    }
'''
if new in s:
    print('already')
else:
    assert s.count(old) == 1, s.count(old)
    s = s.replace(old, new)
    s = s.replace('#include "mister_port.h"\n', '#include "mister_port.h"\n#include "misterpad.h"\n', 1)
    open(p, 'w', encoding='utf-8', newline='\n').write(s); print('patched whaven.c (action names)')

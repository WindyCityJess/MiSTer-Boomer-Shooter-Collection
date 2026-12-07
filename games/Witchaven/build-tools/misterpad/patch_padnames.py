"""MiSTer (2026-11-19): a port's names of the pad's eight actions for the shared Game
Controller Setup menu (misterpad.c), inserted after the game's MiSTer_Init() call, in the
core's button order R B A L Y X Select Start.
usage: patch_padnames.py <tree> <src file relative to the tree> "Fire,Use,Jump,Run,Cast Spell,Use Potion,Map,Menu"
(idempotent)"""
import os, sys
root, rel, names = sys.argv[1], sys.argv[2], sys.argv[3].split(',')
assert len(names) == 8, names
p = os.path.join(root, rel); s = open(p, encoding='utf-8', errors='replace').read()
marker = 'misterpad_setactions(names);'
if marker in s:
    print('already'); sys.exit(0)
idx = s.find('MiSTer_Init();')
assert idx >= 0, 'MiSTer_Init() call not found in ' + rel
eol = s.index('\n', idx) + 1
block = '''    {   // the Game Controller Setup menu's names of the pad's actions (misterpad.c)
        static const char *const names[8] = { %s };
        misterpad_setactions(names);
    }
''' % ', '.join('"%s"' % n.strip() for n in names)
s = s[:eol] + block + s[eol:]
inc = '#include "misterpad.h"\n'
if inc not in s:
    # after the first include of the file
    i = s.find('#include'); e = s.index('\n', i) + 1
    s = s[:e] + inc + s[e:]
open(p, 'w', encoding='utf-8', newline='\n').write(s); print('patched', rel, '(action names)')

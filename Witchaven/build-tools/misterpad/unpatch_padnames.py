"""MiSTer (2026-11-19): removes what patch_padnames.py put into a port's game source (the
action names block after MiSTer_Init() and the misterpad.h include), for the builds without
the Game Controller Setup menu. usage: unpatch_padnames.py <tree> <src file>  (idempotent)"""
import os, re, sys
root, rel = sys.argv[1], sys.argv[2]
p = os.path.join(root, rel); s = open(p, encoding='utf-8', errors='replace').read()
n = s.count('misterpad_setactions(names);')
s2 = re.sub(r'    \{   // the Game Controller Setup menu\'s names of the pad\'s actions \(misterpad\.c\)\n'
            r'        static const char \*const names\[8\] = \{ [^\n]* \};\n'
            r'        misterpad_setactions\(names\);\n    \}\n', '', s)
s2 = s2.replace('#include "misterpad.h"\n', '')
assert 'misterpad' not in s2, 'misterpad still referenced in ' + rel
if s2 != s:
    open(p, 'w', encoding='utf-8', newline='\n').write(s2); print('removed action names from', rel)
else:
    print('clean', rel)

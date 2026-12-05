"""The jfbuild ports on the MiSTer: Shadow Warrior, TekWar, Witchaven, Witchaven II, Corridor 8, Fate, Rock'n Shaolin,
Skilander (WindyCityJess, written with AI assistance, 2026-12-04; Jess's goal: every game function on the pad,
the same way in every game): the right trigger (R2, axis 5) fires like the R button, as it does in the Duke, Blood
and Doom games. The jfSW core's J1 list begins with Fire, so the trigger sets the first action bit; the left
trigger is left to each game's own pad code (patch_padl2.py, where a game has a function for it). Idempotent.
usage: patch_padtriggers.py <tree with jfbuild/>"""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'jfbuild/src/sdlayer2.c')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
old = '\tjoyb = b;\n'.replace('\n', nl)
new = '''\t// R2 (axis 5) fires like the R button, the first action of the jfSW core's J1 list (WindyCityJess, 2026-12-04)
\tif (joyaxis[5] > 8192) b |= 1 << MISTERJOY_ACTION1;
\tjoyb = b;
'''.replace('\n', nl)
if new in s or 'fires like the R button' in s:   # the line stays once other patches came between it and joyb = b
    print('sdlayer2.c already')
else:
    assert s.count(old) == 1, ('sdlayer2.c', s.count(old))
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s.replace(old, new))
    print('sdlayer2.c patched')

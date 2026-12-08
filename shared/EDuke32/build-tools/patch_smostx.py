"""EDuke32 classic renderer, the MiSTer perf goal (WindyCityJess, written with AI assistance, 2026-12-07): the sprite
and mask-wall loops over the walls drawn so far.

Sampled on the SS1 (WWII GI Platoon Leader, Hill 41, 145-172 of 300 frames late; patch_pcprofile.py): after the column
routines the largest cost is classicDrawSprite itself (5,167 of 48,844 samples), almost all of it in the loops
`for (i=smostwallcnt-1; i>=0; i--) { j = smostwall[i]; if (xb1[j] > rx || xb2[j] < lx) continue; ...}` that test
every sprite against every wall drawn this frame: each pass a load of smostwall[i], then xb1[j] and xb2[j] from two
other arrays scattered by j, for walls that are mostly rejected by that first test. In a jungle of sprites that is
hundreds of thousands of dependent loads a frame on the Cortex-A9.

Now the screen x range of each wall is stored beside it when it is appended (smostx1/smostx2, in the same order as
smostwall), and every loop rejects on those first, reading straight through two small arrays. The old test stays
after it, so what a loop does with a wall it keeps is unchanged. xb1/xb2 of a scanned wall do not change after
it is appended: the other writers are the 2D map view's polygon clipping (clippoly, renderFillPolygon, after the 3D
view), and classicDrawSprite's scratch slot MAXWALLSB-1, which is never a scanned wall.
usage: patch_smostx.py <eduke32 tree>  (idempotent)"""
import os, re, sys
root = sys.argv[1]
p = os.path.join(root, 'source/build/src/engine.cpp')
s = open(p, encoding='utf-8', newline='').read()
if 'smostx1[' in s:
    print('engine.cpp already'); sys.exit(0)
crlf = '\r\n' in s
nl = '\r\n' if crlf else '\n'

def one(old, new):
    global s
    old = old.replace('\n', nl); new = new.replace('\n', nl)
    assert s.count(old) == 1, (old[:80], s.count(old))
    s = s.replace(old, new)

one('static char smostwalltype[MAXWALLSB];\n',
    'static char smostwalltype[MAXWALLSB];\n'
    '// the screen x range of each smostwall entry, in its order (patch_smostx.py): the sprite and mask-wall loops reject\n'
    '// on these, read straight through, instead of xb1/xb2[smostwall[i]]\n'
    'static int32_t smostx1[MAXWALLSB], smostx2[MAXWALLSB];\n')

n = len(re.findall(r'smostwall\[smostwallcnt\] = z;', s))
assert n == 5, n
s = s.replace('smostwall[smostwallcnt] = z;',
              'smostwall[smostwallcnt] = z; smostx1[smostwallcnt] = xb1[z]; smostx2[smostwallcnt] = xb2[z];')

# the six loops: a reject on the stored range as the first statement
loops = [
    ('            for (i=smostwallcnt-1; i>=0; i--)\n            {\n                j = smostwall[i];\n\n                if (xb1[j] > rx || xb2[j] < lx)\n',
     '            for (i=smostwallcnt-1; i>=0; i--)\n            {\n                if (smostx1[i] > rx || smostx2[i] < lx) continue;\n                j = smostwall[i];\n\n                if (xb1[j] > rx || xb2[j] < lx)\n'),
    ('            for (i=smostwallcnt-1; i>=0; i--)\n            {\n                j = smostwall[i];\n                if ((xb1[j] > rx) || (xb2[j] < lx)) continue;\n',
     '            for (i=smostwallcnt-1; i>=0; i--)\n            {\n                if (smostx1[i] > rx || smostx2[i] < lx) continue;\n                j = smostwall[i];\n                if ((xb1[j] > rx) || (xb2[j] < lx)) continue;\n'),
    ('        for (i=smostwallcnt-1; i>=0; i--)\n        {\n            if (smostwalltype[i]&daclip) continue;\n',
     '        for (i=smostwallcnt-1; i>=0; i--)\n        {\n            if (smostx1[i] > rx || smostx2[i] < lx) continue;\n            if (smostwalltype[i]&daclip) continue;\n'),
    ('        for (i=smostwallcnt-1; i>=0; i--)\n        {\n            j = smostwall[i];\n\n            if (xb1[j] > sx2 || xb2[j] < sx1)\n',
     '        for (i=smostwallcnt-1; i>=0; i--)\n        {\n            if (smostx1[i] > sx2 || smostx2[i] < sx1) continue;\n            j = smostwall[i];\n\n            if (xb1[j] > sx2 || xb2[j] < sx1)\n'),
    ('        for (i=smostwallcnt-1; i>=0; i--)\n        {\n            j = smostwall[i];\n            if ((xb1[j] > rx) || (xb2[j] < lx)) continue;\n            if ((yp <= yb1[j]) && (yp <= yb2[j])) continue;\n\n',
     '        for (i=smostwallcnt-1; i>=0; i--)\n        {\n            if (smostx1[i] > rx || smostx2[i] < lx) continue;\n            j = smostwall[i];\n            if ((xb1[j] > rx) || (xb2[j] < lx)) continue;\n            if ((yp <= yb1[j]) && (yp <= yb2[j])) continue;\n\n'),
    ('    for (bssize_t i=smostwallcnt-1; i>=0; i--)\n    {\n        int j=smostwall[i];\n        if ((xb1[j] > xb2[z]) || (xb2[j] < xb1[z])) continue;\n',
     '    for (bssize_t i=smostwallcnt-1; i>=0; i--)\n    {\n        if (smostx1[i] > xb2[z] || smostx2[i] < xb1[z]) continue;\n        int j=smostwall[i];\n        if ((xb1[j] > xb2[z]) || (xb2[j] < xb1[z])) continue;\n'),
]
for old, new in loops:
    one(old, new)
assert s.count('if (smostx1[i] >') == 6
open(p, 'w', encoding='utf-8', newline='').write(s)
print('engine.cpp patched: 5 appends, 6 loops')

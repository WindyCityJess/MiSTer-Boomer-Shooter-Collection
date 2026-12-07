"""EDuke32 (MiSTer tree): the UserdefsLabels[] table must follow the USERDEFS_* enum order.

The CON parser's `setu .member` / `getu .member` forms (CON_SETUSERDEF/CON_GETUSERDEF, gamedef.cpp)
look the member up by id and then index UserdefsLabels[] with that id for its flags and array size, so a
row inserted mid-table shifts every row after it. That is how patch_ehighways.py's "esc_key" row broke
Ion Fury's scripts (2026-11-24: "setu .return 1 0" lost its index, 64 errors) and Liquidator's weapon.
This moves any row whose position differs from its enum's to the enum's place and asserts the result.
Run it after every patch that adds a userdef member (last in the chain).
usage: patch_userdef_order.py <eduke32 tree>   (idempotent)"""
import os, re, sys
root = sys.argv[1]
gs = os.path.join(root, 'source/duke3d/src/gamestructures.cpp'); gh = os.path.join(root, 'source/duke3d/src/gamedef.h')
s = open(gs, encoding='utf-8', errors='surrogateescape').read()
h = open(gh, encoding='utf-8', errors='surrogateescape').read()
end = h.index('USERDEFS_END'); start = h.rfind('{', 0, end)
enum = re.findall(r'\b(USERDEFS_\w+)', re.sub(r'//[^\n]*', '', h[start:end]))
a = s.index('UserdefsLabels[]='); b = s.index('};', a)
head, blk, tail = s[:a], s[a:b], s[b:]
lines = blk.split('\n')
rows = {}
others = []
for l in lines:
    m = re.match(r'\s*\{\s*"[^"]+",\s*(USERDEFS_\w+)', l)
    if m: rows[m.group(1)] = l
    else: others.append(l)
missing = [e for e in enum if e not in rows]; extra = [r for r in rows if r not in enum]
assert not missing and not extra, (missing, extra)
ordered = [rows[e] for e in enum]
current = [re.match(r'\s*\{\s*"[^"]+",\s*(USERDEFS_\w+)', l).group(1) for l in lines if re.match(r'\s*\{\s*"[^"]+",\s*USERDEFS_', l)]
if current == enum:
    print('UserdefsLabels[] already follows the enum (%d rows)' % len(enum)); sys.exit(0)
# keep the first line (the declaration) and any trailing non-row lines, rows in enum order
decl = lines[0]
newblk = '\n'.join([decl] + ordered) + '\n'
open(gs, 'w', encoding='utf-8', errors='surrogateescape').write(head + newblk + tail)
print('UserdefsLabels[] reordered to the enum: %d rows; moved: %s' % (len(enum), [e for e, c in zip(enum, current) if e != c][:3]))

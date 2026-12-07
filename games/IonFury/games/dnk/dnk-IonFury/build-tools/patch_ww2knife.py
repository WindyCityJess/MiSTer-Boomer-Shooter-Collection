"""EDuke32 MiSTer (2026-11-19): in WWII GI (and Platoon Leader) the quick kick is the knife; the
engine draws it over the gun, which stays in view. Jess: "when the knife is pulled (mapped to
L2) the gun should disappear momentarily." While the knife plays, the gun is not drawn.
usage: patch_ww2knife.py <eduke32 tree>  (idempotent)"""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'source/duke3d/src/player.cpp'); s = open(p, encoding='utf-8', newline='').read()
old = '''        if (!FURY && sprite[pPlayer->i].xrepeat < 40)
        {
            static int32_t fistPos;
'''
new = '''        if (WW2GI && (quickKickFrame != 14 || pPlayer->last_quick_kick) && ud.drawweapon == 1)
        {
            // MiSTer: the knife alone, the gun is away while it plays (Jess, 2026-11-19)
        }
        else if (!FURY && sprite[pPlayer->i].xrepeat < 40)
        {
            static int32_t fistPos;
'''
if new in s:
    print('already'); sys.exit()
assert s.count(old) == 1, s.count(old)
open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new)); print('patched player.cpp (WWII GI knife hides the gun)')

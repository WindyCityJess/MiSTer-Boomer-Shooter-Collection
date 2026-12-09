"""MiSTer, debugging: MISTER_HYBRID_RUMBLELOG=1 also logs what reaches the
hybrid library (MH_Rumble's answer: 1 when a pad with rumble was told).
usage: patch_rumblelog2.py <eduke32/source>
"""
import os, sys

root = sys.argv[1]
p = os.path.join(root, 'build/src/sdlayer.cpp')
s = open(p, encoding='utf-8').read()
old = '''                if (MH_IsOpen())
                {
                    MH_Rumble(low >> 8, high >> 8);
                    return;
                }
'''
new = '''                if (MH_IsOpen())
                {
                    int const any = MH_Rumble(low >> 8, high >> 8);
                    static int logged = -1;
                    if (logged < 0)
                        logged = getenv("MISTER_HYBRID_RUMBLELOG") != NULL;
                    if (logged)
                        LOG_F(INFO, "mister: rumble %d/%d to the pads: %s", low >> 8, high >> 8, any ? "a pad with rumble" : "no pad with rumble");
                    return;
                }
'''
if new in s:
    print('already patched'); sys.exit(0)
assert s.count(old) == 1
s = s.replace(old, new)
open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('patched')

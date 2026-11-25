"""MiSTer: rumble strong enough to feel on the PlayStation 3 pad.

EDuke32's rumble strengths (dmg << 8 for a shot: 4096 of 65535, 6%) were
tuned for other pads; on the MiSTer's evdev rumble they are barely there,
only the death's full-strength one was felt. A request now starts at a third
of full strength and grows with the damage; the OSD's Strong doubles it. The
low word also alternates by one so that SDL, which skips a request equal to
the last one, passes every shot on.
usage: patch_rumble2.py <eduke32/source>
"""
import os, sys

root = sys.argv[1]
p = os.path.join(root, 'duke3d/src/input.h')
s = open(p, encoding='utf-8').read()
old = '''    lo *= strength, hi *= strength, time = time * (strength + 1) / 2;
'''
new = '''    // a third of full strength at least (the pad's rumble is weak), doubled by Strong
    if (lo || hi)
    {
        static int flip;
        lo = min<int>(UINT16_MAX, (22000 + lo) * strength) ^ (flip ^= 1);
        hi = min<int>(UINT16_MAX, (22000 + hi) * strength);
    }
    time = time * (strength + 1) / 2;
'''
if new in s:
    print('already patched'); sys.exit(0)
assert s.count(old) == 1
s = s.replace(old, new)
open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('patched')

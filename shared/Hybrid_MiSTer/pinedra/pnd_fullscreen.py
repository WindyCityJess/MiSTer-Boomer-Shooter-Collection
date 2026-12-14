#!/usr/bin/env python3
"""Full screen as the default of every Pinedra entry of the collection (cores.d/boomer_shooter_collection.txt):
the Pinedra core's OSD option "Aspect ratio" (Video page, status bit 7: Original, Full screen) is saved by
Main_MiSTer per menu entry in /media/fat/config/<name>.CFG. Sets the bit where it is not set (a file that is not
there is made); everything else in a saved state is kept, and the player can change it back in the OSD.
usage: pnd_fullscreen.py [--dry-run]     (run at the menu)"""
import os, sys
dry = '--dry-run' in sys.argv
n = 0
for line in open('/media/fat/pinedra/cores.d/boomer_shooter_collection.txt', errors='replace'):
    name = line.split('|')[0].strip()
    if not name or name.startswith('#'):
        continue
    p = '/media/fat/config/%s.CFG' % name
    b = bytearray(open(p, 'rb').read()) if os.path.exists(p) else bytearray()
    old = bytes(b)
    b = b.ljust(16, b'\0')
    if b[0] & 0x80 and old:
        continue
    b[0] |= 0x80
    n += 1
    print('%-34s %s -> %s' % (name, old.hex() or '(none)', bytes(b).hex()))
    if not dry:
        open(p, 'wb').write(b)
print('%d entries %s' % (n, 'would change' if dry else 'changed'))

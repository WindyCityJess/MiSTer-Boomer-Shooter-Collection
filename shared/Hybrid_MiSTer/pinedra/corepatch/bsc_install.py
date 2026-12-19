#!/usr/bin/env python3
"""The collection's own copy of the Pinedra core for its entries (cores.d/boomer_shooter_collection.txt): every
entry's shortcut in _Other is pointed at pinedra/config/bsc/Pinedra Collection (the old shortcuts kept in
pinedra/config/bsc/mgl_backup), and the entries' saved OSD state gets the L. / R. Stick Sensitivity default of 50 %
(option bits 34:32 and 37:35 = 6) where both fields are still 0. Run at the menu. usage: bsc_install.py [--dry-run]"""
import os, shutil, sys
dry = '--dry-run' in sys.argv
core = '/media/fat/pinedra/config/bsc/Pinedra Collection.rbf'
assert os.path.exists(core), 'no ' + core
bak = '/media/fat/pinedra/config/bsc/mgl_backup'
os.makedirs(bak, exist_ok=True)
m = c = 0
for line in open('/media/fat/pinedra/cores.d/boomer_shooter_collection.txt', errors='replace'):
    name = line.split('|')[0].strip()
    if not name or name.startswith('#'):
        continue
    p = next((q for q in ('/media/fat/_Pinedra Collection/_Boomer Shooter Collection/%s.mgl' % name,
                          '/media/fat/_Pinedra Collection/%s.mgl' % name, '/media/fat/_Other/_Pinedra Collection/%s.mgl' % name)
              if os.path.exists(q)), '/media/fat/_Other/%s.mgl' % name)
    if os.path.exists(p):
        t = open(p).read()
        old = '<rbf>pinedra/config/Pinedra Collection</rbf>'
        if old in t:
            m += 1
            if not dry:
                shutil.copy2(p, os.path.join(bak, name + '.mgl'))
                open(p, 'w').write(t.replace(old, '<rbf>pinedra/config/bsc/Pinedra Collection</rbf>'))
    q = '/media/fat/config/%s.CFG' % name
    b = bytearray(open(q, 'rb').read()) if os.path.exists(q) else bytearray()
    b = b.ljust(16, b'\0')
    if b[4] & 0x3f == 0:
        c += 1
        b[4] |= 0x36
        if not dry:
            open(q, 'wb').write(b)
print('%d shortcuts %s, %d saved states %s' % (m, 'would change' if dry else 'changed', c, 'would get 50 % sticks' if dry else 'got 50 % sticks'))

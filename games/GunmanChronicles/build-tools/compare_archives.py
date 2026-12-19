"""vsinstall.py ZIPDIR INSTALL: each zip member against the installed game (CRC32 of the file under INSTALL,
case-insensitive). Prints per zip: same / differs / missing counts and the differing and missing paths."""
import zipfile, sys, os, zlib

zd, inst = sys.argv[1], sys.argv[2]
index = {}
for root, _, files in os.walk(inst):
    for f in files:
        p = os.path.join(root, f)
        index[os.path.relpath(p, inst).replace('\\', '/').lower()] = p
crcs = {}


def crc(p):
    if p not in crcs:
        c = 0
        with open(p, 'rb') as f:
            for b in iter(lambda: f.read(1 << 22), b''):
                c = zlib.crc32(b, c)
        crcs[p] = c & 0xffffffff
    return crcs[p]


def target(z, n):
    l = n.lower()
    if 'multiplayer-maps' in z.lower() and '/' in l:
        return 'rewolf/' + l.split('/', 1)[1]        # map_x/maps/x.bsp -> rewolf/maps/x.bsp
    if l.startswith('cd music/'):
        return 'rewolf/media/' + l.split('/', 1)[1]
    if 'to-steam' in z.lower():
        return 'rewolf/' + l
    return l


for z in sorted(os.listdir(zd)):
    if not z.endswith('.zip'):
        continue
    same, diff, miss = [], [], []
    for i in zipfile.ZipFile(os.path.join(zd, z)).infolist():
        if i.is_dir():
            continue
        t = target(z, i.filename)
        p = index.get(t)
        if p is None:
            miss.append((i.filename, i.file_size))
        elif os.path.getsize(p) == i.file_size and crc(p) == i.CRC:
            same.append(i.filename)
        else:
            diff.append((i.filename, i.file_size, os.path.getsize(p)))
    print('## %s: same %d, differs %d, missing %d (%d KB)' % (z, len(same), len(diff), len(miss), sum(s for _, s in miss) // 1024))
    for n, a, b in diff[:25]:
        print('   DIFF %-55s zip %d inst %d' % (n, a, b))
    if len(diff) > 25:
        print('   ... %d more differ' % (len(diff) - 25))
    for n, s in miss[:25]:
        print('   MISS %-55s %d' % (n, s))
    if len(miss) > 25:
        print('   ... %d more missing' % (len(miss) - 25))

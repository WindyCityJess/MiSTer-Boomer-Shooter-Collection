"""unpack_nested.py: second pass over data/ after extract_archives.py.

1. data/music: khg_music.7z and UMX_Project.7z are unpacked side by side and compared file by file (SHA-256).
   When they hold the same files, one copy stays as data/music/Maps and data/music/Music and both .7z go.
2. data/indeo: indeo.7z is unpacked and compared with the loose installer files beside it; when every member
   is already there, the .7z goes.
3. data/cd1, data/cd2: the data track (MODE1/2352) is turned into a plain ISO and unpacked to files/; the
   BIN/CUE stay as the master copy, the temporary ISO is removed.

Nothing is deleted unless its comparison came out identical. Uses Windows' tar.exe (libarchive: 7z, ISO)."""
import hashlib, os, shutil, subprocess, sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DATA = os.path.join(HERE, 'data')
TAR = os.path.join(os.environ.get('SystemRoot', r'C:\Windows'), 'System32', 'tar.exe')


def untar(archive, dest):
    os.makedirs(dest, exist_ok=True)
    subprocess.run([TAR, '-xf', archive, '-C', dest], check=True)


def tree(root):
    out = {}
    for d, _, files in os.walk(root):
        for f in files:
            p = os.path.join(d, f)
            h = hashlib.sha256()
            with open(p, 'rb') as fh:
                for b in iter(lambda: fh.read(1 << 22), b''):
                    h.update(b)
            out[os.path.relpath(p, root).replace('\\', '/').lower()] = h.hexdigest()
    return out


def music():
    m = os.path.join(DATA, 'music')
    a7, b7 = os.path.join(m, 'khg_music.7z'), os.path.join(m, 'UMX_Project.7z')
    if not (os.path.exists(a7) and os.path.exists(b7)):
        print('music: archives not both here, skipped')
        return
    a, b = os.path.join(m, '_khg_music'), os.path.join(m, '_UMX_Project')
    untar(a7, a)
    untar(b7, b)
    ta, tb = tree(a), tree(b)
    if ta == tb:
        for name in os.listdir(a):
            shutil.move(os.path.join(a, name), os.path.join(m, name))
        os.rmdir(a)
        shutil.rmtree(b)
        os.remove(a7)
        os.remove(b7)
        print('music: the two archives hold the same %d files; one copy kept, both .7z removed' % len(ta))
    else:
        only_a, only_b = sorted(set(ta) - set(tb)), sorted(set(tb) - set(ta))
        diff = sorted(k for k in set(ta) & set(tb) if ta[k] != tb[k])
        print('music: archives DIFFER, both kept unpacked: only khg_music %s, only UMX_Project %s, differ %s'
              % (only_a, only_b, diff))


def indeo():
    d = os.path.join(DATA, 'indeo')
    z = os.path.join(d, 'indeo.7z')
    if not os.path.exists(z):
        print('indeo: no indeo.7z, skipped')
        return
    x = os.path.join(DATA, '_indeo7z')
    untar(z, x)
    tx, td = tree(x), tree(d)
    missing = sorted(k for k in tx if td.get(k) != tx[k])
    shutil.rmtree(x)
    if not missing:
        os.remove(z)
        print('indeo: all %d members of indeo.7z are the loose files beside it; indeo.7z removed' % len(tx))
    else:
        print('indeo: indeo.7z kept, these members are not among the loose files: %s' % missing)


def disc(name):
    d = os.path.join(DATA, name)
    files = os.path.join(d, 'files')
    if os.path.isdir(files):
        print('%s: files/ already there, skipped' % name)
        return
    bins = sorted(f for f in os.listdir(d) if f.lower().endswith('.bin'))
    track1 = next(f for f in bins if '(Track' not in f or '(Track 1)' in f)
    with open(os.path.join(d, track1), 'rb') as src:
        def read(lba, length):                          # MODE1: 12 sync + 4 header, 2048 data, 288 EDC/ECC
            out = bytearray()
            while len(out) < length:
                src.seek(lba * 2352 + 16)
                out += src.read(2048)
                lba += 1
            return bytes(out[:length])

        root = joliet = None                            # volume descriptors from sector 16; Joliet has long names
        for s in range(16, 32):
            vd = read(s, 2048)
            if vd[0] == 255:
                break
            if vd[0] == 1:
                root = vd[156:190]
            if vd[0] == 2 and vd[88:91] in (b'%/@', b'%/C', b'%/E'):
                joliet = vd[156:190]

        def walk(rec, dest):
            os.makedirs(dest, exist_ok=True)
            lba, size = int.from_bytes(rec[2:6], 'little'), int.from_bytes(rec[10:14], 'little')
            data, i = read(lba, size), 0
            while i < size:
                n = data[i]
                if n == 0:                              # records do not cross sectors: go to the next one
                    i = (i // 2048 + 1) * 2048
                    continue
                r = data[i:i + n]
                i += n
                raw = r[33:33 + r[32]]
                if raw in (b'\x00', b'\x01'):
                    continue
                fname = (raw.decode('utf-16-be') if joliet else raw.decode('latin-1')).split(';')[0]
                if r[25] & 2:
                    walk(r, os.path.join(dest, fname))
                else:
                    flba, fsize = int.from_bytes(r[2:6], 'little'), int.from_bytes(r[10:14], 'little')
                    with open(os.path.join(dest, fname), 'wb') as dst:
                        left = fsize
                        while left > 0:
                            chunk = min(left, 2048 * 512)
                            dst.write(read(flba, chunk))
                            flba += chunk // 2048
                            left -= chunk

        walk(joliet or root, files)
    n = sum(len(f) for _, _, f in os.walk(files))
    size = sum(os.path.getsize(os.path.join(r, f)) for r, _, fs in os.walk(files) for f in fs)
    print('%s: %s -> files/: %d files, %d MB' % (name, track1, n, size >> 20))


music()
indeo()
disc('cd1')
disc('cd2')

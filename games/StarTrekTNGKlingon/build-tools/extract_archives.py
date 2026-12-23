"""extract_archives.py [--delete]: unpack the downloaded zips in this game folder into data/, one at a time.

Each member is written without the zip's top folder, then read back from disk and compared with the zip's own
size and CRC32. With --delete a zip is removed once every member of it checked out (the disk has no room for
both). Stops before a zip that would leave less than MARGIN free. Thumbs.db is skipped."""
import os, shutil, sys, zipfile, zlib

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DATA = os.path.join(HERE, 'data')
MARGIN = 200 << 20
PREFIX = 'Star-Trek-The-Next-Generation-Klingon-Honor-Guard_'
DEST = [                                             # smallest first
    ('Patch_Win_EN_Life-Support-Patches.zip', 'patches/life-support'),
    ('Patch_Win_EN_Patch-v11.zip', 'patches/v1.1'),
    ('Misc_Win_EN_Indeo-Video-Codec.zip', 'indeo'),
    ('Win_EN_CD1-US-Edition.zip', 'cd1'),
    ('Win_EN_CD2-US-Edition.zip', 'cd2'),
    ('Misc_Win_EN_UMX-Project-Music-without-CD.zip', 'music'),
]


def crc_of(path):
    c = 0
    with open(path, 'rb') as f:
        for b in iter(lambda: f.read(1 << 22), b''):
            c = zlib.crc32(b, c)
    return c & 0xffffffff


def main():
    delete = '--delete' in sys.argv
    for name, dest in DEST:
        zpath = os.path.join(HERE, PREFIX + name)
        if not os.path.exists(zpath):
            print('-- %s: not here, skipped' % name)
            continue
        out = os.path.join(DATA, *dest.split('/'))
        with zipfile.ZipFile(zpath) as z:
            members = [i for i in z.infolist() if not i.is_dir() and os.path.basename(i.filename).lower() != 'thumbs.db']
            need = sum(i.file_size for i in members)
            free = shutil.disk_usage(HERE).free
            if free - need < MARGIN:
                print('STOP %s: needs %d MB, %d MB free' % (name, need >> 20, free >> 20))
                return 1
            bad = 0
            for i in members:
                rel = i.filename.split('/', 1)[1]        # drop the zip's top folder
                target = os.path.join(out, *rel.split('/'))
                os.makedirs(os.path.dirname(target), exist_ok=True)
                with z.open(i) as src, open(target, 'wb') as dst:
                    shutil.copyfileobj(src, dst, 1 << 22)
                if os.path.getsize(target) != i.file_size or crc_of(target) != i.CRC:
                    print('   BAD %s' % rel)
                    bad += 1
        print('## %s -> data/%s: %d files, %d MB, %d bad' % (name, dest, len(members), need >> 20, bad))
        if bad:
            return 1
        if delete:
            os.remove(zpath)
            print('   zip deleted')
    return 0


sys.exit(main())

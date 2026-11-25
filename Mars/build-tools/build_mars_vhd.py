"""MARS (Engine Technology, 1996, DOS) on the MiSTer's ao486 core: the hard-disk image.

A fresh FAT16 image (mars.vhd) in the layout of the SS1's other ao486 games (games/AO486/media/<game>/):
the DOS system and its folders (DOS, DRIVERS, MISTER, UTIL) copied from an existing image of Jess's
(mad dog's: MS-DOS 6.22 with the ao486 CD-ROM driver VIDE-CDD.SYS, MSCDEX, the MiSTer tools), the whole
CD copied to C:\\MARS (the game reads mars.mad and the .anm files from C: and wants a CD-ROM drive: the ISO
is mounted as D: by the menu entry), CONFIG.SYS/AUTOEXEC.BAT that boot straight into the game.
The DOS files are Jess's own copy for his own machine; the image is not for distribution.
usage: build_mars_vhd.py <template.vhd> <CD folder> <out.vhd> [MiB]"""
import os, sys, importlib.util
here = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location('fat16img', os.path.join(here, 'fat16img.py')); fat = importlib.util.module_from_spec(spec); spec.loader.exec_module(fat)
tpl, cd, out = sys.argv[1], sys.argv[2], sys.argv[3]; mib = int(sys.argv[4]) if len(sys.argv) > 4 else 160

src = fat.Fat16(tpl)
mbr = src._read(0, 1); vbr = src._read(src.p0, 1)
if os.path.exists(out): os.remove(out)
fat.new_image(out, mib, mbr, vbr)
dst = fat.Fat16(out, True)

def get(path):
    e = src.lookup(path); assert e, path; return src.read_file(e)
def copy_tree(path, dirstart):
    e = src.lookup(path)
    for name, attr, start, size, *_ in src.entries(src.dirsecs(e[2])):
        if name in ('.', '..'): continue
        if attr & 0x10: copy_tree(path + '/' + name, dst.make_dir(dirstart, name))
        else: dst.write_file(dirstart, name, src.read_file((name, attr, start, size)))

# the system files first: the DOS 6 boot sector wants IO.SYS and MSDOS.SYS as the first two root entries, IO.SYS contiguous
dst.write_file(0, 'IO.SYS', get('/IO.SYS'), 0x27); dst.write_file(0, 'MSDOS.SYS', get('/MSDOS.SYS'), 0x27)
dst.write_file(0, 'COMMAND.COM', get('/COMMAND.COM'))
for d in ('DOS', 'DRIVERS', 'MISTER', 'UTIL'):
    if src.lookup('/' + d): copy_tree('/' + d, dst.make_dir(0, d)); print('copied', d)
config = (
    'DEVICE=C:\\DOS\\HIMEM.SYS /TESTMEM:OFF\r\n'
    'DEVICE=C:\\DOS\\EMM386.EXE RAM I=B000-B7FF 8192 FRAME=D000 D=256 I=C800-CDFF X=CE00-CFFF I=D000-EFFF\r\n'
    'BUFFERS=20,0\r\nFILES=30\r\nDOS=HIGH,UMB\r\nLASTDRIVE=Z\r\nFCBS=4,0\r\n'
    'DEVICEHIGH /L:2,11264 =C:\\DRIVERS\\VIDE-CDD.SYS /D:MSCD001\r\n')
autoexec = (
    '@ECHO OFF\r\nSET BLASTER=A220 I5 D1 H5 P330 T6\r\nSET MIDI=SYNTH:1 MAP:E\r\n'
    'LH /L:3,28032 C:\\DOS\\MSCDEX.EXE /D:MSCD001 /L:D\r\n'
    'LH /L:0;2,3328 /S C:\\DRIVERS\\CTMOUSE\r\n'
    'SET PATH=C:\\DOS;C:\\MISTER;C:\\UTIL\r\nPROMPT $P$G\r\n'
    'C:\r\nCD \\MARS\r\nMARS.EXE\r\n')
dst.write_file(0, 'CONFIG.SYS', config.encode('latin1')); dst.write_file(0, 'AUTOEXEC.BAT', autoexec.encode('latin1'))
# the game: the CD's files (not the SciTech Display Doctor folder), upper-case 8.3 names
mars = dst.make_dir(0, 'MARS'); n = 0; total = 0
for name in sorted(os.listdir(cd)):
    p = os.path.join(cd, name)
    if os.path.isdir(p): continue
    base, _, ext = name.upper().partition('.')
    if len(base) > 8 or len(ext) > 3 or ' ' in name: print('skipped (not 8.3):', name); continue
    data = open(p, 'rb').read(); dst.write_file(mars, base + ('.' + ext if ext else ''), data); n += 1; total += len(data)
dst.flush_fat()
print('MARS: %d files, %.1f MB; image %s' % (n, total / 1e6, out))
chk = fat.Fat16(out)
print('root:', [e[0] for e in chk.entries(chk.dirsecs(0))][:8], '| free clusters', sum(1 for c in range(2, chk.nclus + 2) if chk.fatget(c) == 0), 'of', chk.nclus)
m = chk.lookup('/MARS'); print('MARS dir entries:', len(chk.entries(chk.dirsecs(m[2]))) - 2)

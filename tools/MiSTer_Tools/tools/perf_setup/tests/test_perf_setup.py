# perf_setup test (WindyCityJess, written with AI assistance, 2026-12-22): no network and no real perf. The test
# builds two small Debian packages itself (ar + data.tar.xz), points perf_setup at them and checks: files and
# links are taken out, a library the machine has is left out and a forced one is not, a package with a wrong
# checksum is refused, a failed start installs nothing, a second try with every library is made, --remove works.
# Writes only under /tmp/perf_setup_test (PERF_SETUP_WORK to change). Runs on the MiSTer and on a PC:
#   python3 tests/test_perf_setup.py    (set PERF_SETUP_HELPER if perf_setup.py is elsewhere)
import contextlib
import hashlib
import io
import lzma
import os
import shutil
import sys
import tarfile

HELPER = os.environ.get('PERF_SETUP_HELPER', '/media/fat/Scripts/.config/perf_setup')
WORK = os.path.join(os.environ.get('PERF_SETUP_WORK', '/tmp'), 'perf_setup_test')
sys.dont_write_bytecode = True
sys.path.insert(0, HELPER)
import perf_setup as ps  # noqa: E402

shutil.rmtree(WORK, ignore_errors=True)
os.makedirs(WORK + '/syslib')


def deb(files, links=()):
    """A .deb with the given files {path: bytes} and links (path, target)."""
    raw = io.BytesIO()
    with tarfile.open(fileobj=raw, mode='w') as t:
        for path, data in files.items():
            info = tarfile.TarInfo('./' + path)
            info.size = len(data)
            t.addfile(info, io.BytesIO(data))
        for path, target in links:
            info = tarfile.TarInfo('./' + path)
            info.type = tarfile.SYMTYPE
            info.linkname = target
            t.addfile(info)
    out = b'!<arch>\n'
    for name, body in (('debian-binary', b'2.0\n'), ('control.tar.xz', lzma.compress(b'x')),
                       ('data.tar.xz', lzma.compress(raw.getvalue()))):
        out += ('%-16s%-12s%-6s%-6s%-8s%-10d`\n' % (name, '0', '0', '0', '100644', len(body))).encode() + body
        out += b'\n' if len(body) & 1 else b''
    return out


def entry(name, data, member):
    return {'deb': 'pool/' + name, 'sha256': hashlib.sha256(data).hexdigest(), 'size': len(data), 'member': member}


PERF = deb({'usr/bin/perf_5.10': b'perf program'})
LIBS = deb({'usr/lib/libone-1.2.so': b'one', 'usr/lib/libtwo.so.2': b'two', 'usr/lib/libforced.so.1': b'forced'},
           links=[('usr/lib/libone.so.1', 'libone-1.2.so')])
SERVER = {'pool/perf.deb': PERF, 'pool/libs.deb': LIBS}
table = {'release': 'test', 'version': '5.10-test', 'system': [], 'force': ['libforced.so.1'],
         'perf': entry('perf.deb', PERF, './usr/bin/perf_5.10'),
         'libs': {'libone.so.1': entry('libs.deb', LIBS, './usr/lib/libone.so.1'),      # a link in the package
                  'libtwo.so.2': entry('libs.deb', LIBS, './usr/lib/libtwo.so.2'),
                  'libforced.so.1': entry('libs.deb', LIBS, './usr/lib/libforced.so.1')}}
# the "machine" has libtwo and libforced
for so in ('libtwo.so.2', 'libforced.so.1'):
    open(WORK + '/syslib/' + so, 'w').close()

fetched = []
ps.fetch = lambda path: (fetched.append(path), SERVER[path])[1]
ps.load_table = lambda: table
ps.machine_ok = lambda: None
ps.LIB_DIRS = [WORK + '/syslib']
ps.DEST = WORK + '/card/perf'
ps.TMP = WORK + '/tmp'
os.makedirs(WORK + '/card')
start_results = []
ps.starts = lambda folder: start_results.pop(0) if start_results else (True, 'perf version 5.10-test')


def run(*args):
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        rc = ps.install(*args)
    return rc, out.getvalue()


# 1. a normal install: libone (missing here) and libforced come from Debian, libtwo is the machine's own
rc, text = run(False)
assert rc == 0, text
assert sorted(os.listdir(ps.DEST + '/lib')) == ['libforced.so.1', 'libone.so.1'], os.listdir(ps.DEST + '/lib')
assert open(ps.DEST + '/lib/libone.so.1', 'rb').read() == b'one'          # the link was followed
assert open(ps.DEST + '/perf.bin', 'rb').read() == b'perf program'
assert 'exec env LD_LIBRARY_PATH' in open(ps.DEST + '/perf').read()
assert 'libforced.so.1 libone.so.1' in open(ps.DEST + '/README.txt').read()
assert sorted(fetched) == ['pool/libs.deb', 'pool/perf.deb'], fetched    # each package once
assert not os.path.exists(ps.TMP)
print('install: OK')

# 2. it does not start with the machine's libraries: second try with all of them
start_results[:] = [(False, 'version `X_2.0\' not found'), (True, 'perf version 5.10-test')]
rc, text = run(False)
assert rc == 0 and 'trying again with every library' in text, text
assert sorted(os.listdir(ps.DEST + '/lib')) == ['libforced.so.1', 'libone.so.1', 'libtwo.so.2']
print('second try with every library: OK')

# 3. it never starts: nothing is installed, what was there stays
before = sorted(os.listdir(ps.DEST + '/lib'))
start_results[:] = [(False, 'no'), (False, 'still no')]
rc, text = run(False)
assert rc == 2 and 'Nothing was installed' in text, text
assert sorted(os.listdir(ps.DEST + '/lib')) == before
print('failed start installs nothing: OK')

# 4. a package that is not the one the table names
shutil.rmtree(ps.TMP, ignore_errors=True)
SERVER['pool/libs.deb'] = LIBS + b'tampered'
rc, text = run(False)
assert rc == 2 and 'not the file' in text and 'Nothing was installed' in text, text
SERVER['pool/libs.deb'] = LIBS
print('wrong checksum refused: OK')

# 5. a normal install again puts the folder right (libtwo goes), then --remove
rc, text = run(False)
assert rc == 0 and sorted(os.listdir(ps.DEST + '/lib')) == ['libforced.so.1', 'libone.so.1'], text
with contextlib.redirect_stdout(io.StringIO()):
    assert ps.remove() == 0
assert not os.path.exists(ps.DEST)
shutil.rmtree(WORK, ignore_errors=True)
print('PASS')

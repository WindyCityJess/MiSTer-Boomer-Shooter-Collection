#!/usr/bin/env python3
# perf_setup helper (perf_setup.py)
#
# Puts perf, Linux's profiler, on the MiSTer: /media/fat/perf/perf. MiSTer's Linux has the kernel side of perf
# (perf events) but no perf program, no compiler and no package manager. Debian 11 "bullseye" was built against
# glibc 2.31, the C library MiSTer's Linux has, so its ARM (armhf) perf runs here as it is. This script downloads
# Debian's own packages from Debian's servers, checks each against the SHA256 recorded in perf_table.json (taken
# from Debian's package index), and takes out of them the perf program and only those libraries the MiSTer lacks.
# Nothing outside the perf folder is written, nothing is started at boot, and no Debian file is shipped with this
# tool: they come from Debian.
#
# Exit codes: 0 = done, 1 = not possible on this machine, 2 = failed (nothing was changed).
# Usage: perf_setup.py            install, or put right what is missing
#        perf_setup.py --check    say what is installed, change nothing
#        perf_setup.py --all      bring every library from Debian, also those the MiSTer has (but never the C library)
#        perf_setup.py --remove   delete the perf folder
# For tests: PERF_SETUP_DIR (the folder instead of /media/fat/perf), PERF_SETUP_TMP (instead of /tmp/perf_setup).

import hashlib
import io
import json
import lzma
import gzip
import os
import shutil
import ssl
import subprocess
import sys
import tarfile
import urllib.request

VERSION = '1.0.0'
HERE = os.path.dirname(os.path.abspath(__file__))
TABLE = os.path.join(HERE, 'perf_table.json')
DEST = os.environ.get('PERF_SETUP_DIR', '/media/fat/perf')
TMP = os.environ.get('PERF_SETUP_TMP', '/tmp/perf_setup')
MIRRORS = ['https://deb.debian.org/debian/', 'https://archive.debian.org/debian/']
CERTS = [os.environ.get('SSL_CERT_FILE', ''), '/media/fat/Scripts/.config/downloader/cacert.pem',
         '/etc/ssl/certs/cacert.pem']
LIB_DIRS = ['/lib', '/usr/lib']
NEED_MB = 25

START = '''#!/bin/sh
# perf for this MiSTer (perf_setup %(version)s): Debian 11 (bullseye) armhf linux-perf %(perf)s with the libraries
# the MiSTer lacks, in this folder. See README.txt. Its data and settings go to /tmp, not the SD card.
D=$(dirname "$(readlink -f "$0")")
[ -n "$HOME" ] && [ "$HOME" != / ] || export HOME=/tmp
exec env LD_LIBRARY_PATH=$D/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH} $D/perf.bin "$@"
'''

README = '''perf on this MiSTer (installed by perf_setup %(version)s)

What it is
  Linux's profiler: shows where a program, or the whole machine, spends its processor time.
  perf.bin is /usr/bin/perf_5.10 of Debian 11 "bullseye", package linux-perf-5.10 %(perf)s, armhf. Debian 11's
  programs are built against glibc 2.31, the MiSTer's own. lib/ holds the libraries of the same Debian release
  that this MiSTer does not have:
  %(libs)s
  Every package was downloaded from Debian and checked against the SHA256 of Debian's package index.

How to use it (over SSH)
  /media/fat/perf/perf top -e cpu-clock                      the whole machine, live
  /media/fat/perf/perf record -e cpu-clock -F 999 -g -o /tmp/perf.data -p <pid> -- sleep 10
  /media/fat/perf/perf report -i /tmp/perf.data --stdio --no-children --sort dso,symbol -g none | head -n 60
  /media/fat/perf/perf stat -p <pid> -- sleep 10
  /media/fat/perf/perf stat -e raw_syscalls:sys_enter -p <pid> -- sleep 5      system calls made

  Always give record and top "-e cpu-clock": the DE10-Nano's processor counter counts (perf stat works) but
  raises no interrupt, so the default event records no samples. "perf trace" prints nothing here.
  Keep perf.data in /tmp. A program needs its symbols (not stripped) for function names; the kernel's names come
  from /proc/kallsyms.

Nothing else on the card was changed: no file outside this folder, nothing started at boot.
To remove it: run perf_setup.py --remove, or delete this folder.

Licenses: perf is part of the Linux kernel (GPL-2.0); the libraries have their own (LGPL, GPL, BSD, MIT, Artistic).
Their sources: https://deb.debian.org/debian (or https://archive.debian.org/debian), release bullseye.
'''


def say(text):
    print(text, flush=True)


def load_table():
    with open(TABLE, encoding='utf-8') as f:
        return json.load(f)


def ssl_context():
    for path in CERTS:
        if path and os.path.isfile(path):
            try:
                return ssl.create_default_context(cafile=path)
            except (OSError, ssl.SSLError):
                pass
    return ssl.create_default_context()


def fetch(path):
    """A file of Debian's archive (path from the archive's top), from the first mirror that has it."""
    last = None
    for mirror in MIRRORS:
        try:
            req = urllib.request.Request(mirror + path, headers={'User-Agent': 'perf_setup/' + VERSION})
            with urllib.request.urlopen(req, timeout=60, context=ssl_context()) as r:
                return r.read()
        except Exception as ex:  # the next mirror
            last = ex
    raise OSError('could not download %s: %s' % (path, last))


def get_deb(entry):
    """The package's bytes, from the cache or Debian, checked against the table's size and SHA256."""
    os.makedirs(TMP, exist_ok=True)
    cached = os.path.join(TMP, os.path.basename(entry['deb']))
    data = None
    if os.path.isfile(cached):
        with open(cached, 'rb') as f:
            data = f.read()
        if hashlib.sha256(data).hexdigest() != entry['sha256']:
            data = None
    if data is None:
        say('  downloading %s (%d KB)' % (os.path.basename(entry['deb']), entry['size'] // 1024))
        data = fetch(entry['deb'])
        if len(data) != entry['size'] or hashlib.sha256(data).hexdigest() != entry['sha256']:
            raise OSError('%s is not the file Debian\'s index names (size or SHA256 differ): not used'
                          % os.path.basename(entry['deb']))
        with open(cached, 'wb') as f:
            f.write(data)
    return data


def deb_data(deb):
    """The data archive of a .deb (an ar archive) as a tarfile."""
    if deb[:8] != b'!<arch>\n':
        raise OSError('not a Debian package')
    pos = 8
    while pos + 60 <= len(deb):
        name = deb[pos:pos + 16].decode('ascii', 'replace').strip().rstrip('/')
        size = int(deb[pos + 48:pos + 58].decode('ascii').strip())
        body = deb[pos + 60:pos + 60 + size]
        if name.startswith('data.tar'):
            if name.endswith('.xz'):
                body = lzma.decompress(body)
            elif name.endswith('.gz'):
                body = gzip.decompress(body)
            elif name != 'data.tar':
                raise OSError('package data in a format this script does not read: ' + name)
            return tarfile.open(fileobj=io.BytesIO(body))
        pos += 60 + size + (size & 1)
    raise OSError('no data in the package')


def member_bytes(tar, member):
    """A file of the package by its path; a link there is followed."""
    for _ in range(8):
        info = tar.getmember(member)
        if info.isfile():
            return tar.extractfile(info).read()
        if not (info.issym() or info.islnk()):
            break
        link = info.linkname
        member = './' + os.path.normpath(link.lstrip('./') if info.islnk() or link.startswith('/')
                                         else os.path.join(os.path.dirname(member), link))
    raise OSError('%s is not a file in the package' % member)


def have(soname):
    return any(os.path.exists(os.path.join(d, soname)) for d in LIB_DIRS)


def wanted(table, everything):
    """The libraries to bring from Debian: those the MiSTer lacks, those that must be Debian's, or all."""
    return [so for so in sorted(table['libs']) if everything or so in table['force'] or not have(so)]


def build(table, stage, everything):
    """perf and the wanted libraries into the folder stage. Returns the libraries brought."""
    shutil.rmtree(stage, ignore_errors=True)
    os.makedirs(os.path.join(stage, 'lib'))
    tars = {}

    def take(entry, target):
        if entry['deb'] not in tars:
            tars[entry['deb']] = deb_data(get_deb(entry))
        with open(target, 'wb') as f:
            f.write(member_bytes(tars[entry['deb']], entry['member']))

    take(table['perf'], os.path.join(stage, 'perf.bin'))
    libs = wanted(table, everything)
    for so in libs:
        take(table['libs'][so], os.path.join(stage, 'lib', so))
    words = {'version': VERSION, 'perf': table['version'], 'libs': ' '.join(libs) or '(none)'}
    with open(os.path.join(stage, 'perf'), 'w', newline='\n') as f:
        f.write(START % words)
    with open(os.path.join(stage, 'README.txt'), 'w', newline='\n') as f:
        f.write(README % words)
    with open(os.path.join(stage, 'installed.json'), 'w', newline='\n') as f:
        json.dump({'perf_setup': VERSION, 'perf': table['version'], 'libs': libs}, f)
    for name in ('perf', 'perf.bin'):
        os.chmod(os.path.join(stage, name), 0o755)
    return libs


def starts(folder):
    """(True, version line) if perf of that folder runs here, else (False, what the loader said)."""
    try:
        r = subprocess.run(['sh', os.path.join(folder, 'perf'), '--version'], capture_output=True, text=True, timeout=30)
    except (OSError, subprocess.TimeoutExpired) as ex:
        return False, str(ex)
    out = (r.stdout + r.stderr).strip()
    return (r.returncode == 0 and 'perf version' in out), out


def machine_ok():
    """None if perf can run here, else the reason."""
    if os.uname().machine not in ('armv7l', 'armv8l'):
        return 'this is not a MiSTer\'s ARM processor (%s)' % os.uname().machine
    try:
        libc = os.confstr('CS_GNU_LIBC_VERSION').split()[-1]
        if tuple(int(x) for x in libc.split('.')[:2]) < (2, 28):
            return 'the C library here is %s; Debian 11\'s perf needs 2.28 or later' % libc
    except (ValueError, OSError, AttributeError, IndexError):
        pass
    if not os.path.exists('/proc/sys/kernel/perf_event_paranoid'):
        return 'this kernel was built without perf events, so perf has nothing to measure with'
    return None


def check():
    try:
        with open(os.path.join(DEST, 'installed.json'), encoding='utf-8') as f:
            info = json.load(f)
    except (OSError, ValueError):
        info = None
    if not os.path.isfile(os.path.join(DEST, 'perf.bin')):
        say('perf is not installed (%s).' % DEST)
        return 0
    ok, out = starts(DEST)
    say('%s: %s' % (DEST, out if ok else 'does NOT start: ' + out))
    if info:
        say('installed by perf_setup %s; libraries from Debian: %s' % (info.get('perf_setup'), ' '.join(info.get('libs', [])) or '(none)'))
    else:
        say('not installed by perf_setup (no installed.json).')
    return 0


def remove():
    if os.path.isdir(DEST):
        shutil.rmtree(DEST)
        say('Removed %s.' % DEST)
    else:
        say('Nothing to remove (%s).' % DEST)
    shutil.rmtree(TMP, ignore_errors=True)
    return 0


def install(everything):
    say('perf_setup %s' % VERSION)
    reason = machine_ok()
    if reason:
        say('perf cannot be used here: %s.' % reason)
        return 1
    table = load_table()
    parent = os.path.dirname(DEST.rstrip('/')) or '/'
    os.makedirs(parent, exist_ok=True)
    free = shutil.disk_usage(parent).free // (1 << 20)
    if free < NEED_MB:
        say('Only %d MB free in %s; %d MB are needed.' % (free, parent, NEED_MB))
        return 1
    stage = os.path.join(TMP, 'stage')
    try:
        say('perf %s of Debian 11 (bullseye), from Debian\'s servers:' % table['version'])
        libs = build(table, stage, everything)
        ok, out = starts(stage)
        if not ok and not everything:
            say('  it does not start with this MiSTer\'s own libraries:')
            say('    ' + out.replace('\n', '\n    '))
            say('  trying again with every library from Debian')
            libs = build(table, stage, True)
            ok, out = starts(stage)
        if not ok:
            say('perf does not start here:')
            say('  ' + out.replace('\n', '\n  '))
            say('Nothing was installed.')
            return 2
    except (OSError, KeyError, ValueError, tarfile.TarError, lzma.LZMAError) as ex:
        say('Failed: %s' % ex)
        say('Nothing was installed.')
        return 2
    # the folder is replaced whole: a library no longer wanted must not stay
    new = DEST.rstrip('/') + '.new'
    shutil.rmtree(new, ignore_errors=True)
    shutil.copytree(stage, new)
    shutil.rmtree(DEST, ignore_errors=True)
    os.rename(new, DEST)
    subprocess.run(['sync'])
    shutil.rmtree(TMP, ignore_errors=True)
    size = sum(os.path.getsize(os.path.join(d, f)) for d, _, fs in os.walk(DEST) for f in fs) / 1e6
    say('')
    say('Installed: %s (%.1f MB), %s' % (DEST, size, out))
    say('Libraries from Debian: %s' % (' '.join(libs) or '(none)'))
    say('')
    say('Use it over SSH, for example:')
    say('  %s/perf top -e cpu-clock' % DEST)
    say('  %s/perf record -e cpu-clock -g -o /tmp/perf.data -p <pid> -- sleep 10' % DEST)
    say('More in %s/README.txt' % DEST)
    return 0


def main():
    if '--check' in sys.argv:
        return check()
    if '--remove' in sys.argv:
        return remove()
    return install('--all' in sys.argv)


if __name__ == '__main__':
    sys.exit(main())

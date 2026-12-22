#!/usr/bin/env python3
# perf_fetch.py <work dir> <file listing the MiSTer's own libraries>: makes a perf for the MiSTer (ARM, glibc 2.31)
# from Debian 11 "bullseye" armhf packages, whose programs were built against the same glibc 2.31. Run in WSL.
#   1. the package index (main, binary-armhf), from deb.debian.org or archive.debian.org
#   2. linux-perf-5.10 and the packages it depends on (not the C library's own), each checked against the index's SHA256
#   3. unpacked with dpkg-deb -x (no root needed)
#   4. out/perf.bin and out/lib/: the libraries perf needs that the MiSTer does not have (closure of DT_NEEDED)
# perf's user-space version need not match the kernel's: the perf_event interface is stable.
import hashlib
import lzma
import os
import re
import subprocess
import sys
import urllib.request

WORK = sys.argv[1]
HAVE = set(open(sys.argv[2]).read().split())
MIRRORS = ['https://deb.debian.org/debian', 'https://archive.debian.org/debian']
SKIP = {'libc6', 'libgcc-s1', 'gcc-10-base', 'libc-bin', 'debconf', 'dpkg', 'perl-base', 'libstdc++6'}
# brought along although the MiSTer has a library of that name: Debian's libperl wants libxcrypt's libcrypt
# (version XCRYPT_2.0), the MiSTer's is glibc's own. Only perf sees it (LD_LIBRARY_PATH of its start script).
FORCE = {'libcrypt.so.1'}
READELF = os.path.expanduser('~/ionfury/bin/arm-linux-gnueabihf-readelf')
os.makedirs(WORK + '/debs', exist_ok=True)


def get(url):
    req = urllib.request.Request(url, headers={'User-Agent': 'perf_fetch'})
    with urllib.request.urlopen(req, timeout=120) as r:
        return r.read()


mirror = None
for m in MIRRORS:
    try:
        raw = get(m + '/dists/bullseye/main/binary-armhf/Packages.xz')
        mirror = m
        break
    except Exception as ex:
        print('index not at %s: %s' % (m, ex))
if not mirror:
    sys.exit('no package index')
print('index from', mirror, len(raw), 'bytes')
pkgs = {}
for block in lzma.decompress(raw).decode('utf-8', 'replace').split('\n\n'):
    f = dict(re.findall(r'^([A-Za-z0-9-]+): (.*)$', block, re.M))
    if 'Package' in f:
        pkgs[f['Package']] = f
provides = {}
for name, f in pkgs.items():
    for p in re.split(r',\s*', f.get('Provides', '')):
        if p:
            provides.setdefault(p.split()[0], name)

todo, done = ['linux-perf-5.10'], []
while todo:
    name = todo.pop()
    name = name if name in pkgs else provides.get(name)
    if not name or name in done or name in SKIP:
        continue
    done.append(name)
    f = pkgs[name]
    for dep in re.split(r',\s*', (f.get('Depends', '') + ', ' + f.get('Pre-Depends', '')).strip(', ')):
        if dep:
            todo.append(re.split(r'[\s(|:]', dep.strip())[0])     # the first alternative
print('packages:', ' '.join(sorted(done)))
root = WORK + '/root'
os.makedirs(root, exist_ok=True)
for name in done:
    f = pkgs[name]
    path = WORK + '/debs/' + os.path.basename(f['Filename'])
    if not os.path.exists(path):
        open(path, 'wb').write(get(mirror + '/' + f['Filename']))
    if hashlib.sha256(open(path, 'rb').read()).hexdigest() != f['SHA256']:
        sys.exit('checksum mismatch: ' + path)
    subprocess.run(['dpkg-deb', '-x', path, root], check=True)
print('all checksums match the index; version', pkgs['linux-perf-5.10']['Version'])

# every library file of the unpacked packages by its name (links followed)
libs = {}
for d, _, files in os.walk(root):
    for fn in files:
        if '.so' in fn:
            libs.setdefault(fn, os.path.join(d, fn))


def needed(path):
    out = subprocess.run([READELF, '-d', path], capture_output=True, text=True).stdout
    return re.findall(r'\(NEEDED\).*\[(.+?)\]', out)


perf = root + '/usr/bin/perf_5.10'
out = WORK + '/out'
subprocess.run(['rm', '-rf', out])
os.makedirs(out + '/lib')
subprocess.run(['cp', perf, out + '/perf.bin'], check=True)
seen, queue, missing = set(), needed(perf), []
while queue:
    so = queue.pop()
    if so in seen:
        continue
    seen.add(so)
    if so in HAVE and so not in FORCE:
        continue                          # the MiSTer's own
    if so not in libs:
        missing.append(so)
        continue
    real = os.path.realpath(libs[so])
    subprocess.run(['cp', real, out + '/lib/' + so], check=True)
    queue += needed(real)
# perf_table.json, for perf_setup.py (MiSTer_Tools), which does the same on the MiSTer itself: every library perf can
# need (the whole closure, also the ones this MiSTer has), each with the package it is in, its SHA256 and the file's
# path inside the package.
import json
owner = {}
for name in done:
    listing = subprocess.run('dpkg-deb --fsys-tarfile %s | tar -t' % (WORK + '/debs/' + os.path.basename(pkgs[name]['Filename'])),
                             shell=True, capture_output=True, text=True).stdout
    for line in listing.split('\n'):
        owner[os.path.normpath(line)] = name


def entry(real):
    rel = os.path.relpath(real, root)
    f = pkgs[owner[rel]]
    return {'deb': f['Filename'], 'sha256': f['SHA256'], 'size': int(f['Size']), 'member': './' + rel}


full, queue2, order = set(), needed(perf), []
while queue2:
    so = queue2.pop(0)
    if so in full:
        continue
    full.add(so)
    if so in libs:
        order.append(so)
        queue2 += needed(os.path.realpath(libs[so]))
CLIB = {'libc.so.6', 'libm.so.6', 'libdl.so.2', 'libpthread.so.0', 'librt.so.1', 'ld-linux-armhf.so.3', 'libgcc_s.so.1',
        'libstdc++.so.6', 'libutil.so.1', 'libresolv.so.2'}
table = {'release': 'bullseye', 'version': pkgs['linux-perf-5.10']['Version'], 'perf': entry(perf),
         'system': sorted(full & CLIB), 'force': sorted(FORCE),
         'libs': {so: entry(os.path.realpath(libs[so])) for so in order if so not in CLIB}}
json.dump(table, open(WORK + '/perf_table.json', 'w'), indent=1, sort_keys=True)
print('table: %d libraries in %d packages; not in any package (the C library family): %s' % (
    len(table['libs']), len({e['deb'] for e in table['libs'].values()}), ' '.join(sorted(full - set(order)))))
print('from the MiSTer itself:', ' '.join(sorted(s for s in seen if s in HAVE and s not in FORCE)))
print('brought along:', ' '.join(sorted(os.listdir(out + '/lib'))))
print('MISSING:', ' '.join(missing) if missing else 'none')
print('size: %.1f MB' % (sum(os.path.getsize(os.path.join(d, f)) for d, _, fs in os.walk(out) for f in fs) / 1e6))

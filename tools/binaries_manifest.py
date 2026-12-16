#!/usr/bin/env python3
"""binaries_manifest.py: write BINARIES.md, the list of every compiled program and core in the repository
(ARM ELF programs, shared libraries, .rbf cores) with its size, SHA-256 and the last commit that changed it.
Run it before a check-in that adds or replaces a binary (WindyCityJess, 2026-12-16: every check-in includes
the binaries it built). Developed with the assistance of AI.
usage: tools/binaries_manifest.py [--check]   (--check: exit 1 when BINARIES.md is out of date)"""
import hashlib
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'BINARIES.md')
SKIP = ('games/UnrealTournament/surrealengine/', 'games/Carmageddon/dethrace/dethrace/', 'games/Turok/turok/lib/')


def git(*a):
    return subprocess.run(['git', '-C', ROOT] + list(a), capture_output=True, text=True, check=True).stdout


def is_binary(path):
    if path.endswith('.rbf'):
        return True
    try:
        with open(os.path.join(ROOT, path), 'rb') as f:
            return f.read(4) == b'\x7fELF'
    except OSError:
        return False


rows = []
for p in git('ls-files', '-z').split('\0'):
    if not p or p.startswith(SKIP) or not os.path.isfile(os.path.join(ROOT, p)) or not is_binary(p):
        continue
    data = open(os.path.join(ROOT, p), 'rb').read()
    last = git('log', '-1', '--format=%h %ad', '--date=short', '--', p).strip() or '(not committed yet)'
    rows.append((p, len(data), hashlib.sha256(data).hexdigest()[:16], last))

lines = ['# Compiled programs and cores', '',
         'Every program and core in the repository, as it goes to the SD card (the folder under `games/<Game>/` mirrors',
         '`/media/fat/`). Written by `tools/binaries_manifest.py`; the SHA-256 is cut to 16 characters. Game data is',
         'never here.', '',
         '| File | Size | SHA-256 | Last changed |', '|---|---:|---|---|']
lines += ['| `%s` | %s | `%s` | %s |' % (p, format(n, ','), h, last) for p, n, h, last in sorted(rows)]
lines += ['', '%d files.' % len(rows), '', '---', '',
          'Part of the [MiSTer Boomer Shooter Collection](README.md). This project was developed with the assistance of AI.', '']
text = '\n'.join(lines)
if '--check' in sys.argv:
    old = open(OUT, encoding='utf-8').read() if os.path.exists(OUT) else ''
    strip = lambda t: [l.rsplit('|', 2)[0] for l in t.splitlines()]   # the commit column changes after committing
    sys.exit(0 if strip(old) == strip(text) else 1)
open(OUT, 'w', encoding='utf-8', newline='\n').write(text)
print('BINARIES.md: %d files' % len(rows))

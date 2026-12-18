#!/usr/bin/env python3
"""binaries_line.py PATH...: puts the BINARIES.md row of each committed binary PATH (repository-relative) in place,
in tools/binaries_manifest.py's format and order, and the count under the table; touches no other row. For
auto_build.ps1, which commits a launcher while other sessions may have programs of their own not committed yet
(binaries_manifest.py would list those too). WindyCityJess, 2026-12-18. Developed with the assistance of AI."""
import hashlib
import os
import re
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
OUT = os.path.join(ROOT, 'BINARIES.md')


def git(*a):
    return subprocess.run(['git', '-C', ROOT] + list(a), capture_output=True, text=True, check=True).stdout


lines = open(OUT, encoding='utf-8').read().split('\n')
for path in sys.argv[1:]:
    git('cat-file', '-e', 'HEAD:' + path)                  # committed (raises when not)
    data = open(os.path.join(ROOT, path), 'rb').read()
    last = git('log', '-1', '--format=%h %ad', '--date=short', '--', path).strip()
    row = '| `%s` | %s | `%s` | %s |' % (path, format(len(data), ','), hashlib.sha256(data).hexdigest()[:16], last)
    lines = [l for l in lines if not l.startswith('| `%s` |' % path)]
    rows = [i for i, l in enumerate(lines) if l.startswith('| `')]
    keys = [lines[i].split('`')[1] for i in rows]
    at = next((rows[k] for k, key in enumerate(keys) if key > path), rows[-1] + 1)
    lines.insert(at, row)
n = sum(1 for l in lines if l.startswith('| `'))
lines = [re.sub(r'^\d+ files\.$', '%d files.' % n, l) for l in lines]
open(OUT, 'w', encoding='utf-8', newline='\n').write('\n'.join(lines))
print('BINARIES.md: %d files' % n)

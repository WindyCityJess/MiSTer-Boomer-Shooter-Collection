#!/usr/bin/env python3
"""make_release_zip.py: one zip of the SD-card folders of every game (each games/<Game>/ mirrors /media/fat/:
_Other/, games/, Scripts/, config/), from the files committed at HEAD. Game data is never in the repository, so
it is never in the zip. Developed with the assistance of AI.
usage: tools/make_release_zip.py <out.zip>"""
import subprocess
import sys
import zipfile

ROOT = subprocess.run(['git', 'rev-parse', '--show-toplevel'], capture_output=True, text=True, check=True).stdout.strip()
out = sys.argv[1]
files = subprocess.run(['git', '-C', ROOT, 'ls-tree', '-r', '-z', '--name-only', 'HEAD', '--', 'games'],
                       capture_output=True, text=True, check=True).stdout.split('\0')
TOPS = ('_Other', 'games', 'Scripts', 'config')
seen = {}
with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for f in files:
        parts = f.split('/')
        if len(parts) < 4 or parts[2] not in TOPS:
            continue
        dest = '/'.join(parts[2:])
        if dest in seen:
            print('skipped, same path in %s and %s: %s' % (seen[dest], parts[1], dest))
            continue
        seen[dest] = parts[1]
        data = subprocess.run(['git', '-C', ROOT, 'show', 'HEAD:' + f], capture_output=True, check=True).stdout
        info = zipfile.ZipInfo(dest)
        mode = 0o755 if dest.endswith(('.sh', '')) and '.' not in dest.rsplit('/', 1)[-1] or dest.endswith('.sh') else 0o644
        info.external_attr = (0o100000 | mode) << 16
        info.compress_type = zipfile.ZIP_DEFLATED
        z.writestr(info, data)
print('%s: %d files' % (out, len(seen)))

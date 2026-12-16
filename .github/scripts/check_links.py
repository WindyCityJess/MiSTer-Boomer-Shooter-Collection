"""Fail when a relative link in the collection's own Markdown (README.md, docs/, games/*/*.md, tools/*.md)
points at a file that does not exist. Engine source trees and upstream copies are not checked."""
import os
import re
import subprocess
import sys

files = subprocess.run(['git', 'ls-files', '-z', '*.md'], capture_output=True, text=True, check=True).stdout.split('\0')


def ours(p):
    parts = p.split('/')
    if len(parts) == 1 or parts[0] == 'docs':
        return True
    if parts[0] == 'games' and len(parts) == 3:
        return True
    if parts[0] == 'tools' and len(parts) <= 3:
        return True
    return False


bad = []
for f in files:
    if not f or not ours(f) or not os.path.exists(f):
        continue
    text = open(f, encoding='utf-8', errors='replace').read()
    text = re.sub(r'```.*?```', '', text, flags=re.S)
    for m in re.finditer(r'\]\(([^)\s]+)\)', text):
        url = m.group(1).split('#')[0]
        if not url or re.match(r'^[a-z]+:', url):
            continue
        p = os.path.normpath(os.path.join(os.path.dirname(f), url))
        if p.startswith('..') or not os.path.exists(p):   # a link out of the repository is broken on GitHub too
            bad.append('%s: %s' % (f, m.group(1)))
for b in bad:
    print('broken link', b)
print('%d broken link(s)' % len(bad))
sys.exit(1 if bad else 0)

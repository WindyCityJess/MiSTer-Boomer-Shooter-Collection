"""Fail when a pushed commit by WindyCityJess uses another email address or carries an AI co-author line.
Other authors' commits (engine histories merged in) are not checked.
usage: check_commits.py <before sha or empty> <after sha>"""
import re
import subprocess
import sys

before, after = (sys.argv[1:3] + ['', ''])[:2]
NOREPLY = '4925666+windycityjess@users.noreply.github.com'
if not before or set(before) == {'0'}:
    rng = [after, '-n', '20']
else:
    rng = ['%s..%s' % (before, after)]
try:
    out = subprocess.run(['git', 'log', '--format=%H%x00%an%x00%ae%x00%cn%x00%ce%x00%B%x1e'] + rng,
                         capture_output=True, text=True, check=True).stdout
except subprocess.CalledProcessError:   # a force-push: the old tip is gone; check the last 20
    out = subprocess.run(['git', 'log', '--format=%H%x00%an%x00%ae%x00%cn%x00%ce%x00%B%x1e', after, '-n', '20'],
                         capture_output=True, text=True, check=True).stdout
bad = []
for rec in out.split('\x1e'):
    rec = rec.strip('\n')
    if not rec:
        continue
    sha, an, ae, cn, ce, body = rec.split('\x00', 5)
    mine = 'windycityjess' in (an + ae).lower() or 'jess anderson' in an.lower()
    if not mine:
        continue
    if ae.lower() != NOREPLY:
        bad.append('%s: author email %s is not the noreply address' % (sha[:10], ae))
    if re.search(r'^Co-Authored-By:.*(claude|anthropic|copilot|openai|chatgpt)', body, re.I | re.M):
        bad.append('%s: AI co-author line' % sha[:10])
    if re.search(r'Generated with \[?Claude', body, re.I):
        bad.append('%s: "Generated with Claude" line' % sha[:10])
for b in bad:
    print(b)
print('%d problem(s)' % len(bad))
sys.exit(1 if bad else 0)

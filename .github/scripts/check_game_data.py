"""Fail when a commercial game's data files are tracked (WindyCityJess's rule: game data is never committed).
Free data that may ship (Freedoom, the engines' own pk3 files, test levels inside engine sources) is listed in
.github/game-data-allowlist.txt."""
import os
import subprocess
import sys

EXT = {'.wad', '.grp', '.pak', '.art', '.rff', '.gob', '.lfd', '.sin', '.umx', '.unr', '.utx', '.uax', '.u',
       '.pk3', '.pk4', '.lev', '.vol', '.iso', '.cue', '.chd', '.ssi', '.kzp'}
here = os.path.dirname(os.path.abspath(__file__))
allow = set()
with open(os.path.join(here, '..', 'game-data-allowlist.txt'), encoding='utf-8') as f:
    for line in f:
        line = line.strip()
        if line and not line.startswith('#'):
            allow.add(line)
files = subprocess.run(['git', 'ls-files', '-z'], capture_output=True, text=True, check=True).stdout.split('\0')
bad = [p for p in files if p and os.path.splitext(p)[1].lower() in EXT and p not in allow]
for p in bad:
    print('game data? %s (add it to .github/game-data-allowlist.txt only if it is free to share)' % p)
print('%d file(s) flagged' % len(bad))
sys.exit(1 if bad else 0)

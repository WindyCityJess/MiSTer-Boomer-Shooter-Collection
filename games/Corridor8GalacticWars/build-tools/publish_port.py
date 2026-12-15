#!/usr/bin/env python3
"""Publish the built Corridor 8 tree into the collection's jfcorr8/ folder.

    python3 publish_port.py [tree]      (tree: $C8TREE or ~/ionfury/tier2/jfcorr8)

- jfcorr8/src and jfcorr8/CMakeLists.txt become the tree's (the generated port);
- jfcorr8/build-tools becomes a copy of every script the build runs: this folder's
  own scripts and modules, and the shared ones q_c8full.sh / q_padkeys.sh call from
  elsewhere in the collection (in build-tools/shared/), so the published port
  carries the exact scripts that made it. LICENSE is kept.
Run it after q_c8full.sh (2026-12-15: the copy had been filled by hand on 12/03).
"""
import os, re, shutil, sys

HERE = os.path.dirname(os.path.abspath(__file__))
GAME = os.path.dirname(HERE)
REPO = GAME
while not os.path.isfile(os.path.join(REPO, 'tools', 'env.sh')):
    up = os.path.dirname(REPO)
    if up == REPO:
        sys.exit('collection root (tools/env.sh) not found')
    REPO = up
PORT = os.path.join(GAME, 'jfcorr8')
tree = sys.argv[1] if len(sys.argv) > 1 else os.environ.get('C8TREE', os.path.expanduser('~/ionfury/tier2/jfcorr8'))
if not os.path.isfile(os.path.join(tree, 'build', 'jfcorr8')):
    sys.exit('no build in %s: run q_c8full.sh first' % tree)

# 1. the generated source
shutil.rmtree(os.path.join(PORT, 'src'))
shutil.copytree(os.path.join(tree, 'src'), os.path.join(PORT, 'src'))
shutil.copy2(os.path.join(tree, 'CMakeLists.txt'), os.path.join(PORT, 'CMakeLists.txt'))

# 2. the scripts
BT = os.path.join(PORT, 'build-tools')
lic = open(os.path.join(BT, 'LICENSE'), 'rb').read()
shutil.rmtree(BT)
os.makedirs(os.path.join(BT, 'c8'))
open(os.path.join(BT, 'LICENSE'), 'wb').write(lic)
own = 0
for name in sorted(os.listdir(HERE)):
    p = os.path.join(HERE, name)
    if os.path.isfile(p) and name.endswith(('.py', '.sh')):
        shutil.copy2(p, os.path.join(BT, name)); own += 1
for name in sorted(os.listdir(os.path.join(HERE, 'c8'))):
    p = os.path.join(HERE, 'c8', name)
    if os.path.isfile(p) and not name.endswith('.pyc'):
        shutil.copy2(p, os.path.join(BT, 'c8', name)); own += 1

# the shared scripts the drivers call by their collection path
shared = set()
for drv in ('q_c8full.sh', 'q_padkeys.sh'):
    s = open(os.path.join(HERE, drv)).read()
    for m in re.finditer(r'\$EDUKE32/([A-Za-z0-9_./ -]+?\.(?:py|c|sh))', s):
        rel = m.group(1)
        if not rel.startswith('games/Corridor8GalacticWars/'):
            shared.add(rel)
    # q_padkeys.sh runs its patches from the scratch copy; the collection keeps them in shared/jf-mister-tools
    for m in re.finditer(r'\$S/tier2/(patch_[a-z0-9_]+\.py)', s):
        name = m.group(1)
        for cand in ('shared/jf-mister-tools/' + name, 'games/Corridor8GalacticWars/build-tools/' + name):
            if os.path.isfile(os.path.join(REPO, cand)):
                if cand.startswith('shared/'):
                    shared.add(cand)
                break
        else:
            print('note: %s (q_padkeys.sh) has no copy in the collection' % name)
os.makedirs(os.path.join(BT, 'shared'))
seen = {}
for rel in sorted(shared):
    src = os.path.join(REPO, rel)
    if not os.path.isfile(src):
        print('note: %s not found' % rel); continue
    name = os.path.basename(rel)
    if name in seen:
        sys.exit('two shared scripts named %s: %s and %s' % (name, seen[name], rel))
    seen[name] = rel
    shutil.copy2(src, os.path.join(BT, 'shared', name))
with open(os.path.join(BT, 'shared', 'SOURCES.txt'), 'w', newline='\n') as f:
    f.write('Where each shared script lives in the collection (the build runs it from there):\n')
    for name in sorted(seen):
        f.write('%-32s %s\n' % (name, seen[name]))
print('src: %d files; build-tools: %d own, %d shared' % (len(os.listdir(os.path.join(PORT, 'src'))), own, len(seen)))

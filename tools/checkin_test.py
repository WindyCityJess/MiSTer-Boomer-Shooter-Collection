#!/usr/bin/env python3
"""checkin_test.py: tools/checkin.py in a small repository of its own in the temp folder (nothing here is
touched, nothing is pushed). Prints PASS or what went wrong. Developed with the assistance of AI."""
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ELF = b'\x7fELF'
fails = []


def sh(cwd, *a, ok=True):
    r = subprocess.run(list(a), cwd=cwd, capture_output=True, text=True)
    if ok and r.returncode:
        raise SystemExit('setup failed: %s\n%s%s' % (' '.join(a), r.stdout, r.stderr))
    return r


def want(cond, what):
    if not cond:
        fails.append(what)


tmp = tempfile.mkdtemp(prefix='checkin_test_')
try:
    repo = os.path.join(tmp, 'repo')
    os.makedirs(os.path.join(repo, 'tools'))
    os.makedirs(os.path.join(repo, 'games'))
    for f in ('checkin.py', 'binaries_manifest.py'):
        shutil.copy(os.path.join(HERE, f), os.path.join(repo, 'tools', f))
    sh(repo, 'git', 'init', '-q')
    sh(repo, 'git', 'config', 'user.email', '1+tester@users.noreply.github.com')
    sh(repo, 'git', 'config', 'user.name', 'tester')
    open(os.path.join(repo, 'games', 'mine'), 'wb').write(ELF + b'mine 1')
    open(os.path.join(repo, 'games', 'theirs'), 'wb').write(ELF + b'theirs 1')
    open(os.path.join(repo, 'notes.txt'), 'w').write('one\n')
    sh(repo, 'git', 'add', '-A')
    sh(repo, 'git', 'commit', '-q', '-m', 'start')
    sh(repo, sys.executable, 'tools/binaries_manifest.py')
    sh(repo, 'git', 'add', 'BINARIES.md')
    sh(repo, 'git', 'commit', '-q', '-m', 'manifest')
    msg = os.path.join(tmp, 'msg.txt')
    open(msg, 'w').write('mine: second build\n\nbody\n')
    ci = [sys.executable, 'tools/checkin.py', '--no-push', '-m', msg]

    # 1. my program changes; somebody else's program and text file are changed too and are staged
    open(os.path.join(repo, 'games', 'mine'), 'wb').write(ELF + b'mine 2, longer')
    open(os.path.join(repo, 'games', 'theirs'), 'wb').write(ELF + b'theirs 2, not committed')
    open(os.path.join(repo, 'notes.txt'), 'w').write('two\n')
    sh(repo, 'git', 'add', 'notes.txt')
    r = sh(repo, *ci, 'games/mine', ok=False)
    want(r.returncode == 0, 'case 1: exit %d\n%s%s' % (r.returncode, r.stdout, r.stderr))
    log = sh(repo, 'git', 'log', '--format=%s', '-3').stdout.splitlines()
    want(log[0].startswith('BINARIES.md: mine: second build') and log[1] == 'mine: second build', 'case 1: log %r' % log)
    want(sh(repo, 'git', 'show', '--name-only', '--format=', 'HEAD~1').stdout.split() == ['games/mine'], 'case 1: first commit has other files')
    want(sh(repo, 'git', 'show', '--name-only', '--format=', 'HEAD').stdout.split() == ['BINARIES.md'], 'case 1: second commit has other files')
    diff = [l for l in sh(repo, 'git', 'show', '--format=', 'HEAD').stdout.splitlines() if l[:1] in '+-' and l[:3] not in ('+++', '---')]
    want(len(diff) == 2 and all('games/mine' in l for l in diff), 'case 1: manifest diff is not only my row: %r' % diff)
    st = sh(repo, 'git', 'status', '--porcelain').stdout
    want('M  notes.txt' in st and ' M games/theirs' in st and 'BINARIES.md' not in st, 'case 1: the others\' changes were touched: %r' % st)
    want('games/theirs' in r.stdout and 'NOT part of this check-in' in r.stdout, 'case 1: no note about the foreign row')

    # 2. a text file only: one commit, the manifest untouched
    open(os.path.join(repo, 'mine.txt'), 'w').write('hello\n')
    before = sh(repo, 'git', 'rev-list', '--count', 'HEAD').stdout.strip()
    r = sh(repo, *ci, 'mine.txt', ok=False)
    after = sh(repo, 'git', 'rev-list', '--count', 'HEAD').stdout.strip()
    want(r.returncode == 0 and int(after) == int(before) + 1, 'case 2: exit %d, commits %s -> %s\n%s' % (r.returncode, before, after, r.stdout + r.stderr))
    want('BINARIES.md' not in sh(repo, 'git', 'status', '--porcelain').stdout, 'case 2: BINARIES.md left changed')

    # 3. refusals: nothing to commit, AI line in the message, the manifest as a path, a wrong e-mail
    want(sh(repo, *ci, 'mine.txt', ok=False).returncode == 1, 'case 3a: nothing to commit was not refused')
    bad = os.path.join(tmp, 'bad.txt')
    open(bad, 'w').write('x\n\nCo-Authored-By: somebody\n')
    open(os.path.join(repo, 'mine.txt'), 'w').write('hello 2\n')
    want(sh(repo, sys.executable, 'tools/checkin.py', '--no-push', '-m', bad, 'mine.txt', ok=False).returncode == 1, 'case 3b: co-author line was not refused')
    want(sh(repo, *ci, 'BINARIES.md', ok=False).returncode == 1, 'case 3c: BINARIES.md as a path was not refused')
    sh(repo, 'git', 'config', 'user.email', 'real@example.com')
    want(sh(repo, *ci, 'mine.txt', ok=False).returncode == 1, 'case 3d: a real e-mail was not refused')
    sh(repo, 'git', 'config', 'user.email', '1+tester@users.noreply.github.com')

    # 4. a new program and a deleted one: a row added, a row removed, the count line right
    open(os.path.join(repo, 'games', 'new'), 'wb').write(ELF + b'new')
    os.remove(os.path.join(repo, 'games', 'mine'))
    r = sh(repo, *ci, 'games/new', 'games/mine', ok=False)
    text = open(os.path.join(repo, 'BINARIES.md')).read()
    want(r.returncode == 0 and '`games/new`' in text and '`games/mine`' not in text and '\n2 files.' in text,
         'case 4: exit %d\n%s%s\n%s' % (r.returncode, r.stdout, r.stderr, text))
    want('`games/theirs`' in text, 'case 4: the foreign row is gone')
finally:
    shutil.rmtree(tmp, ignore_errors=True)
print('PASS' if not fails else 'FAIL:\n' + '\n'.join(fails))
sys.exit(1 if fails else 0)

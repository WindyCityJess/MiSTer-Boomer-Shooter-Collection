#!/usr/bin/env python3
"""checkin.py: one check-in to this repository, done the same way every time. The repository's folder is shared
by several people and sessions, and its "Checks" workflow fails when BINARIES.md does not match the programs in
it, so this script does the steps that are easy to forget:

  1. commits ONLY the paths it is given (never the whole working tree, never what somebody else has staged);
  2. writes BINARIES.md again, takes over only the rows of the files just committed (rows of other people's
     files stay as they were) and commits it as a second commit when it changed;
  3. pushes both, then waits for the workflow runs of the pushed commit and prints how they ended.

usage: tools/checkin.py -m MESSAGE_FILE [--no-push] [--wait SECONDS] PATH [PATH ...]
exit:  0 done (and the runs passed), 1 refused or failed, 2 pushed but a workflow run failed

It refuses when: the commit e-mail is not a GitHub noreply address; the message has a co-author or AI line;
BINARIES.md is given as a path or was already changed by somebody; a path has nothing to commit.
Developed with the assistance of AI."""
import argparse
import json
import os
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MANIFEST = 'BINARIES.md'


def run(*a, check=True):
    r = subprocess.run(list(a), cwd=ROOT, capture_output=True, text=True, encoding='utf-8', errors='replace')
    if check and r.returncode:
        sys.exit('FAILED: %s\n%s%s' % (' '.join(a), r.stdout, r.stderr))
    return r


def git(*a, check=True):
    return run('git', *a, check=check)


def rows_of(text):
    """{file: whole table line} of a BINARIES.md text."""
    out = {}
    for line in text.splitlines():
        if line.startswith('| `'):
            out[line.split('`')[1]] = line
    return out


def same_file(a, b):
    """Two table lines describe the same bytes (the last column, the commit, is left out)."""
    return a is not None and b is not None and a.rsplit('|', 2)[0] == b.rsplit('|', 2)[0]


def merge_manifest(old, new, mine):
    """The new manifest text with every row that is not one of `mine` put back as it was in `old`.
    Returns (text, rows of other people's files that differ from the working tree)."""
    old_rows, new_rows = rows_of(old), rows_of(new)
    rows = dict(old_rows)
    for p in mine:
        if p in new_rows:
            rows[p] = new_rows[p]
        else:
            rows.pop(p, None)
    foreign = sorted(p for p in set(old_rows) | set(new_rows)
                     if p not in mine and not same_file(old_rows.get(p), new_rows.get(p)))
    out, done = [], False
    for line in new.splitlines():
        if line.startswith('| `'):
            if not done:
                out += [rows[p] for p in sorted(rows)]
                done = True
        elif line.endswith(' files.') and line.split()[0].isdigit():
            out.append('%d files.' % len(rows))
        else:
            out.append(line)
    return '\n'.join(out) + '\n', foreign


def main():
    ap = argparse.ArgumentParser(description='Path-limited commit, BINARIES.md, push, workflow result.')
    ap.add_argument('-m', '--message-file', required=True)
    ap.add_argument('--no-push', action='store_true')
    ap.add_argument('--wait', type=int, default=900, help='seconds to wait for the workflow runs (0: do not wait)')
    ap.add_argument('paths', nargs='+')
    a = ap.parse_args()

    email = git('config', 'user.email').stdout.strip()
    if not email.endswith('@users.noreply.github.com'):
        sys.exit('REFUSED: the commit e-mail is %r, not a GitHub noreply address' % email)
    msg = open(a.message_file, encoding='utf-8').read()
    low = msg.lower()
    for word in ('co-authored-by', 'claude', 'assistance of ai', 'generated with'):
        if word in low:
            sys.exit('REFUSED: the commit message contains %r' % word)
    if not msg.strip():
        sys.exit('REFUSED: the commit message is empty')
    paths = [os.path.relpath(os.path.abspath(p), ROOT).replace('\\', '/') for p in a.paths]
    if MANIFEST in paths:
        sys.exit('REFUSED: do not give BINARIES.md; it is written here')
    if git('status', '--porcelain', '--', MANIFEST).stdout.strip():
        sys.exit('REFUSED: BINARIES.md is already changed in the working tree (somebody else is mid check-in?)')
    for p in paths:
        if not os.path.exists(os.path.join(ROOT, p)) and not git('ls-files', '--', p).stdout.strip():
            sys.exit('REFUSED: %s does not exist and is not tracked' % p)

    git('add', '--', *paths)
    staged = git('diff', '--cached', '--name-only', '--', *paths).stdout.split('\n')
    staged = [s for s in staged if s]
    if not staged:
        sys.exit('REFUSED: nothing to commit in the given paths')
    others = [s for s in git('diff', '--cached', '--name-only').stdout.split('\n') if s and s not in staged]
    if others:
        print('note: %d file(s) staged by somebody else stay out of this commit: %s' % (len(others), ', '.join(others[:5])))
    git('commit', '-F', a.message_file, '--', *paths)
    first = git('rev-parse', '--short', 'HEAD').stdout.strip()
    mine = set(git('show', '--name-only', '--format=', 'HEAD').stdout.split('\n')) - {''}
    print('committed %s: %d file(s)' % (first, len(mine)))
    for p in sorted(mine):
        full = os.path.join(ROOT, p)
        print('   %10s  %s' % (format(os.path.getsize(full), ',') if os.path.isfile(full) else 'deleted', p))

    man = os.path.join(ROOT, MANIFEST)
    old = open(man, encoding='utf-8').read() if os.path.exists(man) else ''
    run(sys.executable, os.path.join(ROOT, 'tools', 'binaries_manifest.py'))
    new = open(man, encoding='utf-8').read()
    merged, foreign = merge_manifest(old, new, mine) if old else (new, [])
    open(man, 'w', encoding='utf-8', newline='\n').write(merged)
    changed = sorted(p for p in mine if rows_of(old).get(p) != rows_of(merged).get(p))
    if changed:
        subject = msg.strip().splitlines()[0]
        git('commit', '-m', 'BINARIES.md: %s (%s)' % (subject[:60], first), '--', MANIFEST)
        print('BINARIES.md committed %s: rows of %s' % (git('rev-parse', '--short', 'HEAD').stdout.strip(), ', '.join(changed)))
    else:
        git('checkout', '--', MANIFEST)
        print('BINARIES.md: no row of this check-in changed')
    if foreign:
        print('note: BINARIES.md rows of files that are NOT part of this check-in differ from the working tree '
              '(left as they were; if they are committed already, "Checks" stays red until their owner writes '
              'BINARIES.md again):')
        for p in foreign:
            print('   ' + p)

    if a.no_push:
        print('not pushed (--no-push)')
        return 0
    head = git('rev-parse', 'HEAD').stdout.strip()
    push = git('push', 'origin', 'HEAD', check=False)
    if push.returncode:
        print('PUSH FAILED (the commits are local; nothing was rewritten):\n' + push.stdout + push.stderr)
        return 1
    print('pushed %s' % head[:9])
    if a.wait <= 0:
        return 0
    end, runs = time.time() + a.wait, []
    while time.time() < end:
        r = run('gh', 'run', 'list', '--commit', head, '--json', 'name,status,conclusion', check=False)
        try:
            runs = json.loads(r.stdout or '[]')
        except ValueError:
            runs = []
        if runs and all(x['status'] == 'completed' for x in runs):
            break
        time.sleep(20)
    if not runs:
        print('no workflow run was found for %s within %d s' % (head[:9], a.wait))
        return 2
    for x in runs:
        print('   %-28s %s %s' % (x['name'], x['status'], x.get('conclusion') or ''))
    return 0 if all(x.get('conclusion') in ('success', 'skipped') for x in runs) else 2


if __name__ == '__main__':
    sys.exit(main())

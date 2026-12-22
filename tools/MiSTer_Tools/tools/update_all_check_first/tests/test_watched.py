# Watched files (1.4.0; WindyCityJess, written with AI assistance, 2026-12-21): --watch records a file, an "update"
# that replaces it is named by --watched-after, one that leaves it alone is not, and a file that was already
# different before the update is said to be so. Writes only under /tmp/ucf_test. Runs on the MiSTer and on a PC:
#   python3 tests/test_watched.py    (set UCF_DIR if ucf.py is elsewhere)
import contextlib
import io
import os
import shutil
import sys

UCF_DIR = os.environ.get('UCF_DIR', '/media/fat/Scripts/.config/update_all_check_first')
WORK = os.path.join(os.environ.get('UCF_WORK', '/tmp'), 'ucf_test', 'watched')
sys.dont_write_bytecode = True
sys.path.insert(0, UCF_DIR)
import ucf  # noqa: E402

shutil.rmtree(WORK, ignore_errors=True)
os.makedirs(WORK + '/card/Scripts')
ucf.BASE = (WORK + '/card').replace('\\', '/')
ucf.CONF_DIR = WORK + '/conf'
ucf.WATCHED = WORK + '/conf/watched_files.txt'
ucf.WATCHED_BEFORE = WORK + '/before.json'
ucf.HISTORY = WORK + '/conf/history.log'


def write(rel, text):
    with open(os.path.join(ucf.BASE, rel), 'w', newline='\n') as f:
        f.write(text)


def after():
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        n = ucf.watched_after()
    return n, out.getvalue()


write('Scripts/a.sh', 'patched a\n')
write('Scripts/b.sh', 'patched b\n')
with contextlib.redirect_stdout(io.StringIO()):
    assert ucf.watch_file(ucf.BASE + '/Scripts/a.sh') == 0      # the full path
    assert ucf.watch_file('Scripts/b.sh') == 0                  # from the card's top folder
    assert ucf.watch_file('Scripts/b.sh') == 0                  # twice: still one line
    assert ucf.watch_file('Scripts/none.sh') == 2
assert [r for _, r in ucf.load_watched()] == ['Scripts/a.sh', 'Scripts/b.sh'], ucf.load_watched()
assert ucf.watched_state() == {'Scripts/a.sh': 'same', 'Scripts/b.sh': 'same'}

# an update that changes nothing: silent
ucf.watched_before()
n, text = after()
assert n == 0 and text == '', text

# an update that replaces a.sh
ucf.watched_before()
write('Scripts/a.sh', 'upstream a\n')
n, text = after()
print(text)
assert n == 1 and 'REPLACED by this update: Scripts/a.sh' in text and 'b.sh' not in text, text
assert 'Scripts/a.sh' in open(ucf.HISTORY).read()

# the next update: a.sh was already different, b.sh is removed now
ucf.watched_before()
os.remove(os.path.join(ucf.BASE, 'Scripts/b.sh'))
n, text = after()
print(text)
assert n == 1 and 'REMOVED by this update: Scripts/b.sh' in text, text
assert 'not as recorded since before this update: Scripts/a.sh' in text, text

# without the "before" file (the MiSTer restarted during the update): the files are still named
write('Scripts/b.sh', 'upstream b\n')
n, text = after()
assert n == 2 and 'REPLACED by this update: Scripts/a.sh' in text and 'Scripts/b.sh' in text, text

# the change made again and recorded: silent again; --unwatch takes a file out
write('Scripts/a.sh', 'patched a, second time\n')
with contextlib.redirect_stdout(io.StringIO()):
    ucf.watch_file('Scripts/a.sh')
    ucf.watch_file('Scripts/b.sh', remove=True)
ucf.watched_before()
n, text = after()
assert n == 0 and text == '', text
assert [r for _, r in ucf.load_watched()] == ['Scripts/a.sh']
shutil.rmtree(WORK, ignore_errors=True)
print('PASS')

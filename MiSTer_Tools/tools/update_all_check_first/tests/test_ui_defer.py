# Scripted UI test (defer): Computer: defer all, Enter on #1 -> Install (its choice menu, 1.2.0) -> Done; Console:
# Enter on #1 -> Defer; continue + confirm. Expects the Console item deferred (filtered, in deferred.json, not in
# blocked.json), the Computer one installed, and the filter back to normal after release. See test_ui_common.py.
from test_ui_common import *  # noqa: F401,F403

BEFORE = filter_terms()
script = [
    ('--menu', 0, category_key('Computer')), ('--menu', 0, '~'), ('--menu', 0, '1'), ('--menu', 0, 'I'), ('--menu', 0, 'D'),
    ('--menu', 0, category_key('Console')), ('--menu', 0, '1'), ('--menu', 0, 'L'), ('--menu', 0, 'D'),
    ('--menu', 0, 'G'), ('--yesno', 0, ''),
]
scripted(script)
rc = ucf.run_ui()
print('\n'.join(log))
print('RC', rc, 'script left', script)
added = filter_terms()[len(BEFORE):]
pending = ucf.load_deferred()
print('terms added for this run:', added)
print('deferred.json:', [e['term'] for e in pending])
print('blocked.json entries:', len(ucf.load_state()))
assert rc == 0 and not script
assert added == ['!ucftestconsole'], added
assert [e['term'] for e in pending] == ['ucftestconsole']
assert not ucf.load_state(), 'defer must not record permanent blocks'
hist = open(ucf.HISTORY).read()
assert 'installed: ucftestcore' in hist, hist

ucf.release_deferred()  # what the launcher runs after Update All
print('after release:', filter_terms()[len(BEFORE):], 'deferred.json exists:', os.path.exists(ucf.DEFERRED))
assert filter_terms() == BEFORE
assert not os.path.exists(ucf.DEFERRED)
print(hist)
print('PASS')

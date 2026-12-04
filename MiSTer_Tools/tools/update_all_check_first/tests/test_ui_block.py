# Scripted UI test (block): Computer: install all, Enter on #1 -> Block (its choice menu, 1.2.0) -> Done; view the
# automatic changes; the filter menu: switch the blocked Console item to install; continue + confirm. Expects exactly
# the Computer test core in the filter and in blocked.json. See test_ui_common.py.
from test_ui_common import *  # noqa: F401,F403

BEFORE = filter_terms()
script = [
    ('--menu', 0, category_key('Computer')), ('--menu', 0, '+'), ('--menu', 0, '1'), ('--menu', 0, 'B'), ('--menu', 0, 'D'),
    ('--menu', 0, 'A'), ('--textbox', 0, ''),
    ('--menu', 0, 'F'), ('--menu', 0, '2'), ('--menu', 0, 'I'), ('--menu', 1, ''),   # the Console item (2nd blocked): install it; Back
    ('--menu', 0, 'G'), ('--yesno', 0, ''),
]
scripted(script)
rc = ucf.run_ui()
print('\n'.join(log))
print('RC', rc, 'script left', script)
added = filter_terms()[len(BEFORE):]
print('added terms:', added)
print(open(ucf.HISTORY).read())
assert rc == 0 and not script
assert added == ['!ucftestcore'], added
state = ucf.load_state()
assert list(state) == ['ucftestcore@mister'], list(state)
assert not os.path.exists(ucf.DEFERRED)
print('PASS')

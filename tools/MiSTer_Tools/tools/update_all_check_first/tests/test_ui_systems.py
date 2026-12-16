# Scripted UI test (Systems menu, 1.3.0): the test filter gets !gameboy (an alias of gb), !sufami (an alias of
# supernintendo) and a term no database has. Expects Game Boy and Super Nintendo shown as filtered out and Game Boy
# Color kept. In the Systems menu: untick the four systems on the Master System core (Master System, Game Gear,
# Mark III, SG-1000), tick Super Nintendo, Save. Expects !gamegear and !sms added, !sufami removed, !gameboy left
# alone, and only the made-up term reported unused. See test_ui_common.py.
from test_ui_common import *  # noqa: F401,F403

with open(ucf.MAIN_INI, 'w') as f:  # a filter of its own: the real one's terms would change the starting state
    f.write('[mister]\nfilter = !gameboy !sufami !ucfnosuchtag\n\n[distribution_mister]\ndb_url = https://example.invalid/db.json.zip\n')
BEFORE = filter_terms()
a = ucf.analyze()
rows = ucf.system_rows(a)
idx = {r['name']: str(n + 1) for n, r in enumerate(rows)}
state = {r['name']: r['kept'] for r in rows}
assert not state['Game Boy'] and state['Game Boy Color'], 'gameboy is an alias of gb: Game Boy is filtered out'
assert not state['Super Nintendo / Super Famicom'], 'sufami is an alias of supernintendo'
assert state['Sega Master System'] and state['Sega Game Gear'] and state['Sega Mark III']
assert ucf.unused_terms(a) == ['ucfnosuchtag'], ucf.unused_terms(a)

SMS_CORE = ['Sega Master System', 'Sega Game Gear', 'Sega Mark III', 'Sega SG-1000']
# the list is a menu (1.3.1): Enter on a system flips its box and the first line (S) saves; the kept systems on
# the Master System core are unticked, Super Nintendo ticked
flips = [idx[n] for n in SMS_CORE if state[n]] + [idx['Super Nintendo / Super Famicom']]
script = [('--menu', 0, 'S')] + [('--menu', 0, t) for t in flips] + [
    ('--menu', 0, 'S'), ('--yesno', 0, ''),
    ('--menu', 0, 'X'), ('--yesno', 0, ''),
]
scripted(script)
rc = ucf.run_ui()
print('\n'.join(log))
print('RC', rc, 'script left', script)
after = filter_terms()
added = [t for t in after if t not in BEFORE]
removed = [t for t in BEFORE if t not in after]
print('added:', added, 'removed:', removed)
assert rc == 1 and not script
assert sorted(added) == ['!gamegear', '!sms'], added
assert removed == ['!sufami'], removed
assert '!gameboy' in after, 'Game Boy Color is kept, so the Game Boy core (gb) stays filtered as before'
hist = open(ucf.HISTORY).read()
assert 'Sega Master System' in hist and 'systems kept again:   Super Nintendo / Super Famicom' in hist, hist
print(hist)
print('PASS')

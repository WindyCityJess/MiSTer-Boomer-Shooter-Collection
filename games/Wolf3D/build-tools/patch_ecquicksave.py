"""EC7Wolf (Corridor 7) on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-03): Start + L3 is the quick
save (as F8), Start + R3 the quick load (as F9); Start alone opens the menu on its release, and not at all after
a combo. id_in.cpp's Menu button edge (IN_MiSTerMenuPressed) gains IN_MiSTerQuickSave(); CheckKeys (wl_play.cpp)
takes it. Danik's ECWolf (Wolfenstein 3D) has another Start path and is not patched here. Idempotent.
usage: patch_ecquicksave.py <ec7wolf tree>"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
    nl = '\r\n' if '\r\n' in s else '\n'
    for old, new in pairs:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        if new in s:
            continue
        assert s.count(old) == 1, (rel, old[:60], s.count(old))
        s = s.replace(old, new); n += 1
    if n:
        open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched' if n else 'already')

edit('src/id_in.h', [
    ('bool IN_MiSTerMenuPressed();   // the core\'s Menu button, pressed since the last call\n',
     'bool IN_MiSTerMenuPressed();   // the core\'s Menu button, pressed since the last call\n'
     'int IN_MiSTerQuickSave();      // Start + L3 clicked since the last call: 1 (quick save); Start + R3: 2 (quick load)\n'),
])
edit('src/id_in.cpp', [
    ('''bool IN_MiSTerMenuPressed()
{
	const bool r = g_misterMenuEdge;
	g_misterMenuEdge = false;
	return r;
}
''', '''bool IN_MiSTerMenuPressed()
{
	const bool r = g_misterMenuEdge;
	g_misterMenuEdge = false;
	return r;
}
// Start + L3 clicked: 1, Start + R3: 2 (WindyCityJess, 2026-12-03; IN_JoyButtons sets it)
static int g_misterQuickSave = 0;
int IN_MiSTerQuickSave()
{
	const int r = g_misterQuickSave;
	g_misterQuickSave = 0;
	return r;
}
'''),
    ('''	{
		static int menuWas = 0;
		const int menuNow = (res >> 7) & 1;
		if(menuNow && !menuWas)
		{
			g_misterMenuEdge = true;
			if(getenv("EC7_PADLOG")) fprintf(stderr, "ec7 pad: menu press edge\\n");
		}
		menuWas = menuNow;
		res &= ~(1 << 7);
	}
''', '''	{
		// Start + L3 is the quick save, Start + R3 the quick load (IN_MiSTerQuickSave, taken by CheckKeys);
		// Start alone counts on its release, so the menu does not open first (WindyCityJess, 2026-12-03)
		static int menuWas = 0, combo = 0, l3Was = 0, r3Was = 0;
		const int menuNow = (res >> 7) & 1, l3 = (res >> 30) & 1, r3 = (res >> 31) & 1;
		if(menuNow)
		{
			if(l3 && !l3Was) { g_misterQuickSave = 1; combo = 1; }
			if(r3 && !r3Was) { g_misterQuickSave = 2; combo = 1; }
		}
		else if(menuWas)
		{
			if(!combo)
			{
				g_misterMenuEdge = true;
				if(getenv("EC7_PADLOG")) fprintf(stderr, "ec7 pad: menu press edge\\n");
			}
			combo = 0;
		}
		menuWas = menuNow; l3Was = l3; r3Was = r3;
		res &= ~((1 << 7) | (1 << 30) | (1 << 31));
	}
'''),
])
# wl_loadsave.h goes in BEFORE wl_menu.h: patch_ec7module.py puts its mister.h block right after wl_menu.h, and with
# both after it each one's check failed and both were added again at every build (11 copies by 2026-12-08). Here
# the copies are taken out first, then the one include goes in.
LOADSAVE = '#include "wl_loadsave.h"   // GameSave::QuickLoadOrSave for Start + L3 / R3\n'
MISTERH = '#ifdef MISTER_HYBRID\n#include "mister/mister.h"\n#endif\n'
_p = os.path.join(root, 'src/wl_play.cpp')
_s = open(_p, encoding='utf-8', errors='surrogateescape', newline='').read()
_nl = '\r\n' if '\r\n' in _s else '\n'
_t = _s.replace('\r\n', '\n')
if _t.count(LOADSAVE) != 1 or LOADSAVE + '#include "wl_menu.h"\n' not in _t:
    _t = _t.replace(LOADSAVE, '')
    while '#include "wl_menu.h"\n' + MISTERH + MISTERH in _t:
        _t = _t.replace('#include "wl_menu.h"\n' + MISTERH + MISTERH, '#include "wl_menu.h"\n' + MISTERH)
    open(_p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(_t.replace('\n', _nl))
edit('src/wl_play.cpp', [
    ('#include "wl_menu.h"\n', LOADSAVE + '#include "wl_menu.h"\n'),
    ('''	if(getenv("EC7_PADLOG") && escAsked) fprintf(stderr, "ec7 pad: menu asked\\n");
''', '''	if(getenv("EC7_PADLOG") && escAsked) fprintf(stderr, "ec7 pad: menu asked\\n");
	{
		// Start + L3 / Start + R3 (id_in.cpp): the quick save and the quick load, as F8 and F9 above
		const int quick = IN_MiSTerQuickSave();
		if(quick == 1 && players[ConsolePlayer].state != player_t::PST_DEAD)
		{
			GameSave::QuickLoadOrSave(false);
			return;
		}
		if(quick == 2)
		{
			GameSave::QuickLoadOrSave(true);
			return;
		}
	}
'''),
])

"""ECWolf (Wolfenstein 3D, Spear of Destiny) on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-04):
Start + L3 is the quick save (as F8), Start + R3 the quick load (as F9); Start alone opens the menu on its release,
and not at all after a combo. Danik's ECWolf reads the core's Menu button in PollJoystickButtons (wl_play.cpp),
so the combo lives there and CheckKeys takes it; EC7Wolf (Corridor 7) has patch_ecquicksave.py instead. Idempotent.
usage: patch_ecwolfquicksave.py <ecwolf tree>"""
import os, sys
p = os.path.join(sys.argv[1], 'src/wl_play.cpp')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
nl = '\r\n' if '\r\n' in s else '\n'

def edit(old, new):
    global s, n
    old, new = old.replace('\n', nl), new.replace('\n', nl)
    # the mark of an applied edit: the first line of the new text that is not in the old one and is not a bare
    # directive or brace ("#ifdef MISTER_HYBRID" or "{" are everywhere: such a mark skipped the edit, 2026-12-04)
    marker = next((l for l in new.splitlines() if l.strip() and l not in old and not l.strip().startswith('#')
                   and l.strip().strip('{}();') != ''), None)
    if new in s or (marker and marker in s):
        return
    assert s.count(old) == 1, (old[:60], s.count(old))
    s = s.replace(old, new); n += 1

edit('#include "wl_menu.h"\n', '#include "wl_menu.h"\n#include "wl_loadsave.h"   // GameSave::QuickLoadOrSave for Start + L3 / R3\n')
edit('''void PollJoystickButtons (void)
{
#ifdef MISTER_HYBRID
	// The core's Menu button opens the menu like Esc, it is not a control
	// the game lets you assign
	if(IN_JoyButtons() & (1 << MISTER_JOY_MENU))
		control[ConsolePlayer].buttonstate[bt_esc] = true;
''', '''#ifdef MISTER_HYBRID
// Start + L3 clicked: 1 (the quick save), Start + R3: 2 (the quick load); CheckKeys takes it (WindyCityJess, 2026-12-04)
static int misterQuickSave = 0;
#endif

void PollJoystickButtons (void)
{
#ifdef MISTER_HYBRID
	// The core's Menu button opens the menu like Esc, it is not a control the game lets you assign.
	// Start + L3 is the quick save, Start + R3 the quick load (misterQuickSave); Start alone counts on its
	// release, so the menu does not open first (WindyCityJess, 2026-12-04)
	{
		static bool menuWas = false, combo = false, l3Was = false, r3Was = false;
		const int jb = IN_JoyButtons();
		const bool menu = (jb >> MISTER_JOY_MENU) & 1, l3 = (jb >> 30) & 1, r3 = (jb >> 31) & 1;
		if(menu)
		{
			if(l3 && !l3Was) { misterQuickSave = 1; combo = true; }
			if(r3 && !r3Was) { misterQuickSave = 2; combo = true; }
		}
		else if(menuWas)
		{
			if(!combo)
				control[ConsolePlayer].buttonstate[bt_esc] = true;
			combo = false;
		}
		menuWas = menu; l3Was = l3; r3Was = r3;
	}
''')
edit('''	if(Keyboard[sc_Alt] && Keyboard[sc_Enter])
		VL_ToggleFullscreen();
''', '''	if(Keyboard[sc_Alt] && Keyboard[sc_Enter])
		VL_ToggleFullscreen();

#ifdef MISTER_HYBRID
	// Start + L3 / Start + R3 (PollJoystickButtons): the quick save and the quick load, as F8 and F9 below
	if(misterQuickSave)
	{
		const int quick = misterQuickSave;
		misterQuickSave = 0;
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
#endif
''')
if n:
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
print('wl_play.cpp', 'patched' if n else 'already')

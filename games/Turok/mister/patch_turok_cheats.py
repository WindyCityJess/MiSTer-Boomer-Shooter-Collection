"""Turok on the MiSTer: the OSD's Cheats page (WindyCityJess, written with AI assistance, 2026-12-04; Jess's goal:
every game's cheats in the MiSTer OSD Cheat menu). mister/gfx_mister.cpp reads the page (turok_osd_cheats(): the
jfSW core's God Mode / No Clipping / Give / Next Level bits, which Turok runs on from its menu entry, and the Turok
core's extras); this puts the consumer at the top of every frame (CEngineApp__CreateGraphicsTask in tengine.c): a
switch that changed on the page sets or clears the game's own cheat flag (the in-game cheat menu keeps toggling
them), Give Weapons and Keys turns on the all-weapons and all-keys flags, Next Level warps to the next level's start
as the game's own warp cheats do (levels 1..7; the 8th has no next). Runs after patch_turok_rumble.py from
tools/build_mister.sh; idempotent. usage: patch_turok_cheats.py <turok-port tree>"""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'src', 'PR', 'tengine', 'tengine.c')
s = open(p, encoding='latin1', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
MARK = "MiSTer: the OSD's Cheats page (mister/patch_turok_cheats.py"
old = '''	pFData = CEngineApp__GetFrameData(pThis);

	if ((pThis->m_Mode == MODE_GAME) || (pThis->m_Mode == MODE_GAMEOVER))
	{
		// Update on screen overlays
'''.replace('\n', nl)
new = '''	pFData = CEngineApp__GetFrameData(pThis);

	{	/* MiSTer: the OSD's Cheats page (mister/patch_turok_cheats.py, 2026-12-04): a switch that changed on the page
		 * sets or clears the game's cheat flag (the cheat menu still toggles them); the triggers act once each */
		extern unsigned turok_osd_cheats(int *triggers);   /* mister/gfx_mister.cpp */
		static const DWORD osdFlag[12] = { CHEATFLAG_INVINCIBILITY, CHEATFLAG_FLYMODE, CHEATFLAG_SPIRITMODE,
			CHEATFLAG_UNLIMITEDAMMO, CHEATFLAG_INFINITELIVES, CHEATFLAG_ALLMAP, CHEATFLAG_BIGHEADS,
			CHEATFLAG_TINYENEMYMODE, CHEATFLAG_PENANDINKMODE, CHEATFLAG_PURDYCOLORS, CHEATFLAG_DISCO, CHEATFLAG_QUACKMODE };
		static const int nextWarp[8] = { 0, 1000, 2000, 3000, 4000, 5000, 6000, 8000 };   /* the start of level 2..8 */
		static unsigned osdWas = 0;
		int trig = 0, i;
		unsigned osd = turok_osd_cheats(&trig), changed = osd ^ osdWas;
		osdWas = osd;
		for (i = 0; i < 12; i++)
			if (changed & (1u << i))
			{
				if (osd & (1u << i)) pThis->m_dwCheatFlags |= osdFlag[i];
				else pThis->m_dwCheatFlags &= ~osdFlag[i];
			}
		if (trig & 1)
			pThis->m_dwCheatFlags |= CHEATFLAG_ALLWEAPONS | CHEATFLAG_ALLKEYS;
		if ((trig & 2) && pThis->m_Mode == MODE_GAME && pThis->m_Level >= 1 && pThis->m_Level <= 7)
		{
			CEngineApp__NewLife(pThis);
			pThis->m_WarpID = nextWarp[pThis->m_Level];
			CEngineApp__SetupFadeTo(pThis, MODE_RESETLEVEL);
		}
	}

	if ((pThis->m_Mode == MODE_GAME) || (pThis->m_Mode == MODE_GAMEOVER))
	{
		// Update on screen overlays
'''.replace('\n', nl)
if MARK in s:
    print('tengine.c already')
else:
    assert s.count(old) == 1, ('tengine.c', s.count(old))
    s = s.replace(old, new)
    if '#include "cheats.h"' not in s:
        inc = '#include "tengine.h"' + nl
        assert s.count(inc) >= 1, 'tengine.h include'
        s = s.replace(inc, inc + '#include "cheats.h"   /* MiSTer: the OSD cheats (patch_turok_cheats.py) */' + nl, 1)
    open(p, 'w', encoding='latin1', newline='').write(s)
    print('tengine.c patched')

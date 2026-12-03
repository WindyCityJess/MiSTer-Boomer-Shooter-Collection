"""ECWolf (Wolfenstein 3D, Spear of Destiny) and EC7Wolf (Corridor 7) on the MiSTer (WindyCityJess, written with AI
assistance, 2026-12-02): in the menu of a running game End Game and Quit (Corridor 7: Abort Current Mission and
Exit Building) are greyed out and cannot be picked (Jess: "Remove End Game and Quit Game from every in game
menu"; leaving a game is the OSD's Reset or another core). ECWolf's Menu cannot hide an item, so they stay
visible, disabled. The title screen keeps Quit. Under MISTER_HYBRID. Idempotent.
usage: patch_ecmenuquit.py <ecwolf or ec7wolf tree>"""
import os, sys
p = os.path.join(sys.argv[1], 'src/wl_menu.cpp')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
nl = '\r\n' if '\r\n' in s else '\n'

def edit(old, new, must=True):
    global s, n
    old, new = old.replace('\n', nl), new.replace('\n', nl)
    if new in s:
        return
    c = s.count(old)
    if c == 0 and not must:
        return
    assert c == 1, (old[:60], c)
    s = s.replace(old, new); n += 1

# Corridor 7's menu (EC7Wolf only)
edit('''			mainMenu[C7MENU_ABORT]->setEnabled(Net::IsArbiter());
''', '''#ifdef MISTER_HYBRID
			mainMenu[C7MENU_ABORT]->setEnabled(false); // MiSTer: no Abort / Exit in a running mission (WindyCityJess, 2026-12-02)
#else
			mainMenu[C7MENU_ABORT]->setEnabled(Net::IsArbiter());
#endif
''', must=False)
edit('''		mainMenu[C7MENU_EXIT]->setEnabled(true);
''', '''#ifdef MISTER_HYBRID
		mainMenu[C7MENU_EXIT]->setEnabled(!ingame);
#else
		mainMenu[C7MENU_EXIT]->setEnabled(true);
#endif
''', must=False)
# Wolfenstein's menu: End Game (the View Scores row) and Quit, the last row
edit('''		mainMenu[mainMenu.countItems()-3]->setEnabled(Net::IsArbiter());
''', '''#ifdef MISTER_HYBRID
		mainMenu[mainMenu.countItems()-3]->setEnabled(false); // MiSTer: no End Game / Quit in a running game (WindyCityJess, 2026-12-02)
		mainMenu[mainMenu.countItems()-1]->setEnabled(false);
#else
		mainMenu[mainMenu.countItems()-3]->setEnabled(Net::IsArbiter());
#endif
''')
# the title screen's branch: the line after "mainMenu[0]->setEnabled(true);" differs between Danik's ECWolf
# (Net::InitVars.mode) and EC7Wolf (Session::TracksHighScores()), so only its start is matched
edit('''		mainMenu[0]->setEnabled(true);
		if (gameinfo.TrackHighScores == true &&''', '''		mainMenu[0]->setEnabled(true);
#ifdef MISTER_HYBRID
		mainMenu[mainMenu.countItems()-1]->setEnabled(true); // the title screen keeps Quit
#endif
		if (gameinfo.TrackHighScores == true &&''')
if n:
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
print('wl_menu.cpp', 'patched' if n else 'already')

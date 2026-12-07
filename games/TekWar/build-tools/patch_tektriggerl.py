"""TekWar on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-04; Jess's goal: every game function on
the pad): L2 crouches. The engine presses the game's crouch key (keys[9]) for the left trigger (misterjoytriggerlkey,
patch_padtriggerl.py), set beside the d-pad strafe key in tekgame.c. Idempotent. usage: patch_tektriggerl.py <tree>"""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'src', 'tekgame.c')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
old = '     { extern int misterjoydpadstrafekey; misterjoydpadstrafekey = keys[5]; }   // MiSTer: d-pad left/right strafe (patch_dpadstrafe_game.py)\n'
new = old + '     { extern int misterjoytriggerlkey; misterjoytriggerlkey = keys[9]; }   // MiSTer: L2 crouches (patch_tektriggerl.py, 2026-12-04)\n'
old, new = old.replace('\n', nl), new.replace('\n', nl)
if 'patch_tektriggerl.py' in s:
    print('tekgame.c already')
else:
    assert s.count(old) == 1, ('tekgame.c', s.count(old))
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s.replace(old, new))
    print('tekgame.c patched')

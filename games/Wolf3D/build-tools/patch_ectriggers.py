"""ECWolf (Wolfenstein 3D, Spear of Destiny) and EC7Wolf (Corridor 7) on the MiSTer (WindyCityJess, written with AI
assistance, 2026-12-04; Jess's goal: every game function on the pad, the same way in every game): the triggers
join the buttons, as in the Doom games: R2 (axis 5) attacks like R, L2 (axis 4) runs like the Run button
(Wolfenstein's A, Corridor 7's L). IN_JoyButtons (id_in.cpp) folds them into the button mask it returns.
Idempotent. usage: patch_ectriggers.py <ecwolf or ec7wolf tree> <attack button> <run button>"""
import os, sys
root, attack, run = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
p = os.path.join(root, 'src/id_in.cpp')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
old = '''	int res = 0;
	int i;
	for(i = 0; i < JoyNumButtons && i < 32; i++)
		res |= SDL_JoystickGetButton(Joystick, i) << i;
'''.replace('\n', nl)
new = ('''	int res = 0;
	int i;
	for(i = 0; i < JoyNumButtons && i < 32; i++)
		res |= SDL_JoystickGetButton(Joystick, i) << i;
	// the triggers as buttons (WindyCityJess, 2026-12-04): R2 (axis 5) is the attack, L2 (axis 4) runs
	if(JoyNumAxes > 5 && SDL_JoystickGetAxis(Joystick, 5) > 8192) res |= 1 << %d;
	if(JoyNumAxes > 4 && SDL_JoystickGetAxis(Joystick, 4) > 8192) res |= 1 << %d;
''' % (attack, run)).replace('\n', nl)
if '// the triggers as buttons (WindyCityJess, 2026-12-04)' in s:
    print('id_in.cpp already')
else:
    assert s.count(old) == 1, ('id_in.cpp', s.count(old))
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s.replace(old, new))
    print('id_in.cpp patched')

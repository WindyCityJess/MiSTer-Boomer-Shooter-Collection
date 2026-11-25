"""ECWolf on the MiSTer (2026-11-19): the d-pad walks and strafes instead of walking and turning
(Jess: the left stick and the d-pad move and strafe, the right stick turns and looks). The
MiSTer code in PollJoystickMove() pressed Turn Left/Right for d-pad left/right; Strafe Left/
Right now. The paused automap still pans with it.
usage: patch_ecdpad.py <ecwolf tree>  (idempotent)"""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'src/wl_play.cpp'); s = open(p, encoding='utf-8', errors='replace').read()
old = '''			if(hat & SDL_HAT_LEFT)
				(pan ? cmd.ambuttonstate[bt_panleft] : cmd.buttonstate[bt_turnleft]) = true;
			if(hat & SDL_HAT_RIGHT)
				(pan ? cmd.ambuttonstate[bt_panright] : cmd.buttonstate[bt_turnright]) = true;
'''
new = '''			if(hat & SDL_HAT_LEFT)
				(pan ? cmd.ambuttonstate[bt_panleft] : cmd.buttonstate[bt_strafeleft]) = true;   // MiSTer: the d-pad strafes (patch_ecdpad.py)
			if(hat & SDL_HAT_RIGHT)
				(pan ? cmd.ambuttonstate[bt_panright] : cmd.buttonstate[bt_straferight]) = true;
'''
if new in s:
    print('already'); sys.exit(0)
assert s.count(old) == 1, s.count(old)
s = s.replace(old, new).replace('// The d-pad walks and turns like the arrow keys', '// The d-pad walks and strafes')
open(p, 'w', encoding='utf-8', newline='\n').write(s); print('patched wl_play.cpp (d-pad strafes)')

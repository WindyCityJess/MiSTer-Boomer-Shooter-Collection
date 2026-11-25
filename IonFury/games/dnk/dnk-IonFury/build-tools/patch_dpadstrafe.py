"""EDuke32 MiSTer (2026-11-19): the d-pad's default is walk and strafe, not walk and turn
(Jess: "the left analog stick and the D-pad should move the character forward, backward,
strafe left and strafe right; the right analog stick should look up and down and turn").
The defaults only make new configs: the sets' eduke32.cfg (ControllerButton13/14) are
changed on the SS1 as well. usage: patch_dpadstrafe.py <eduke32 tree>  (idempotent)"""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'source/duke3d/src/config.cpp'); s = open(p, encoding='utf-8', newline='').read()
old = '''        { CONTROLLER_BUTTON_DPAD_LEFT, gamefunc_Turn_Left },
        { CONTROLLER_BUTTON_DPAD_RIGHT, gamefunc_Turn_Right },
'''
new = '''        { CONTROLLER_BUTTON_DPAD_LEFT, gamefunc_Strafe_Left },     // MiSTer: the d-pad strafes (Jess, 2026-11-19)
        { CONTROLLER_BUTTON_DPAD_RIGHT, gamefunc_Strafe_Right },
'''
if new in s:
    print('already'); sys.exit()
assert s.count(old) == 1, s.count(old)
s = s.replace(old, new).replace('// The core\'s joystick 1 (mister.h): its J1 buttons, the d-pad walking and\n    // turning,', '// The core\'s joystick 1 (mister.h): its J1 buttons, the d-pad walking and\n    // strafing,')
open(p, 'w', encoding='utf-8', newline='').write(s); print('patched config.cpp (d-pad strafes)')

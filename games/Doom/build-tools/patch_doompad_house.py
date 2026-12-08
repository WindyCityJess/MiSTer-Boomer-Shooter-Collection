"""Crispy Doom on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-08; Jess: Doom's buttons should
match the other ports): the house layout of the first-person ports (tools/MiSTer_Tools/tools/mappings/
Gamepad_Mapping.py, "PROPOSED HOUSE LAYOUT") in the Doom program, so in Doom, Doom II, Final Doom, the expansions
and Freedoom:
  A (the core's Run button)  jumps (Crispness: Allow Jumping); with jumping off it runs while held
  L2                         runs while held (it was the same button as A)
  L3                         turns always-run on and off (Crispy's own toggle, with its "Always run" message)
  R / R2 fire, B use, L strafe, Y next weapon, X previous weapon, Select map, Start menu: as before.
Start + L3 / Start + R3 stay the quick save / quick load (patch_quicksave_pad.py). Heretic, Hexen and Strife
(mister_dpad_actions set) keep their own buttons. Runs after patch_doomjump.py (it replaces its L3 jump).
Idempotent. usage: patch_doompad_house.py <crispydoom tree>"""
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
    print(rel, 'patched %d' % n if n else 'already')

edit('src/i_joystick.c', [
    ('#include "mister/mister_port.h"\n',
     '#include "mister/mister_port.h"\n#include "crispy.h"   // crispy->jump: the house layout\'s A (WindyCityJess, 2026-12-08)\n'),
    ('    joybjump = MISTER_JOY_L3;   // Doom: L3 jumps when Crispy\'s Allow Jumping is on (WindyCityJess, 2026-12-04)\n',
     '    // Doom: the house layout of the ports (WindyCityJess, 2026-12-08): A, the core\'s Run button, jumps (Allow\n'
     '    // Jumping; with it off A runs, MiSTer_UpdateJoystick()), L2 runs, L3 turns always-run on and off\n'
     '    // (Heretic, Hexen, Strife: their own, below)\n'
     '    joybjump = mister_dpad_actions ? -1 : MISTER_JOY_RUN;\n'
     '    if (!mister_dpad_actions && joybspeed < MAX_VIRTUAL_BUTTONS)\n'
     '    {\n'
     '        joybspeed = MISTER_JOY_L2;\n'
     '    }\n'),
    ('        buttons |= 1u << (mister_dpad_actions & MISTER_DPAD_FLY ? MISTER_JOY_L2 : MISTER_JOY_RUN);\n',
     '        // L2 runs: its own button in Doom (A jumps there) and in Heretic and Hexen (Run flies down)\n'
     '        buttons |= 1u << (mister_dpad_actions & MISTER_DPAD_FLY || !mister_dpad_actions ? MISTER_JOY_L2 : MISTER_JOY_RUN);\n'),
    ('        // L3 on its own is a button of the game (the jump in Doom), not with Start (WindyCityJess, 2026-12-04)\n'
     '        if (l3 && !start) buttons |= 1u << MISTER_JOY_L3;\n',
     '        // L3 on its own (not with Start): in Doom it turns always-run on and off, Crispy\'s key for it (its\n'
     '        // message), only the key down, which G_BuildTiccmd() takes back itself (WindyCityJess, 2026-12-08)\n'
     '        if (!mister_dpad_actions)\n'
     '        {\n'
     '            static unsigned int l3Alone;\n'
     '            if (l3 && !start && !l3Alone && !combo)\n'
     '            {\n'
     '                event_t kev;\n'
     '                memset(&kev, 0, sizeof kev);\n'
     '                kev.type = ev_keydown; kev.data1 = key_toggleautorun; D_PostEvent(&kev);\n'
     '            }\n'
     '            l3Alone = l3;\n'
     '        }\n'
     '        else if (l3 && !start) buttons |= 1u << MISTER_JOY_L3;\n'),
    ('    mister_joy_pressed = buttons & ~mister_joy_held;\n',
     '    // Doom with Allow Jumping off: A has no jump to do, so it runs, as on the other ports\' games without one\n'
     '    if (!mister_dpad_actions && !crispy->jump && (buttons & (1u << MISTER_JOY_RUN)))\n'
     '    {\n'
     '        buttons |= 1u << MISTER_JOY_L2;\n'
     '    }\n'
     '    mister_joy_pressed = buttons & ~mister_joy_held;\n'),
])
# Crispy's always-run toggle puts back the button it had before; the first time, its default 2 was the Run
# button, A, which jumps now
edit('src/doom/g_game.c', [
    ('        static int joybspeed_old = 2;\n',
     '#ifdef MISTER_HYBRID\n        static int joybspeed_old = MISTER_JOY_L2;   // L2 runs (patch_doompad_house.py)\n#else\n'
     '        static int joybspeed_old = 2;\n#endif\n'),
])

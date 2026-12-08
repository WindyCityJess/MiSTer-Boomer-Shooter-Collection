"""Crispy Doom on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-03; Jess: "Add Key Combination of
Start+L3 to Quick Save (flash banner at top of screen) and Start+R3 to Quick Load"): L3 (hybrid SDL button 30)
clicked while Start is held presses the quick save key, R3 (button 31) the quick load key (the games' own
quicksave and quickload, with their messages); Start alone reaches the game on its release, and not at all
after a combo, so the menu does not open first. Doom, Heretic, Hexen and Strife share i_joystick.c.
usage: patch_quicksave_pad.py <crispydoom tree>  (idempotent)"""
import os, sys
p = os.path.join(sys.argv[1], 'src/i_joystick.c')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
old = '''    mister_joy_pressed = buttons & ~mister_joy_held;
'''.replace('\n', nl)
new = '''    // Start + L3 is the quick save, Start + R3 the quick load (the games' keys for them, with their messages);
    // Start alone reaches the game on its release, so the menu does not open first (WindyCityJess, 2026-12-03)
    {
        static unsigned int startWas, combo, pulse, l3Was, r3Was;
        unsigned int start = buttons & (1u << MISTER_JOY_MENU);
        unsigned int l3 = buttons & (1u << 30), r3 = buttons & (1u << 31);
        int quick = 0;

        if (start)
        {
            if (l3 && !l3Was) { quick = key_menu_qsave; combo = 1; }
            if (r3 && !r3Was) { quick = key_menu_qload; combo = 1; }
            buttons &= ~(1u << MISTER_JOY_MENU);
        }
        else
        {
            if (startWas && !combo) pulse = 2;
            combo = 0;
        }
        if (pulse) { buttons |= 1u << MISTER_JOY_MENU; pulse--; }
        startWas = start; l3Was = l3; r3Was = r3;
        if (quick)
        {
            event_t kev;
            memset(&kev, 0, sizeof kev);
            kev.type = ev_keydown; kev.data1 = quick; D_PostEvent(&kev);
            kev.type = ev_keyup; D_PostEvent(&kev);
        }
    }
    mister_joy_pressed = buttons & ~mister_joy_held;
'''.replace('\n', nl)
# the block is in once its own Start + L3 line is (the later patches rewrite other lines of it: patch_doomjump.py,
# patch_doompad_house.py; a check for the whole block put a second copy in every build after them, 2026-12-08)
if new in s or 'if (l3 && !l3Was) { quick = key_menu_qsave; combo = 1; }' in s:
    print('i_joystick.c already')
else:
    assert s.count(old) == 1, s.count(old)
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s.replace(old, new))
    print('i_joystick.c patched')

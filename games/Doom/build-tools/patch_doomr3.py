"""Crispy Doom on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-08; Jess approved the house layout's
R3): in the Doom program (Doom, Doom II, Final Doom, the expansions, Freedoom) R3 alone centers the view: Crispy's
look-center key (End) is held while R3 is. Not with Start (Start + R3 is the quick load). Heretic, Hexen and Strife
too since 2026-12-14 (QOL.txt view centering; R3 has no other job there): their look-center key is the same
key_lookcenter. The block goes just before patch_doompad_house.py's jump block, outside
every other patch's text. Runs after patch_doompad_house.py. Idempotent. usage: patch_doomr3.py <crispydoom tree>"""
import os, sys

p = os.path.join(sys.argv[1], 'src/i_joystick.c')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
anchor = '    // Doom with Allow Jumping off: A has no jump to do, so it runs, as on the other ports\' games without one\n'
block = '''    // Doom: R3 alone centers the view, the house layout's R3: Crispy's look-center key held while R3 is; not with
    // Start, Start + R3 is the quick load (patch_doomr3.py, WindyCityJess, 2026-12-08)
    {   // every game: Doom, Heretic, Hexen, Strife (2026-12-14)
        static int r3Center;
        int r3 = (buttons >> 31) & 1, start = SDL_JoystickGetButton(joystick, MISTER_JOY_MENU);
        event_t kev;

        memset(&kev, 0, sizeof kev);
        kev.data1 = key_lookcenter;
        if (r3 && !start && !r3Center && key_lookcenter)
        {
            kev.type = ev_keydown; D_PostEvent(&kev); r3Center = 1;
        }
        else if (!r3 && r3Center)
        {
            kev.type = ev_keyup; D_PostEvent(&kev); r3Center = 0;
        }
    }
'''
anchor, block = anchor.replace('\n', nl), block.replace('\n', nl)
OLD = '    if (!mister_dpad_actions)' + nl + '    {' + nl + '        static int r3Center;'
NEW = '    {   // every game: Doom, Heretic, Hexen, Strife (2026-12-14)' + nl + '        static int r3Center;'
if 'patch_doomr3.py' in s and OLD in s:   # the 2026-12-08 block, Doom only: for every game now
    s = s.replace(OLD, NEW)
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print('src/i_joystick.c patched (every game)')
elif 'patch_doomr3.py' in s:
    print('src/i_joystick.c already')
else:
    assert s.count(anchor) == 1, ('anchor', s.count(anchor))
    s = s.replace(anchor, block + anchor)
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print('src/i_joystick.c patched')

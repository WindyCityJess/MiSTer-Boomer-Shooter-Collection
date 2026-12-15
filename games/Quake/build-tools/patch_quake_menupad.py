"""Quake (ChocolateQuake) on the MiSTer: A chooses and B goes back in the menus (Jess, 2026-12-15).
  The hybrid build's menus took Enter / Escape only from the OSD's and the core's Menu OK / Menu Back buttons,
  which Main_MiSTer's default map for the 8BitDo Pro 2 leaves without a button: on the SS1 the main menu could be
  walked with the d-pad but no entry chosen (2026-12-15). In a menu A is now Enter and B Escape (not while a
  button is being bound); in the game they stay the pad's own buttons (jump, ...).
By WindyCityJess, written with AI assistance, 2026-12-15. Idempotent.
usage: patch_quake_menupad.py <ChocolateQuake_MiSTer tree>"""
import os, sys
p = os.path.join(sys.argv[1], 'chocolatequake', 'src', 'input', 'src', 'in_gamepad.c')
s = open(p, encoding='utf-8', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
old = ('        default:\n'
       '            if (key_dest == key_menu && !bind_grab) {\n'
       '                return 0;\n'
       '            }\n')
new = ('        default:\n'
       '            // MiSTer (patch_quake_menupad.py, 2026-12-15): A Enter, B Escape in the menus\n'
       '            if (key_dest == key_menu && !bind_grab\n'
       '                && Sys_FloatTime() - bound_time >= 0.25) {\n'
       '                if (button == &buttons[SDL_CONTROLLER_BUTTON_A]) {\n'
       '                    return K_ENTER;\n'
       '                }\n'
       '                if (button == &buttons[SDL_CONTROLLER_BUTTON_B]) {\n'
       '                    return K_ESCAPE;\n'
       '                }\n'
       '            }\n'
       '            if (key_dest == key_menu && !bind_grab) {\n'
       '                return 0;\n'
       '            }\n')
# The pad log of 2026-12-15 (SS1): one press of A came as A plus the OSD's Menu OK (PADDLE3, Enter) and Menu Back
# (PADDLE4, Escape) in the same frame, so Single Player opened and closed again. A Menu Back that comes while A is
# held is dropped.
eold = ('        case K_ESCAPE:\n'
        '            if (button == &buttons[SDL_CONTROLLER_BUTTON_START]) {\n')
enew = ('        case K_ESCAPE:\n'
        '            // MiSTer (patch_quake_menupad.py, 2026-12-15): not the Menu Back that comes with A\n'
        '            if (button->key == K_ESCAPE && button != &buttons[SDL_CONTROLLER_BUTTON_START]\n'
        '                && buttons[SDL_CONTROLLER_BUTTON_A].pressed) {\n'
        '                return 0;\n'
        '            }\n'
        '            if (button == &buttons[SDL_CONTROLLER_BUTTON_START]) {\n')
eold, enew = eold.replace('\n', nl), enew.replace('\n', nl)
if enew not in s:
    assert s.count(eold) == 1, 'escape anchor not found'
    s = s.replace(eold, enew)
    open(p, 'w', encoding='utf-8', newline='').write(s)
    print('in_gamepad.c escape patched')

# MISTER_PADLOG=1 (tests): each controller button event to stderr with the pad it came from, the one the game reads,
# the menu state and the key it became (2026-12-15)
lold = ('static void IN_ButtonEvent(const SDL_ControllerButtonEvent* event) {\n'
        '    if (event->which != gamepad_id) {\n')
lnew = ('static void IN_ButtonEvent(const SDL_ControllerButtonEvent* event) {\n'
        '    if (getenv("MISTER_PADLOG")) // MiSTer (patch_quake_menupad.py, 2026-12-15)\n'
        '        fprintf(stderr, "quake pad: button %d %s from %d, the game reads %d, key_dest %d\\n", event->button,\n'
        '                event->state == SDL_PRESSED ? "down" : "up", (int) event->which, (int) gamepad_id, (int) key_dest);\n'
        '    if (event->which != gamepad_id) {\n')
lold, lnew = lold.replace('\n', nl), lnew.replace('\n', nl)
if lnew not in s:
    assert s.count(lold) == 1, 'log anchor not found'
    s = s.replace(lold, lnew)
    if '#include <stdlib.h>' not in s:
        s = '#include <stdlib.h>' + nl + '#include <stdio.h>' + nl + s
    open(p, 'w', encoding='utf-8', newline='').write(s)
    print('in_gamepad.c log patched')
old, new = old.replace('\n', nl), new.replace('\n', nl)
if new in s:
    print('in_gamepad.c already')
else:
    assert s.count(old) == 1, 'anchor not found'
    open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new))
    print('in_gamepad.c patched')

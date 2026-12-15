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
old, new = old.replace('\n', nl), new.replace('\n', nl)
if new in s:
    print('in_gamepad.c already')
else:
    assert s.count(old) == 1, 'anchor not found'
    open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new))
    print('in_gamepad.c patched')

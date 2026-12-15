"""Descent / Descent II (DXX-Rebirth) on the MiSTer: one pad press acts in one window only (Jess, 2026-12-15).
The pad comes in twice, as an SDL game controller and as an SDL joystick, so each press is two SDL events in the same
batch. On New Game's Select Starting Level page the first one closed the page, and the second one then reached
the mission list under it, which chose the mission again and opened the page again: the game never started
(SS1, DXX_PADLOG backtrace, patch_dxx_menulog.py). event_poll already stops between batches when the front window
changes ("pressing 'Return' really fast at 'Difficulty Level' causing multiple games to be started"); this does
the same inside a batch for presses: once the front window has changed, the batch's key / button / mouse-button
downs are dropped. Releases, axes and hats still go through, so no button stays held.
By WindyCityJess, written with AI assistance, 2026-12-15. Idempotent.
usage: patch_dxx_menudouble.py <DXXRebirth_MiSTer tree>"""
import os, sys
p = os.path.join(sys.argv[1], 'dxxrebirth', 'common', 'arch', 'sdl', 'event.cpp')
s = open(p, encoding='utf-8', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
old = ('\tfor (auto &&event : events)\n'
       '\t{\n'
       '\t\twindow_event_result result;\n'
       '\t\tswitch(event.type) {\n')
new = ('\tfor (auto &&event : events)\n'
       '\t{\n'
       '\t\twindow_event_result result;\n'
       '\t\t/* MiSTer (patch_dxx_menudouble.py): a press that came in the same batch as the one that changed the\n'
       '\t\t * front window is dropped: the pad is both a game controller and a joystick, two events a press.\n'
       '\t\t */\n'
       '\t\tif (window_get_front() != front_window)\n'
       '\t\t\tswitch (event.type)\n'
       '\t\t\t{\n'
       '\t\t\t\tcase SDL_KEYDOWN:\n'
       '\t\t\t\tcase SDL_MOUSEBUTTONDOWN:\n'
       '#if DXX_MAX_JOYSTICKS\n'
       '\t\t\t\tcase SDL_JOYBUTTONDOWN:\n'
       '#if SDL_MAJOR_VERSION == 2\n'
       '\t\t\t\tcase SDL_CONTROLLERBUTTONDOWN:\n'
       '#endif\n'
       '#endif\n'
       '\t\t\t\t\tcontinue;\n'
       '\t\t\t\tdefault:\n'
       '\t\t\t\t\tbreak;\n'
       '\t\t\t}\n'
       '\t\tswitch(event.type) {\n')
old, new = old.replace('\n', nl), new.replace('\n', nl)
if 'patch_dxx_menudouble.py' in s:
    print('event.cpp already')
else:
    assert s.count(old) == 1, 'anchor: %d' % s.count(old)
    open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new))
    print('event.cpp patched')

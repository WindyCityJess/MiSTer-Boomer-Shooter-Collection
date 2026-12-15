"""Screamer and Screamer 2 (OpenScreamer) on the MiSTer: A chooses and B goes back in the menus (Jess, 2026-12-15).
  On the hybrid build the menus took Enter / Escape only from the OSD's or the core's own Menu OK / Menu Back
  buttons, which Main_MiSTer's default map for the 8BitDo Pro 2 leaves without a button, so no menu entry could be
  chosen with the pad. A set map that put Menu OK on A crashed the game (exit code 139, SS1 2026-12-14 and
  2026-12-15), so the map stays off and the game itself now takes A as Enter and B as Escape while a menu is up
  (as its non-hybrid build does). In a race A and B stay Accelerate and Brake.
By WindyCityJess, written with AI assistance, 2026-12-15. Idempotent.
usage: patch_screamer_pad.py <OpenScreamer_MiSTer tree>"""
import os, sys
p = os.path.join(sys.argv[1], 'openscreamer', 'port', 'src', 'controls.c')
s = open(p, encoding='utf-8', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
old = ('    case SDL_CONTROLLER_BUTTON_PADDLE1:    return SDLK_ESCAPE;\n'
       '#else\n')
new = ('    case SDL_CONTROLLER_BUTTON_PADDLE1:    return SDLK_ESCAPE;\n'
       '    /* MiSTer (patch_screamer_pad.py, 2026-12-15): A and B in the menus too, as without the core */\n'
       '    case SDL_CONTROLLER_BUTTON_A:          return SDLK_RETURN;\n'
       '    case SDL_CONTROLLER_BUTTON_B:          return SDLK_ESCAPE;\n'
       '#else\n')
old, new = old.replace('\n', nl), new.replace('\n', nl)
if new in s:
    print('controls.c already')
else:
    assert s.count(old) == 1, 'anchor not found'
    open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new))
    print('controls.c patched')

"""Screamer and Screamer 2 (OpenScreamer) on the MiSTer: a menu choice with the pad no longer crashes (Jess, 2026-12-15).
  The crash (exit code 139, SS1 2026-12-14 and 2026-12-15): one press of A reached the menu as two Enter keys in the
  same frame (A as the library's Menu OK when the pad has no MiSTer mapping, plus a second source: the set map's
  Menu OK on A, or this script's first version, which made A Enter in the game too). menu_run() takes the item list
  and its length once a frame (items, n) and every key of that frame against them: the first Enter changed the page,
  the second took &items[sel[page]] of the old page's list with the new page's selection, past its end (the crash
  build's backtrace: menu_run, main.c 9614, a wild 'it'). Now the keys after a page change wait for the next frame.
  This script's first version (A Enter and B Escape in the menus in controls.c) is taken out again: the library
  already gives A as Menu OK without a mapping, and a second Enter would toggle an option twice.
By WindyCityJess, written with AI assistance, 2026-12-15. Idempotent.
usage: patch_screamer_pad.py <OpenScreamer_MiSTer tree>"""
import os, sys
src = os.path.join(sys.argv[1], 'openscreamer', 'port', 'src')

def edit(name, old, new, undo=False):
    p = os.path.join(src, name)
    s = open(p, encoding='utf-8', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    old, new = old.replace('\n', nl), new.replace('\n', nl)
    if undo:
        if old not in s:
            print(name, 'already'); return
    elif new in s:
        print(name, 'already'); return
    assert s.count(old) == 1, (name, old[:60])
    open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new))
    print(name, 'patched')

# the first version's A / B in the menus, out again
edit('controls.c',
     '    case SDL_CONTROLLER_BUTTON_PADDLE1:    return SDLK_ESCAPE;\n'
     '    /* MiSTer (patch_screamer_pad.py, 2026-12-15): A and B in the menus too, as without the core */\n'
     '    case SDL_CONTROLLER_BUTTON_A:          return SDLK_RETURN;\n'
     '    case SDL_CONTROLLER_BUTTON_B:          return SDLK_ESCAPE;\n',
     '    case SDL_CONTROLLER_BUTTON_PADDLE1:    return SDLK_ESCAPE;\n', undo=True)

# one page a frame: the keys after a page change go to the next frame's list
edit('main.c',
     '            SDL_Event ev;\n'
     '            while (SDL_PollEvent(&ev)) {\n'
     '                if (ev.type == SDL_QUIT) result = 0;\n'
     '                if (ev.type != SDL_KEYDOWN) continue;\n'
     '                const menu_item *it = &items[sel[page]];\n',
     '            SDL_Event ev;\n'
     '            const int poll_page = page;   /* MiSTer (patch_screamer_pad.py, 2026-12-15): items and n are this page\'s */\n'
     '            while (page == poll_page && SDL_PollEvent(&ev)) {\n'
     '                if (ev.type == SDL_QUIT) result = 0;\n'
     '                if (ev.type != SDL_KEYDOWN) continue;\n'
     '                const menu_item *it = &items[sel[page]];\n')

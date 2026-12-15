"""Electric Highways on the MiSTer (Jess, 2026-11-24): English only, and the opening sequence can be skipped.

- The title went to a language screen (English / Russian: GAME_SPRITE's AGAME_SPRITE2, mouse boxes) before
  the main menu. It now goes straight to the main menu as English (LANGUAGE_VAR 0), the way the English
  choice did.
- "New game" runs a long text-and-camera opening (AGAME_SPRITE3..15, each page on Use) that ends in
  AGAME_SPRITE16 (white flash, the player teleported to the start, music on). Start (Esc on the pad) during
  any of those pages jumps to that end: the music starts, the overlays are cleared, AGAME_SPRITE16 finishes.
Edits the set's GAME.CON and DEFS.CON (copies of Data/). usage: patch_ehmenu.py <set folder>  (idempotent)"""
import os, sys
setdir = sys.argv[1]

def edit(name, pairs):
    p = os.path.join(setdir, name)
    s = open(p, encoding='latin1', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    n = 0
    for old, new in pairs:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        # in already: the whole edit, or (DEFS.CON, where patch_ehperf.py adds lines after the same anchor) its first new line
        if new in s or (new.startswith(old) and new[len(old):].split(nl)[0] + nl in s): continue
        assert s.count(old) == 1, f'{name}: {old[:60]!r} x{s.count(old)}'
        s = s.replace(old, new); n += 1
    if n: open(p, 'w', encoding='latin1', newline='').write(s)
    print(name, 'patched' if n else 'already')

edit('DEFS.CON', [
    ('gamevar myz 0 0\n', 'gamevar myz 0 0\ngamevar EH_INTRO 0 0   // MiSTer (patch_ehmenu.py): in the opening sequence\ngamevar EH_ESC 0 0\n'),
])
SKIP = '''// MiSTer (Jess, 2026-11-24): Start (Esc) skips the opening sequence: straight to its end, AGAME_SPRITE16
setvar EH_INTRO 0
ifaction AGAME_SPRITE3 setvar EH_INTRO 1
ifaction AGAME_SPRITE4 setvar EH_INTRO 1
ifaction AGAME_SPRITE5 setvar EH_INTRO 1
ifaction AGAME_SPRITE6 setvar EH_INTRO 1
ifaction AGAME_SPRITE7 setvar EH_INTRO 1
ifaction AGAME_SPRITE8 setvar EH_INTRO 1
ifaction AGAME_SPRITE9 setvar EH_INTRO 1
ifaction AGAME_SPRITE10 setvar EH_INTRO 1
ifaction AGAME_SPRITE11 setvar EH_INTRO 1
ifaction AGAME_SPRITE12 setvar EH_INTRO 1
ifaction AGAME_SPRITE13 setvar EH_INTRO 1
ifaction AGAME_SPRITE14 setvar EH_INTRO 1
ifaction AGAME_SPRITE15 setvar EH_INTRO 1
ifvare EH_INTRO 1
{
getuserdef[THISACTOR].esc_key EH_ESC
ifvare EH_ESC 1
{
setuserdef[THISACTOR].esc_key 0
ifvarn MUSIC_VAR 666 starttrack 0
globalsound SOUND21
setvar ALPHA_VAR 0 setvar ALPHA_VAR2 0 setvar TEXTVAR 0 setvar TEXTBRIGHTNESS3 0 setvar PRESS_VAR 1
palfrom 60 63 63 63
action AGAME_SPRITE16
}
}

ifaction AGAME_SPRITE3 {
state controlplayer
setplayer[THISACTOR].horiz 100
setvar PRESS_VAR 1'''
edit('GAME.CON', [
    # the title: English, straight to the main menu
    ('setvar MENU_VAR 1 palfrom 60 0\nsetvar PRESS_VAR 0 setvar MENU_SCREEN 1 action AGAME_SPRITE2 }',
     'setvar MENU_VAR 1 palfrom 60 0\nsetvar TEXTVAR 0 setvar PRESS_VAR 1 setvar LANGUAGE_VAR 0 setvar MENU_SCREEN 0 action AGAME_SPRITE_LOADGAME }   // MiSTer: English, no language screen (Jess, 2026-11-24)'),
    # the opening sequence: Start skips it
    ('ifaction AGAME_SPRITE3 {\nstate controlplayer\nsetplayer[THISACTOR].horiz 100\nsetvar PRESS_VAR 1', SKIP),
])

# The menu (title and in-game, MENU_VAR 1) was a mouse cursor over five hit boxes; on the pad only the right stick
# moved it. The d-pad (and the left stick) now step between the items: up/down walk the cursor to the next item's
# box, skipping LOAD GAME when there is no saved game, and holding repeats every 8 tics. (Jess, 2026-12-07)
edit('DEFS.CON', [
    ('gamevar EH_ESC 0 0\n', 'gamevar EH_ESC 0 0\ngamevar EH_ITEM 0 0   // MiSTer (patch_ehmenu.py): d-pad menu stepping\ngamevar EH_DIR 0 0\ngamevar EH_NAVCD 0 0\n'),
])
NAV = '''// MiSTer (patch_ehmenu.py, 2026-12-07): the d-pad steps the menu cursor between the five items
state ehnav_step
ifvarn EH_NAVCD 0 break
setvar EH_NAVCD 8
setvar EH_ITEM 4
ifvarl mousey 9191424 setvar EH_ITEM 3
ifvarl mousey 7241728 setvar EH_ITEM 2
ifvarl mousey 5259264 setvar EH_ITEM 1
ifvarl mousey 3309568 setvar EH_ITEM 0
addvarvar EH_ITEM EH_DIR
ifvarl EH_ITEM 0 setvar EH_ITEM 4
ifvarg EH_ITEM 4 setvar EH_ITEM 0
ifvare EH_ITEM 1 ifvarn SAVEDGAME_VAR 1 addvarvar EH_ITEM EH_DIR
setvar mousex 10485760
ifvare EH_ITEM 0 setvar mousey 2310144
ifvare EH_ITEM 1 setvar mousey 4276224
ifvare EH_ITEM 2 setvar mousey 6242304
ifvare EH_ITEM 3 setvar mousey 8241152
ifvare EH_ITEM 4 setvar mousey 10174464
ends

onevent EVENT_MOVEFORWARD
setvar RETURN -1
ifvare MENU_VAR 1 { setvar EH_DIR -1 state ehnav_step }
endevent

onevent EVENT_MOVEBACKWARD
setvar RETURN -1
ifvare MENU_VAR 1 { setvar EH_DIR 1 state ehnav_step }
endevent'''
edit('GAME.CON', [
    ('onevent EVENT_MOVEFORWARD\nsetvar RETURN -1 \nendevent\n\nonevent EVENT_MOVEBACKWARD\nsetvar RETURN -1 \nendevent', NAV),
])
# the repeat delay runs down every tic the menu reads input
edit('SCREEN.CON', [
    ('onevent EVENT_PROCESSINPUT\n\nifvarg MENU_VAR 0 state mousecontrol',
     'onevent EVENT_PROCESSINPUT\n\nifvarg EH_NAVCD 0 subvar EH_NAVCD 1   // MiSTer (patch_ehmenu.py): d-pad repeat delay\nifvarg MENU_VAR 0 state mousecontrol'),
])

# The pad test of 2026-12-15 (SS1, virtual pad): up and the left stick step the menu, but A (Jump) chose nothing
# (the items act on Use: ifhitspace) and d-pad down (Crouch) did not step. In the menu A now also presses Use,
# and Crouch steps down like the left stick back. (Jess, 2026-12-15)
edit('DEFS.CON', [
    ('gamevar EH_NAVCD 0 0\n', 'gamevar EH_NAVCD 0 0\ngamevar EH_BITS 0 0   // MiSTer (patch_ehmenu.py): A as Use in the menu\ngamevar EH_B 0 0\n'),
])
edit('GAME.CON', [
    ('onevent EVENT_CROUCH\nsetvar RETURN -1\nendevent\n',
     'onevent EVENT_CROUCH\nsetvar RETURN -1\nifvare MENU_VAR 1 { setvar EH_DIR 1 state ehnav_step }   // MiSTer (patch_ehmenu.py): d-pad down steps the menu\nendevent\n'),
])
edit('SCREEN.CON', [
    ('\t\tsetinput[THISACTOR].horz 0\n\t\tsetinput[THISACTOR].avel 0\n',
     '\t\tsetinput[THISACTOR].horz 0\n\t\tsetinput[THISACTOR].avel 0\n'
     '\t\t// MiSTer (patch_ehmenu.py, 2026-12-15): A (Jump, bit 0) also presses Use (bit 29), which the items act on\n'
     '\t\tgetinput[THISACTOR].bits EH_BITS\n\t\tsetvarvar EH_B EH_BITS\n\t\tandvar EH_B 1\n'
     '\t\tifvare EH_B 1 { orvar EH_BITS 536870912 setinput[THISACTOR].bits EH_BITS }\n'),
])

# The opening's pages ("click to continue") also go on Use: with the pad, A turns them too. Seen 2026-12-15: New Game
# started the opening but A did not turn its first page. (Jess, 2026-12-15)
edit('SCREEN.CON', [
    ('ifvarg MENU_VAR 0 state mousecontrol\n\nendevent',
     'ifvarg MENU_VAR 0 state mousecontrol\n'
     'ifvarg EH_INTRO 0 { getinput[THISACTOR].bits EH_BITS setvarvar EH_B EH_BITS andvar EH_B 1 ifvare EH_B 1 { orvar EH_BITS 536870912 setinput[THISACTOR].bits EH_BITS } }   // MiSTer (patch_ehmenu.py): A turns the opening\'s pages\n'
     '\nendevent'),
])

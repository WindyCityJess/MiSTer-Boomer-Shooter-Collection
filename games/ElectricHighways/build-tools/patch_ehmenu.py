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
        if new in s: continue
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

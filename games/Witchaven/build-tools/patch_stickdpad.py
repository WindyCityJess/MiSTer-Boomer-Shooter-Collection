"""jfbuild ports on the MiSTer (2026-12-02, Jess: the left stick is to strafe, not turn as well): each game
tells the engine layer when a menu is up. Main_MiSTer presses the d-pad together with the left stick, and the
engine turns the d-pad into the arrow keys, so a stick tilted fully left strafed by its axis and turned by the
arrow at once (or, where patch_dpadstrafe_game.py holds the strafe key with d-pad left/right, held the strafe
key, which blocks the right stick's turning). setjoystickdpad(0) (jfbuild/src/sdlayer2.c, misterjoyupdate)
drops the d-pad directions the stick points in while playing; setjoystickdpad(1) keeps them in the menus, which
the stick moves through as the d-pad does. Danik's Shadow Warrior does the same (draw.c: setjoystickdpad
(UsingMenus)). The call is guarded by MISTER_HYBRID (the x86 host builds have no such function).
usage: patch_stickdpad.py <tree or src parent> tekwar|whaven|whaven2|corr8|fate|shaolin  (idempotent)"""
import os, sys
root, game = sys.argv[1], sys.argv[2]
note = '// MiSTer: the left stick strafes, it is the d-pad only in the menus (patch_stickdpad.py)'
D = 'extern void setjoystickdpad(int);'

def guard(indent, expr):
    return ('#ifdef MISTER_HYBRID\n' + indent + '{ ' + D + ' setjoystickdpad(' + expr + '); }   ' + note + '\n#endif\n')

spec = {
    # (file, [(anchor, insertion, before?)])
    'tekwar': ('src/tekgame.c', [
        ('        mistercheats(activemenu == 0 && option[4] == 0);\n',
         '        { ' + D + ' setjoystickdpad(activemenu != 0); }   ' + note + '\n', False),
        # after the play loop: the mission screens, debriefing and the end screens pick with the d-pad
        ('          drawscreen(screenpeek,(totalclock-gotlastpacketclock)*(65536/TICSPERFRAME));\n     }\n     ready2send = 0;\n',
         guard('     ', '1'), False),
    ]),
    'whaven': ('src/whaven.c', [
        ('        mistercheats(gameactivated == 1 && escapetomenu == 0);\n',
         '        { ' + D + ' setjoystickdpad(gameactivated == 0 || escapetomenu == 1); }   ' + note + '\n', False),
    ]),
    'whaven2': ('src/whaven.c', [
        ('          mistercheats(gameactivated == 1 && escapetomenu == 0);\n',
         '          { ' + D + ' setjoystickdpad(gameactivated == 0 || escapetomenu == 1); }   ' + note + '\n', False),
    ]),
    'corr8': ('src/c8port.c', [
        # every frame flip, in play and in the menus, goes through c8_nextpage()
        ('void c8_nextpage(void) {\n    handleevents();\n',
         '    { extern int playingGameFlag, inMenuFlag; ' + D + ' setjoystickdpad(!playingGameFlag || inMenuFlag); }   ' + note + '\n', False),
    ]),
    'fate': ('src/fate.c', [
        # no menus: once, before the play loop
        ('    stepClock = totalclock;\n', guard('    ', '0'), False),
    ]),
    'shaolin': ('src/lsp_main.c', [
        ('        handleevents();\n        if (quitevent) break;\n',
         guard('        ', 'lsp_menu_isopen() || lsp_screen != SCREEN_GAME'), False),
    ]),
}
rel, edits = spec[game]
p = os.path.join(root, rel); s = open(p, encoding='utf-8', errors='replace', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
n = 0
for anchor, line, before in edits:
    anchor, line = anchor.replace('\n', nl), line.replace('\n', nl)
    if line in s:
        continue
    assert s.count(anchor) == 1, (game, anchor[:50], s.count(anchor))
    s = s.replace(anchor, (line + anchor) if before else (anchor + line)); n += 1
if n:
    open(p, 'w', encoding='utf-8', newline='').write(s)
print(game, rel, 'patched' if n else 'already')

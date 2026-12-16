"""Electric Highways on the MiSTer: A confirms in the main menu (Jess, 2026-12-16; claude-2f's Pinedra pass: the main
menu is the game's own pointer menu, GAME.CON's mouse boxes with ifhitspace, so only Use, the pad's B, clicked).
In the player actor, each tic, EH_A is 1 while Use or Jump (the pad's A; input bit 0, SK_JUMP) is held; the menu's
blocks (actor MENU_SPRITE) test EH_A where they tested ifhitspace, and its press latch (PRESS_VAR) waits for both to be let go. The
pointer still moves with the stick; B still clicks. Only MENU_SPRITE's blocks: the ending sequences and the play
itself are unchanged. WindyCityJess, written with AI assistance, 2026-12-16.
Edits the set's GAME.CON and DEFS.CON. Idempotent. usage: patch_ehmenua.py <set folder>"""
import os, sys, re
setdir = sys.argv[1]
TAG = 'patch_ehmenua.py'

def load(name):
    p = os.path.join(setdir, name)
    s = open(p, encoding='latin1', newline='').read()
    return p, s, ('\r\n' if '\r\n' in s else '\n')

p, s, nl = load('DEFS.CON')
if 'gamevar EH_A ' not in s:
    old = 'gamevar myz 0 0' + nl
    assert s.count(old) == 1
    s = s.replace(old, old + 'gamevar EH_A 0 0   // MiSTer (' + TAG + '): Use or Jump held, the menu\'s click' + nl
                  + 'gamevar EH_BITS 0 0' + nl)
    open(p, 'w', encoding='latin1', newline='').write(s); print('DEFS.CON patched')
else:
    print('DEFS.CON already')

p, s, nl = load('GAME.CON')
if TAG in s:
    print('GAME.CON already'); sys.exit(0)
latch = 'ifvare PRESS_VAR 1 ifhitspace { } else setvar PRESS_VAR 0'
assert s.count(latch) == 1, s.count(latch)
s = s.replace(latch,
    '// MiSTer (' + TAG + '): EH_A = Use or Jump (the pad\'s A) held; the menu clicks on it' + nl
    + 'setvar EH_A 0 ifhitspace setvar EH_A 1' + nl
    + 'getinput[THISACTOR].bits EH_BITS andvar EH_BITS 1 ifvare EH_BITS 1 setvar EH_A 1' + nl
    + 'ifvare PRESS_VAR 1 ifvare EH_A 1 { } else setvar PRESS_VAR 0', 1)
start = s.index('actor MENU_SPRITE')  # the menu's actor, to its end
end = s.index('enda', start)
seg = s[start:end]
n1 = seg.count('ifhitspace ifvare PRESS_VAR 0')
n2 = seg.count('ifvare PRESS_VAR 0 ifhitspace')
seg = seg.replace('ifhitspace ifvare PRESS_VAR 0', 'ifvare EH_A 1 ifvare PRESS_VAR 0')
seg = seg.replace('ifvare PRESS_VAR 0 ifhitspace', 'ifvare PRESS_VAR 0 ifvare EH_A 1')
s = s[:start] + seg + s[end:]
open(p, 'w', encoding='latin1', newline='').write(s)
print('GAME.CON patched: %d + %d menu clicks' % (n1, n2))

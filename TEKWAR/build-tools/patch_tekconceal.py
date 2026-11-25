"""MiSTer (TekWar, Jess 2026-11-24): the 8BitDo's L3 (left stick click) conceals the weapon.

TekWar starts you unarmed; the first Fire draws the gun and "Conceal Weapon" (keys[27], the slash
key by default) lowers it again. The core's "J1," list has no slot for it, but the hybrid's SDL
joystick driver reports the stick clicks as buttons 30 (L3) and 31 (R3) beside the eight J1
buttons (EDuke32's MISTER_JOY_L3/R3). Engine layer (jfbuild/src/sdlayer2.c): button 30 becomes
joyb bit 10, the free bit after the eight actions (MISTERJOY_ACTION1 + 8). Game (src/tekgame.c):
the pad table grows to nine entries, the ninth being action 27, Conceal Weapon.
Jess's build only (a layout choice): not for the pull requests.
usage: patch_tekconceal.py <jftekwar tree>   (idempotent)"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', errors='replace', newline='').read()
    crlf = '\r\n' in s
    n = 0
    for old, new in pairs:
        if crlf:
            old, new = old.replace('\n', '\r\n'), new.replace('\n', '\r\n')
        if new in s:
            continue
        assert s.count(old) == 1, f'{rel}: {old[:50]!r} x{s.count(old)}'
        s = s.replace(old, new); n += 1
    if n:
        open(p, 'w', encoding='utf-8', newline='').write(s)
    print(rel, 'patched' if n else 'already')

edit('jfbuild/src/sdlayer2.c', [
    ('''	if (misterjoybuttons & ((1 << 29) | (1 << (MISTERJOY_NUMACTIONS + 1)))) b |= 1 << MISTERJOY_MENUBACK;
''', '''	if (misterjoybuttons & ((1 << 29) | (1 << (MISTERJOY_NUMACTIONS + 1)))) b |= 1 << MISTERJOY_MENUBACK;
	// SDL joystick button 30: the left stick's click (L3), which the hybrid driver reports beside the
	// J1 list; bit 10 of joyb, the free one after the eight actions (TekWar: Conceal Weapon)
	if (misterjoybuttons & (1 << 30)) b |= 1 << (MISTERJOY_ACTION1 + 8);
'''),
])
edit('src/tekgame.c', [
    ('''          static const int misterjoyactions[8] = { 6, 7, 8, 4, 21, 26, 14, -1 };
          for(i=0; i<8; i++) {
''', '''          static const int misterjoyactions[9] = { 6, 7, 8, 4, 21, 26, 14, -1, 27 };   // joyb bit 10 = L3: Conceal Weapon (2026-11-24)
          for(i=0; i<9; i++) {
'''),
])

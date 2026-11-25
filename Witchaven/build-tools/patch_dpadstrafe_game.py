"""jfbuild ports on the MiSTer (2026-11-19): each game tells the engine layer its strafe modifier
key (patch_dpadstrafe.py: held with d-pad left/right, so the d-pad strafes), from its input
routine every tic (the key tables load at different points in the four games).
usage: patch_dpadstrafe_game.py <tree> whaven|whaven2|tekwar|corr8  (idempotent)"""
import os, sys
root, game = sys.argv[1], sys.argv[2]
note = '// MiSTer: d-pad left/right strafe (patch_dpadstrafe_game.py)'
spec = {
    'whaven': ('src/whinp.c', '\tif(keystatus[keys[KEYSTRAFE]] == 0) {\n',
               '\t{ extern int misterjoydpadstrafekey; misterjoydpadstrafekey = keys[KEYSTRAFE]; }   ' + note + '\n'),
    'whaven2': ('src/whinp.c', '     if (keystatus[keys[KEYSTRAFE]] == 0 && keystatus[keys[KEYSTRAFE]+0x80] == 0) {\n',
                '     { extern int misterjoydpadstrafekey; misterjoydpadstrafekey = (unsigned char)keys[KEYSTRAFE]; }   ' + note + '\n'),
    'tekwar': ('src/tekgame.c', '     if( keystatus[keys[5]] == 0 && strafing == 0 ) {    // Les 09/28/95\n',
               '     { extern int misterjoydpadstrafekey; misterjoydpadstrafekey = keys[5]; }   ' + note + '\n'),
    'corr8': ('src/c8port.c', '    static int lastb, stickdown[8];\n',
              '    { extern int misterjoydpadstrafekey; misterjoydpadstrafekey = (unsigned char)keys[KEYSTRAFE]; }   ' + note + '\n'),
}
rel, anchor, line = spec[game]
p = os.path.join(root, rel); s = open(p, encoding='utf-8', errors='replace').read()
if line in s:
    print('already'); sys.exit(0)
assert s.count(anchor) == 1, (game, s.count(anchor))
# corr8: after the anchor (inside the function, after its declarations); the others: before it
s = s.replace(anchor, anchor + line) if game == 'corr8' else s.replace(anchor, line + anchor)
open(p, 'w', encoding='utf-8', newline='\n').write(s); print('patched', rel, '(d-pad strafe key)')

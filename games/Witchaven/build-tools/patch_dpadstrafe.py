"""jfbuild ports on the MiSTer (2026-11-19): the d-pad walks and strafes instead of walking and
turning (Jess: "the left analog stick and the D-pad should move the character forward,
backward, strafe left and strafe right"). The games' keyboard code turns on the left/right
arrows unless their strafe modifier key (Alt in all four: Witchaven KEYSTRAFE, Witchaven II
KEYSTRAFE, TekWar keys[5], Corridor 8 KEYSTRAFE) is held, so the engine layer holds that key
while d-pad left or right is down. The arrows still go out, so the menus keep working. The
game tells the engine its modifier key: misterjoydpadstrafekey = keys[KEYSTRAFE] after its
config is read (patch_dpadstrafe_game.py).
usage: patch_dpadstrafe.py <jfbuild>  (idempotent)"""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'src/sdlayer2.c'); s = open(p, encoding='utf-8', errors='replace').read()
pairs = [
    ('''static int misterjoybuttons = 0, misterjoyhat = 0, misterjoystickdpad = 1;
''', '''static int misterjoybuttons = 0, misterjoyhat = 0, misterjoystickdpad = 1;
int misterjoydpadstrafekey = 0;   // the game's strafe modifier scan code: held with d-pad left/right (patch_dpadstrafe.py)
'''),
    ('''		static int lastb = 0;
		int changed = b ^ lastb, k;

		for (k = 0; k < (int)(sizeof padkeys / sizeof padkeys[0]); k++) {
			if (changed & (1 << padkeys[k].bit)) {
				keystatus[padkeys[k].key] = (b >> padkeys[k].bit) & 1;
			}
		}
		lastb = b;
''', '''		static int lastb = 0;
		int changed = b ^ lastb, k;

		for (k = 0; k < (int)(sizeof padkeys / sizeof padkeys[0]); k++) {
			if (changed & (1 << padkeys[k].bit)) {
				keystatus[padkeys[k].key] = (b >> padkeys[k].bit) & 1;
			}
		}
		// d-pad left/right strafe: the game's strafe modifier key goes down with them
		if (misterjoydpadstrafekey && (changed & ((1 << MISTERJOY_DPADLEFT) | (1 << MISTERJOY_DPADRIGHT)))) {
			keystatus[misterjoydpadstrafekey & 0xff] = (b & ((1 << MISTERJOY_DPADLEFT) | (1 << MISTERJOY_DPADRIGHT))) != 0;
		}
		lastb = b;
'''),
]
n = 0
for old, new in pairs:
    if new in s: continue
    assert s.count(old) == 1, (old[:50], s.count(old))
    s = s.replace(old, new); n += 1
if n: open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('patched sdlayer2.c (d-pad strafe)' if n else 'already')

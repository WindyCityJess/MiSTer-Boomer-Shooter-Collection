"""MiSTer (the jfbuild ports on the jfSW core: Witchaven, Witchaven II, TekWar, Fate, Rock'n Shaolin, Skilander, Shadow
Warrior): QOL.txt "L/R stick sensitivity 25-300% in the OSD". The jfSW core's L. / R. Stick Sensitivity lines (status
bits 28:26 and 31:29: 100, 125, 150, 200, 300, 25, 50, 75 %) scale the sticks as the engine takes them from the pad
(joyaxis[] in jfbuild/src/sdlayer2.c): axes 0 and 1 by the left line, 2 and 3 by the right, clamped to the axis range.
The log says "mister: stick sensitivity left N%, right N% (OSD)" when the lines change. Not for Corridor 8, which scales
in its own pad code (patch_c8sticksens.py). WindyCityJess, written with AI assistance, 2026-12-17. Idempotent; runs
after patch_padads.py (it keeps the aim-down-the-barrel halving).
usage: patch_sticksens.py <jfbuild>"""
import os, sys

p = os.path.join(sys.argv[1], 'src', 'sdlayer2.c')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
TAG = 'patch_sticksens.py'
if TAG in s:
    print('sdlayer2.c already'); sys.exit(0)
nl = '\r\n' if '\r\n' in s else '\n'
func = ('// the OSD\'s L. / R. Stick Sensitivity lines (' + TAG + '): an axis of the core\'s pad scaled by its stick\'s line\n'
        'static int misterstickscale(int axis, int value)\n'
        '{\n'
        '\tstatic const int pct[8] = { 100, 125, 150, 200, 300, 25, 50, 75 };\n'
        '\tstatic int lastl = 100, lastr = 100;\n'
        '\tuint64_t st = MH_IsOpen() ? MH_OSDStatus() : 0;\n'
        '\tint l = pct[(st >> 26) & 7], r = pct[(st >> 29) & 7], v;\n'
        '\tif (l != lastl || r != lastr) { buildprintf("mister: stick sensitivity left %d%%, right %d%% (OSD)\\n", l, r); lastl = l; lastr = r; }\n'
        '\tv = value * (axis < 2 ? l : r) / 100;\n'
        '\treturn v > 32767 ? 32767 : v < -32768 ? -32768 : v;\n'
        '}\n\n').replace('\n', nl)
anchor = '// joyb from the buttons and the d-pad of the core\'s joystick' + nl
assert s.count(anchor) == 1, ('anchor', s.count(anchor))
s = s.replace(anchor, func + anchor)
# its declaration right before misterjoyupdate's, which handleevents follows: text no other patch matches as a whole
# (next to misterfollowresolution it broke the already-applied checks of patch_cheats.py and Fate's patch_hostbuild.py)
decl = 'static void misterjoyupdate(void);' + nl
assert s.count(decl) == 1, ('misterjoyupdate', s.count(decl))
s = s.replace(decl, 'static int misterstickscale(int axis, int value);   // ' + TAG + nl + decl)
old = 'joyaxis[ ev.jaxis.axis ] = (misterads && (ev.jaxis.axis == 2 || ev.jaxis.axis == 3)) ? ev.jaxis.value / 2 : ev.jaxis.value;'
assert s.count(old) == 1, ('axis', s.count(old))
s = s.replace(old, 'joyaxis[ ev.jaxis.axis ] = misterstickscale(ev.jaxis.axis, (misterads && (ev.jaxis.axis == 2 || ev.jaxis.axis == 3)) ? ev.jaxis.value / 2 : ev.jaxis.value);   // ' + TAG)
open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
print('sdlayer2.c patched')

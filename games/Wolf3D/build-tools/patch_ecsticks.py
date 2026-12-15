"""ECWolf (Wolfenstein 3D, Spear of Destiny) on the MiSTer: the collection's stick lines (WindyCityJess, written with
AI assistance, 2026-12-14; Jess approved L. and R. Stick Sensitivity, 25% to 300%, as on the other cores). The core's
Stick Sensitivity (O[31:28], 4 bits, 8 entries) becomes R. Stick Sensitivity on O[30:28] (old saved values 0..7 keep
their meaning: bit 31 was always 0), and L. Stick Sensitivity is new on O[40:38]; both 100, 125, 150, 200, 300, 25,
50, 75% (core/ECWolf.sv, ecwolf_core_sticks.patch).
  - the turn (controlx, whichever axis drives it) by R, as before, in patch_ecpadmenu.py's block (aim assist after)
  - every other stick function by its stick: the left stick's (axes 0, 1: forward / back, strafe) by L, the right
    stick's (axes 2, 3: a look assigned to its Y in Game Controller Setup) by R
Not on the automap's pan, not on the d-pad (digital, PollJoystickButtons()). The anchors sit outside every other
patch's text (patch_ecpadmenu.py checks its own whole). Runs after patch_ecpadmenu.py. Under MISTER_HYBRID.
Idempotent. usage: patch_ecsticks.py <ecwolf tree, e.g. ~/ionfury/ECWolf_MiSTer/ecwolf>"""
import os, sys

root = os.path.join(sys.argv[1], 'src')
TAG = 'patch_ecsticks.py'


def edit(rel, pairs):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
    if TAG in s:
        print(rel, 'already')
        return
    nl = '\r\n' if '\r\n' in s else '\n'
    for old, new in pairs:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        assert s.count(old) == 1, (rel, 'anchor', s.count(old), old[:70])
        s = s.replace(old, new)
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched')


edit('mister/mister.cpp', [
    ('''int MiSTer_StickSensitivity()
{
	static const int percent[16] = { 100, 125, 150, 200, 300, 25, 50, 75, 100, 100, 100, 100, 100, 100, 100, 100 };
	return percent[MH_OSD_GAME_BITS(MH_OSDStatus(), 28, 4)];
}
''', '''// R. Stick Sensitivity (bits 30:28; the old Stick Sensitivity's 4 bits, whose
// top bit was always 0) and L. Stick Sensitivity (bits 40:38), the
// collection's lines (patch_ecsticks.py, WindyCityJess, 2026-12-14)
static const int StickPercent[8] = { 100, 125, 150, 200, 300, 25, 50, 75 };

int MiSTer_StickSensitivity()
{
	return StickPercent[MH_OSD_GAME_BITS(MH_OSDStatus(), 28, 3) & 7];
}

int MiSTer_LStickSensitivity()
{
	return StickPercent[MH_OSD_GAME_BITS(MH_OSDStatus(), 38, 3) & 7];
}
'''),
])

edit('mister/mister.h', [
    ('''int MiSTer_StickSensitivity();
''', '''int MiSTer_StickSensitivity();
// L. Stick Sensitivity, the left stick's move and strafe, in percent; the
// right stick's is MiSTer_StickSensitivity() (patch_ecsticks.py, 2026-12-14)
int MiSTer_LStickSensitivity();
'''),
])

edit('wl_play.cpp', [
    ('''			else if(control[ConsolePlayer].buttonstate[bt_run])
				axis <<= 1;
#ifdef MISTER_HYBRID
			// Stick Sensitivity from the core's menu, for turning
''', '''			else if(control[ConsolePlayer].buttonstate[bt_run])
				axis <<= 1;
#ifdef MISTER_HYBRID
			// L. / R. Stick Sensitivity from the core's menu for everything but
			// the turn, by stick: the left stick (axes 0, 1) moves and strafes,
			// the right stick's Y (axis 3) looks (patch_ecsticks.py,
			// WindyCityJess, 2026-12-14)
			if(!useam && scheme->axis != (int)offsetof(TicCmd_t, controlx))
				axis = axis * (axisnum < 2 ? MiSTer_LStickSensitivity() : MiSTer_StickSensitivity()) / 100;
#endif
#ifdef MISTER_HYBRID
			// Stick Sensitivity from the core's menu, for turning
'''),
])

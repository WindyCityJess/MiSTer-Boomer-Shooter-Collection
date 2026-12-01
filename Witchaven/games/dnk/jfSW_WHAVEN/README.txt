
2026-11-19: A and B swapped on the pad: A jumps, B uses/opens, as the core's OSD "Define jfSW buttons"
labels them and as Duke Nukem 3D, Shadow Warrior and the other Build games on the MiSTer do
(Gamepad_Mapping.xlsx, recommendation 1). The rest of the layout is unchanged.

Game Controller Setup (removed 2026-11-19): the Select + Start popup menu of the
jfbuild ports (Witchaven/build-tools/misterpad/) is no longer in the builds.
WindyCityJess: button mapping is the MiSTer OSD's job; the code is kept for later
(unpatch_misterpad.py / unpatch_padnames.py take it out of a tree).

D-pad (2026-11-19): walks and strafes (left/right sidestep), the right stick turns
and looks; the engine layer holds the game's strafe modifier key with d-pad
left/right (Witchaven/build-tools/patch_dpadstrafe.py, patch_dpadstrafe_game.py).

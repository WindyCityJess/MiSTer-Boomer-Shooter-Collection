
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

Help pages from RTCM (2026-12-04)
  The main menu's Help (Esc / Start) shows the game's ten screens, then a 20-page field guide in
  help/rtcm_NN.pg: story, weapons, spells, potions, items, enemies, tips, cheats, credits and
  screenshots. The same keys turn the pages (down / right next, up / left back; Esc closes).
  Facts (in our own words) and pictures come from the RTCM Knowledge Base, Witchaven page by
  Corvin, Hank and ETTiNGRiNDER: https://rtcmsite.neocities.org/knowledge-base/build-games/witchaven
  Made by MiSTer_Tools/tools/rtcm_help/make_help_pages.py; the game side is
  Witchaven/build-tools/patch_whhelp.py.

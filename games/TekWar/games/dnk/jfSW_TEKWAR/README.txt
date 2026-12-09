TekWar on the MiSTer (unofficial add-on to ItsDanik's jfSW_MiSTer)

Mirrors /media/fat/games/dnk/jfSW_TEKWAR/ on the SS1. The game runs on the
jfSW (Shadow Warrior) core through the menu entry _Other/dnk-TekWar.mgl (set
name jfSW_TEKWAR), the way Ion Fury runs on the EDuke32 core.

jftekwar is JonoF's TekWar port (github.com/jonof/jftekwar) built with the
MiSTer branches of his Build engine and sound library taken from jfSW_MiSTer
(jfsw/jfbuild, jfsw/jfaudiolib: 15kHz video modes, the core's clock and
joystick, the core's MIDI synthesizer / FM chip), plus src/mister_port.c
(the screen mode from the OSD, the data check with the core's logo screen)
and the hooks of build-tools/patch_tekwar.py in src/tekgame.c. Build:
build-tools/q_tier2prep.sh (trees in WSL ~/ionfury/tier2), q_tekwar.sh.

Game data (not staged): everything in the game's RUN folder (TILES*.ART,
PALETTE.DAT, LOOKUP.DAT, NLOOKUP.DAT, the .MAP files, SONGS, SOUNDS, the
.SMK videos). Settings and saves are written next to them.

Fixes of 2026-11-17 (late):
- Text: the game's messages and dialogues (printext256, 8x8 and 4x6 engine
  fonts) were squeezed to half their width in the 640x200 / 640x240 modes
  (a pixel there is half as wide as in 320x200 on the 4:3 screen) and could
  not be read. The engine now draws every font column two pixels wide in
  those modes (build-tools/patch_text.py, applied by q_padkeys.sh).
- The intro videos (tvopen, tekndie, tekintro, intro) are skipped:
  MISTER_HYBRID_NOINTRO=1 in eduke32_env.sh, which the launcher sources
  (build-tools/patch_nointro.py); drop the line to see them. The Smacker
  main menu is not a video and stays.

Mission menu lettering (2026-11-17, late): the mission screen is a frame of
the 640x480 video SMKMM.SMK, which the core can only show squeezed into 200
or 240 lines, so its words are a smear in every mode. The game now draws the
same words over the frame in the engine's small font (build-tools/
patch_teksmk.py): the seven names, the key help in both emblems, "MATRIX",
and the boxes for stats (S), quit (Esc), "cannot access matrix" and help (H),
keyed to the frame the game asks for. The frame is drawn 4:3 and pillarboxed,
so the positions are mapped through that. The general-play map chooser
(SMKGM.SMK) is not covered.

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

Conceal Weapon on L3 (2026-11-24)
  TekWar starts you unarmed; the first Fire draws the gun. Clicking the left stick (L3) lowers it again,
  the game's own "Conceal Weapon" action. The core's button list has no slot for it, so the engine layer
  reads the stick click straight from the pad driver (build-tools/patch_tekconceal.py).

Help pages from RTCM (2026-12-04)
  Options > HELP (the Esc / Start menu; F1 on a keyboard) shows the game's own help page, then a
  21-page field guide in help/rtcm_NN.pg: story, weapons, items, people, TekGoons, TekLords, tips,
  cheats, credits and screenshots. Right / Down / Enter turn to the next page, Left / Up go back,
  Esc / Start closes it. Facts (in our own words) and pictures come from the RTCM Knowledge Base,
  TekWar page by Corvin and Hank: https://rtcmsite.neocities.org/knowledge-base/build-games/tekwar
  Made by MiSTer_Tools/tools/rtcm_help/make_help_pages.py; the game side is build-tools/patch_tekhelp.py.

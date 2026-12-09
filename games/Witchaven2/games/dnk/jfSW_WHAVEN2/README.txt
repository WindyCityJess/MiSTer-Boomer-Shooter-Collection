Witchaven II on the MiSTer (unofficial add-on to ItsDanik's jfSW_MiSTer)

Mirrors /media/fat/games/dnk/jfSW_WHAVEN2/ on the SS1. The game runs on the
jfSW (Shadow Warrior) core through the menu entry _Other/dnk-Witchaven2.mgl
(set name jfSW_WHAVEN2), the way Witchaven and TekWar do.

jfwhaven2 is a port of Capstone's Witchaven II source (the WHAVEN2 archive at
lesbird.github.io/capstone, v2.0g) made the way JonoF made jfwhaven for the
first game: the sequel's game modules on JonoF's jfwhaven tree (its MiSTer
branches of the Build engine and sound library, his sound, video, network and
MiSTer modules). The port's transformations are scripts, run on fresh copies
of the DOS sources by build-tools/q_wh2full.sh (WSL ~/ionfury/tier2/jfwhaven2):
  build-tools/wh2/make_icorp.py   icorp.h (prototypes, externs) and wh2globals.c
  build-tools/wh2/port_wh2.py     the DOS main module replaced (timer, keyboard,
                                  palette, main loop), engine API changes
  build-tools/wh2/port_wh2b.py    the pad (the engine's joystick instead of the
                                  joystick port), the menu entry, and the bugs:
                                  the orb array overrun (an endless loop under
                                  GCC -O2), keytimerstuff() from the engine's
                                  120 Hz timer, events pumped on every nextpage()
  build-tools/patch_rumble.py     rumble (engine), patch_whrumble.py (weapon,
                                  damage)
  build-tools/patch_padkeys.py, patch_osdres.py  the engine's MiSTer pad and OSD
                                  resolution patches (shared with the others)

Pad: left stick moves and strafes, right stick turns, d-pad = arrow keys,
R fire, B jump, A use, L run, Y cast spell, X use potion, Select map,
Start = Enter in the menus (and Back = Esc through the core).
L4 = quick save (F10), R4 = quick load (F9): the back buttons of an 8BitDo pad
in D-input mode (2026-12-09, build-tools/patch_wh2paddles.py).

Game data (not staged in the zip): everything in the game's folder (TILES*.ART,
PALETTE.DAT, LOOKUP.DAT, TABLES.DAT, the LEVEL*.MAP files, JOESND, W_SONGS,
CONTROLS.CFG, PREF.DAT) and the CD's SMK folder as smk/ (intro.smk, ending1-3,
stairs). Lower-case names are fine. The FGSFDS level fixes (LEVEL5, LEVEL13)
are drop-in map replacements. Settings and saves are written next to the data.

Logo: logos/WHAVEN2.mhl, from the "Witchaven II" lettering of the game's
640x480 menu picture (tile 1049), build-tools/WHAVEN2_logo_source.png.

Fixes of 2026-11-17 (late):
- Options > Gameplay hung the MiSTer hard: thedifficulty() in whmenu.c never
  pumped events before its timed block, so the clock never advanced
  (build-tools/patch_wh2menu.py adds handleevents() to its loop).
- The black screen at startup was smk/intro.smk (2769 frames) playing with
  nothing visible; any key ended it. The intro is skipped now
  (MISTER_HYBRID_NOINTRO=1 in eduke32_env.sh, which the launcher sources;
  drop the line to see it). The ending videos go through the same player.
- Engine text in the 640-wide modes is drawn two pixels a column
  (build-tools/patch_text.py), see the TekWar README.

2026-11-19: A and B swapped on the pad: A jumps, B uses/opens, as the core's OSD "Define jfSW buttons"
labels them and as Duke Nukem 3D, Shadow Warrior and the other Build games on the MiSTer do
(Gamepad_Mapping.xlsx, recommendation 1). The rest of the layout is unchanged.

Game Controller Setup (removed 2026-11-19): the Select + Start popup menu of the
jfbuild ports (Witchaven/build-tools/misterpad/) is no longer in the builds.
WindyCityJess: button mapping is the MiSTer OSD's job; the code is kept for later
(unpatch_misterpad.py / unpatch_padnames.py take it out of a tree).

Fixes of 2026-11-19 (build-tools): patch_wh2fancy.py, the crash in the game
(fancyfont lower-cased a string literal in place: a write into read-only
memory on Linux, SIGSEGV in strlwr); patch_wh2dead.py, the death screen that
took no key (playerdead's wait loops never polled input: Fire, Use, Esc or F9
now work there, then Space or four seconds). A crash now prints its addresses
to the log (mister_crash.c, shared by the jfbuild ports).

D-pad (2026-11-19): walks and strafes (left/right sidestep), the right stick turns
and looks; the engine layer holds the game's strafe modifier key with d-pad
left/right (Witchaven/build-tools/patch_dpadstrafe.py, patch_dpadstrafe_game.py).

Help pages from RTCM (2026-12-04)
  The main menu's Help (Esc / Start) shows the game's ten screens, then a 19-page field guide in
  help/rtcm_NN.pg: story, weapons, spells, potions, items, enemies, tips, cheats, credits and
  screenshots. The same keys turn the pages (down / right next, up / left back; Esc closes).
  Facts (in our own words) and pictures come from the RTCM Knowledge Base, Witchaven II page by
  Corvin, Hank and ETTiNGRiNDER: https://rtcmsite.neocities.org/knowledge-base/build-games/witchaven2
  Made by MiSTer_Tools/tools/rtcm_help/make_help_pages.py; the game side is
  Witchaven/build-tools/patch_whhelp.py.

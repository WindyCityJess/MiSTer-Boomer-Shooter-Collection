Fate on the MiSTer (unofficial add-on to ItsDanik's jfSW hybrid port)

Mirrors /media/fat/games/dnk/jfSW_FATE/ on the SS1. Menu entry
_Other/dnk-Fate.mgl (set name jfSW_FATE).

Fate is DogBone Software's unreleased 1996 Build engine game; this is its
October 18, 1996 preview (the four maps START, POWER, POWER2 and BASMENT),
rewritten in C from the Fate-RE reconstruction of FATE.EXE (Fate/src) on
JonoF's jfbuild (the MiSTer branch under the Witchaven and TekWar ports), with
SDL2 and SDL2_mixer in place of the DOS runtime and the HMI sound system. Build:
build-tools/q_fate.sh (WSL); the sources are in build-tools/src.

Files
  jffate                  the game (ARM binary, built from build-tools/src)
  danik_hybrid_launch.sh  the launcher the jfSW core's script runs for this set
  eduke32_env.sh          the set's switches (MISTER_HYBRID_*)
  README.txt              this file
The demo's own files go next to them, as they come: TILES000.ART to
TILES011.ART, PALETTE.DAT, TABLES.DAT, START.MAP, POWER.MAP, POWER2.MAP,
BASMENT.MAP, SOUNDS, TEXT.DAT, and the soundtrack in Music/ (Fate - 1 - ... to
Fate - 6 - ....mp3, played for the demo's CD tracks).

Controls on the pad (2026-12-07): d-pad moves and turns, left stick moves and
strafes, right stick turns and looks; R (or R2) fires, B uses, A jumps, L ducks,
Y the next weapon, X smashes or punches; Select tapped opens the inventory panel,
Select held (or L2) the map once you carry the locator; Start the main menu
(new game, options, load, save in ten slots, help, back to the game, quit).
In the inventory panel the d-pad moves the cursor, Menu OK (A on most pads)
picks a part up and puts it down (onto its other part: the two become one),
X takes a part off, Menu Back puts a held part back or closes the panel.
The menus: d-pad or left stick, Menu OK picks, Menu Back or Start goes back.
Saves (sss.g00..09, svgmnms.sav) and fate.cfg are kept in the game's folder.

Help pages from RTCM (2026-12-04)
  Main menu > HELP > ABOUT (since 2026-12-07; the pause showed them before): left / right turn through RTCM's 18-page field guide, Menu Back returns.
  Facts (in our own words) and pictures come from the RTCM Knowledge Base, Fate page by Corvin and Hank:
  https://rtcmsite.neocities.org/knowledge-base/build-games/fate
  The pages are help/rtcm_NN.pg, made by MiSTer_Tools/tools/rtcm_help/make_help_pages.py.

Developed with the assistance of AI.

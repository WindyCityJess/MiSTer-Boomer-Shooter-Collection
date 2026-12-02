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

Controls on the pad follow the demo's keys through the jfSW core's mapping:
d-pad and left stick move, right stick turns and looks, A jumps, B uses,
X fires, Y crouches, L and R strafe, Start is the menu, Select the map.

Developed with the assistance of AI.

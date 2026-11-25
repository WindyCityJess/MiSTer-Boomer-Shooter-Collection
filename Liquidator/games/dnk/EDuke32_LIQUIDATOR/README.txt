Liquidator on the MiSTer (unofficial add-on to ItsDanik's EDuke32 hybrid port)

Mirrors /media/fat/games/dnk/EDuke32_LIQUIDATOR/ on the SS1. Menu entry
_Other/dnk-Liquidator.mgl (set name EDuke32_LIQUIDATOR).

Liquidator (A.B.T. / Partizan Software, published by Akella, 1998) is a
Russian Build-engine game with all-new art, sounds and six maps in three
campaigns. The pack by fgsfds (https://github.com/fgsfds/Liquidator-3D,
version 1.5) carries the game's data rebuilt for modern ports, translated
to English: LIQUID.CON as the main script (EDUKE.CON includes it and the
voxel key rotation), its own TILES*.ART, palette, MIDI and VOC files, a few
PNG tiles (tilefromtexture) and one voxel. Like DukePlus it runs as a
conversion on top of Duke Nukem 3D: the set folder has duke3d.grp (copied
on the SS1 from the EDuke32 base set) and the pack in Liquidator/, started
with -game_dir Liquidator -x EDUKE.CON -h duke3d.def.

Files
  eduke32                 the Duke-engine build with the MiSTer patches (no
                          engine entry needed: the game is picked as Duke 3D)
  Liquidator/             the pack (its duke3d.def's menu music line points
                          at mid/GRABBAG.MID: the pack names a MENU.MID it
                          does not contain)
  autoexec.cfg            r_size 8, hud_althud 0: the game's own full status bar
                          (the engine's mini-HUD icons are big first-aid art in
                          this game's tiles and hung off the screen)
  danik_hybrid_launch.sh  the launch script, eduke32_env.sh its environment
  logos/LIQUIDATOR.mhl    the start logo (the menu title)

Game data (not staged): duke3d.grp (Duke Nukem 3D Atomic, 44 MB) next to
the Liquidator folder. The pack itself (80 MB) is in Liquidator/.
Runs on the SS1: menu, "Welcome" level with HUD and weapons (2026-11-19).
LIQUID.CON compiles with 10 warnings, no errors.

Cheats (2026-11-19): the game refuses every cheat at its top skill, SUPERMAN
("YOU'RE TOO GOOD TO BE CHEATING!"), as Duke does at Damn I'm Good. The set's
eduke32_env.sh sets MISTER_HYBRID_CHEATS_ANYSKILL=1, which lifts that in this
build of the engine (IonFury build-tools\patch_anyskill.py): the OSD's Cheats
page and triggers, and typed cheats, work at every skill. Remove the line to
get the game's rule back; the switch works in any EDuke32 set's eduke32_env.sh.

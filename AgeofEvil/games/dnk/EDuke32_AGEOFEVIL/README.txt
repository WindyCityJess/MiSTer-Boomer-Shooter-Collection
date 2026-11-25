Age of Evil on the MiSTer (unofficial add-on to ItsDanik's EDuke32 hybrid port)

Mirrors /media/fat/games/dnk/EDuke32_AGEOFEVIL/ on the SS1. Menu entry
_Other/dnk-Age of Evil.mgl (set name EDuke32_AGEOFEVIL).

Age of Evil is a Duke Nukem 3D Atomic total conversion (two episodes of
six and nine maps, new art, sounds and CON scripts). Its installer swaps
DUKE3D.GRP for a small GRP of its own (palette, tables, lookup, DUKE3D.BIN,
timbres) and lays the game's files loose next to it, renaming the CONs. For
EDuke32 all of that is packed into one AGEOFEVIL.GRP by
build-tools/pack_grp.py (141 files, 19.7 MB, checksum 0xE1F82069), which
the engine takes as the main data file. No Duke 3D GRP is needed: the
game's ART covers everything it uses (2770 tiles).

Files
  eduke32                 the Duke-engine build with the MiSTer patches
                          (build-tools/patch_ageofevil.py: the game's entry
                          in the engine's table)
  ageofevil.grpinfo       tells EDuke32 what AGEOFEVIL.GRP is ("dependency 0")
  danik_hybrid_launch.sh  the launch script, eduke32_env.sh its environment
  logos/AGEOFEVIL.mhl     the start logo (the menu title)

Game data (not staged): AGEOFEVIL.GRP, built from the game's folder with
  python pack_grp.py <AgeofEvil folder> AGEOFEVIL.GRP
Runs on the SS1: menu, episode 1 "Psychiatric Ward" with HUD and weapons
(2026-11-19). GAME.CON compiles with 8 warnings, no errors. Episodes 3 and
4 in its USER.CON are Duke's own level list left over and have no maps.

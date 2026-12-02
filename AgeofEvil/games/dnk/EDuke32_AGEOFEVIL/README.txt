Age of Evil on the MiSTer (unofficial add-on to ItsDanik's EDuke32 hybrid port)

Mirrors /media/fat/games/dnk/EDuke32_AGEOFEVIL/ on the SS1. Menu entry
_Other/dnk-Age of Evil.mgl (set name EDuke32_AGEOFEVIL).

Age of Evil is a Duke Nukem 3D Atomic total conversion (two episodes of
six and nine maps, new art, sounds and CON scripts). Its installer swaps
DUKE3D.GRP for a small GRP of its own (palette, tables, lookup, DUKE3D.BIN,
timbres) and lays the game's files loose next to it, renaming the CONs. The
installer also extracts every sound (VOC) of DUKE3D.GRP next to them: the
game keeps Duke's weapon, hit and ambient sounds and brings 87 of its own.
For EDuke32 all of that is packed into one AGEOFEVIL.GRP by
build-tools/pack_grp.py (438 files, 26.3 MB, checksum 0x0A59E5DD), which
the engine takes as the main data file; the game's ART covers everything it
draws (2770 tiles), so DUKE3D.GRP is only needed to pack. The first pack
(2026-11-19, 141 files, checksum 0xE1F82069) left Duke's sounds out: the
weapons were silent ("Sound #122 (shotgun7.voc) not precached" in the log).

Files
  eduke32                 the Duke-engine build with the MiSTer patches
                          (build-tools/patch_ageofevil.py: the game's entry
                          in the engine's table)
  ageofevil.grpinfo       tells EDuke32 what AGEOFEVIL.GRP is ("dependency 0")
  danik_hybrid_launch.sh  the launch script, eduke32_env.sh its environment
  logos/AGEOFEVIL.mhl     the start logo (the menu title)

Game data (not staged): AGEOFEVIL.GRP, built from the game's folder and
Duke Nukem 3D 1.5 Atomic Edition's DUKE3D.GRP with
  python pack_grp.py <AgeofEvil folder> AGEOFEVIL.GRP <DUKE3D.GRP>
Runs on the SS1: menu, episode 1 "Psychiatric Ward" with HUD and weapons
(2026-11-19). GAME.CON compiles with 8 warnings, no errors. Episodes 3 and
4 in its USER.CON are Duke's own level list left over and have no maps.

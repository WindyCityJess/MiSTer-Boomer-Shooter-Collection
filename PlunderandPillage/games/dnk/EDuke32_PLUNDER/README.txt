Plunder & Pillage on the MiSTer (unofficial add-on to ItsDanik's EDuke32 hybrid port)

Mirrors /media/fat/games/dnk/EDuke32_PLUNDER/ on the SS1. Menu entry
_Other/dnk-Plunder and Pillage.mgl (set name EDuke32_PLUNDER).

Plunder & Pillage (Jesse Petrilla / Petrilla Enterprises, 2001) is a free
demo of a pirate game on a hacked Duke Nukem 3D 1.5 exe. PIRATE.GRP (26 MB)
is the whole game: its own ART, palette, sounds, MIDI music, ANMs and the
three maps of the Parrot Island episode (plus a Dukematch map in the update).
It needs no DUKE3D.GRP. The v1.01b update's four maps and USER.CON sit loose
next to the GRP and override its copies (EDuke32 reads loose files first).

Files
  eduke32                 the Duke-engine build with the MiSTer patches
                          (build-tools/patch_plunder.py: the game's entry in
                          the engine's table, keyed on the GRP checksum
                          0x01A4C223)
  plunder.grpinfo         tells EDuke32 what PIRATE.GRP is ("dependency 0")
  E1L1-3.MAP, TOWN.MAP, USER.CON   the v1.01b update (from
                          plunderandpillageupdatev1.01b.zip)
  danik_hybrid_launch.sh  the launch script, eduke32_env.sh its environment
  logos/PLUNDER.mhl       the start logo (the menu title)

Game data (not staged): PIRATE.GRP from the game's instfiles folder.
Runs on the SS1: menu, Parrot Island level 1 with HUD and weapons
(2026-11-19). GAME.CON compiles with 6 warnings, no errors.

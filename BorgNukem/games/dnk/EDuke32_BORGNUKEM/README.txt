Borg Nukem on the MiSTer (unofficial add-on to ItsDanik's EDuke32 hybrid port)

Mirrors /media/fat/games/dnk/EDuke32_BORGNUKEM/ on the SS1. Menu entry
_Other/dnk-Borg Nukem.mgl (set name EDuke32_BORGNUKEM).

Borg Nukem (Kef_Nukem and 4of10, 2002, http://borgn.totalconversions.com) is
a free Duke Nukem 3D total conversion that is a complete game of its own:
BORG3D.GRP (49 MB) carries its ART, palette, sounds, MIDI music, cutscene
ANMs and 25 maps (the .BN files) across four episodes, and needs no
DUKE3D.GRP. Its GAME.CON compiles with 23 warnings and no errors on the
current EDuke32, as it did on the 2018 one.

Files
  eduke32                 the Duke-engine build with the MiSTer patches
                          (build-tools/*.py of the Ion Fury set, plus
                          build-tools/patch_borgnukem.py of this folder: the
                          game's entry in the engine's table, keyed on the
                          GRP checksum 0x33153FD9)
  borgnukem.grpinfo       tells EDuke32 what BORG3D.GRP is ("dependency 0":
                          it stands alone)
  danik_hybrid_launch.sh  the launch script (plain -usecwd -nosetup: the
                          game has the engine's menu, with its own art),
                          eduke32_env.sh its environment
  logos/BORGNUKEM.mhl     the start logo (the menu title)

Game data (not staged): BORG3D.GRP from the game's BN folder.

Option: the game's authors shipped a "low quality" script for slow machines
(GAMELOW.con, BNLOW.bat: no Borg smoke, no gun spatters). Copy GAMELOW.con
next to the GRP and add -xGAMELOW.con to the eduke32 line of the launcher
to use it if a level runs slow.

Controls: the EDuke32 core's standard pad layout (see the Gamepad_Mapping
spreadsheet); the engine menu answers Menu OK / Back.

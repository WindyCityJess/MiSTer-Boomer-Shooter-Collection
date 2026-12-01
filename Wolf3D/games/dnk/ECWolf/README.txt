ECWolf on the MiSTer (2026-11-19)

The Wolfenstein 3D and Spear of Destiny sets (ECWolf_WL, ECWolf_SOD, ECWolf_SD2,
ECWolf_SD3) run Danik's ECWolf core program, /media/fat/games/dnk/ECWolf/ECWolf.
This folder holds a build of the same source (ItsDanik/ECWolf_MiSTer, commit
a89f308c) with one change, build-tools/patch_ecdpad.py: the d-pad walks and
strafes (WindyCityJess's pad rule: left stick and d-pad move and strafe, right stick
turns), where it walked and turned.

An in-game Game Controller Setup menu (build-tools/patch_ecpadmenu.py) was in
this build for part of 2026-11-19 and taken out again on WindyCityJess's call ("remove
the in game controller setup"); the script stays for reference, the build
script no longer runs it.

Files: ECWolf (the program) and ecwolf.pk3 (its data lump, built with it).
On the SS1 Danik's originals are kept as ECWolf.danik and ecwolf.pk3.danik,
the build before each change as *.prev; copy them back to undo.
Build: build-tools/build_ecwolf.sh (WSL).
Corridor 7 (ECWolf_CORR7, EC7Wolf) has its own menu system and is not covered.

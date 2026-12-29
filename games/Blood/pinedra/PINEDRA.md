# NBlood's games on the Pinedra GPU core

Blood, Cryptic Passage, Redneck Rampage, Rides Again, PowerSlave and Shadow Warrior (with its two add-ons) as
programs on Pinedra Collection's core: NBlood_MiSTer's tree with the Ion Fury Pinedra build's renderer (Polymost on
fixed-function OpenGL 1.x, `POLYMOST_GL1`; `games/IonFury/PINEDRA.md` has how it works). Started 2026-12-13.

| File | What |
|---|---|
| `nblood-pinedra.patch` | the changes against NBlood_MiSTer's `nblood/` tree (the Ion Fury patch's engine part; the games' "hybrid screen" checks turned into `MISTER_SCREEN()`) |
| `build.sh` | `GAME=blood\|rr\|exhumed\|sw build.sh arm` in `~/nblood-pinedra` (a copy of the tree) |
| `run.sh`, `sets.txt`, `install_on_ss1.sh` | one run script for all (`run.sh <KEY>`), the menu entries, the installer for the MiSTer |

On the SS1: programs in `games/dnk/NBlood_PND/`, data from the hybrid sets (`games/dnk/NBloodD`, `games/dnk/jfSW`),
each game's own settings and saves in a `pinedra*/` folder beside its data, menu entries `_Other/<name> (Pinedra).mgl`.

## State (2026-12-14, the SS1, from the menu entries with the virtual 8BitDo)

| Game | State |
|---|---|
| Blood | in a level at 60 fps (16.7 ms a frame); the pad works in the menus |
| Cryptic Passage | starts (22 ms a frame); not seen in a level |
| Redneck Rampage | E1L1 at 18.9 ms a frame (53 fps); Rides Again not rerun since the fix |
| PowerSlave | in a level at 60 fps |
| Shadow Warrior | in a level at 11 ms a frame; Wanton Destruction and Twin Dragon reach the menu. VoidSW has no MiSTer code (no rumble, L4/R4, OSD lines) |

What was wrong at first: the games' per-frame resolution update (`mister_port.cpp`, `UpdateResolution`) set the hybrid
core's 8-bit mode again, so Redneck Rampage and PowerSlave ran the software renderer (90 % of the time in palette
searches); the engine's 2D scaling for 240 lines letterboxed the picture; VoidSW takes `-j<dir>` without a space.

Open: the checklist of `QOL.txt` for each game, the cheat maps (`NBLOOD_PND_BITMAP`), Redneck Rampage's music
(track02.ogg not found), a hand test.

2026-12-29: Blood ends cleanly when its core is taken away (`build-tools/patch_nblood_pnd_quit.py`: the game's own
SIGTERM handler, the main loop leaves through `ShutDown()`). Before, the log library's handler ended it at once and
`nblood.cfg` was never written unless the game was left through its own Quit. In `nblood-pinedra.patch` now, which is
the tree's whole difference again (`git diff HEAD` in `~/nblood-pinedra/nblood`); built as the package of
`shared/Hybrid_MiSTer/pinedra/collection_titles/blood` (0.1.1, program bef394ca). The collection's own entry
(`games/dnk/NBlood_PND/nblood`, 3b00371a) and the other NBlood programs do not have it yet.

2026-12-29, two faults WindyCityJess found playing (program 21bf9991, package 0.1.2; installed as
`games/dnk/NBlood_PND/nblood` too, `nblood.prev` = 3b00371a):

- **Start did not always open the menu** (`build-tools/patch_nblood_pnd_startmenu.py`). The pad code showed the game
  its Menu button for two input polls after Start was released, which the game could miss, and Blood opened the menu
  only when Start was the one button down (a held fire button or d-pad direction blocked it). Now the button stays
  shown for 250 ms or until the game took it, and Start counts whatever else is held. On the SS1: three presses in a
  level opened, closed and opened the menu.
- **A crash when the level restarted after dying**: "Assertion failed: dx != 0 || dy != 0 in file
  source/blood/src/gameutil.cpp at line 392". The projected crosshair asked `HitScan` along the player's aim vector,
  which is still zero in a restarted level's first frame (`build-tools/patch_nblood_crosshair_zeroaim.py`; the check
  is in `patch_crosshair_projected.py` too, so the hybrid core's next build has it). Not reproduced by a test: the fix
  follows from the assertion and the one caller that passes the aim vector before a tic.

The same day, the other games (WindyCityJess: "fix the same crashes in the other games"):

- **Redneck Rampage and PowerSlave** do not have the crash: their projected crosshairs call the engine's `hitscan`
  with a direction made from the player's angle, never Blood's `HitScan` with its assertion. They share the pad code,
  so both are rebuilt with the Start fix (rednukem f41d2de5, pcexhumed 53a69504, in `games/dnk/NBlood_PND/`, the old
  ones beside them as `.prev`).
- **Every game leaves through its own exit when the core is taken away** (`build-tools/patch_nblood_pnd_corequit.py`):
  the layer takes the driver's SIGTERM and calls the games' `misterCoreGone` hook from the next input poll. Redneck
  Rampage ended with status 143 and wrote nothing before; now status 0 with "Wrote rednukem.cfg", PowerSlave the
  same with `pcexhumed.cfg`. (SDL did not turn the signal into `SDL_QUIT` here, which the first version relied on.)
- **The hybrid Blood** (`games/dnk/NBloodD/nblood-bin`) had the crash too and is rebuilt with the check (c8462b65,
  the old one beside it as `nblood-bin.before_zeroaim`); it ran 80 s through the menus on its core.
- Tried on the SS1: Redneck Rampage into E1L1, Start opens the menu there; PowerSlave through its menus (not seen in
  a level this time). Shadow Warrior, TekWar and Witchaven use the same layer and are not rebuilt.

`build.sh` finds the repository by its own place now. Blood's package 0.1.2 was built before the SIGTERM change in
the layer (Blood has its own handler), so `nblood-pinedra.patch` is a little ahead of that package's source archive.

A core name longer than 31 characters is cut by Main_MiSTer (the daemon then finds no program): the menu names are short.

This build was developed with the assistance of AI.

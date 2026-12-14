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

## State (2026-12-13, the SS1, first runs from the menu entries)

| Game | State |
|---|---|
| Blood | runs: the demo behind the menu at 60 fps (16.7 ms a frame) |
| Cryptic Passage | starts (the logo; 22 ms a frame); not seen further |
| Redneck Rampage, Rides Again | start and load E1L1, but the loading screen takes more than a minute (80-140 ms a frame while it loads) and the 2D is letterboxed: open |
| PowerSlave | starts, the screen stays black (71-100 ms a frame): open |
| Shadow Warrior, Wanton Destruction, Twin Dragon | the menu shows at 180 fps but in red only (the palette): open. VoidSW has no MiSTer pad code: open |

A core name longer than 31 characters is cut by Main_MiSTer (the daemon then finds no program): the menu names are short.

This build was developed with the assistance of AI.

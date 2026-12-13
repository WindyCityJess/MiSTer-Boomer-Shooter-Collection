# Ion Fury

Ion Fury on the MiSTer, running on the **EDuke32 hybrid core** with the `fury` build of the shared engine in [`../EDuke32`](../../shared/EDuke32). Most of the collection's EDuke32 build and test tools live here, because Ion Fury was the first port.

## Layout

| Path | What |
|---|---|
| `_Other/dnk-Ion Fury.mgl` | the menu entry |
| `games/dnk/EDuke32_FURY/` | the set folder: launcher, `ashock.def`, `autoexec.cfg`, README |
| `games/dnk/EDuke32_FURY/build-tools/` | the EDuke32 toolbox: engine patches (`patch_*.py`: 2D aspect, lazy and deflated art, A.W.O.L. fixes, pad, backtraces, ...), the crash handler, the launcher and logo generators (`gen_launchers.py`, `make_logos.py`), memory and speed probes (`memsurvey.sh`, `memmap.sh`, `levelstats.sh`, the benchmarks), and the SS1 test scripts (`gametest.ps1`, `hudtest.ps1`, `gdbsoak.ps1`) |
| `mods/` | Ion Fury mod material (maps, medkit, sound, visual, weapons) |
| `fury.cfg` | the game's settings |
| `data/` | the game itself (not in the repository) |

## State

Playing. Render thread, rumble, a PGO build, packed map-state snapshots (memory 236 to 201 MB).

Open: only half of the You Died screen shows (the engine flips between two modes).

A second build runs on the **Pinedra GPU core** (Polymost through Pinedra's OpenGL 1.x, 640 x 480): `_Other/Ion Fury
(Pinedra).mgl`, the files in `pinedra/`, the notes in [PINEDRA.md](PINEDRA.md).

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

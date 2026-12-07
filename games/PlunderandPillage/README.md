# Plunder and Pillage

The Plunder and Pillage demo on the MiSTer, running on the **EDuke32 hybrid core** (set `EDuke32_PLUNDER`). The engine is the shared EDuke32 build in [`../EDuke32`](../../shared/EDuke32); this folder holds only what makes it this game.

## Layout

| Path | What |
|---|---|
| `_Other/dnk-Plunder and Pillage.mgl` | the MiSTer menu entry (loads the EDuke32 core with set `EDuke32_PLUNDER`) |
| `games/dnk/EDuke32_PLUNDER/` | the set folder as it goes to `/media/fat/games/dnk/EDuke32_PLUNDER/`: launcher, switches (`eduke32_env.sh`), grpinfo/def files, README |
| `build-tools/patch_plunder.py` | the demo's fixes for the MiSTer |
| `data/` | the game's own files (not in the repository) |

## State

Playing.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

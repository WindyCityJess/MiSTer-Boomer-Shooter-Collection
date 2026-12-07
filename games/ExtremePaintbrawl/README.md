# Extreme Paintbrawl

Extreme Paintbrawl (1998, a Build-engine game) on the MiSTer, running on the **EDuke32 hybrid core** (set `EDuke32_PAINTBRAWL`). The engine is the shared EDuke32 build in [`../EDuke32`](../../shared/EDuke32); this folder holds only what makes it this game.

## Layout

| Path | What |
|---|---|
| `_Other/dnk-Extreme Paintbrawl.mgl` | the MiSTer menu entry (loads the EDuke32 core with set `EDuke32_PAINTBRAWL`) |
| `games/dnk/EDuke32_PAINTBRAWL/` | the set folder as it goes to `/media/fat/games/dnk/EDuke32_PAINTBRAWL/`: launcher, switches (`eduke32_env.sh`), grpinfo/def files, README |
| `build-tools/` | `make_pbgame.py`, `make_pbmister.py`, `make_pbseason.py` (generate the CON game), `patch_paintbrawl.py` |
| `patches/, manual/` | work in progress and the manual (not in the repository) |
| `data/` | the game's own files (not in the repository) |

## State

Experiment. The DOS game's CON scripts are rebuilt for EDuke32: hits, paint splats and the season rules were read from the DOS executable with Ghidra, plus team AI and red-team markers. The team AI and the markers are unverified.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

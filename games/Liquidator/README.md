# Liquidator

Liquidator (with the fgsfds/Dzierzan modern-port pack) on the MiSTer, running on the **EDuke32 hybrid core** (set `EDuke32_LIQUIDATOR`). The engine is the shared EDuke32 build in [`../EDuke32`](../../shared/EDuke32); this folder holds only what makes it this game.

## Layout

| Path | What |
|---|---|
| `_Other/dnk-Liquidator.mgl` | the MiSTer menu entry (loads the EDuke32 core with set `EDuke32_LIQUIDATOR`) |
| `games/dnk/EDuke32_LIQUIDATOR/` | the set folder as it goes to `/media/fat/games/dnk/EDuke32_LIQUIDATOR/`: launcher, switches (`eduke32_env.sh`), grpinfo/def files, README |
| `games/dnk/EDuke32_LIQUIDATOR/Liquidator/readme.txt` | the port pack's readme |
| `data/` | the game's own files (not in the repository) |

## State

Playing. The player starts unarmed by design.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

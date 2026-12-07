# Duke Nukem 3D with DukePlus

Duke Nukem 3D with the DukePlus 2.40 mod on the MiSTer, running on the **EDuke32 hybrid core** (set `EDuke32_DUKEPLUS`). The engine is the shared EDuke32 build in [`../EDuke32`](../../shared/EDuke32); this folder holds only what makes it this game.

## Layout

| Path | What |
|---|---|
| `_Other/dnk-DN3D DukePlus.mgl` | the MiSTer menu entry (loads the EDuke32 core with set `EDuke32_DUKEPLUS`) |
| `games/dnk/EDuke32_DUKEPLUS/` | the set folder as it goes to `/media/fat/games/dnk/EDuke32_DUKEPLUS/`: launcher, switches (`eduke32_env.sh`), grpinfo/def files, README |
| `NOTES.md` | where DukePlus comes from and how the set is laid out |
| `data/` | the game's own files (not in the repository) |

## State

Playing. The fix for preloading a deflated GRP lives in the shared engine.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

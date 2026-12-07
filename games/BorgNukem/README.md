# Borg Nukem

Borg Nukem (a free Duke Nukem 3D total conversion) on the MiSTer, running on the **EDuke32 hybrid core** (set `EDuke32_BORGNUKEM`). The engine is the shared EDuke32 build in [`../EDuke32`](../../shared/EDuke32); this folder holds only what makes it this game.

## Layout

| Path | What |
|---|---|
| `_Other/dnk-Borg Nukem.mgl` | the MiSTer menu entry (loads the EDuke32 core with set `EDuke32_BORGNUKEM`) |
| `games/dnk/EDuke32_BORGNUKEM/` | the set folder as it goes to `/media/fat/games/dnk/EDuke32_BORGNUKEM/`: launcher, switches (`eduke32_env.sh`), grpinfo/def files, README |
| `build-tools/patch_borgnukem.py` | the conversion's fixes for the MiSTer |
| `settings.cfg` | the EDuke32 settings the set ships with |
| `data/BN/readme.txt` | the conversion's own readme |
| `data/` | the game's own files (not in the repository) |

## State

Playing.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

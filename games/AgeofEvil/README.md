# Age of Evil

Age of Evil (an EDuke32 total conversion) on the MiSTer, running on the **EDuke32 hybrid core** (set `EDuke32_AGEOFEVIL`). The engine is the shared EDuke32 build in [`../EDuke32`](../../shared/EDuke32); this folder holds only what makes it this game.

## Layout

| Path | What |
|---|---|
| `_Other/dnk-Age of Evil.mgl` | the MiSTer menu entry (loads the EDuke32 core with set `EDuke32_AGEOFEVIL`) |
| `games/dnk/EDuke32_AGEOFEVIL/` | the set folder as it goes to `/media/fat/games/dnk/EDuke32_AGEOFEVIL/`: launcher, switches (`eduke32_env.sh`), grpinfo/def files, README |
| `build-tools/pack_grp.py` | packs the game's files and Duke 3D's sounds into one GRP |
| `build-tools/patch_ageofevil.py` | the game's fixes for the MiSTer |
| `data/` | the game's own files (not in the repository) |

## State

Playing. Its in-game Game Controller Setup menu is the model the other engines copied. The GRP is packed from the game's files plus Duke Nukem 3D's sounds; the first pack left the sounds out and the weapons were silent (fixed 2026-12-02).

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

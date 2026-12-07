# Electric Highways

Electric Highways (a free EDuke32 game) on the MiSTer, running on the **EDuke32 hybrid core** (set `EDuke32_EHIGHWAYS`). The engine is the shared EDuke32 build in [`../EDuke32`](../../shared/EDuke32); this folder holds only what makes it this game.

## Layout

| Path | What |
|---|---|
| `_Other/(menu entry from gen_launchers.py)` | the MiSTer menu entry (loads the EDuke32 core with set `EDuke32_EHIGHWAYS`) |
| `games/dnk/EDuke32_EHIGHWAYS/` | the set folder as it goes to `/media/fat/games/dnk/EDuke32_EHIGHWAYS/`: launcher, switches (`eduke32_env.sh`), grpinfo/def files, README |
| `build-tools/` | `patch_ehperf.py` (the speed fix), `patch_con.py`, `patch_ehighways.py`, `patch_ehmenu.py`, `pack_art.py`, the logo source, `NOTES.txt` |
| `settings.cfg` | the EDuke32 settings the set ships with |
| `data/` | the game's own files (not in the repository) |

## State

Playing, but slow: 7.7 fps stock, 32 fps after `patch_ehperf.py` (it stops the whole-map texture walk that ran once per level). Still CPU-bound in its 2D overlay script.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

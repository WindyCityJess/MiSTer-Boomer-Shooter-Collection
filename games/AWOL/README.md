# A.W.O.L.

A.W.O.L. (the EDuke32 total conversion) on the MiSTer, running on the **EDuke32 hybrid core** (set `EDuke32_AWOL`). The engine is the shared EDuke32 build in [`../EDuke32`](../../shared/EDuke32); this folder holds only what makes it this game.

## Layout

| Path | What |
|---|---|
| `_Other/dnk-AWOL.mgl` | the MiSTer menu entry (loads the EDuke32 core with set `EDuke32_AWOL`) |
| `games/dnk/EDuke32_AWOL/` | the set folder as it goes to `/media/fat/games/dnk/EDuke32_AWOL/`: launcher, switches (`eduke32_env.sh`), grpinfo/def files, README |
| `games/dnk/EDuke32_AWOL/build-tools/` | `render_models.py` and `views_to_art.py` (models to sprite views), `pack_art.py`, and patches for the compass, cover strip, cutscene letterbox, dialogue and launcher |
| `src/` | A.W.O.L.'s own EDuke32 source release, kept for reference (the build uses `../EDuke32`) |
| `data/` | the game's own files (not in the repository) |

## State

Playing. The tutorial crash is fixed. Art that the PC game draws only with OpenGL models is replaced by rendered sprites: every model prop is a rotating sprite with eight views and a top view, anchored to the floor, picked in `mister/awol_views.con` when the sprite is drawn.

Open: a large slowdown with four enemies in one room (the CON A* path), a once-a-second flash never pinned down, and a family of CON-side crashes (the crash handler prints the CON line).

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

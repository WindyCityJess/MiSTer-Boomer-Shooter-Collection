# Blood

Blood runs on ItsDanik's **NBloodD** set. WindyCityJess rebuilds the NBlood core and engine with an OSD Cheats page; the scripts for that are here, with the readmes of the music and voxel packs used with the set.

## Layout

| Path | What |
|---|---|
| `_Other/dnk/dnk-NBloodD_20261102.rbf` | ItsDanik's core as released in [dnk_Distribution_MiSTer](https://github.com/ItsDanik/dnk_Distribution_MiSTer) (downloaded 2026-12-06 for reference; .rbf files are not in the repository) |
| `build-tools/build_nblood.sh` | cross-builds NBlood for the MiSTer |
| `build-tools/patch_nblood_mister.py` | the engine changes for the hybrid core |
| `build-tools/nblood_core_cheats.patch` | the core's OSD Cheats page (status bits 39-46, Blood only) |
| `build-tools/patch_crosshair_projected.py` | the crosshair follows where shots land |
| `games/dnk/NBloodD/` | the set folder (game data, not in the repository) |
| `music/, roland/music/` | readmes of fgsfds's Noderus music pack and the Roland music |
| `voxel/` | the readme of the Blood voxel pack |

## State

The core and engine build with the Blood cheats (core clone: `cores/NBlood_MiSTer`). End Game and Quit were removed from the menus in Blood, Redneck Rampage and PowerSlave.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

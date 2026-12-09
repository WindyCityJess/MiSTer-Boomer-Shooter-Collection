# Shadow Warrior

Shadow Warrior on the MiSTer, and the home of the **jfSW core** that most of the Build-engine ports here run on.

## Layout

| Path | What |
|---|---|
| `_Other/dnk/dnk-jfSW_20261028.rbf` | ItsDanik's core as released in [dnk_Distribution_MiSTer](https://github.com/ItsDanik/dnk_Distribution_MiSTer) (downloaded 2026-12-06 for reference) |
| `_Other/dnk/dnk-jfSW_20261208.rbf` | the jfSW core built from `jfSW_MiSTer/` as it runs on the SS1 (2026-12-08, with the OSD Gamma line) |
| `jfSW_MiSTer/` | the jfSW hybrid core (FPGA core and packaging), merged in from WindyCityJess's fork. Every `jfSW_*` set (TekWar, Witchaven, Corridor 8, Rise of the Triad, Skilander, Rock'n Shaolin, Fate, the Terminator games) loads this core |
| `build-tools/build_sw.sh` | cross-builds the Shadow Warrior engine on [`../jfbuild`](../../shared/jfbuild) |
| `build-tools/patch_sw*.py` | extra cheats, crosshair, menu, quick save, rumble and left-trigger patches |
| `voxel/` | the readme of the Shadow Warrior voxel pack |
| `data/, manual/` | a level pack and the manual (not in the repository) |

## State

Playing, with rumble and the OSD cheats. The core's button order is R, B, A, L, Y, X, Select, Start.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

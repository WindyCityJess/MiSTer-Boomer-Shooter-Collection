# Wolfenstein 3D and Spear of Destiny

These run on ItsDanik's **ECWolf** set. This folder rebuilds the engine (and the core's OSD) with pad and menu improvements. The ECWolf core also runs Corridor 7 and Dune II here.

## Layout

| Path | What |
|---|---|
| `_Other/dnk/dnk-ECWolf_20261028.rbf` | ItsDanik's core as released in [dnk_Distribution_MiSTer](https://github.com/ItsDanik/dnk_Distribution_MiSTer) (downloaded 2026-12-06 for reference; .rbf files are not in the repository) |
| `ecwolf/` | the engine: [ItsDanik/ecwolf](https://github.com/ItsDanik/ecwolf) (branch mister) with the changes of `build-tools/` applied, as built |
| `ecwolf_MiSTer/` | the core: [ItsDanik/ecwolf_MiSTer](https://github.com/ItsDanik/ecwolf_MiSTer) with the OSD lines of the collection; its `ecwolf` and `hybrid` are links to `ecwolf/` and `shared/Hybrid_MiSTer` |
| `build-tools/build_ecwolf.sh` | cross-builds ECWolf |
| `build-tools/patch_ecdpad.py` | the d-pad strafes |
| `build-tools/patch_ecpadmenu.py` | a Game Controller Setup menu |
| `build-tools/patch_ec*quicksave.py, patch_ectriggers.py, patch_eccrosshair.py, patch_ecmenuquit.py` | quick save, trigger buttons, crosshair, no Quit in the menu |
| `build-tools/ecwolf_core_osd.patch` | the core's OSD changes |
| `games/dnk/ECWolf/` | the set's README (the game data is not in the repository) |

## State

Playing on Danik's set with these changes.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

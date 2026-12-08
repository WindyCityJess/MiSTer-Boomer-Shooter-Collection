# Dark Forces

Dark Forces runs on ItsDanik's **TheForceEngine** set. Only the engine program is rebuilt here; the core is Danik's.

## Layout

| Path | What |
|---|---|
| `_Other/dnk/dnk-TheForceEngine_20261028.rbf` | ItsDanik's core as released in [dnk_Distribution_MiSTer](https://github.com/ItsDanik/dnk_Distribution_MiSTer) (downloaded 2026-12-06 for reference; .rbf files are not in the repository) |
| `theforceengine/` | The Force Engine as Danik's `mister` branch has it (ef956c7b), unchanged: the source the program is built from |
| `build-tools/tfe_build.sh` | cross-builds The Force Engine in WSL, the patches below first |
| `build-tools/patch_tfe_quickdet.py` | the quick thermal detonator (d-pad Left: hold to charge, let go to throw) |
| `build-tools/patch_tfe_house.py` | the ports' house button layout, a dead zone against stick drift, quick save / load on the pad |
| `games/dnk/TheForceEngine/` | the set folder (data, not in the repository) |
| `NOTES.md` | notes on the build (sources, what changed and why, install, what to test) |

## Controls (this build)

| Button | In play |
|---|---|
| Left stick / right stick | move and strafe / turn and look (dead zone 0.2) |
| R, R2 | Fire |
| L2 | Alt Fire |
| A / B | Jump / Use |
| L | Crouch |
| Y / X | Next / previous weapon |
| L3 / R3 | Always run on/off / center view |
| Select | Automap (held + d-pad Up: PDA, Down: ice cleats) |
| Start | Menu (when let go) |
| D-pad | Up head lamp, Down night vision, Left quick thermal detonator, Right gas mask |
| Start + L3, L4 | Quick save |
| Start + R3, R4 | Quick load |

The OSD's *Define TheForceEngine buttons* page shows these names once the rebuilt core (the gamma build, 2026-12-08) is installed; Danik's 20261028 core still shows his old names.

## State

The 2026-12-08 build (house layout, stick dead zone, pad quick save) is built, not yet tested on the SS1.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

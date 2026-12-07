# Fate

Fate (DogBone Software's 1996 demo), rewritten in C onto [`../jfbuild`](../../shared/jfbuild) from the Fate-RE reconstruction and run on the **jfSW core** as set `jfSW_FATE`.

## Layout

| Path | What |
|---|---|
| `_Other/dnk-Fate.mgl` | the menu entry |
| `games/dnk/jfSW_FATE/` | the set folder: launcher, switches, README |
| `build-tools/` | the port: `src/` (the game in C), `CMakeLists.txt`, `q_fate.sh`, the pad and host patches, `host_walk.sh` (a PC walk test), the logo |
| `src/` | the Fate-RE byte-identical reconstruction project: its docs and tools |
| `PORT_PLAN.md` | how the port was planned |
| `STATUS.md` | what works and what is missing |
| `original-readme.txt` | the 1996 demo's readme |
| `data/FateDoom-readme.txt` | the readme of the Doom total conversion of Fate |

## State

Runs on the SS1 since 2026-12-02: the four demo maps, doors, crushers, weapons, pickups, the actors with the demo's navigation, sound and the soundtrack. Since 2026-12-07 (built, not yet on the SS1): the intro, the demo's menus (Start), save and load in ten slots, and the inventory panel on the pad (Select), see `STATUS.md`.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

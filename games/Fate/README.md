# Fate

Fate (DogBone Software's 1996 demo), rewritten in C onto [`../jfbuild`](../../shared/jfbuild) from the Fate-RE reconstruction and run on the **jfSW core** as set `jfSW_FATE`.

## Layout

| Path | What |
|---|---|
| `_Other/dnk-Fate.mgl` | the menu entry |
| `games/dnk/jfSW_FATE/` | the set folder: launcher, switches, README |
| `build-tools/` | the port: `src/` (the game in C), `CMakeLists.txt`, `q_fate.sh`, the pad and host patches, `host_walk.sh` (a PC walk test), the logo |
| `src/` | the Fate-RE byte-identical reconstruction project: its docs and tools |
| `docs/PORT_PLAN.md` | how the port was planned |
| `docs/STATUS.md` | what works and what is missing |
| `docs/original-readme.txt` | the 1996 demo's readme |
| `data/FateDoom-readme.txt` | the readme of the Doom total conversion of Fate |

## State

Runs on the SS1 since 2026-12-02: the four demo maps, doors, crushers, weapons, pickups, the actors with the demo's navigation, sound and the soundtrack. Since 2026-12-07 (built, not yet on the SS1): the intro, the demo's menus (Start), save and load in ten slots, and the inventory panel on the pad (Select), see `docs/STATUS.md`.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

## The start logo (2026-12-08)
The program asks for its logo already (`MiSTer_PickGame()`, id FATE). `package/logos/FATE.png` is a logo of our own typesetting (`tools/logos/make_typeset_logos.py`, Metal Mania, OFL; ATTRIBUTION.md), shipped as `games/dnk/jfSW_FATE/logos/FATE.mhl`. The earlier one, `build-tools/logo/FATE.png` (2026-12-04), is cut from the game's own title art (ART tiles 2108/2109): it may be the one on the SD card, but as game data it should not be in the public repository.

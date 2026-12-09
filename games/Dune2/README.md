# Dune II

Dune II on the MiSTer through **OpenDUNE**, running on the **ECWolf hybrid core** as set `ECWolf_DUNE2`.

To install and play it, see [INSTALL.md](INSTALL.md).

## Layout

| Path | What |
|---|---|
| `_Other/dnk-Dune II.mgl` | the menu entry |
| `games/dnk/ECWolf_DUNE2/` | the set folder: launcher, switches, `opendune.ini` |
| `opendune/` | the OpenDUNE source with the MiSTer changes |
| `build-tools/opendune_build.sh` | cross-builds OpenDUNE |
| `build-tools/patch_opendune_*.py` | the MiSTer port, the cheats and the speed work |
| `build-tools/ecwolf_core_dune2_cheats.patch` | the core's OSD Cheats page for Dune II |
| `INSTALL.md` | how to install and play |
| `data/` | the game's files (not in the repository) |

## State

Running. The audio click is fixed (8-bit silence was going into a 16-bit device); it has its own resampler with ramps, direct RGB565 drawing and OSD cheats (God = no damage to your house, Give = 5000 credits, Next Level = mission won). Unverified in play; stall instrumentation is in the log.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

## The start logo (2026-12-08)
The game's logo on the purple screen while it loads (host version 17): `build-tools/patch_opendune_logo.py` (run by `opendune_build.sh`) has `main()` open the core and call `MH_PickGame()` with data/DUNE.PAK, ENGLISH.PAK and SCENARIO.PAK, so the start shows "Checking Game Data...", "Game Data OK", the logo and "Loading Dune II...", or the message naming the PAKs. `logos/DUNE2.mhl` in `games/dnk/ECWolf_DUNE2/`, made from `package/logos/DUNE2.png`: our own typesetting (`tools/logos/make_typeset_logos.py`, Cinzel, OFL; ATTRIBUTION.md).

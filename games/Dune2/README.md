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

## Even timers and the stats line (2026-12-22)
Measured in play on the SS1 at 1000 MHz (House Ordos, first mission): the game runs at its right speed (60.0 game ticks a second, no `s_timer_count` warning in play) and uses 9 to 12 % of a processor; a frame costs 0.3 to 0.6 ms to draw and 0.25 ms to hand over, and the hand-over does not wait for the field. On a quiet map about 23 frames a second reach the core and two thirds of them are palette steps only (the windtrap and selection colors), so the pace line's "later" count is mostly unchanged picture there. What was uneven was the timer: OpenDUNE measured the time between its 120 Hz timer signals in whole milliseconds, so the video tick and the 60 Hz game tick came after two signals or after three, and about a quarter of the video ticks came 25 ms after the one before instead of 16.7 ms. With the pointer or the map moving, frames reached the core 8, 17 or 25 ms apart. `build-tools/patch_opendune_perf2.py` (run by `opendune_build.sh`) takes the time in microseconds and runs a timer at the signal nearest to its due time, the remainder carried: the mean rates are unchanged, and frames in motion now come 16.7 ms apart (pointer sweep: 116 / 179 / 127 presents under 12 / 12 to 21 / 21 to 29 ms apart before, 0 / 413 / 0 after). `MISTER_DUNE2_TIMER=0` in the set's `eduke32_env.sh` gives the old arithmetic back. `MISTER_DUNE2_STATS=1` prints one line every 5 s into the run log (game and video ticks, presents and what kind, draw and present times, the longest loop iteration), which is the figure to read for this game instead of the pace line.

## The start logo (2026-12-08)
The game's logo on the purple screen while it loads (host version 17): `build-tools/patch_opendune_logo.py` (run by `opendune_build.sh`) has `main()` open the core and call `MH_PickGame()` with data/DUNE.PAK, ENGLISH.PAK and SCENARIO.PAK, so the start shows "Checking Game Data...", "Game Data OK", the logo and "Loading Dune II...", or the message naming the PAKs. `logos/DUNE2.mhl` in `games/dnk/ECWolf_DUNE2/`, made from `package/logos/DUNE2.png`: our own typesetting (`tools/logos/make_typeset_logos.py`, Cinzel, OFL; ATTRIBUTION.md).

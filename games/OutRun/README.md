# OutRun

The OutRun arcade game on the MiSTer through **CannonBall**, running on the **ReNFS (Need for Speed) hybrid core** as set `ReNFS_OUTRUN`. The ReNFS core itself is in [`../NeedForSpeed`](../NeedForSpeed).

To install and play it, see [INSTALL.md](INSTALL.md).

## Layout

| Path | What |
|---|---|
| `_Other/dnk-OutRun.mgl` | the menu entry |
| `games/dnk/ReNFS_OUTRUN/` | the set folder: launcher, switches, `config.xml` |
| `cannonball/` | the CannonBall source with the MiSTer changes |
| `source/` | an upstream CannonBall copy kept for reference |
| `build-tools/cannonball_build.sh` | cross-builds CannonBall |
| `build-tools/patch_cannonball_mister.py, rendersurface_mister.cpp` | the port: direct 320x240 drawing, audio, OSD options |
| `../../shared/jf-mister-tools/mister_crash.c` | the crash handler (shared with the jfbuild ports) |
| `INSTALL.md` | how to install and play (you need the OutRun ROMs) |

## State

Running. Direct 320x240 rendering (two early crashes were in the scaled software renderer), the SE engine fixes ported, audio drift fixed (sound chips at 44400 Hz), Enhanced mode at 60 fps, OSD Turbo = frozen timer and Rally Tracks = the Japanese tracks. Unverified in play. Hi-res mode is too slow for the ARM: keep it off.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

## The start logo (2026-12-08)
The game's logo on the purple screen while it loads (host version 17): `build-tools/patch_cannonball_logo.py` (run by `cannonball_build.sh`) has `main()` open the core and call `MH_PickGame()` with three of the arcade ROMs in roms/, so the start shows "Checking Game Data...", "Game Data OK", the logo and "Loading OutRun...", or the message naming the ROMs (CannonBall itself only wrote the missing ROM to its log). `logos/OUTRUN.mhl` in `games/dnk/ReNFS_OUTRUN/`, made from `package/logos/OUTRUN.png`: our own typesetting (`tools/logos/make_typeset_logos.py`, Racing Sans One, OFL; ATTRIBUTION.md).

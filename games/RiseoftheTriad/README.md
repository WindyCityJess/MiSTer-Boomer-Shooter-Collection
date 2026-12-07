# Rise of the Triad: Dark War

Rise of the Triad on the MiSTer with two engines side by side, both on the **jfSW core**: **rottexpr** (set `jfSW_ROTT`) and **Taradino** (set `jfSW_ROTTTARA`).

To install and play it, see [INSTALL.md](INSTALL.md).

## Layout

| Path | What |
|---|---|
| `_Other/dnk-Rise of the Triad (rottexpr).mgl` | the rottexpr menu entry |
| `_Other/dnk-Rise of the Triad (Taradino).mgl` | the Taradino menu entry |
| `games/dnk/jfSW_ROTT/, games/dnk/jfSW_ROTTTARA/` | the two set folders |
| `rottexpr/, taradino/` | the two engines' sources with the MiSTer changes |
| `build-tools/rott_build.sh, taradino_build.sh` | cross-build each engine |
| `build-tools/patch_rott*.py, patch_taradino_mister.py` | the MiSTer port, cheats, crosshair, menu, quick save, rumble |
| `build-tools/mister_music*.c` | MIDI music through the core (the crash handler is `shared/jf-mister-tools/mister_crash.c`) |
| `orig/` | the ECWolf-based launcher it started from |
| `INSTALL.md` | how to install and play |
| `data/, manual/` | the game's files and manual (not in the repository) |

## State

The pad was fixed twice (the joystick was opened before video; instance ids after a video re-init). OSD cheats work, and No Clipping is the fly powerup. Both sets are unverified since the pad fixes.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

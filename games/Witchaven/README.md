# Witchaven

Witchaven on the MiSTer through **jfwhaven** on [`../jfbuild`](../../shared/jfbuild), run on the **jfSW core** as set `jfSW_WHAVEN`.

## Layout

| Path | What |
|---|---|
| `_Other/dnk-Witchaven.mgl` | the menu entry |
| `games/dnk/jfSW_WHAVEN/` | the set folder: launcher, switches, README |
| `jfwhaven/` | the jfwhaven source with the MiSTer changes |
| `build-tools/` | the jf port layer, `misterpad/` (pad support shared by the jf ports), the patches (pad keys, d-pad strafe, stick as d-pad, triggers, quick save, rumble, cheats, OSD resolution, wide mode, crosshair, no intro, text), `q_whaven.sh` |
| `README` | the game's readme |
| `data/, manual/` | the game's files and manual (only the original readmes are in the repository) |

## State

Playing. The loader logo is remade from the title screen. Upstream PR jonof/jfwhaven#2.

Since 2026-12-23 the game leaves by itself when another core is loaded (`build-tools/patch_whexit.py`: it now reads the engine's quit event and takes its own way out, writing `whaven.ini`). Before, it played on until the launcher killed it, and the run log never reached `logs/dnk/jfSW_WHAVEN/`. Measured on the SS1: gone 0.27 s after a SIGTERM, about 1 s after the menu core's load command.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

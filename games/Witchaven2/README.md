# Witchaven II: Blood Vengeance

Witchaven II, ported here from Capstone's released source onto the jfwhaven tree (its source: [`jfwhaven2/`](jfwhaven2/README.md) in this folder) and run on the **jfSW core** as set `jfSW_WHAVEN2`.

## Layout

| Path | What |
|---|---|
| `_Other/dnk-Witchaven2.mgl` | the menu entry |
| `games/dnk/jfSW_WHAVEN2/` | the set folder: launcher, switches, README |
| `build-tools/wh2/` | the port scripts (`port_wh2.py`, `port_wh2b.py`, palette and script fixes, the SOS sound headers) |
| `build-tools/patch_*.py` | death, fancy font, help, menu, pad keys, rumble, cheats, OSD resolution, no intro, text |
| `build-tools/q_wh2full.sh` | the full build |
| `data/, manual/` | the game's files and manual (only the original readmes are in the repository) |

## State

Playing. Fixed: the DOS `rand()` range (the jump-scare face fired every frame), an orb-array overrun, the fancy-font crash, the FGSFDS level fixes.

Since 2026-12-23 the game leaves by itself when another core is loaded (`build-tools/patch_wh2exit.py`: it now reads the engine's quit event and takes its own way out, writing `pref.dat`). Before, it played on until the launcher killed it, and the run log never reached `logs/dnk/jfSW_WHAVEN2/`. Measured on the SS1: gone 0.23 s after a SIGTERM, 1.6 s and 2.9 s after the menu core's load command in two runs (the slower one 1.4 s after the launcher's SIGTERM, inside its 2 s).

Open: a stutter report.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

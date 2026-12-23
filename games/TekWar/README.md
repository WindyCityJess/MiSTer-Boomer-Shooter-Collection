# TekWar

TekWar on the MiSTer through **jftekwar** on [`../jfbuild`](../../shared/jfbuild), run on the **jfSW core** as set `jfSW_TEKWAR`.

## Layout

| Path | What |
|---|---|
| `_Other/dnk-TekWar.mgl` | the menu entry |
| `games/dnk/jfSW_TEKWAR/` | the set folder: launcher, switches, README |
| `jftekwar/` | the jftekwar source with the MiSTer changes |
| `build-tools/` | the shared jf port layer (`mister_port.c`), the patches (pad keys, rumble, cheats, OSD resolution, wide mode, no intro, conceal weapon, Smacker video, text), `deploy_jf.sh`, `gen_jf_launcher.py`, the `q_*.sh` builds |
| `data/, manual/` | the game's files and manual (not in the repository) |

## State

Playing. L3 = Conceal Weapon. Upstream PR jonof/jftekwar#7.

Since 2026-12-23 the game leaves by itself when another core is loaded (`build-tools/patch_tekexit.py`: a mission and the films now read the engine's quit event too, and the game takes the steps of its own end, writing `tekwar.ini`). Before, it played on until the launcher killed it, and the run log never reached `logs/dnk/jfSW_TEKWAR/`. Measured on the SS1: gone 0.16 s after a SIGTERM, 0.9 s after the menu core's load command.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

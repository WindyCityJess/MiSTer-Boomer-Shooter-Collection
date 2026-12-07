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

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

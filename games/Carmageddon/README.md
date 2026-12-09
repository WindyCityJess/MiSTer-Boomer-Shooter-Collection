# Carmageddon

Carmageddon and the Splat Pack run on ItsDanik's **Dethrace** hybrid core. The folder holds Danik's release as it goes on the SD card, and a fork of its source (`dethrace/`) with faster races: the same pictures, drawn on both CPUs, and the Splat Pack's blended triangles rewritten. Not installed yet; see [NOTES.md](NOTES.md).

## Layout

| Path | What |
|---|---|
| `dethrace/` | the source: a copy of [Dethrace_MiSTer](https://github.com/ItsDanik/Dethrace_MiSTer) with its submodules, changed for speed ([NOTES.md](NOTES.md)) |
| `build-tools/` | the ARM build in WSL (profile guided), benchmark races on the PC, under qemu and on the SS1, picture checksums |
| `_Other/dnk/dnk-Dethrace_20261028.rbf` | the core (the .rbf is not in the repository) |
| `_Other/*.mgl` | the menu entries (`dnk-Carmageddon*.mgl`) |
| `games/dnk/Dethrace/` | the set folder: the program, `danik_hybrid_launch.sh`, `games.txt`, `info.txt`, the licenses, loader logos, covers and OLED images (only the scripts, lists and readmes go into the repository) |

Downloaded 2026-12-06 from [dnk_Distribution_MiSTer](https://github.com/ItsDanik/dnk_Distribution_MiSTer) at commit 05d7030. The game data comes from your own copy.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

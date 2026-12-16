# Screamer

Screamer and Screamer 2 run on ItsDanik's **OpenScreamer** hybrid core, and on Pinedra (`pinedra/`). The collection's
changes: the pad layout of the house standard (`build-tools/patch_screamer_pad.py`, input maps in
`build-tools/config/inputs/`), the collection's OSD lines (`build-tools/patch_screamer_osdlines.py` for the program,
`build-tools/screamer_core_lines.patch` for the core: rumble and the other standard lines), and a Pinedra build.

## Layout

| Path | What |
|---|---|
| `_Other/dnk/dnk-OpenScreamer_20261214.rbf` | the core, rebuilt 2026-12-14 with the collection's OSD lines |
| `_Other/*.mgl` | the menu entries (`dnk-Screamer*.mgl`) |
| `games/dnk/OpenScreamer/` | the set folder: the program (built 2026-12-15 with the pad and OSD patches), `danik_hybrid_launch.sh`, `games.txt`, `info.txt`, the licenses, loader logos, covers and OLED images |
| `build-tools/` | the patches above |
| `pinedra/` | the Pinedra port: `build.sh`, `run.sh`, `install_on_ss1.sh`, `sets.txt` and the program (`OpenScreamer`, built 2026-12-15) |

Based on Danik's release from [dnk_Distribution_MiSTer](https://github.com/ItsDanik/dnk_Distribution_MiSTer) at
commit 05d7030 (downloaded 2026-12-06); the programs and the core checked in on 2026-12-16 are the builds running on
the SS1. The game data comes from your own copy.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

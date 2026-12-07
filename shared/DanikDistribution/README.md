# Danik's distribution: the shared pieces

The parts of ItsDanik's [dnk_Distribution_MiSTer](https://github.com/ItsDanik/dnk_Distribution_MiSTer) that belong to no single game, as they go on the SD card. The per-game parts (cores, menu entries, set folders) are in each game's folder. Downloaded 2026-12-06 from [dnk_Distribution_MiSTer](https://github.com/ItsDanik/dnk_Distribution_MiSTer) at commit 05d7030. ScummVM was left out on purpose.

## Layout

| Path | What |
|---|---|
| `Scripts/danik_hybrid_ports.sh` | the launcher daemon: watches `/tmp/CORENAME` and starts a set's `danik_hybrid_launch.sh` |
| `Scripts/.danik_hybrid_ports/` | the launcher's chooser UI and `catalogue.txt` (`Engine|ID|Title`) |
| `games/dnk/danik_hybrid_cores.sh` | Danik's core helper script |
| `games/dnk/SoundFonts/` | GeneralUser GS, the SoundFont the cores' MIDI synthesizer uses, with its license (the .sf2 is not in the repository) |
| `ports.txt, shared.txt` | the distribution's lists of ports and shared files |
| `README.upstream.md` | the distribution's own README |

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

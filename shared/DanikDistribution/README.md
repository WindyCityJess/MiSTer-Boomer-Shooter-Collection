# ItsDanik's distribution: the mirror and its updater

The parts of ItsDanik's [dnk_Distribution_MiSTer](https://github.com/ItsDanik/dnk_Distribution_MiSTer) that belong
to no single game, as they go on the SD card, plus the script that keeps the whole mirror current. The per-game
parts (cores, menu entries, set folders) are in each game's folder under `games/` (the EDuke32 core in
`shared/EDuke32/_Other/dnk/`). ScummVM is left out on purpose; the MIDI Player is kept on this machine only.

## Updating

```
python shared/DanikDistribution/update.py            # the distribution's current commit
python shared/DanikDistribution/update.py --dry-run  # report only
python shared/DanikDistribution/update.py --ref <commit or branch>
```

Each run clones the distribution again (shallow, into a temporary folder) and copies its files into place.
`manifest.txt` records every mirrored file with the hash it had after the last update, so:

- a file that still matches the manifest is replaced by Danik's new version, and a new file is added;
- a file changed here since (a local rebuild, such as the ECWolf or The Force Engine program) is kept, and
  the run lists it;
- a file Danik dropped is removed, unless it was changed here.

Replaced here on purpose (2026-12-16): Screamer's core `dnk-OpenScreamer_20261028.rbf` gave way to a local build,
`dnk-OpenScreamer_20261214.rbf` (the collection's OSD lines), and its `OpenScreamer` program is a local build too.
The manifest still lists Danik's `_20261028.rbf`: the next update copies it back next to the local core. Delete it
again, or the MiSTer may load whichever of the two its menu entry finds first.

A new engine or menu entry is reported rather than guessed: add it to `SETS`, `CORES` or `MGL` at the top of
`update.py`. Review `git status` afterwards and commit, naming the upstream commit (the manifest's second line).

## Layout

| Path | What |
|---|---|
| `update.py` | the updater (above) |
| `manifest.txt` | the mirrored files, their hashes, and the upstream commit |
| `Scripts/danik_hybrid_ports.sh` | the launcher daemon: watches `/tmp/CORENAME` and starts a set's `danik_hybrid_launch.sh` |
| `Scripts/.danik_hybrid_ports/` | the launcher's chooser UI and `catalogue.txt` (`Engine|ID|Title`) |
| `games/dnk/danik_hybrid_cores.sh` | Danik's core helper script |
| `games/dnk/SoundFonts/` | GeneralUser GS by S. Christian Collins, the SoundFont the cores' MIDI synthesizer uses, with its license |
| `ports.txt`, `shared.txt` | the distribution's lists of ports and shared files |
| `README.upstream.md` | the distribution's own README |

Everything Danik publishes is GPL (each set carries its LICENSE files; the sources are in
[Hybrid_MiSTer](https://github.com/ItsDanik/Hybrid_MiSTer)); GeneralUser GS has its own license, next to it.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

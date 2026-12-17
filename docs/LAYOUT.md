# Folder layout

How the collection is organized, so every game folder looks the same. New work follows this; anything that does
not yet is listed under "Exceptions".

## Top level

| Folder | What | On GitHub |
|---|---|---|
| `games/<Game>/` | one folder per game (below) | yes, minus game data |
| `shared/` | trees several games build from: `EDuke32`, `jfbuild`, `jf-mister-tools`, `Hybrid_MiSTer`, `DanikDistribution` | yes |
| `tools/` | collection-wide scripts: the release zip, the binaries list, SS1 sync, `env.sh`/`env.ps1`, `logos/`, `qol/` (the QOL sheet), `pad_tests/`, `ss1_linux/`, and `MiSTer_Tools/` (the card-side tools and the Downloader database) | yes |
| `docs/` | collection-wide notes: usage, rules, pull requests, performance, known issues, this file | yes |
| `_local/` | kept on this machine only: `archives/` (installers, zips, level packs, games with no port), `ss1/` (pad notes, filters, backups from the SS1), `extras/` (skybox and voxel material), `misc/` | **no** (ignored) |

`local.env`, `QOL.txt` and `Jess Notes.txt` at the top are personal and ignored.

## A game folder: `games/<Game>/`

The folder name is the game's title in CamelCase without punctuation (`RocknRollShaolin`, `WWIIGI`).

| Path | What | On GitHub |
|---|---|---|
| `README.md` | what the port is, its status, a table of this folder | yes |
| `NOTES.md` | how the port works, what was changed and why (optional) | yes |
| `INSTALL.md`, `PINEDRA.md` | install steps; the Pinedra build (optional) | yes |
| `docs/` | everything else written about the port: plans, status, backlogs, design notes, screenshots for the README | yes |
| `_Other/` | the menu entries, `dnk-<Title>.mgl`, and the core in `_Other/dnk/` when it is built here (SD card layout) | yes |
| `games/dnk/<Set>/` | the set folder as it goes to the card: program, `danik_hybrid_launch.sh`, switches, logos | yes, minus game data |
| `Scripts/`, `config/` | other files that go to the card's `Scripts/` and `config/` | yes |
| `build-tools/` | the scripts that patch, build and install the port | yes |
| `pinedra/` | the Pinedra build's files | yes |
| `package/` | sources for the release: logos (`package/logos/`), `games.txt` | yes |
| `manual/` | the game's manuals (lowercase `manual`) | yes (not .docx) |
| `<engine>/` | the engine's source, where it was forked for the port, under its upstream name (`ecwolf`, `taradino`, `dethrace`) | yes |
| `data/` | the game data the build or tests use | **no** |

`tools/make_release_zip.py` packs `_Other/`, `games/`, `Scripts/` and `config/` of every game folder, so those four hold
only what goes to the SD card: a menu entry or config file elsewhere is left out of the release.

## Exceptions

- `games/Doom`, `games/Turok`, `games/UnrealTournament` are cores built from Hybrid_MiSTer's template
  (`shared/Hybrid_MiSTer/new_core.sh`) and keep its layout: `core/`, `build.sh`, `package.sh`, `tools/`, `hybrid`
  (a link to `shared/Hybrid_MiSTer`), `CLAUDE.md`. Their scripts depend on it.
- `games/Freedoom` holds the free Freedoom WADs themselves (BSD license), used by `games/Doom`.
- `games/Terminator/tools/` holds the data tools of its own engine.
- `games/Diablo`, `games/DukeNukem3DWorldTour`, `games/RedneckDeerHuntin` and `games/MIDIPlayer` are local only.

---

Part of the [MiSTer Boomer Shooter Collection](../README.md).

This project was developed with the assistance of AI.

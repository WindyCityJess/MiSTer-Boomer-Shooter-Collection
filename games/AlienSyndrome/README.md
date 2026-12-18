# Alien Syndrome

A native MiSTer (SuperStation one) port of the 3D remake of Alien Syndrome from *Sega Classics Collection*
(PlayStation 2, SLUS-21009; in Japan *Sega Ages 2500 Series Vol. 14*).

**Status: data formats decoded, game logic partly mapped, no game code yet.** The game's files can be unpacked
and converted on a PC. Nothing runs on the MiSTer so far.

You need your own copy of the game disc. No game data is in this repository.

## This folder

| Path | What |
|---|---|
| `build-tools/fbc_list.py` | lists and unpacks the game's `.FBC` containers |
| `build-tools/rw_dump.py` | prints the chunk tree of a RenderWare file |
| `build-tools/rwps2.py` | reads the RenderWare (PS2) textures, models and stage worlds; writes PNG and OBJ |
| `build-tools/rw_preview.py` | renders a preview picture of a stage or model (PC only, needs numpy and Pillow) |
| `build-tools/vag2wav.py` | converts the `.vag` sound effects to `.wav` |
| `build-tools/bin2iso.py` | converts a raw `.bin` CD image to a mountable `.iso` |
| `build-tools/elf_table.py`, `lib_boundary.py`, `opcode_stats.py` | read tables from, and measure, the game program |
| `build-tools/ghidra/`, `build-tools/annotate_decomp.py` | Ghidra scripts and the annotator that produce the readable listing |
| `build-tools/rw2bench.py`, `build-tools/bench/` | the software rendering speed test and its scene exporter |
| `docs/FORMATS.md` | the file formats, as worked out so far |
| `docs/GAME_LOGIC.md`, `docs/logic_stage_player.md`, `docs/symbols.tsv` | how the game works, from the disassembly |
| `docs/PORT_APPROACH.md` | measurements and the plan for the port |
| `data/` | the game data, disc images and all converted output (not on GitHub) |

## Getting the data

1. Copy the disc's `AS` folder to `data/AS`.
2. `python build-tools/fbc_list.py -s -x data/unpacked data/AS/DATA/AS`
3. `python build-tools/vag2wav.py data/sounds data/unpacked`

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md).

This project was developed with the assistance of AI.

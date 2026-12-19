# Alien Syndrome

A native MiSTer (SuperStation one) port of the 3D remake of Alien Syndrome from *Sega Classics Collection*
(PlayStation 2, SLUS-21009; in Japan *Sega Ages 2500 Series Vol. 14*).

**Status: work in progress, not a game yet.** On the MiSTer's Pinedra GPU core the first stage is drawn at
640x480 and 60 frames per second from the game's camera, with both players skinned and animated; player 1 runs
around with the pad and is stopped by the walls. No enemies, weapons, doors, sound or game rules so far. The data
formats are decoded and the game logic is mapped in `docs/`.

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
| `build-tools/rwchar.py` | reads a skinned character and its animations; packs them for the port |
| `build-tools/rwcoll.py` | packs a stage's wall and floor collision worlds for the port |
| `build-tools/make_thumbnail.py` | makes the launcher picture from a screenshot and the game's title logo |
| `pinedra/as_view.c`, `pinedra/build.sh` | the port's program for the Pinedra GPU core, and its build |
| `pinedra/run.sh`, `pinedra/install_on_ss1.sh` | the launcher's run script and the installer of the menu entry |
| `games/dnk/AlienSyndrome_PND/as_view` | the built program (ARM) |
| `docs/FORMATS.md` | the file formats, as worked out so far |
| `docs/GAME_LOGIC.md`, `docs/logic_stage_player.md`, `docs/logic_stage_player_2.md`, `docs/logic_weapons.md`, `docs/symbols.tsv` | how the game works, from the disassembly |
| `docs/PORT_APPROACH.md` | measurements and the plan for the port |
| `data/` | the game data, disc images and all converted output (not on GitHub) |

## Getting the data

1. Copy the disc's `AS` folder to `data/AS`.
2. `python build-tools/fbc_list.py -s -x data/unpacked data/AS/DATA/AS`
3. `python build-tools/vag2wav.py data/sounds data/unpacked`

## The Pinedra entry

Needs the Pinedra GPU core and Pinedra Collection on the MiSTer. From the unpacked data (`M` =
`data/unpacked/STAGE00.FBC/MapModel.fbc`; the player models, textures and animations are in the unpacked
player containers, see each tool's usage text):

1. `python build-tools/rw2bench.py stage00.bin M/as_map00.rp2`
2. `python build-tools/rwcoll.py coll00.bin M/as_map00coli.rp2 M/as_map00coli2.rp2`
3. `python build-tools/rwchar.py pack p1.bin <p1 model.dff> <p1 textures.rp2> <p1 animations>`, and the same for `p2.bin`
4. Copy `games/dnk/AlienSyndrome_PND/as_view`, `pinedra/run.sh`, `pinedra/install_on_ss1.sh`, the four `.bin`
   files and the launcher picture `alien_syndrome.png` to one folder on the MiSTer and run
   `sh install_on_ss1.sh` there. The entry is **Alien Syndrome (Pinedra)** in `_Other`.

Left stick or d-pad runs player 1; Start + Select held for 2 seconds returns to the menu.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md).

This project was developed with the assistance of AI.

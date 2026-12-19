# Smash T.V.: how the MiSTer build works

## The pieces

| Piece | Where | Published |
|---|---|---|
| smashport's Linux kit (the machine, the sound board, the translators) | `~/smashtv/kit` in WSL, from its release archive | no (not ours, no license to redistribute) |
| The ROM's two programs as C++ | `~/smashtv/gen`, made by the kit's `prepare.py` from the player's ROM set | never (the ROM's code) |
| The MiSTer front end, `mister_main.cpp` | `_local/SmashTV/mister/` | no (it follows smashport's SDL host) |
| Build, patch and test scripts, `build-tools/fastdiv.c`, launcher, menu entry | this folder | yes |

`build-tools/build_stv.sh arm` does it all: validates and translates the ROM set, patches copies of the kit and of
the translated program, and cross-builds. `build-tools/pgo_all.sh` makes the profile-guided build that is installed.

## The front end

- **Video**: the machine's frame of pen indices (410 or 547 x 256) is handed to a video thread on the second CPU,
  which turns it into 640x240 RGB565 (NEON; every output pixel is one source pixel or the mean of two; one line of
  16 is averaged with its neighbour for 256 -> 240) and gives it to the core. The frame buffers are swapped, not
  copied.
- **Sound**: the mixer runs at the core's 44.1 kHz and the core's sample clock paces the game (54.7 frames a
  second). The YM2151's synthesis runs on the kit's own worker thread, on the second CPU. If a frame takes too
  long the core's queue would run dry and crackle: that frame's sound is stretched to cover the gap instead.
- **Input**: left stick or d-pad moves, right stick or the face buttons fire (top up, bottom down, left left, right
  right), Select is a coin. Start starts or joins in attract mode and at a continue; anywhere else it opens the
  pause menu (playfield, new weapons, bonus skip, restart; more since: see the README). L4 saves the game, R4 loads it (F5 / F8), one
  slot per playfield. A player's death rumbles. The MiSTer menu pauses the game.
- **Cheats**: [docs/CHEATS.md](docs/CHEATS.md).

## Speed

A frame has 18.28 ms. Measured on the MiSTer (scripted game, 2026-12-18), game and sound per frame:

| Build | Arcade 4:3 | Widescreen |
|---|---|---|
| first build (everything on one CPU) | 19 (attract) | 30 (attract) |
| + video and YM2151 threads, fast division, NEON scaler | 20 | 43 |
| + profile-guided build | 14.6 | 40 |
| + no sprite coverage in Widescreen | 14.6 | 17.6 to 20.7 |

What each step is:

- **64-bit division** (`build-tools/fastdiv.c`, `patch_kit.py`): the board's time is kept in picoseconds and attoseconds,
  and the Cortex-A9 has no divide instruction: about 11,000 library divisions a frame. They go through the FPU with
  an exact integer correction; the commonest (by constants) are inlined.
- **Coverage stores** (`patch_gen.py`): the translated program marks every instruction it runs in a table nothing
  in the game reads. Removed.
- **Lean scan-out and no sprite coverage** (`patch_kit.py`, the front end): in Widescreen smashport keeps five more
  arrays next to the video memory (inks, tags, depths, floor copies), written for every sprite pixel and every
  scanned line, so that turrets and companions are layered among the sprites and for its Windows effects. Here they
  are off: half of Widescreen's time. Turrets are drawn over the scene instead of between sprites; in a scripted
  9000-frame game the picture differed from the reference in 36 pixels of one frame. `STV_COVERAGE=1` in
  `smashtv_env.sh` switches them back on.
- **Profile-guided optimization** (`pgo_all.sh`): the instrumented program plays a scripted game in both playfields
  under qemu; the final build uses what it ran. A quarter off the translated code's time.

## Checks

- `test_same.sh` runs two builds through the same scripted game (`STV_AUTOPLAY=1`: coin, Start, move, fire) and
  compares the frames they show. The reference is `STV_REF=1 build_stv.sh pc`: the kit and the translated program
  untouched. The installed ARM program gives the reference's pictures in both playfields (Widescreen with coverage
  on; without it, see above).
- Quick save and load: a run that saves at frame 2000 and loads at 2600 ends 600 frames later on the same picture
  as a straight run, in both playfields.
- `STV_PROF=<file>` in the program's environment writes a sampling profile; `prof_report.py` names the functions.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md).

This project was developed with the assistance of AI.

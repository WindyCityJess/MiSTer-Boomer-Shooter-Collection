# Smash T.V. (MiSTer hybrid port)

Smash T.V. on the MiSTer's ARM, shown through the jfSW hybrid core (set `jfSW_SMASHTV`, menu entry
`_Other/dnk-Smash TV.mgl`).

The game is **Smash T.V. Enhanced** by **Meathax** (<https://github.com/meathax/smashport>, v1.0.31): a static
recompilation of the arcade board's main and sound programs, with the arcade-exact 4:3 game and a rebuilt 16:9
widescreen campaign. Smash T.V. is by Williams Electronics Games, Inc.

**Nothing of the game is in this repository.** smashport ships no ROMs and no built game; its tools translate *your
own* retail revision L8 ROM set (MAME `smashtv.zip`) into a program on your PC. The same holds here: this folder has
only the scripts that do that build for the MiSTer, the launcher and the menu entry. The program they build contains
the ROM's code and must not be shared, and smashport's source has no license that allows redistributing it, so the
MiSTer front end written against its SDL host is kept out of the repository as well.

## Status (2026-12-18)

Playing on the SS1, both playfields, measured with a scripted game (a frame has 18.28 ms):

| Playfield | Game and sound per frame | |
|---|---|---|
| Arcade 4:3 | 14 to 15 ms | full speed |
| Widescreen 16:9 (the default) | 17 to 19 ms | full speed but for the busiest moments, where the sound is stretched a few percent instead of crackling |

- Controls: left stick or d-pad moves, right stick or the face buttons fire, Select is a coin, Start starts or
  joins; during play Start opens the pause menu (playfield, crosshair, new weapons, bonus skip, restart).
- L4 saves the game and R4 loads it (one slot per playfield). A player's death rumbles.
- Cheats on the MiSTer menu's Cheats page: [docs/CHEATS.md](docs/CHEATS.md).
- In Widescreen, turrets are drawn over the scene rather than layered among the sprites (the layering costs half
  the game's time; `STV_COVERAGE=1` in `smashtv_env.sh` brings it back).
- Not done: the game's logo at the start, button remapping, the rest of the QOL list. The pause menu, rumble and the
  cheats have been tested on a PC and by script; a hands-on playtest is still to come.

How it works and what was measured: [NOTES.md](NOTES.md).

## Building

In WSL, with the cross toolchain of the other ports (`~/ionfury/bin`) and `qemu-arm-static`:

1. Unpack smashport's `SmashTV-1.0.31-Linux-x64.tar.gz` into `~/smashtv/kit` and put your ROM set at
   `~/smashtv/rom/smashtv.zip`.
2. `build-tools/build_stv.sh arm` builds `~/smashtv/out/smashtv.arm.stripped` in about ten minutes. The faster,
   profile-guided program takes about fifty: `STV_REF=1 build-tools/build_stv.sh pc` (the reference for its
   checks), then `build-tools/pgo_all.sh` → `~/smashtv/out/smashtv.arm.pgo.stripped`.
3. Copy the program as `smashtv`, with your `smashtv.zip`, to `games/dnk/jfSW_SMASHTV/` on the SD card.

`games/dnk/jfSW_SMASHTV/smashtv_env.sh` (optional) holds switches: `STV_ARGS="--classic"`, `export STV_COVERAGE=1`,
`export STV_PERF=1`.

| Path | What |
|---|---|
| `_Other/dnk-Smash TV.mgl` | the menu entry |
| `games/dnk/jfSW_SMASHTV/danik_hybrid_launch.sh` | the set's launcher |
| `build-tools/fastdiv.c` | 64-bit division through the FPU, for an ARM without a divide instruction |
| `build-tools/build_stv.sh` | translates the ROM set and builds the program (PC or ARM) |
| `build-tools/patch_kit.py`, `patch_gen.py` | the speed changes and cheat hooks, applied to copies of the kit and of the translated program |
| `build-tools/pgo_all.sh`, `pgo_train.sh`, `build_all.sh` | the profile-guided build |
| `build-tools/test_same.sh`, `test_arm.sh`, `test_pc.sh`, `ppm2png.py`, `ppm_diff.py` | checks: two builds, the same scripted game, the same pictures |
| `build-tools/prof_report.py` | names the functions of a profile taken on the MiSTer |
| `docs/CHEATS.md`, `NOTES.md` | the cheats and their sources; how the build works |

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md).

This project was developed with the assistance of AI.

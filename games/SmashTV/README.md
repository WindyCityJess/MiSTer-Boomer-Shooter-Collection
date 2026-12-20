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
  joins; during play Start opens the pause menu (save and load, playfield, sound, picture, new weapons, bonus
  skip, cheats, restart).
- L4 saves the game and R4 loads it (one slot per playfield). A player's death rumbles.
- Cheats on the MiSTer menu's Cheats page, which shows this game's lines only (the jfSW core of 2026-12-18):
  [docs/CHEATS.md](docs/CHEATS.md).
- The game's own SMASH T.V. lettering is the logo at the start (`build-tools/make_stvlogo.py` cuts it from two frames
  of your game's title page; game art, so the picture is not here).
- In Widescreen, turrets are drawn over the scene rather than layered among the sprites (the layering costs half
  the game's time; `STV_COVERAGE=1` in `smashtv_env.sh` brings it back).
- Not done: button remapping, the rest of the QOL list. The pause menu, rumble and the
  cheats have been tested on a PC and by script; a hands-on playtest is still to come.

### Since (2026-12-18, evening; the Pinedra entry is on the SS1: widescreen play at 13 to 15 ms a frame of 18.3)

- **Recorded sound**: with the recordings of the Xbox Live Arcade version (your own copy;
  [docs/X360.md](docs/X360.md)) the game plays a recording per sound command and does not emulate the sound board:
  about a third of the time per frame, and clean sound. Chosen in the pause menu (Sound: Recorded / Arcade chips),
  with separate volumes for music, effects and voices.
- **Pinedra build** (`pinedra/`): the same program for the Pinedra GPU core; the picture goes out in the arcade's
  own pixels and the GPU scales it. Entry "Smash TV (Pinedra)", with a picture on the launcher's Games page.
- **Pause menu** in two pages: settings and cheats (God mode, unlimited ammo, infinite lives, game speed, next
  weapon, call off the room's waves), so the cheats need no MiSTer menu page. Both stick clicks together pause
  anywhere, also where Start starts a game.
- **Save and resume**: L4 saves the game and R4 loads it, at any moment; "Save game" and "Load saved game" in
  the pause menu do the same. The saved game is a file on the card and is loaded as well after the MiSTer was off
  (R4 at the title page). Seen on the SS1.
- **Picture**: Sharp, Smooth or Enhanced in the pause menu (Enhanced, the default on Pinedra: every line twice,
  then the GPU's blending). The Pinedra build hands the GPU 32-bit pixels, its own format.
- **Played by hand on the SS1** (2026-12-18): voices at their pitch, a pause is quiet and stops the rumble, the
  infinite lives cheat works. No crosshair any more.
- **Fast start**: the board's half-minute self test is skipped from the second start on (the machine is saved at
  the first title page).

How it works and what was measured: [NOTES.md](NOTES.md).

### The Xbox 360 release as an entry of its own (2026-12-19)

"Smash TV X360 (Pinedra)" runs the player's Xbox Live Arcade package itself, translated to C, beside the
arcade-based entry: [docs/X360.md](docs/X360.md), last section. Pause menu, quick save on L4 and quick load on R4,
cheats, the package's recordings for sound; 40 to 55 frames a second in play on the SS1.

## Building

In WSL, with the cross toolchain of the other ports (`~/ionfury/bin`) and `qemu-arm-static`:

1. Unpack smashport's `SmashTV-1.0.31-Linux-x64.tar.gz` into `~/smashtv/kit` and put your ROM set at
   `~/smashtv/rom/smashtv.zip`.
2. `build-tools/build_stv.sh arm` builds `~/smashtv/out/smashtv.arm.stripped` in about ten minutes. The faster,
   profile-guided program takes about fifty: `STV_REF=1 build-tools/build_stv.sh pc` (the reference for its
   checks), then `build-tools/pgo_all.sh` → `~/smashtv/out/smashtv.arm.pgo.stripped`.
3. Copy the program as `smashtv`, with your `smashtv.zip`, to `games/dnk/jfSW_SMASHTV/` on the SD card.
4. The logo (optional): two title frames with `STV_NATIVESHOT=1 ~/smashtv/out/smashtv.pc ... --classic --frames=1950`
   and `--frames=2250` (each with `--shot=<file>`), then `build-tools/make_stvlogo.py` and Hybrid_MiSTer's
   `tools/make_logo.py`; the result goes to `games/dnk/jfSW_SMASHTV/logos/SMASHTV.mhl`.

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
| `build-tools/make_stvlogo.py` | the start-up logo from two frames of the title page |
| `docs/CHEATS.md`, `NOTES.md` | the cheats and their sources; how the build works |

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md).

This project was developed with the assistance of AI.

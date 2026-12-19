# Alien Resurrection on the MiSTer

The PlayStation's *Alien Resurrection* (USA, SLUS-00633) as a hybrid port for MiSTer: the game runs on the
MiSTer's ARM CPU and the jfSW hybrid core gives it 15 kHz video, sound and the controllers. It is built on
[AlienReRecomp](https://github.com/DiegoDeDios/AlienReRecomp) by DiegoDeDios (MIT), a static recompilation of the
game's MIPS code with a runtime that stands in for the PlayStation's BIOS and hardware. This folder adds the MiSTer
side: a front end for the [Hybrid Core Framework](https://github.com/ItsDanik/Hybrid_MiSTer) (Danik), a faster
software rasterizer with the same output as the port's reference one, and the drawing on the second CPU.

No part of the game is included. You need your own disc image. The recompiled C that the port's `tools/regen.sh`
makes from it is derived from the game: build it for yourself, never publish it.

This project was developed with the assistance of AI.

## Install

1. `games/dnk/jfSW_ALIENRES/` on the SD card: the program `alienres` (built below), `danik_hybrid_launch.sh`, the
   jfSW set's `mh_message`, and your disc image, `Alien Resurrection (USA).cue` with its four `.bin` tracks.
2. `_Other/dnk-AlienResurrection.mgl` in `/media/fat/_Other/`. It loads the jfSW core with the set name
   `jfSW_ALIENRES`.
3. Memory cards and the quick save are kept in `games/dnk/jfSW_ALIENRES/saves/`.
4. 8BitDo Pro 2 in D-input mode: `config/inputs/jfSW_ALIENRES_input_2dc8_6006_v3.map` in
   `/media/fat/config/inputs/` gives it the layout below (Main_MiSTer's default mapping of that pad on the jfSW core
   drops several buttons). Other pads: define the buttons in the OSD as for the other jfSW games.

## Controls (the collection's house layout)

| Pad | In game |
| --- | --- |
| Left stick | walk and strafe |
| Right stick | turn and look |
| D-pad | the game's d-pad (turn, look, menus) |
| R, R2 | fire |
| L2 | action |
| B | use / open |
| A, L | crouch (A is also OK in menus) |
| Y | next weapon |
| X | next item (back in menus) |
| L3 | run on/off |
| R3 | center view |
| Select | map |
| Start | pause |
| L4 / R4 (or Start + L3 / Start + R3) | quick save / quick load |

The MiSTer menu's OK and Back buttons work in the game's menus. Rumble follows the game's own Vibration option and
the core's OSD Rumble line.

## Build (WSL)

```
git clone https://github.com/DiegoDeDios/AlienReRecomp ~/alienres/arr
# your disc in ~/alienres/arr/AlienResurrectionBinary/, psx_psyq_signatures in reference/, then: sh tools/regen.sh
build-tools/build_mister.sh recompiled     # -> ~/alienres/mister-recompiled/alienres
build-tools/test_gpu_fast.sh 100000        # the rasterizer against the reference: 0 differ
```

`build_mister.sh interpreted` builds without the recompiled code; it reads the game's code from the disc (slower).

## Files

- `mister/mister_main.c` the front end (picture, sound, pad, rumble, quick save, map, test hooks)
- `mister/gpu_fast.c` the rasterizer; `mister/gpu_thread.c` drawing on CPU 1
- `build-tools/` build, patch (four small changes to the port, applied by `patch_alienres_mister.py`), tests, the
  SS1 profiler (`ss1_sample.sh`)
- `games/dnk/jfSW_ALIENRES/danik_hybrid_launch.sh`, `_Other/dnk-AlienResurrection.mgl`

Test switches (in `games/dnk/jfSW_ALIENRES/alienres_env.sh`): `ALIENRES_ARGS="--skip-intro"`,
`ALIENRES_SHOT=600,1200` (frames to /tmp/ar_*.ppm), `ALIENRES_PRESS="300:start,600:cross"`, `ALIENRES_PADLOG=1`,
`ALIENRES_GPUCHECK=50` (compare every 50th primitive with the reference), `ALIENRES_GPUREF=1`, `ALIENRES_GPUTHREAD=0`,
`ALIENRES_FRAMESKIP=0` (draw every frame even when behind; the sound then crackles), `ALIENRES_SKIPLAG=100` (how far
behind, in percent of a frame, before a frame is skipped), `ALIENRES_GPULAG=2` (frames the drawing may trail the game).

When the drawing can't keep up, a game frame is left out now and then (never two in a row), so the game and its sound
stay at full speed. The game's log is in `logs/dnk/jfSW_ALIENRES/alienres.log`, saved every 20 seconds.

## Credits

AlienReRecomp by DiegoDeDios (MIT). The Hybrid Core Framework and the jfSW core by Danik. *Alien Resurrection* by
Argonaut Games, published by Fox Interactive; all game content belongs to its owners.

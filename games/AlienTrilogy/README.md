# Alien Trilogy on the MiSTer

The PlayStation's *Alien Trilogy* (USA, SLUS-00007) as a hybrid port for MiSTer: the game runs on the MiSTer's ARM
CPU and the jfSW hybrid core gives it 15 kHz video, sound, the controllers and rumble. It is built on
[Alien Trilogy Remastered](https://github.com/Atlantean98/Alien-Trilogy-Remastered) by Atlantean / NobleElite (MIT),
a C++ reconstruction of the game with a Windows host. This folder adds the MiSTer side: a small Linux stand-in for
the Win32/GDI calls the host uses, a front end for the
[Hybrid Core Framework](https://github.com/ItsDanik/Hybrid_MiSTer) (Danik), and a faster software rasterizer with
the same output as the port's own.

The screen is 320x240 in play and 640x480 while a menu is open: the port's menus are laid out for 480 lines or more,
and its 3D is drawn at half the screen's size, so play stays at 320x240 for speed (`AT_640=1` keeps 640x480).

No part of the game is included. You need your own disc image; the port's importer turns it into `GameData/`.

This project was developed with the assistance of AI.

## Build (WSL)

1. `build-tools/build_mister.sh`: clones the port, puts the Linux layer in place, patches the host files
   (`patch_linux.py`, every change behind `#ifndef _WIN32`) and cross-builds `alientrilogy` for the MiSTer.
2. Game data, once: in the port's folder, `python3 tools/import_pc_ps1.py --disc "Alien Trilogy (USA).cue"` and then
   `python3 tools/build_game_data.py`.

The installed program (`games/dnk/jfSW_ALIENTRI/alientrilogy` here) is built from the port's v0.9.8-beta (2026-12-16):
`AT_REPO=~/alientrilogy/Alien-Trilogy-Remastered-098 build-tools/build_mister.sh` with that tag checked out.
`patch_linux.py` also still applies to the older port. Split-screen (new in v0.9.8) has no second player on the MiSTer
yet: it lists no controllers here.

**Arena music from the PC disc.** The 1996 PC CD has four music tracks the PlayStation disc lacks (PC tracks 14-17,
which the PC game plays only on its ten network levels). `build-tools/pc_arena_music.py "ALIEN_TRILOGY_PC.ccd" GameData`
copies them from your own PC disc image (CloneCD) to `GameData/PS1/Music/track27.wav` .. `track30.wav`. The program then
plays them in Survival (Colony Hive, Foundry Lair, Derelict Lair; Queen's Revenge in any arena gets the fourth) and in
Extermination (one track per deck), and logs `mister: arena music trackNN.wav`. Without the files, or with
`AT_ARENA_MUSIC=0`, those modes keep the port's own music.

`build_pc.sh` builds a headless x86-64 version for tests (`AT_HEADLESS=1`, scripted keys and pad with `AT_KEYS` and
`AT_PAD`, screenshots with `AT_SHOTS`; `shots.sh` is an example).

## Install

1. `games/dnk/jfSW_ALIENTRI/` on the SD card: `alientrilogy`, `danik_hybrid_launch.sh`, the jfSW set's
   `mh_message`, and the port's `GameData/`, `languages/` and `textures/` folders.
2. `_Other/dnk-Alien Trilogy.mgl` in `/media/fat/_Other/`. It loads the jfSW core with the set name `jfSW_ALIENTRI`.
3. Settings and the quick save are kept in `games/dnk/jfSW_ALIENTRI/decompilation/user/`.
4. `build-tools/config/inputs/jfSW_ALIENTRI_input_2dc8_6006_v3.map` in `/media/fat/config/inputs/`: the 8BitDo Pro 2
   (D-input) on this set, the same map as Alien Resurrection's. Main_MiSTer's own default for that pad on the jfSW
   core sends the game no face buttons and no d-pad, so A, B and the d-pad did nothing in the menus without it.

## Controls (the collection's house layout)

| Pad | In game |
| --- | --- |
| D-pad | walk and turn |
| Right stick | look |
| R, R2 | fire |
| A, B | use / open (A is OK and B is back in menus) |
| L | reload |
| L2 | previous weapon |
| Y | next weapon |
| X | grenade |
| L3 | run |
| R3 | center view |
| L4 | quick save |
| R4 | quick load |
| Select | map |
| Start | pause |

Rumble follows the game's own (firing, hits), at the strength set in the core's OSD.

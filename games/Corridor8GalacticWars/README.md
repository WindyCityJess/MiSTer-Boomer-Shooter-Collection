# Corridor 8: Galactic Wars

The unfinished 1996 Corridor 8 prototype, ported here onto [`../jfbuild`](../../shared/jfbuild) as **jfcorr8** and run on the **jfSW core** as set `jfSW_CORR8`.

## Layout

| Path | What |
|---|---|
| `_Other/dnk-Corridor 8.mgl` | the menu entry |
| `games/dnk/jfSW_CORR8/` | the set folder: launcher, README |
| `jfcorr8/` | the port's source tree |
| `build-tools/c8/` | the porting layer (`c8port.c`, `sosemu.c` for the SOS sound library, `port_c8.py`) |
| `build-tools/patch_*.py` | crash, hitscan, pad, menu, music, quit, use, cheats, rumble, wide-screen and OSD resolution patches |
| `build-tools/replace_doom.py, replace_doom_fx.py, c8_audio.py, arttiles.py, make_title.py` | replace the prototype's Doom leftovers (Freedoom sounds, own art) and make the title |
| `build-tools/c8/c8design.c, patch_c8design.py, make_design_art.py, populate_maps.py, c8map.py` | the design packet's features: missions, characters, power-ups, pass cards, wall units, objectives, Camera Eye, status bar, map content |
| `build-tools/patch_c8quicksave.py, patch_c8sndbuf.py, patch_c8voxguard.py, patch_c8gore.py, patch_c8sectguard.py` | crash fixes of 2026-12-14/15 (quick save, sound buffers, voxel sprites, gore chunks, moves into no sector) |
| `build-tools/make_freedoom_menu.py, patch_c8menufd.py, patch_c8demo.py` | the menus in Freedoom's look: run `make_freedoom_menu.py <set folder> games/Freedoom/freedoom2.wad` after the other art scripts (it writes Freedoom's menu font into tiles000 132-167, the pointer, sliders and title bar into tiles015, and FREEDOOM-COPYING.txt); the menu code draws its big font from those tiles; the demos behind the title menu are `demo1.c8d` .. `demo9.c8d` in the set folder (they take turns), recorded with `C8_DEMO_RECORD=<file>` and `C8_START_SIDE/MISSION/MAP`; new recordings carry sync markers checked on playback |
| `build-tools/c8drive.py` | the test tour's virtual pad: presses on the menu screens the game logs (C8_TEST, or C8_MENULOG=1), then fires every weapon, or plays for a demo recording (`--play N`) |
| `build-tools/patch_c8rename.py` | the last build step: the source's Corridor 7 file names and texts become Corridor 8, the game reads CORR8.INI |
| `build-tools/patch_c8weapsets.py` | each side its own weapons: the alien set (`[ALIENWEAPON1-7]` in corr8.ini, written by `make_design_art.py`) for the Axis player and the Allied side's enemies |
| `build-tools/patch_c8exit.py` | the game leaves by itself when another core is loaded (2026-12-23): it reads the engine's quit event and takes its normal shutdown, which writes the control settings to `corr8.ini`. Before, it played on until the launcher killed it, and the run log never reached `logs/dnk/jfSW_CORR8/`. Measured on the SS1: gone 0.06 s after a SIGTERM, 0.8 s after the menu core's load command |
| `build-tools/publish_port.py` | after a build: refreshes `jfcorr8/src`, `CMakeLists.txt` and the script copy in `jfcorr8/build-tools` |
| `build-tools/shrink_sounds.py, patch_c8mvtrap.py` | smaller sound files; a debug-build trap for the mixer (`C8DEBUG=1 C8TREE=... q_c8full.sh`) |
| `build-tools/q_c8full.sh` | the full build |
| `docs/` (`ARTWORK_IDEAS.md`, `Corridor8_audio_assets.xlsx`) | art and audio planning |
| `data/, manual/` | the prototype's files and documents (only `data/Readme.txt` is in the repository) |

## State

Playing. Since 2026-12-14 the game has the features of Capstone's design packet (manual/Documents): three missions a side made of four maps each, three characters a side with their own health, fire power and speed, working power-ups, five pass cards, FIRST AID and AMMO BAY wall units, secondary objectives with a report after each map, the Camera Eye, colored light on the alien levels, and kills and score on the status bar (all three Allied missions tested on the SS1 with a scripted tour; C8_TEST in eduke32_env.sh). Since 2026-12-15: alien weapon names on the Axis side, R3 centers the view, a green card lock on les, smaller sound files, and the files and settings named after Corridor 8 instead of Corridor 7 (corr8*.c, CORR8.INI); later that day each side got its own weapons (the packet's alien weapons, drawn green, also carried by the aliens you fight on the Allied side), and ablev5 came back as map 2 of the second mission with the lifts its sunken start hall never had. On 2026-12-16 the enemy count survives a loaded game, the death screen says "Press Button to Continue", the magenta bars on ablev1 and testa are gone (see-through sign and railing pictures on solid walls), the demos behind the menu take turns and check that they play back in sync, and the test tour presses on the screens it sees. The original release's files in `data/` (not in the repository) are named CORR8* instead of CORR7*; `q_c8full.sh` reads either. Crashes fixed on the way: quick save before the save menu, sounds overrunning their buffers, recycled gore chunks drawn as voxels, moves into no sector, and an original bug that deleted random items and enemies of a new map. All Doom leftovers are replaced, the crash on hitscans outside the map is fixed, and MIDI music plays through the core's synthesizer (unverified). Feedback goes to this repository's Issues.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

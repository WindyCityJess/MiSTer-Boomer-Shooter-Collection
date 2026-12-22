# Gunman Chronicles

Rewolf Software's 2000 shooter, a Half-Life engine game. Its port is planned as a program on Pinedra Collection's
core, on the same Xash3D FWGS build as Half-Life, Opposing Force and Blue Shift (`games/HalfLife/pinedra`), so it
gets the same pad layout, rumble, quick save / load and OSD cheats.

**Status (2026-12-18): runs on the SS1 as "Gunman Chronicles (Pinedra)"** in `_Other` and Pinedra's launcher (with
its title picture): the menu, the opening ride with its level changes, and the levels with the HUD, at 60 frames a
second (`PINEDRA.md`: what was fixed, the measurements, what is open). Since 2026-12-22 the HUD at 640x480 is the
original's small casing (the large one from 641 wide on), and the heaviest maps run faster (city3a 44 -> 48 fps,
rust1 57 -> 59 fps: the world drawn in batches, the hybrid library's bridge thread off the game's CPU). Rewolf's own game code (`gunman.dll`,
`client.dll`) is Windows x86 code with no released source, so it cannot run on the MiSTer's ARM. Its place is taken
by the open reconstruction, hammermaps' [Gunman Chronicles SDK](https://github.com/hammermaps/halflife-updated-gunman)
(branch `gunman`, "Alpha 2", Valve's HL SDK license), built for ARM with FWGS's
[FreeVGUI](https://github.com/FWGS/freevgui) in the client instead of Valve's x86 `vgui.so`.

## Layout

| Path | What | On GitHub |
|---|---|---|
| `games/dnk/Xash3D/rewolf/` | what goes to the SD card beside the game data: the ARM libraries (`cl_dlls/client_armv7hf.so`, `dlls/gunman_armv7hf.so`), `gameinfo.txt`, `userconfig.cfg` | yes |
| `pinedra/build_gamelibs.sh` | builds `client_armv7hf.so` and `gunman_armv7hf.so` for ARM in WSL (`~/gunman-pinedra`) | yes |
| `pinedra/deploy_ss1.sh`, `install_on_ss1.sh`, `gc_test.sh` | copy to the SS1 and install the menu entry; one test run with screenshots and frame times | yes |
| `pinedra/patch_arm.py`, `pinedra/arm_toolchain.cmake` | the SDK's x86-only CMake parts replaced (x87 flags, Valve's VGUI, its SDL2) | yes |
| `build-tools/compare_archives.py` | each archive member against an installed copy, by CRC (how the archives below were compared) | yes |
| `manual/` | the manual, the strategy guide, the "How to Play" notes | yes |
| `data/rewolf/` | the game data: the installed retail game (with the demo levels and CD music) plus the 30 multiplayer maps | **no** |

## Where the data came from (2026-12-18)

The base is the MagiPack repack as installed in `C:\Users\Jess\Home\Games\GunmanChronicles` (Xash3D 0.99 build 4344,
widescreen): the retail CD's `rewolf` folder, the demo add-on's levels and the CD music as MP3s (`media/cdaudio.txt`,
which FWGS also reads). The source archives are kept in `_local/archives/GunmanChronicles` (not on GitHub), with
what each adds:

| Archive | Compared with the install |
|---|---|
| `Gunman_Chronicles_Win_ROM_USA.EN.zip` | the retail CD (BIN/CUE, 12 tracks): the master copy |
| `Gunman-Chronicles_Win_EN_Repack.zip` | the installer the install came from |
| `Gunman-Chronicles_Mod_Win_EN_GC-Demo-Addon.zip` | all 144 game files already in the install |
| `Gunman-Chronicles_Misc_Win_EN_CD-music.zip` | all 13 MP3s already in the install |
| `Gunman-Chronicles_Map_Win_EN_Multiplayer-Maps.zip` | 30 multiplayer maps, not in the install: added to `data/rewolf` |
| `Gunman_Chronicles_Steam_Version.1.zip` | the Steam mod (`pak0.pak`, Steam's menu backgrounds and detail textures): not used |
| `Gunman-Chronicles_Mod_Win_EN_Gunman-To-Steam-Patch.zip` | the CD game made a Steam mod; its MP3s are lower-bitrate copies |
| `Gunman-Chronicles_Demo_Win_EN.zip`, `_NoCD_`, `_Fix_` (skip intro, DPI) | the demo installer and Windows fixes |

Removed as exact duplicates: `GC-Demo-Addon(1).zip` (byte for byte the same file), the MagiPack zip and the loose
`Gunman Chronicles_Repack_Setup.exe` / `-1.bin` (the same installer as `Win_EN_Repack.zip`). The CD key file
moved out of `manual/` to the archive folder, so it stays off GitHub.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own
copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

# Rock'n Shaolin: Legend of the Seven Paladins 3D on the MiSTer: what it would take (2026-12-01)

Rock'n Shaolin (Accend Inc, Taiwan, 1994; also sold in Korea by SKC Soft Land) is the first commercial game
on Ken Silverman's Build engine, made on an early, unlicensed copy of it (map format 4, April to
September 1994). 3D Realms and Ken Silverman say it was never meant to ship; a sealed retail box turned up
in 2008, and the files here are a release. Only the MS-DOS demo is on JonoF's site (l7pdemo.zip, 3.5 MB).
No source code of the game or of its engine build was ever released.

## What the folder holds

The DOS game, as it shipped. The data files are Build files under other names:

| File | What it is |
|---|---|
| `75.EXE` (23 KB) | the launcher |
| `LAART000.DAT` (381 KB), `LTART000.DAT` (333 KB) | not art: DOS executables (MZ header), the game and its engine, hidden as data files; the launcher runs them |
| `L0ART000.DAT`, `L1ART000.DAT`, `LCART000.DAT`, `LFART000.DAT`, `LGART000.DAT`, `LMART000.DAT`, `LVART000.DAT` | the tiles (Build ART, version 1 header) |
| `PALETTE.DAT`, `TABLES.DAT` | Build's palette and lookup tables |
| `SETUP.EXE`, `SETUP.DAT`, `SETUP_SKIPINTRO.DAT`, `CHKMEM.EXE`, `DOS4GW.EXE` | the DOS setup and extender |
| `config.conf` | a DOSBox configuration (the game runs in DOSBox on the PC) |

The maps, sounds, music and movies are inside the ART-named files or the executables' group data; the Java
reimplementation (below) reads them from the same files.

## Ways to run it on the MiSTer

1. **The DOS game in an emulator.** The ao486 core is the straightforward way for a DOS game, but a 1994
   Build game at 320x200 wants a fast 486 or a Pentium; ao486 is a slow 486. Playable at best in the
   smallest window. Not a hybrid port.
2. **A C port on jfbuild, hosted by the jfSW core** (what Witchaven, TekWar, Corridor 8 and Skilander are
   here). There is no C source port to start from. The one reimplementation is BuildGDX's, in Java
   (atsb/NuBuildGDX, GPL-3.0, the maintained fork of m210's BuildGDX): package `src/ru/m210projects/LSP`,
   73 files, 616 KB of Java, written by m210 from the DOS binary. The big files are `Weapons.java` (54 KB),
   `Sprites.java` (29 KB), `Sectors.java` (25 KB), `View.java`, `Main.java`, the player, the menus, the
   loaders (`LSPGroup`, `SafeLoader`, `MovieFile`, `PCXFile`, `VOC`, `SECTORV4`, `WALLV4`). A port is a
   translation of that package to C against jfbuild's API, the way Skilander's host was written against
   the decompile. jfbuild already loads map format 4 (`loadboardv4` in `jfbuild/src/engine.c`), which
   removes the one engine-side risk. Sound: the game's VOC effects and its music through the collection's
   usual jfaudiolib path. Estimate: a week of work for a first playable build, then the usual pad, OSD,
   cheats and pacing work of the other jfSW ports.
3. **A reverse engineering of the DOS binary** (Ghidra on `LAART000.DAT`): no symbols, Watcom 32-bit,
   1994 Build: slower than translating the Java, which is that reverse engineering already done.

Option 2 is the one worth doing. It is a port project of its own, not a build-and-install.

## Before starting

- Decide the set name (`jfSW_SHAOLIN`) and the menu title ("Rock'n Shaolin").
- An unofficial English translation of the game's data exists (fgsfds/Legend-of-the-Seven-Paladins-3D on
  GitHub); the Taiwanese release's text is Chinese. Whether to ship the port with the translation's files
  is a question of the translation's terms.
- The GPL-3.0 of NuBuildGDX is compatible with jfbuild's BUILD licence the same way the other ports here
  are handled (the game code under the GPL, the engine under its own licence; see `ATTRIBUTION.md`).

Developed with the assistance of AI.

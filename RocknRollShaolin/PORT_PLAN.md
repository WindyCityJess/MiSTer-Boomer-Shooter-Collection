# Rock'n Shaolin: Legend of the Seven Paladins 3D on the MiSTer: what it would take (2026-12-01)

Rock'n Shaolin (Accend Inc, Taiwan, 1994; the Korean edition by TWIM and SKC is "Euijeok: Im Kkeokjeong") is
the first commercial game on Ken Silverman's Build engine, made on an early, unlicensed copy of it (map
format 4, April to September 1994). 3D Realms and Ken Silverman say it was never meant to ship; a sealed
retail box turned up in 2008, and the files here are a release. Only the MS-DOS demo is on JonoF's site
(l7pdemo.zip, 3.5 MB). No source code of the game or of its engine build was ever released; the original
C and assembly are lost.

## What the folder holds

The English release: every data file here is byte for byte the file in fgsfds's unofficial English
translation (version 1.1, 25 September 2019, GitHub fgsfds/Legend-of-the-Seven-Paladins-3D, translation
and graphics by fgsfds, additional translation by tenyuhuang), without its DOSBox. So the translation
question is settled: a port reads these files as they are, and the collection ships no game data anyway.

| File | What it is (ModdingWiki, "Legend of Seven Paladins 3D") |
|---|---|
| `75.EXE` (23 KB) | the launcher |
| `LAART000.DAT` (381 KB), `LTART000.DAT` (333 KB) | not art: DOS executables (MZ header), the game and its engine, hidden as data files; the launcher runs them |
| `L0ART000.DAT` (4.6 MB), `L1ART000.DAT` (5.3 MB) | the tiles (Build ART): level textures and sprites |
| `LCART000.DAT`, `LFART000.DAT`, `LGART000.DAT` | FLIC animations (the intro and cutscenes) |
| `LMART000.DAT` (36 files), `LVART000.DAT` (135 files) | the archives: maps, VOC sounds, MIDI music, PCX pictures, palettes |
| `PALETTE.DAT`, `TABLES.DAT` | Build's palette and lookup tables |
| `SETUP.EXE`, `SETUP.DAT`, `SETUP_SKIPINTRO.DAT`, `CHKMEM.EXE`, `DOS4GW.EXE` | the DOS setup and extender |
| `config.conf` | a DOSBox configuration (the game runs in DOSBox on the PC) |

The archive format (ModdingWiki, "Legend of Seven Paladins 3D Archive Format") is a bare offset table:
a list of UINT32LE offsets, one per file, ending with an entry equal to the archive's size; a file's
size is the next offset minus its own. No names, no compression. The type of each file is its first
byte: 0x00 or 0x1F a 6-bit VGA palette, 0x04 a Build map (version 4), 0x0A PCX, 0x43 VOC, 0x4D MIDI.
Extractors exist: S&F Prod's LOTSPE (DOS, source included, sfprod.shikadi.net) and parlortricks's lotspe
and lotspp (Fennel on Lua, Codeberg). The port needs none of them: reading the table is a dozen lines.

## Ways to run it on the MiSTer

1. **The DOS game in an emulator.** The ao486 core is the straightforward way for a DOS game, but a 1994
   Build game at 320x200 wants a fast 486 or a Pentium; ao486 is a slow 486. Playable at best in the
   smallest window. Not a hybrid port.
2. **A C port on jfbuild, hosted by the jfSW core** (what Witchaven, TekWar, Corridor 8 and Skilander are
   here). There is no C source port to start from. The one reimplementation is BuildGDX's, in Java,
   written by m210 from the DOS binary: package `src/ru/m210projects/LSP`, 73 files, 616 KB of Java,
   GPL-3.0. It is in m210's BuildGDX and in the fork atsb/NuBuildGDX (archived, last push January 2025),
   which is the copy to read because it is a plain Git tree. The big files are `Weapons.java` (54 KB),
   `Sprites.java` (29 KB), `Sectors.java` (25 KB), `View.java`, `Main.java`, the player, the menus, the
   loaders (`LSPGroup`, `SafeLoader`, `MovieFile`, `PCXFile`, `VOC`, `SECTORV4`, `WALLV4`). A port is a
   translation of that package to C against jfbuild's API, the way Skilander's host was written against
   the decompile. jfbuild already loads map format 4 (`loadboardv4` in `jfbuild/src/engine.c`), which
   removes the one engine-side risk. Sound: the game's VOC effects and its music through the collection's
   usual jfaudiolib path; the FLIC cutscenes through a small FLI decoder (BuildGDX's `MovieFile`).
   Estimate: a week of work for a first playable build, then the usual pad, OSD, cheats and pacing work
   of the other jfSW ports.
3. **A reverse engineering of the DOS binary** (Ghidra on `LAART000.DAT`): no symbols, Watcom 32-bit,
   1994 Build: slower than translating the Java, which is that reverse engineering already done.

Option 2 is the one worth doing. It is a port project of its own, not a build-and-install.

## Status (2026-12-02)

Done as option 2. `build-tools/src` is the game in C (fourteen files), `build-tools/q_shaolin.sh` builds it in WSL
for the MiSTer (ARM) and as an x86 test build that captures frames headless (`LSP_CAPTURE_FRAME`,
`LSP_CAPTURE_PATH`). The set is `games/dnk/jfSW_SHAOLIN` (the menu entry `_Other/dnk-Rock'n Shaolin.mgl`). On
the SS1 the intro, the hub map and the levels draw through the jfSW core; sound effects play through the core
and the MIDI songs through its synthesizer. Open: play with the pad (the sticks and the J1 actions are wired
as the other jfSW ports), a loader logo, the menu font of the Java port (its own extra tiles, not the game's),
the help pictures of the archive, the intro's full animation, a frame-rate measurement.

## Before starting

- Decide the set name (`jfSW_SHAOLIN`) and the menu title ("Rock'n Shaolin").
- The GPL-3.0 of BuildGDX is compatible with jfbuild's BUILD licence the same way the other ports here
  are handled (the game code under the GPL, the engine under its own licence; see `ATTRIBUTION.md`).
- The game's cheats (from the translation's readme): hold Num Lock and type KUO for invincibility and all
  weapons; tilde with right Alt, right Ctrl and A warps to the next level. These become OSD cheats.

Developed with the assistance of AI.

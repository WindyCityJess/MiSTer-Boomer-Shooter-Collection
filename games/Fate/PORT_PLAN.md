# Fate (1996 demo) on the MiSTer: what it would take (2026-12-01)

Started 2026-12-01 and running on the SS1 on 2026-12-02: see `STATUS.md` for what is ported.

Fate is DogBone Software's unreleased Build engine game; the folder holds the October 18, 1996 preview
(`FATE.EXE`, 741,347 bytes), its four maps (START, POWER, POWER2, BASMENT) and its data, plus `src/`, the
Fate-RE project: a byte-identical reconstruction of that executable (Watcom 10.5 C under DOSBox for the
matched C routines, NASM for the rest, packed into the same LE image, verified by SHA-256 in CI). The Doom
total conversion `FATEDOOM.ipk3` is a different game on GZDoom and is not a port target.

## What the demo is made of

| Part | Format | Port cost |
|---|---|---|
| Maps | Build map version 7 (all four) | none: jfbuild's native format |
| Tiles | `TILES000.ART` to `TILES011.ART`, ART version 1, 17 MB | none |
| `PALETTE.DAT`, `TABLES.DAT` | standard Build | none |
| `SOUNDS` (2.8 MB) | the game's own sound archive; its header is not a known group format, the loader is `src/fate/load_sound_archive.asm` | a day: read the loader, write the C |
| Music | CD audio in the demo (`initialize_cd_audio`, `play_cd_track`, `next_cd_track`: the game plays the disc's tracks); the soundtrack is in `Music/` as six MP3s (Title: Captain O'Kane; Town 1: The Clergy's Lamentation; Dungeon 1, 2, 3; Town 2: Good Morning To Your Nightcap and Behind the Haystack). The HMI SOS driver files and `TEST.HMI` serve the setup utility only | the port plays the MP3s where the demo asks for CD tracks, the way the Blood and Powerslave sets play their music packs; tracks 5 and 6 arrived as AAC in MP4 containers with `.mp3` names and were re-encoded to MP3 on 2026-12-01 (the originals kept as `.m4a`) |
| `TEXT.DAT` | fixed-width message strings | none |
| `VIDEO.DAT`, `CONFIG.DAT`, `SETUP.INI`, `HMISET.CFG` | DOS video and sound setup | replaced by the OSD and config files |

## What Fate-RE gives a port

The reconstruction splits the 414 KB of code into four folders, every routine named from its behavior:

| Folder | x86 code | Files | Role in a port |
|---|---|---|---|
| `engine/` | 109 KB | 126 asm, 34 C | Ken Silverman's 1996 Build: dropped, jfbuild takes its place |
| `runtime/` | 82 KB | 240 asm | Watcom C runtime, DOS4GW, HMI audio, VESA: dropped, SDL and jfaudiolib take its place |
| `network/` | small | 3 asm, 12 C | IPX and serial play: dropped |
| `fate/` | 185 KB | 344 asm, 44 C | the game: this is what gets translated |

So the port is a translation of the `fate/` folder to C against jfbuild's API: actors (`actor_movement`,
the twelve `actor_profile_*_mode_*` behaviors, `actor_projectile`), the player (`player_motion`,
`player_projectile`, `melee_trigger`, `weapon_animation`), crushers and sector effects (`crush_*`,
`sector_activation`, `sector_panning`, `teleport_*`, `level_script_board_5/7`), sprite sequences
(`start_sequence`, `advance_sequences`, `init_object_sequences`), the menus, save and load, the status
panel and inventory, the intro (`draw_animated_intro`), palette fades and the ripple texture. The
`docs/GAMEPLAY.md` constants (120 Hz timer, 40 Hz movement clock, clipmove radii, eye heights, the START
door and barrel sequences) are the test oracle: the port must reproduce them.

It is the same kind of job as Skilander's host, written against a decompile, with two advantages: every
routine already has a name and a known data layout, and 44 of them are already C. The disadvantage is
that 344 routines are still Watcom-compiled x86 to be read and rewritten, not Java to be transliterated as
with Rock'n Shaolin. Estimate: two weeks to a first playable build of the four demo maps on the jfSW core
as `jfSW_FATE`, then the usual pad, OSD, cheats (the demo's F8 god mode) and pacing work. The game data is
small (22 MB plus the 60 MB soundtrack), fits the MiSTer easily, and runs at 320x200 like the other 1996 Build games here.

## Before starting

- Decide the set name (`jfSW_FATE`) and the menu title ("Fate").
- Licensing: Fate-RE carries `BUILDLIC.TXT` and `GPL-2.0.TXT`; the translated game code would be released
  under the GPL like the other game hosts here, the engine under the BUILD licence (see `ATTRIBUTION.md`).
- The demo disables New Game saves ("UNTIL LOAD AND SAVE GAME ARE ENABLED"); the port can enable them
  since the routines exist.

Developed with the assistance of AI.

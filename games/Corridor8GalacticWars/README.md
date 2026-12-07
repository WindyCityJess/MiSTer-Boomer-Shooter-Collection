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
| `build-tools/replace_doom.py, c8_audio.py, arttiles.py, make_title.py` | replace the prototype's Doom leftovers (Freedoom sounds, own art) and make the title |
| `build-tools/q_c8full.sh` | the full build |
| `ARTWORK_IDEAS.md, Corridor8_audio_assets.xlsx` | art and audio planning |
| `data/, manual/` | the prototype's files and documents (only `data/Readme.txt` is in the repository) |

## State

Playing. All Doom leftovers are replaced, the crash on hitscans outside the map is fixed, and MIDI music plays through the core's synthesizer (unverified). Feedback goes to this repository's Issues.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

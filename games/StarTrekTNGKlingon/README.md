# Star Trek: The Next Generation - Klingon Honor Guard

MicroProse's 1998 shooter, built on an early version of the Unreal engine (maps are `.unr`, music is `.umx`).

**Status (2026-12-23): no port yet.** The folder holds the game data, unpacked and checked, ready for a port to
start from. `data/khg/` is the game as the installer lays it out, with the 1.1 patch, the Life Support patches and
the UMX Project's music applied (`build-tools/apply_patches.sh`). Not started yet on any machine. Its `Khg.ini`
(from the Life Support patches) still says `UseCDMusic=True` / `UseDigitalMusic=False`: the `.umx` music will
likely need those switched.

## Layout

| Path | What | On GitHub |
|---|---|---|
| `build-tools/extract_archives.py` | unpacks the downloaded zips into `data/`, checks every file against the zip's CRC32, removes each zip that checked out | yes |
| `build-tools/unpack_nested.py` | second pass: the nested `.7z` files compared and unpacked, the discs' data tracks unpacked to `files/` (its own ISO 9660 / Joliet reader, straight from the BIN) | yes |
| `build-tools/unpack_cab.sh` | third pass, in WSL with `unshield`: the install disc's InstallShield cabinet `data1.cab` unpacked to `data/khg` | yes |
| `build-tools/unpack_patch11.sh` | in WSL with `cabextract` and `unshield`: the 1.1 patch unpacked without running it (a Microsoft cabinet after the program, an InstallShield setup inside) to `data/patches/v1.1/setup` and `files` (39 files) | yes |
| `build-tools/apply_patches.sh` | in WSL: the 1.1 files, then the Life Support files, into `data/khg/System`; the UMX maps over `Maps/`, the UMX music into `Music/` | yes |
| `data/khg/` | the game, patched: `System/` (55: `Khg.exe` 1.1, the 1.0 `Klingons.exe`, the engine DLLs, `.u` / `.int` / `.ini`, dgVoodoo's `DDraw.dll` / `Glide2x.dll`, `UnrealEd.exe`), `Maps/` (41 `.unr`, 28 of them the UMX Project's), `Music/` (14 `.umx`), `Textures/` (33 `.utx`), `Sounds/` (2 `.uax`), `Editor/` (18 Windows controls UnrealEd installs) | **no** |
| `manual/CheatCodes.txt` | the console cheat codes | yes |
| `data/cd1/` | the Install Disc (US): BIN/CUE, the master copy, and `files/` (349 files: the installer with `data1.cab`, `intro.avi`, DirectX, Glide, `Readme.txt`) | **no** |
| `data/cd2/` | the Game Disc (US): BIN/CUE with 1 data track and 7 audio tracks (the CD music), and `files/Avi/` (35 briefing and cutscene videos) | **no** |
| `data/music/` | the UMX Project: the CD music as 14 `.umx` files (`Music/`) and the 28 maps changed to play them (`Maps/`), so the game has music without the disc | **no** |
| `data/patches/v1.1/` | the official 1.1 patch (`khg_v11.exe`) | **no** |
| `data/patches/life-support/` | the "Life Support" patches for current Windows: `Khg.exe`, `WinDrv.dll`, dgVoodoo's `DDraw.dll` / `Glide2x.dll`, the two `.ini` files | **no** |
| `data/indeo/` | the Indeo 5 video codec installer (the videos are Indeo `.avi`) | **no** |

## Where the data came from (2026-12-23)

Seven downloads of 2026-12-18, all named `Star-Trek-The-Next-Generation-Klingon-Honor-Guard_...`. The disk had no
room for the zips and their contents, so each zip was removed once every file from it had been read back from
disk and matched the zip's size and CRC32 (Jess's decision; no copy of the zips is kept).

| Download | Went to |
|---|---|
| `Win_EN_CD1-US-Edition.zip` | `data/cd1` |
| `Win_EN_CD2-US-Edition.zip` | `data/cd2` |
| `Misc_Win_EN_UMX-Project-Music-without-CD.zip` | `data/music` |
| `Patch_Win_EN_Patch-v11.zip` | `data/patches/v1.1` |
| `Patch_Win_EN_Life-Support-Patches.zip` | `data/patches/life-support` |
| `Misc_Win_EN_Indeo-Video-Codec.zip` | `data/indeo` |
| `Misc_Win_EN_Cheat-Codes.txt` | `manual/CheatCodes.txt` |

Removed as exact duplicates (SHA-256 of every file):

- `UMX_Project.7z` and `khg_music.7z` in the music zip held the same 42 files: one copy kept.
- `indeo.7z` in the codec zip held the same 21 files as the loose installer beside it.
- `Thumbs.db` in the codec zip (a Windows thumbnail cache) was not unpacked.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own
copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

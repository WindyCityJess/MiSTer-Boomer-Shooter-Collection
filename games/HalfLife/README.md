# Half-Life

Half-Life, Opposing Force and Blue Shift run on ItsDanik's **Xash3D** hybrid core. Its engine is forked here
(2026-12-08) for one reason so far: the main menus were too slow for the 480i menu's frame every field on the
SS1. The core (RTL), the games' libraries and the launcher stay Danik's.

## Layout

| Path | What |
|---|---|
| `_Other/dnk/dnk-Xash3D_20261028.rbf` | the core (the .rbf is not in the repository) |
| `_Other/*.mgl` | the menu entries (`dnk-Half-Life.mgl`, `dnk-HL *.mgl`) |
| `games/dnk/Xash3D/` | the set folder as Danik's release puts it on the SD card (only the scripts, lists and readmes go into the repository) |
| `xash3d/` | the fork: Danik's [Xash3D_MiSTer](https://github.com/ItsDanik/Xash3D_MiSTer) tree with the engine's own sources in `xash3d/xash3d/` (not its `3rdparty/`, nor the `hybrid/` and `hlsdk/` submodules: `xash3d/xash3d/SUBMODULES.txt`, [ATTRIBUTION.md](../../ATTRIBUTION.md)); our change is also `xash3d/xash3d-menu-caches.patch` against Danik's engine 459b6407 |
| `xash3d/tools/wsl_build.sh` | `build.sh` without the Docker container: `tools/wsl_build.sh mister engine` (GCC 14 of `~/ionfury/bin`, glibc 2.27) |
| `build-tools/` | the PC measurements: `xash_menu.sh` (a menu against fakecore, plain or under callgrind with Cortex-A9-like caches), `prof.py` (the game's PC samples, `MISTER_HYBRID_PROFILE`), `cgcalls.py`, `pgo_train.sh` (the profile-guided build's training under qemu-arm) |

Rebuilding: `git clone --recursive https://github.com/ItsDanik/Xash3D_MiSTer ~/xash3d-mister`, copy
`xash3d/xash3d/ref/soft/*` and `xash3d/tools/wsl_build.sh` over (or `git -C xash3d apply` the patch), run
`build-tools/pgo_train.sh` on a `PGO=generate` build, copy `/tmp/xash3d-pgo` to `build/pgo`, then
`tools/wsl_build.sh mister engine` (it takes `build/pgo` when it is there) and strip the binary. Danik's own counts
came from his MiSTer and are not public. Danik's release was downloaded 2026-12-06 from
[dnk_Distribution_MiSTer](https://github.com/ItsDanik/dnk_Distribution_MiSTer) at commit 05d7030; the game data comes
from your own copy.

## The menus' speed (2026-12-08)

Measured on the SS1 (frames late of 300, `MISTER_HYBRID_PACE`): Half-Life's main menu ~90, with the quit question
over it ~225; Blue Shift's ~55; Opposing Force's 0. Not a cap: the late frames were handed over 8.7 to 9.3 ms into
a field (a cap shows 0.0), `fps_max` plays no part (`Host_Autosleep()` returns at once while the hybrid library
paces, `MiSTer_Paced()`), and the 640x480 menu takes a frame at every field at 480i (`MH_SetFieldRate`).

The cause is Steam's 25th anniversary data. `valve/liblist.gam` has `hd_background "1"`, so the menu draws
`resource/HD_BackgroundLayout.txt`: 105 pictures of 256x256 (a 3840x1600 layout, 13.7 MB as the renderer keeps them)
shrunk to 0.3 every frame, each screen row reading its own 512-byte row of a picture; and `animated_title "1"`
adds the moving logo and its blurred glows (about 190,000 pixels blended a frame through the 1.5 MB `alphamap`).
Blue Shift draws its twelve 800x600 pictures and the same kind of text. Opposing Force's data was not looked at.

What changed (`ref/soft/r_draw.c`, `r_image.c`, `r_local.h`; every change under `MISTER_HYBRID`):

- **The stretched pictures' cache**: a picture drawn the same way again (the same upload, place, part and screen
  size) whose pixels do not depend on what is under it (opaque, or an alpha channel that is full everywhere) is kept
  as the rows it drew and copied the next time. The whole background then is 600 KB read straight through instead
  of 2.8 MB from 105 pictures. Dropped all at once past 4 MB or 512 pictures.
- **The blended pictures' cache**: a picture drawn over what is under it (alpha, colour, additive: the text, the
  buttons, a still logo) that is drawn twice at the same place keeps what was under it and what it left; drawn again
  over the same pixels (compared row by row) it is copied. A draw that moved since the last one is drawn as before
  without keeping anything (the animated title moves nearly every frame). Past 8 MB everything is dropped.
- **The question's darkening** (`Draw_Fill`, alpha 2 over all 307,200 pixels): two pixels a 32-bit load and store.
- `MISTER_STRETCH_CACHE=0` turns both caches off, `1` keeps only the first (for an A/B on the SS1);
  `MISTER_STRETCH_CHECK=1` draws every copied picture the old way as well and logs the pixels that differ;
  `MISTER_STRETCH_STATS=1` logs the pixels copied and drawn every 20,000 draws.

Checked: 0 pixels different over every cached draw with `MISTER_STRETCH_CHECK=1` (Half-Life and Blue Shift, the menu
and the question, the PC build and the ARM build under qemu-arm, hundreds of thousands of draws); the fill's word
loop against the old one on 300,000 random rows (x86 and ARM). The PC's counts before and after are in
`tools/MiSTer_Tools/tools/perf/PERF.md` (2026-12-08). What is left, by those counts: the animated title's glows
(blended every frame while they move), the question's fill, and the conversion of the 640x480 frame for the core.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

# Electric Highways

Electric Highways (a free EDuke32 game) on the MiSTer, running on the **EDuke32 hybrid core** (set `EDuke32_EHIGHWAYS`). The engine is the shared EDuke32 build in [`../EDuke32`](../../shared/EDuke32); this folder holds only what makes it this game.

## Layout

| Path | What |
|---|---|
| `_Other/(menu entry from gen_launchers.py)` | the MiSTer menu entry (loads the EDuke32 core with set `EDuke32_EHIGHWAYS`) |
| `games/dnk/EDuke32_EHIGHWAYS/` | the set folder as it goes to `/media/fat/games/dnk/EDuke32_EHIGHWAYS/`: launcher, switches (`eduke32_env.sh`), grpinfo/def files, README |
| `build-tools/` | `patch_ehperf.py` (the speed fixes), `eh_lightpath.py` (traces the road lights through the map), `patch_con.py`, `patch_ehighways.py`, `patch_ehmenu.py`, `patch_ehmenua.py`, `patch_ehoptions.py` (the menu's OPTIONS item), `pack_art.py`, the logo source, `NOTES.txt` |
| `settings.cfg` | the EDuke32 settings the set ships with |
| `data/` | the game's own files (not in the repository) |

## State

Playing, but slow: 7.7 fps stock, 32 fps after `patch_ehperf.py` (it stops the whole-map texture walk that ran once per level). The main menu (150-185 frames late of 300 on the SS1) is not a cap: it draws its box over tile 3280, translucent over the whole screen, so the moving city is rendered behind it every frame, and the game thread carries the full-screen translucent overlay and the level's own logic (PERF.md, 2026-12-08). `shared/EDuke32/build-tools/patch_transcols.py` makes the overlay's column loop cheaper; installed 2026-12-09 with `patch_smostidx.py` (engine 5bda673e): 151 -> 127 late of 300 at the main menu. `patch_ehperf.py` also removes a road light (LIGHT_SPRITE) once it is past the end of the map, instead of the engine walking all 2,503 sectors for it every tic (installed 2026-12-09: 191 / 176 -> 146 / 113 late of 300 at the level start).

Since 2026-12-16 the game's menu (at the title and in play) has an OPTIONS item between INVERT AIM and EDUKE32 CREDITS (`patch_ehoptions.py`, run after `patch_ehmenu.py` and `patch_ehmenua.py`). The game keeps Esc for its own menu, so EDuke32's settings were out of reach. OPTIONS opens EDuke32's Options page: Display Setup (with view bob, weapon sway, screen shake and flashes), sound, controls. Start (Esc) backs out of that page to the game's menu. The six items are 24 lines apart; the d-pad steps through all six. This game's art has no tiles for EDuke32's menu fonts, so the patch puts the game's own font, narrowed to three quarters of its width so long labels clear their values, into them (art files `mister/art/ehmenu_*.art` listed in `mister/ehighways_mister.def`, written by `pack_art.py`, which runs `patch_ehoptions.py` again itself), draws the game's dark box under EDuke32's pages, and puts the player's mode back when the pages close (the game opens EDuke32's menus with the menu mode alone, and EDuke32 will not close a menu then). Seen on the SS1 on 2026-12-16: OPTIONS opens the Options page, Display Setup shows View bob, Weapon sway, Screen shake and Screen flashes, and Start returns to the game's menu.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

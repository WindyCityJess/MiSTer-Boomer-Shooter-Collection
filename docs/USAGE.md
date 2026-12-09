# Using and building the ports

## Put a set on a MiSTer

1. Install the engine's core and Danik's launcher as his README says (update_all with
   `downloader_danik_hybrid_ports.ini`, run **danik_hybrid_ports** once from the Scripts menu).
2. Copy the game folder's `games/dnk/<Core>_<ID>/` to `/media/fat/games/dnk/<Core>_<ID>/` and its
   `_Other/dnk-<Title>.mgl` to `/media/fat/_Other/`. Make the launcher and the program executable.
3. Put the game's data in the set folder as the set's `README.txt` or `MISTER_README.txt` says. A USB drive works
   too: `/media/usb0/games/dnk/<Core>_<ID>/` (programs stay on the SD card; USB is mounted noexec).
4. Build the program (`shared/EDuke32`, `fury`, `jftekwar`, `rott`, `opendune`, `cannonball`, `games/Turok`...) into the set
   folder, or take the one in the set folder here: the repository stores each set's program as the SS1 runs it
   (since 2026-12-07). The build scripts are in each `build-tools/` or `tools/`.
5. Add the game to the launcher's lists: a line in `games/dnk/<Core>/games.txt` and in
   `Scripts/.danik_hybrid_ports/catalogue.txt`. update_all rewrites both files when the official ports
   update, so the lines have to be re-added afterwards.
6. Load the entry from the Other menu. The game's log is `/media/fat/logs/dnk/<set>/<game>.log`.

For a core built here (Turok, SurrealEngine) the `.rbf` goes to `/media/fat/_Other/` and the set folder is
named after the core (`games/dnk/Turok`); `games/Turok/tools/install_core_ss1.sh` does all of it for the SS1.

## Switches

Each set's `eduke32_env.sh` (sourced by every launcher, whatever the engine) holds the environment the hybrid
library and the engines read:

| Variable | Effect |
|---|---|
| `MISTER_HYBRID_NOINTRO=1` | skip the startup videos and logos (off for WWII GI by choice) |
| `MISTER_HYBRID_PACE=1` | every 300 frames a pacing line in the log: frames on time, in the next field, late |
| `MISTER_HYBRID_RENDERTHREAD=1` | EDuke32: draw the 3D view on the second CPU |
| `MISTER_HYBRID_CONPROFILE=1` | EDuke32: time the CON script events (where a slow game spends its tic) |
| `MISTER_HYBRID_RUMBLELOG=1`, `MISTER_PAD_LOG=1` | log rumble and pad events |
| `MISTER_HYBRID_ARTPRELOAD=0` | EDuke32: read ART tiles from the GRP on demand (deflated GRPs are preloaded anyway) |
| `SDL_MISTER_VSYNC=1`, `SDL_MISTER_DIRECT=1` | the hybrid SDL: wait for the field; draw straight into the core's frame (needs a window of the mode's size) |
| `TUROK_SOFT_STATS=1`, `TUROK_FPS`, `TUROK_MISTER_MODE`, `TUROK_SOFT_BLUR=1` | Turok: the rasterizer's statistics line, a frame cap, the video mode, the PC port's menu blur (off by default) |
| `SURREAL_MISTER_MODE`, `SURREAL_ARGS` | Unreal Tournament: the video mode, extra engine arguments |

## OSD

- **Defaults** are set through the OSD config files, never pinned in code: `tools/MiSTer_Tools/tools/ss1_osd/apply_defaults_v2.py`
  writes Full Screen, HQ2x, 640x200 (or the nearest the core has), 50% stick sensitivity and the EDuke32 games'
  view options into every set's `.CFG`. `dnk_osd_autosave.py` then saves every change made in the OSD without
  "Save settings".
- **Cheats page**: every core has one, fixed in its bitstream. What each entry does per game is in
  `tools/MiSTer_Tools/tools/mappings/Cheats_Mapping.xlsx`. The labels cannot be changed without a Quartus build of the
  core, hence "No Clipping" flying in Rise of the Triad and Need for Speed's labels on OutRun. The proposed
  CONF_STR lines for a core build are in `games/Corridor7AlienInvasion/build-tools/ECWolf.sv.cheats`.
- **Rumble** (2026-12-02): every core built here has the line *Rumble* after *FPS Counter*: 100%, 125%, 150%,
  200%, Off, 25%, 50%, 75%. The same status bits (109:107) in every core, and the hybrid library scales every
  rumble call by it (`shared/Hybrid_MiSTer/hps/mister_triggers.c`, `MH_RumbleStrength()`), so a game needs no code;
  EDuke32's and Crispy Doom's own Rumble lines went. The games that rumble: the EDuke32 games, Doom, Heretic,
  Hexen, Strife, TekWar, Witchaven, Witchaven II, Corridor 8, Corridor 7, and since later the same day Fate,
  Rock'n Shaolin, Skilander (the take-off of a jump, a crash), Rise of the Triad in both builds
  (`games/RiseoftheTriad/build-tools/patch_rottrumble.py`), Turok (`games/Turok/mister/patch_turok_rumble.py`, the service in
  `mister/gfx_mister.cpp`) and Shadow Warrior (`games/ShadowWarrior/build-tools/patch_swrumble.py` with TekWar's
  `patch_rumble.py`, built by `build_sw.sh` in WSL with the static Ogg Vorbis libraries `tools/vorbis.sh` puts in
  the prefix): a light burst when the player's weapon goes off, heavier for the
  heavier weapons, a heavy one when the player is hurt, harder for a bigger hit. Wolfenstein 3D, Dune II and UT
  do not rumble. Danik's ReNFS and TheForceEngine cores keep their own lines (OutRun, Dark Forces). The ECWolf
  core's line is `games/Wolf3D/build-tools/ecwolf_core_osd.patch` on Danik's `ecwolf_MiSTer` (with the Dune II cheats).
- Blood's cheats on the OSD (2026-12-02): Danik's `NBloodD` core rebuilt here with Blood's other cheats on its Cheats
  page (`games/Blood/build-tools/nblood_core_cheats.patch` on `NBlood_MiSTer/core/NBlood.sv`): Infinite Ammo, Invisibility,
  Jump Boots, Invulnerability and Guns Akimbo + Weapons kept on while their line is on (a power-up given again when it
  runs out), and a Give line (Medkit, 200% Health, Health + Suit, 200% Armor, All Armor) given once when picked, next
  to Danik's God Mode, No Clipping, Show Full Map, Give Everything / Weapons / Keys and Next Level. The three programs
  are built by `games/Blood/build-tools/build_nblood.sh` in WSL after `patch_nblood_mister.py` (the game code of the cheats,
  and no End Game / Quit in the menu of a running game in Blood, Redneck Rampage and PowerSlave; the title screen's
  Quit stays). The rbf is `_Other/dnk/dnk-NBloodD_20261202.rbf` next to Danik's, which the menu entries pick by its
  newer date; deleting it falls back to his.
- No End Game / Quit in the menu of a running game (WindyCityJess, 2026-12-03, at Jess's request: leaving a game is
  the OSD's Reset or another core; every title screen keeps its Quit). Removed: the EDuke32 games and Ion Fury
  (`shared/EDuke32/build-tools/patch_menuquit.py`), Doom, Heretic, Hexen and Strife (`games/Doom/build-tools/patch_menuquit.py`;
  Heretic, Hexen and Strife run our Crispy Doom builds since), Blood, Redneck Rampage and PowerSlave
  (`games/Blood/build-tools/patch_nblood_mister.py`), Rise of the Triad in both builds (`RiseoftheTriad/build-tools/
  patch_rottmenu.py`: BACK TO GAME takes END GAME's row), Turok's pause menu (`TUROK_MISTER` in `tools/build_mister.sh`),
  Corridor 8 (`patch_c8quit.py`) and Rock'n Shaolin (its menu is Continue, Save, Load). Greyed out, as their menus
  cannot hide a row: Shadow Warrior's Quit (`games/ShadowWarrior/build-tools/patch_swmenu.py`), Wolfenstein 3D's End Game
  and Quit and Corridor 7's Abort Current Mission and Exit Building (`games/Wolf3D/build-tools/patch_ecmenuquit.py`).
  Untouched: Fate (Start pauses, no menu), TekWar (no quit entry), Witchaven and Witchaven II (Esc asks QUIT GAME
  Y/N, no menu), Skilander (QUIT is on its title menu alone), Dune II, OutRun, Unreal Tournament, and the games on
  Danik's own cores (Quake, Quake II, Half-Life, Dark Forces, Descent, the racers, ScummVM).
- Quick save and quick load on the pad (WindyCityJess, 2026-12-03, at Jess's request): Start + L3 saves, Start + R3
  loads, through each game's own quick save and its message on the screen; Start alone opens the menu when it is
  released, so holding it for the combo does not open the menu first. In: the EDuke32 games and Ion Fury, Blood and
  Redneck Rampage (`shared/EDuke32/build-tools/patch_quicksave_pad.py`, the shared build layer of both engines), Doom,
  Heretic, Hexen and Strife (`games/Doom/build-tools/patch_quicksave_pad.py`), Shadow Warrior (`Witchaven/build-tools/
  patch_padquicksave.py` in the jfbuild layer with `games/ShadowWarrior/build-tools/patch_swquicksave.py`), Rock'n Shaolin
  (slot 0, as its menu), Rise of the Triad in both builds (`games/RiseoftheTriad/build-tools/patch_rottquicksave.py`), Turok
  (the port's quick save file, no message yet), Corridor 7 (`games/Wolf3D/build-tools/patch_ecquicksave.py`) and, since
  2026-12-04, Wolfenstein 3D (`games/Wolf3D/build-tools/patch_ecwolfquicksave.py`) and, since 2026-12-08, Dark Forces
  (`games/DarkForces/build-tools/patch_tfe_house.py`: The Force Engine's own quick save, its two alternating slots and
  "Game Saved." message, in play only). Not yet: TekWar, Witchaven, Witchaven II and Corridor 8 (their
  saves are menus with a slot to pick), PowerSlave (no quick save in the game), Fate and Skilander (no saves at all),
  Dune II, OutRun and Unreal Tournament.
- L4 quick save, R4 quick load (WindyCityJess, 2026-12-08, at Jess's request): the back buttons of an 8BitDo pad in
  D-input mode (the Pro 2 over USB with its switch on D: L4 sends BTN_Z, R4 BTN_C) save and load on their own, without
  Start, in every game above that has the quick save. The hybrid library reads them from Linux (`MH_ReadPaddles()`,
  `shared/Hybrid_MiSTer/hps/mister_triggers.c`, only on 8BitDo pads: elsewhere C and Z are face buttons), each engine
  takes them next to its Start + L3 block (`tools/patch_paddle_quicksave.py`; Dark Forces in its own
  `games/DarkForces/build-tools/patch_tfe_house.py`). Start + L3 / Start + R3 still work, for a
  pad in X-input mode, which has no L4 / R4 of its own (its back buttons can only copy another button).
- Projected crosshair (WindyCityJess, 2026-12-04, Jess: "Give all games a projected crosshair"): the crosshair sits
  where the shot would land, as Crispy Doom's projected crosshair: the player's hitscan is traced each frame the way
  the game aims it (the auto aim, no spread) and the hit point is projected to the screen with the renderer's own
  arithmetic. In: Duke Nukem 3D and its mods, Ion Fury, NAM and WWII GI (`shared/EDuke32/build-tools/patch_crosshair_projected.py`),
  Redneck Rampage, Blood and PowerSlave (`games/Blood/build-tools/patch_crosshair_projected.py`), Shadow Warrior
  (`games/ShadowWarrior/build-tools/patch_swcrosshair.py`), Fate and Rock'n Shaolin (a small cross drawn by their own
  code). The trace starts at the camera of the frame, not the tic's position, or the point jumps between two spots
  ("Duke Nukem was drawing 2 crosshairs"). Games whose shots go along the middle of the view get a center cross,
  which is where their shot lands: Rise of the Triad (its aim cross, now on by default and at 320 wide too,
  `games/RiseoftheTriad/build-tools/patch_rottcrosshair.py`), Wolfenstein 3D and Corridor 7
  (`games/Wolf3D/build-tools/patch_eccrosshair.py`), Turok (`games/Turok/mister/gfx_mister.cpp`). Coming: TekWar, Witchaven,
  Witchaven II, Corridor 8. Not planned: Skilander (its view is scripted in Lua), Dune II, OutRun, Unreal Tournament.
- Aim down the barrel (WindyCityJess, 2026-12-04, Jess: "Give all games an aim down the barrel option like AWOL"): a
  click of R3 aims, another lets go. While aiming the view zooms (the field of view at 60% of the game's setting), the
  right stick turns and looks at half speed, and in Duke, Ion Fury, NAM, WWII GI and Redneck Rampage the weapon is drawn
  pulled toward the middle. In every Build game (`shared/EDuke32/build-tools/patch_ads.py` for Duke, Ion Fury, NAM, WWII GI,
  Blood, Redneck, PowerSlave; `games/Witchaven/build-tools/patch_padads.py` in the jfbuild engine for Shadow Warrior, TekWar,
  Witchaven, Witchaven II, Corridor 8, Fate, Shaolin, Skilander) and Rise of the Triad (`RiseoftheTriad/build-tools/
  patch_rottads.py`, its focal width). Start + R3 stays the quick load. R3 no longer reaches the games as a button:
  Duke's Quick Kick keeps L2, Blood's Turn Around is off the pad, PowerSlave's Look Straight Ahead moved to L2. A.W.O.L. keeps
  its own aim down sights (R2): `MISTER_NO_ADS=1` in its `eduke32_env.sh` turns ours off there. Not in: Doom, Heretic,
  Hexen, Strife, Wolfenstein 3D, Corridor 7 (their renderers have no field of view to change) and Turok.
- Doom: L3 (a click of the left stick) jumps when Crispy's *Allow Jumping* is on (WindyCityJess, 2026-12-04,
  `games/Doom/build-tools/patch_doomjump.py`; Jess: "Crispydoom allows jump but there is no button mapped to it").
- Turok has a Cheats page in the OSD (WindyCityJess, 2026-12-04; Jess's goal: every game's cheats in the OSD Cheat
  menu). From the menu entry (the jfSW core) its four entries are God Mode, Fly Mode (the core's No Clipping line),
  Give All (all weapons and keys) and Next Level; the Turok core of its own (`_Other/Turok_20261204.rbf`) adds
  Spirit Mode, Unlimited Ammo, Infinite Lives, Full Map, Big Heads, Tiny Enemies, Pen and Ink, Purdy Colors, Disco
  and Quack Mode (`games/Turok/core/Turok.sv`, `games/Turok/mister/patch_turok_cheats.py`). Fate's page gained No Clipping. The
  cheats workbook `tools/MiSTer_Tools/tools/mappings/Cheats_Mapping.xlsx` has every game's codes and OSD coverage.
- The triggers everywhere (WindyCityJess, 2026-12-04; Jess's goal: every game function on the pad, the same way in
  every game): R2 fires in the jfSW core's games too (Shadow Warrior, TekWar, Witchaven, Witchaven II, Corridor 8,
  Fate, Shaolin, Skilander: `games/Witchaven/build-tools/patch_padtriggers.py` in the jfbuild engine), and in Wolfenstein 3D
  and Corridor 7, where L2 runs (`games/Wolf3D/build-tools/patch_ectriggers.py`), as the Duke, Blood and Doom games already
  had. L2 got the function each game was missing (`games/Witchaven/build-tools/patch_padtriggerl.py` makes it a pad bit
  the games read, or a key the engine presses for them): Previous Weapon in Shadow Warrior, crouch in TekWar, the next
  weapon in Witchaven, Witchaven II and Corridor 8 (they had only the number keys). The sheet
  `tools/MiSTer_Tools/tools/mappings/Gamepad_Mapping.xlsx` has every game's pad, now with rows for Rise of the Triad, Fate,
  Shaolin, Skilander and Turok too.
  Hexen and Strife keep jumping on Prev Weapon.
- **Save Diagnostic Report** (the OSD's last line) writes the last 60 seconds of frame pacing and CPU to
  `games/dnk/diagnostics/`. `games/IonFury/games/dnk/EDuke32_FURY/build-tools/perf_report.py` turns those into the
  rows of `tools/MiSTer_Tools/tools/perf/PERF.md`.

## Controller

The layout across all games is in `tools/MiSTer_Tools/tools/mappings/Gamepad_Mapping.xlsx`: left stick and d-pad
move and strafe, right stick turns and looks, Start opens the menu. The 8BitDo Pro 2 in D-input mode needs an
entry in `/media/fat/linux/gamecontrollerdb/gamecontrollerdb_user.txt` (its USB revision had none, the sticks
delivered nothing). Rumble reaches it through a HID output report from the hybrid library. The d-pad-strafes
change is a preference and stays out of the upstream pull requests. Main_MiSTer presses the d-pad together with
the left stick, and the jfbuild engine turns the d-pad into the arrow keys, so in a jfbuild port the stick tilted
fully left also turned (or held the strafe key, which blocked the right stick's turning). Every jfbuild port tells
the engine when a menu is up (`setjoystickdpad()`; `games/Witchaven/build-tools/patch_stickdpad.py` for TekWar,
Witchaven, Witchaven II, Corridor 8, Fate and Rock'n Shaolin, 2026-12-02; Shadow Warrior had it): in play the
left stick only moves and strafes, in the menus it moves the cursor as the d-pad does. EDuke32 and Crispy Doom
have their own code for the same rule.

## Building

The engines are built in WSL against the hybrid SDL2 prefix (`shared/EDuke32/build/sdl/mister/prefix` once built, or
the one in the WSL build tree), either in Danik's Docker toolchain or with a native ARM cross compiler
(crosstool-NG gcc 14, `-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard`, static libstdc++; the MiSTer has glibc
2.31). Every game's `build-tools/` has a driver script and idempotent patch scripts (`patch_*.py`: each asserts
its anchor, applies once, and reports "already" on a second run):

| Game | Build |
|---|---|
| Ion Fury and the EDuke32 sets | `wsl_duke.sh`, `wsl_pgo.sh` (PGO), `wsl_build.sh`; `gametest.ps1 -Set <SET>` deploys, launches and screenshots; `perftest.ps1` measures |
| TekWar, Witchaven | `q_tekwar.sh`, `q_whaven.sh`, `deploy_jf.sh`, `gen_jf_launcher.py` |
| Witchaven II, Corridor 8 | `q_wh2full.sh`, `q_c8full.sh`: the whole port from the DOS sources |
| Skilander | `q_skilander.sh` (CMake host in `build-tools/src`) |
| Corridor 7 | `build_ec7.sh` (in the WSL home), patches `patch_ec7*.py` |
| Rise of the Triad | `rott_build.sh` (rottexpr), `taradino_build.sh` (Taradino, CMake) |
| Dune II | `opendune_build.sh` (configure and make, three patch scripts) |
| OutRun | `cannonball_build.sh` with `patch_cannonball_mister.py` |
| Dark Forces | `tfe_build.sh` |
| Crispy Doom, ECWolf | `patch_doomdpad.py`, `build_ecwolf.sh` with the two ECWolf patches |
| Extreme Paintbrawl | `py -3.14 build-tools/make_pbmister.py . games/dnk/EDuke32_PAINTBRAWL` (needs Pillow) |
| Turok | `Turok/tools/build_mister.sh <turok tree>` (WSL cross compiler, no Docker; `host` builds the rasterizer's PC test); `games/Turok/tools/install_ss1.sh` and `install_core_ss1.sh` for the SS1 |
| Unreal Tournament | `games/UnrealTournament/tools/build_mister.sh` (WSL, no Docker: builds `zipdir` natively for the pk3, then the ARM engine); `games/UnrealTournament/tools/install_ss1.sh` for the SS1 |
| The FPGA cores | `quartus_sh --flow compile <Core>` in `games/Turok/core`, `games/UnrealTournament/core`, `shared/EDuke32/core`, `games/Doom/core`, `games/ShadowWarrior/jfSW_MiSTer/core` with Quartus Prime Lite 17.0.2 (the version MiSTer cores are built with; its installer needs no `--accept_eula`, needs elevation, and re-enables Intel's JTAG server, which is not needed) |

Two checks keep the repository and the SS1 in step (2026-12-08):

- `pwsh tools/sync_ss1_binaries.ps1 -Check` lists every program, `.rbf` core and `.mhl` logo whose copy here differs from
  the SS1's (`-Skip <regex>` leaves paths out; without `-Check` it copies the SS1's over, md5-checked, and stages nothing).
- `tools/check_build_idempotent.sh [game ...]` (WSL) builds each game twice and fails when the second build changes its
  source tree: a patch script that does not see its own work adds its code again at every build.

Python scripts that need Pillow or openpyxl run with `py -3.14`. The WSL build trees were clones of the former
forks; builds now read the trees in this repository (or a WSL-side copy of them for faster I/O).

---

Part of the [MiSTer Boomer Shooter Collection](../README.md). This project was developed with the assistance of AI.

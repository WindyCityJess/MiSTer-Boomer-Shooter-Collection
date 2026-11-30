# MiSTer Boomer Shooter Collection

Build tools, patches, launch scripts, notes and spreadsheets for running classic PC shooters (and a few
racers and strategy games) on MiSTer FPGA through ItsDanik's **hybrid cores**: the game runs on the
MiSTer's ARM CPU, a small FPGA core shows the picture, plays the sound and reads the controllers. Everything
here was made for one machine, Jess's Super Station One ("the SS1"), and the repository is the working
folder of that effort, checked in as it is.

**What is here**

- one folder per game: the files that turn a stock hybrid core into a new game "set" (launcher, switches,
  menu entry, grpinfo/def files, logo sources), plus `build-tools/` with the scripts that patch and build
  the game's engine for the MiSTer
- two new cores of their own in the making (Turok, Unreal Tournament), scaffolded from the hybrid template
- the shared notes: how the ports work, what was changed and why, what is still open
- the spreadsheets: OSD cheats per core and game, gamepad mapping across every hybrid game
- the upstream pull-request material and the performance reports

**What is not here**

- game data (GRP, WAD, PAK, ROM, CD images, the GOG and Steam installs). You need your own copy of every game.
- compiled binaries, the release zips, archives. The engines are built from the forks listed below.
- the WSL build trees themselves (`~/ionfury`); the forks' `mister-build` branches hold those.

The games are a mix of commercial titles (your own copy) and free or source-available ones. Licenses and the
origin of every piece of code and data are in [ATTRIBUTION.md](ATTRIBUTION.md).

---

## How a hybrid port works

A hybrid core is one of ItsDanik's FPGA cores (EDuke32, jfSW, ECWolf, ReNFS, CrispyDoom, TheForceEngine and
others). On the SD card a game is a **set**:

| On the SD card | What |
|---|---|
| `_Other/dnk-<Title>.mgl` | the menu entry: loads the engine's core with a set name, e.g. `jfSW_TEKWAR` |
| `_Other/dnk/dnk-<Core>_<date>.rbf` | the core itself (Danik's, unchanged; it is the FPGA bitstream) |
| `games/dnk/<Core>_<ID>/` | the set folder: the program, `danik_hybrid_launch.sh`, `eduke32_env.sh` (switches), the game data, `logos/<ID>.mhl`, README |
| `games/dnk/<Core>/games.txt` and `Scripts/.danik_hybrid_ports/catalogue.txt` | the launcher's lists (`ID|Title`, `Engine|ID|Title`) |
| `config/<Core>_<ID>.CFG` | the set's OSD settings (a 128-bit status word) |
| `logs/dnk/<Core>_<ID>/<game>.log` | the game's log, kept after exit (`/tmp/<game>.log` while it runs) |

`Scripts/danik_hybrid_ports.sh` (Danik's launcher daemon) watches `/tmp/CORENAME` and runs the set's
`danik_hybrid_launch.sh` whenever its menu entry is loaded. A new set folder therefore starts without any
registration; only the launcher's chooser screen needs the two list files updated.

Each game folder in this repository mirrors that layout, so `TEKWAR/games/dnk/jfSW_TEKWAR/` is exactly what
goes to `/media/fat/games/dnk/jfSW_TEKWAR/` on the card, minus the game data.

---

## The games

Core = Danik's core the set runs on. Program = the engine binary the set carries. State as of 2026-11-29;
"unverified" means a build is installed on the SS1 but no play session has confirmed it yet.

### On the EDuke32 core (Duke Nukem 3D engine)

One shared EDuke32 binary serves NAM, WWII GI, Zombie Crisis, DukePlus, A.W.O.L. and the total conversions;
`fury` is the Ion Fury build of the same tree. All of them inherit the core's OSD Cheats page through the engine.

| Folder | Set | Game | State |
|---|---|---|---|
| `IonFury` | `EDuke32_FURY` | Ion Fury (fury build; the main engine tree and most build tools live here) | playing. Render thread, rumble, PGO build, map-state snapshots packed (RSS 236 to 201 MB). Open: "only half the You Died screen" (the engine flips between two modes). |
| `Nam` | `EDuke32_NAM` | NAM | playing, rumble verified |
| `WWIIGI` | `EDuke32_WW2GI`, `EDuke32_PLATOONL` | WWII GI, Platoon Leader | playing. Knife fix (gun not drawn during the quick kick) in upstream PR eduke32#2. Intros kept on purpose. |
| `ZombieCrisis` | `EDuke32_ZOMBIECRISIS` | Zombie Crisis | playing (its grpinfo needs `dependency 0`) |
| `DukePlus` | `EDuke32_DUKEPLUS` | Duke Nukem 3D with DukePlus 2.40 | playing. Deflated GRP preload fix. |
| `AWOL` | `EDuke32_AWOL` | A.W.O.L. | playing. Tutorial crash fixed; OpenGL-only art replaced by rendered sprites (`render_models.py`). Open: large slowdown with four enemies in a room (the CON A* path), a once-a-second flashing never pinned down, a CON-side crash family (the crash handler now prints the CON line). |
| `ElectricHighways` | `EDuke32_EHIGHWAYS` | Electric Highways (free) | playing but slow: 7.7 fps stock, 32 fps after `patch_ehperf.py` (the whole-map texture walk once per level). Still CPU-bound in its 2D overlay script. |
| `BorgNukem` | `EDuke32_BORGNUKEM` | Borg Nukem (free TC) | playing |
| `PlunderandPillage` | `EDuke32_PLUNDER` | Plunder and Pillage demo | playing |
| `AgeofEvil` | `EDuke32_AGEOFEVIL` | Age of Evil (TC) | playing; its in-game Game Controller Setup menu is the model for the other engines |
| `Liquidator` | `EDuke32_LIQUIDATOR` | Liquidator (with the fgsfds/Dzierzan modern-port pack) | playing; the player starts unarmed by design |
| `ExtremePaintbrawl` | `EDuke32_PAINTBRAWL` | Extreme Paintbrawl | experiment. The DOS game's CON scripts rebuilt for EDuke32 (`make_pbgame.py`, `make_pbmister.py`, `make_pbseason.py`: hits, splats, season rules read from the DOS executable with Ghidra, team AI, red-team markers). Team AI and markers unverified. |
| `DukeNukem3D` | `EDuke32` (Danik's set) | Duke Nukem 3D | Danik's set as is; only an autoload pack and `duke3d.def` here |
| `DukeWorldTour` | - | Duke Nukem 3D World Tour | only the uncensorship patch's readme; no set |

### On the jfSW core (JonoF's Build engine, Shadow Warrior core)

Each game is its own port on JonoF's jfbuild "mister" branch: pad as keys, rumble, OSD Cheats page, OSD
resolution while running, 640-wide text fix, intro skip, wide mode.

| Folder | Set | Game | State |
|---|---|---|---|
| `TekWar` | `jfSW_TEKWAR` | TekWar (jftekwar, source in `TekWar/jftekwar`) | playing. L3 = Conceal Weapon. Upstream PR jonof/jftekwar#7. |
| `Witchaven` | `jfSW_WHAVEN` | Witchaven (jfwhaven, source in `Witchaven/jfwhaven`) | playing. Loader logo remade from the title screen. Upstream PR jonof/jfwhaven#2. |
| `Witchaven2` | `jfSW_WHAVEN2` | Witchaven II (ported here from Capstone's source onto the jfwhaven tree; repository WindyCityJess/jfwhaven2) | playing. DOS `rand()` range fixed (the jump-scare face fired every frame), orb-array overrun fixed, fancy-font crash fixed, FGSFDS level fixes. Open: a stutter report. |
| `Corridor8GalacticWars` | `jfSW_CORR8` | Corridor 8: Galactic Wars (the unfinished 1996 prototype, ported here; source in `Corridor8GalacticWars/jfcorr8`, also the repository WindyCityJess/jfcorr8) | playing. All Doom leftovers replaced (Freedoom sounds, own art), hitscan-outside-the-map crash fixed, MIDI music through the core's synthesizer (unverified). |
| `RiseoftheTriad` | `jfSW_ROTT` ("Rise of the Triad (rottexpr)"), `jfSW_ROTTTARA` ("Rise of the Triad (Taradino)") | Rise of the Triad: Dark War, two engines side by side (sources in `RiseoftheTriad/rottexpr` and `RiseoftheTriad/taradino`) | pad fixed twice (joystick opened before video; instance ids after a video re-init), OSD cheats, No Clipping = the fly powerup. Both unverified since the pad fixes. The 11/24 report measured 8 fps at 320x200 before them. |
| `Skilander` | `jfSW_SKILANDER` | Skilander (2024 scene skiing game) | ported: a new host written from the Ghidra decompile of maxbuild.exe (`build-tools/src`), Lua 5.3 and KDM sound on jfbuild. Runs on the SS1. No cheats exist in the game. |

### On the ECWolf core (Wolfenstein 3D engine)

| Folder | Set | Game | State |
|---|---|---|---|
| `Corridor7AlienInvasion` | `ECWolf_CORR7` | Corridor 7: Alien Invasion (EC7Wolf, source in `Corridor7AlienInvasion/ec7wolf`) | playing. Rumble, OSD cheats, OSD Stick/Mouse Sensitivity ported, a squared response curve on the turn axis (aiming was "impossible"). Aiming change unverified. Upstream PR jeddhor/EC7Wolf#36. |
| `Dune2` | `ECWolf_DUNE2` | Dune II (OpenDUNE, source in `Dune2/opendune`) | running. Audio click fixed (8-bit silence into a 16-bit device), own resampler with ramps, direct RGB565 draw, OSD cheats (God = no damage to your house, Give = 5000 credits, Next Level = mission won). Unverified; stall instrumentation in the log. |
| `Wolf3D` | `ECWolf` (Danik's set) | Wolfenstein 3D, Spear of Destiny | Danik's set; here: d-pad strafes and a Game Controller Setup menu (`patch_ecdpad.py`, `patch_ecpadmenu.py`) |

### Other cores

| Folder | Core / set | Game | State |
|---|---|---|---|
| `Outrun` | `ReNFS_OUTRUN` (the Need for Speed core) | OutRun (CannonBall, source in `Outrun/cannonball`) | running. Direct 320x240 render (two early crashes were the scaled software renderer), SE engine fixes ported, audio drift fixed (chips at 44400 Hz), Enhanced mode at 60 fps, OSD Turbo = frozen timer and Rally Tracks = Japanese tracks. Unverified in play. Hires mode is too slow for the ARM: keep it off. |
| `DarkForces` | `TheForceEngine` (Danik's set) | Dark Forces | only the engine binary is rebuilt here: L2 = quick thermal detonator (`patch_tfe_quickdet.py`). Unverified. |
| `Doom` | `CrispyDoom` (Danik's set) | Doom, Doom II | d-pad strafes in Doom and Doom II only (`patch_doomdpad.py`); Heretic, Hexen, Strife keep Danik's binaries |
| `Mars` | ao486 (not a hybrid core) | MARS (1996 DOS game, no source) | a FAT16 hard-disk image builder for the ao486 core (`build_mars_vhd.py`, `fat16img.py`) and the menu entry |

### New cores in the making

Both are scaffolds from Hybrid_MiSTer's `new_core.sh` template: `core/<Name>.sv` around the Template_MiSTer
`sys/`, `build.sh`, `package.sh`, `tools/`, `package/games.txt`, and `hybrid/` as a submodule. Neither has run
on a MiSTer and neither FPGA core has been built (Quartus).

| Folder | Core | Game | State |
|---|---|---|---|
| `Turok` | `Turok` | Turok: Dinosaur Hunter (turok-port, the PC port of the Nintendo 64 engine source, in `Turok/turok`) | runs on its own core on the SS1 (Quartus-built, `Turok_YYYYMMDD.rbf`) with a software rasterizer (`Turok/mister`); slow (6 fps on the title screen, being optimised), no audio (upstream lacks the sound sources). The jfSW core hosts the same game as the test set `jfSW_TUROK`. See `Turok/STATUS.md`; reference links in `Turok/NOTES.md`. |
| `UnrealTournament` | `SurrealEngine` | Unreal Tournament v436 on Surreal Engine (a reimplementation of Unreal Engine 1) | the engine with a software render device and a GPU-free `MISTER_HYBRID` build, in `UnrealTournament/surrealengine` (moved in from the fork WindyCityJess/SurrealEngine_MiSTer). Builds for x86-64 and ARMv7, the renderer passes its synthetic test; never run with game data. Upstream asks that AI-written changes are not sent as pull requests, so the port stays in the fork. See `UnrealTournament/BACKLOG.md`. |

### Reference only (no set)

`Blood`, `Powerslave`, `ShadowWarrior` hold the readmes of voxel and music packs used with Danik's NBlood and
jfSW sets. `Fate` holds the 1996 Fate demo's readme and the Fate-RE byte-identical reconstruction project's
docs and tools (no MiSTer port). The Doom total conversion's readme is `Fate/FateDoom-readme.txt`. `SkyboxReplacements` is empty
in the repository (data only).

---

## Files at the repository root

| File | What |
|---|---|
| `ATTRIBUTION.md` | every source, fork, license and upstream pull request |
| `PERF.md` | frame-rate measurements from the cores' diagnostic reports, the changes made for speed, candidates not installed |
| `claude.md` | the running notes of the work, session by session: findings, fixes, lessons, the rules that stuck |
| `Cheats_Mapping.py` / `.xlsx` | every hybrid core's OSD Cheats page (from the cores' CONF_STR), what each entry does in each game, the games' own cheat codes, decisions |
| `Gamepad_Mapping.py` / `.xlsx` | the button map of every hybrid game, the OSD Define Buttons order, the proposed consistent layout |
| `MiSTer 15KHz RGB.xlsx` | NML32's third-party list of 15 kHz-compatible MiSTer cores, kept for reference |
| `Defaults.txt` | the wanted OSD and in-game defaults for every set |
| `catalogue.txt` | a copy of the launcher's catalogue (the ports Danik's database knows) |
| `danik_hybrid_ports.sh`, `danik_hybrid_cores.sh` | copies of Danik's launcher daemon (version 3 and the current one), for reading |
| `danik_hybrid_launch.sh`, `fury.cfg`, `settings.cfg`, `autoexec.cfg` | the Ion Fury set's launcher and configs, as they were on the card |
| `dnk_osd_autosave.py` | the OSD autosave daemon (also in `SS1/`) |
| `SS1/` | what runs on the MiSTer itself: `apply_defaults_v2.py`0 sets from the menu entries writes the wanted defaults into every set's `.CFG`; `dnk_osd_autosave.py` saves OSD changes as they are made |
| `pull-request/` | the per-upstream patches, `PR_NOTES.md` (what went where, PR text, status), regeneration scripts |
| `perf-reports/` | the measured runs' logs and screenshots behind `PERF.md` |

---

## How to use

### Put a set on a MiSTer

1. Install the engine's core and Danik's launcher as his README says (update_all with
   `downloader_danik_hybrid_ports.ini`, run **danik_hybrid_ports** once from the Scripts menu).
2. Copy the game folder's `games/dnk/<Core>_<ID>/` to `/media/fat/games/dnk/<Core>_<ID>/` and its
   `_Other/dnk-<Title>.mgl` to `/media/fat/_Other/`. Make the launcher and the program executable.
3. Put the game's data in the set folder as the set's `README.txt` or `MISTER_README.txt` says. A USB drive works
   too: `/media/usb0/games/dnk/<Core>_<ID>/` (programs stay on the SD card; USB is mounted noexec).
4. Build or copy the program (`eduke32`, `fury`, `jftekwar`, `rott`, `opendune`, `cannonball`...) into the set
   folder. The build scripts are in each `build-tools/`; binaries are not in this repository.
5. Add the game to the launcher's lists: a line in `games/dnk/<Core>/games.txt` and in
   `Scripts/.danik_hybrid_ports/catalogue.txt`. update_all rewrites both files when the official ports
   update, so the lines have to be re-added afterwards.
6. Load the entry from the Other menu. The game's log is `/media/fat/logs/dnk/<set>/<game>.log`.

### Switches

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

### OSD

- **Defaults** are set through the OSD config files, never pinned in code: `SS1/apply_defaults_v2.py`0 sets from the menu entries writes
  Full Screen, HQ2x, 640x200 (or the nearest the core has), 50% stick sensitivity and the EDuke32 games' view
  options into every set's `.CFG`. `dnk_osd_autosave.py` then saves every change made in the OSD without
  "Save settings".
- **Cheats page**: every core has one, fixed in its bitstream. What each entry does per game is in
  `Cheats_Mapping.xlsx`. The labels cannot be changed without a Quartus build of the core, hence "No Clipping"
  flying in Rise of the Triad and Need for Speed's labels on OutRun. The proposed CONF_STR lines for a core
  build are in `Corridor7AlienInvasion/build-tools/ECWolf.sv.cheats`.
- **Save Diagnostic Report** (the OSD's last line)0 sets from the menu entries writes the last 60 seconds of frame pacing and CPU to
  `games/dnk/diagnostics/`. `IonFury/games/dnk/dnk-IonFury/build-tools/perf_report.py` turns those into the
  rows of `PERF.md`.

### Controller

The layout across all games is in `Gamepad_Mapping.xlsx`: left stick and d-pad move and strafe, right stick
turns and looks, Start opens the menu. The 8BitDo Pro 2 in D-input mode needs an entry in
`/media/fat/linux/gamecontrollerdb/gamecontrollerdb_user.txt` (its USB revision had none, the sticks delivered
nothing). Rumble reaches it through a HID output report from the hybrid library. The d-pad-strafes change is a
preference and stays out of the upstream pull requests.

### Building

**The EDuke32 core and engine are in this repository** since 2026-11-30: `EDuke32/` is the core repository's tree (from the fork WindyCityJess/EDuke32_MiSTer, branch mister-build, without its release zips), `EDuke32/eduke32` the engine (the fork WindyCityJess/eduke32, branch mister-build, with the Electric Highways esc_key fix) and `EDuke32/hybrid` the framework as a submodule. Trees only: the forks keep the history and the open pull requests, and the WSL build tree is still a clone of the forks.

**The hybrid core framework is in this repository too**, once: `Hybrid_MiSTer/` (the fork WindyCityJess/Hybrid_MiSTer, branch mister-build, which is Danik's main plus the triggers change of the open PR #1). `Turok/hybrid`, `UnrealTournament/hybrid` and `EDuke32/hybrid` are symbolic links to it, so the cores' build scripts and `files.qip` keep their paths. A checkout needs symbolic links: on Windows, Git with `core.symlinks=true` and Developer Mode on (or an elevated shell); otherwise those three paths come out as small text files holding the link target, and the links have to be made by hand.

**The jfSW core** (Shadow Warrior, and the host of TekWar, Witchaven, Witchaven II, Corridor 8, Rise of the Triad and the Turok test set) is `ShadowWarrior/jfSW_MiSTer`: the fork WindyCityJess/jfSW_MiSTer's mister-pads branch, the one behind the open PR ItsDanik/jfSW_MiSTer#1, without its release zips; `hybrid` a link to the framework, `jfsw` the engine as a submodule pointer.

**Crispy Doom the same way as EDuke32:** `CrispyDoom/` is the core repository's tree (the fork WindyCityJess/CrispyDoom_MiSTer, branch mister-build, without its release zips), `CrispyDoom/crispydoom` the engine (the fork WindyCityJess/crispy-doom, branch mister-build) and `CrispyDoom/hybrid` a link to the framework.

The engines are built in WSL (`~/ionfury`) against the hybrid SDL2 prefix from `EDuke32_MiSTer`
(`build/sdl/mister/prefix`), either in Danik's Docker toolchain or with a native ARM cross compiler. Every
game's `build-tools/` has a driver script and idempotent patch scripts (`patch_*.py`: each asserts its anchor,
applies once, and reports "already" on a second run):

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
| Turok | `Turok/build.sh` in Danik's Docker toolchain; `core/build_core.sh` needs Quartus |
| Unreal Tournament | `UnrealTournament/build.sh` (Docker; `host` for a PC build against `hybrid/tools/fakecore`); `core/build_core.sh` needs Quartus |

Python scripts that need Pillow or openpyxl run with `py -3.14`. Never `git checkout` files in the eduke32
submodule of the WSL tree: the MiSTer work there is uncommitted and lives in the patch files.

---

## Forks and pull requests

Every upstream tree touched is forked under github.com/WindyCityJess. Branch `mister-pads` is the pull-request
change set; `mister-build` is the exact build tree. State on 2026-11-29:

| Upstream pull request | Content | State |
|---|---|---|
| ItsDanik/eduke32#1 | gamepad input, rumble, OSD Cheats page, render thread, packed snapshots (the engine) | open |
| ItsDanik/eduke32#2 | WWII GI: the gun is not drawn while the knife plays | open |
| ItsDanik/Hybrid_MiSTer#1 | MiSTer triggers | open |
| ItsDanik/jfbuild#1 | pad menu buttons, OSD Resolution while running, 640-wide modes | open |
| ItsDanik/EDuke32_MiSTer#1, jfSW_MiSTer#1, ecwolf_MiSTer#1 | the game lists | open |
| jonof/jfwhaven#2, jonof/jftekwar#7 | the Witchaven and TekWar ports | open |
| jeddhor/EC7Wolf#36 | the MiSTer build of Corridor 7 | open |
| fabiangreffrath/taradino#140, #141 | joystick buttons by instance id; type-punned reads | merged |

New repositories: WindyCityJess/jfwhaven2, jfcorr8 (the two ports), rottexpr, taradino, OpenDUNE, cannonball
(`mister-build` branches with the patched trees), SurrealEngine_MiSTer (the Unreal Tournament engine fork).
Details and the full fork table: `ATTRIBUTION.md`, `pull-request/PR_NOTES.md`.

---

## Performance

Target: 59.6 frames a second with 0% frames shown twice at 640x200 (15 kHz), without trading picture quality.
Witchaven and TekWar reach it. Ion Fury measured 52.6 fps before the render thread and PGO build. Electric
Highways went from 7.7 to 32 fps and is still CPU-bound in its scripts. Rise of the Triad measured 8 fps on
11/24 (before later fixes; to be measured again). An LTO build of the EDuke32 engine is prepared but not
installed, pending an A/B test. The table of every report is in `PERF.md`.

---

## Known issues

- **A.W.O.L.**: a large slowdown with four enemies in a room (the pathfinding in `awol_astar.con`); a
  once-a-second flashing of walls, floors and sprites reported once and never pinned down; crashes inside the
  CON interpreter (the crash handler now names the CON line, keyword and sprite).
- **Electric Highways**: 32 fps at best; the remaining cost is the per-frame 2D overlay script.
- **Ion Fury**: the "You Died" screen draws only half: the engine flips between 640x240 and 320x320 every frame.
- **Witchaven II**: a stutter report is open.
- **Extreme Paintbrawl**: an experiment. The team AI (red hunts the human, blue follows him as a squad) and the
  red-team markers are installed but unverified. `make_pbmister.py` reuses two tile names (harmless so far).
- **Rise of the Triad**: slow in the one report so far (8 fps, 59% of frames shown twice); the pad fixes and
  cheats of 11/25 have not been played yet.
- **OutRun**: hires and widescreen must stay off (the ARM saturates at 640x480); two early crashes are fixed by
  the direct renderer, but no report has been seen from the fixed build yet. The Japanese ROMs load the first
  time Rally Tracks is switched on.
- **Dune II**: a stall at each sound effect is the working hypothesis for the slow animations; the log now times
  `DSP_Play` and missed timer ticks. The two extra OSD switches (Control Enemy Units, No Fog) read status bits
  the ECWolf core does not have yet: they do nothing until someone builds the core with them. Until then
  `opendune.ini` is the way.
- **Corridor 7**: the OSD sensitivity and the response curve need a play test.
- **Corridor 8**: whether the core's synthesizer plays the Freedoom MIDIs is unconfirmed (the log's `c8 music:`
  lines tell).
- **Dark Forces**: the L2 quick detonator build is installed, unverified.
- **Turok, Unreal Tournament**: scaffolds; nothing runs yet (see each folder's status and backlog files).
- **OSD labels**: fixed in each core's bitstream. "No Clipping" flies in Rise of the Triad; OutRun's cheats wear
  Need for Speed's names; only the first three Cheats entries exist on the ECWolf core.
- **Launcher lists**: update_all rewrites `games.txt` and `catalogue.txt`; the added games disappear from the
  chooser screen until the lines are re-added (the sets keep working).
- **Taradino upstream**: main fails `-Werror` at `-O2` (their CI builds without optimization).
- **The OSD cannot be screenshotted** from the MiSTer; it is driven blind with `sendkeys.ps1` and read back from
  the log.

---

## Working rules (the ones that stuck)

- Check `/tmp/CORENAME` before loading anything on the MiSTer: it is often in use. A headless test program
  may start only when the core is `MENU`, in the same command. Binaries are installed only at `MENU`; a `.prev`
  copy of the stable build stays next to every new one.
- Defaults only through the OSD config files and `settings.cfg`, never pinned in code.
- Never run memory-heavy tools (gdb) on the MiSTer while a game runs.
- Logos: 440x200 PNG through `make_logo.py` to `logos/<ID>.mhl`; they must fit the screen.
- Pull requests upstream are for fixes and features. Layout preferences (d-pad strafes, A/B swaps) stay on the
  `mister-build` branches.
- Every source gets a row in `ATTRIBUTION.md` when it is added.

---

## Attribution

Hybrid core framework and the cores: [ItsDanik](https://github.com/ItsDanik). Engines: EDuke32, JonoF's jfbuild
and ports, ECWolf and EC7Wolf, Crispy Doom, The Force Engine, rottexpr and Taradino, OpenDUNE, CannonBall,
turok-port, Surreal Engine. Build engine: Ken Silverman (BUILDLIC.TXT applies to everything derived from it).
Every origin, commit and license: [ATTRIBUTION.md](ATTRIBUTION.md). The patches and scripts written here may be
released under GPL-2.0-or-later alongside the engines they modify.

This project was developed with the assistance of AI.

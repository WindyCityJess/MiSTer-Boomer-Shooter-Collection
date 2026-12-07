# MiSTer Boomer Shooter Collection

Classic PC shooters (and a few racers and strategy games) on MiSTer FPGA through ItsDanik's **hybrid
cores**: the game runs on the MiSTer's ARM CPU, a small FPGA core shows the picture, plays the sound and
reads the controllers. Everything here was made for one machine, WindyCityJess's Super Station One ("the SS1"),
and the repository is the working folder of that effort, checked in as it is. Since 2026-11-30 it is one
repository: the engines, the cores, the framework and the tools that used to be separate forks live here.

## Made with a massive amount of AI coding

Handcrafted with love by your friendly neighborhood WindyCityJess, and written, for the most part, by an AI.
WindyCityJess decides what games gets built and how each should behave, tests every build on the real hardware, 
monitors test results and tries to playtest each game to the end on normal difficulty (usually with some cheats enabled).

Many people have myriad opinions on the facets of AI.  We're not debating here: You are welcome here, I don't judge. 
- Treat the code as AI-written. It is tested on one machine, by one person, in the games he plays. Bugs
  found here are as likely to be the AI's as anyone's.
- Pull requests from this work say so in their description. Projects that do not accept AI-written
  changes (Surreal Engine asks for that) get none.
- Every commit ends with "Developed with the assistance of AI." so the history is honest line by line.

**What is here**

- one folder per game: the files that turn a hybrid core into a new game "set" (launcher, switches, menu
  entry, grpinfo/def files, logo sources), `build-tools/` with the scripts that patch and build the
  engine for the MiSTer, and, where the engine was forked for it, the engine's source tree
- the cores WindyCityJess maintains with their engines: `shared/EDuke32`, `games/Doom` (Crispy Doom), `games/ShadowWarrior/jfSW_MiSTer`
- two cores of his own: `games/Turok` (running on the SS1) and `games/UnrealTournament` (installed, first run pending)
- the shared trees, once: `shared/Hybrid_MiSTer` (Danik's framework) and `shared/jfbuild` (JonoF's Build engine)
- `tools/MiSTer_Tools`: the tools, the OSD cheats and gamepad spreadsheets, the performance reports, the
  scripts that run on the card, the game recommendation lists
- the notes: how the ports work, what was changed and why, what is still open; the pull-request material

**What is not here**

- game data (GRP, WAD, PAK, ROM, CD images, the GOG and Steam installs). You need your own copy of every game.
- compiled binaries, release zips, archives, with one exception: ItsDanik's released cores and set folders
  (see "ItsDanik's cores" below), kept as he publishes them. Everything else is built from the trees here.

The games are a mix of commercial titles (your own copy) and free or source-available ones. Licenses and the
origin of every piece of code and data are in [ATTRIBUTION.md](ATTRIBUTION.md).

---

## How a hybrid port works

A hybrid core is one of ItsDanik's FPGA cores (EDuke32, jfSW, ECWolf, ReNFS, CrispyDoom, TheForceEngine and
others), or one built here the same way. On the SD card a game is a **set**:

| On the SD card | What |
|---|---|
| `_Other/dnk-<Title>.mgl` | the menu entry: loads the engine's core with a set name, e.g. `jfSW_TEKWAR` |
| `_Other/dnk/dnk-<Core>_<date>.rbf` | the core itself (the FPGA bitstream) |
| `games/dnk/<Core>_<ID>/` | the set folder: the program, `danik_hybrid_launch.sh`, `eduke32_env.sh` (switches), the game data, `logos/<ID>.mhl`, README |
| `games/dnk/<Core>/games.txt` and `Scripts/.danik_hybrid_ports/catalogue.txt` | the launcher's lists (`ID|Title`, `Engine|ID|Title`) |
| `config/<Core>_<ID>.CFG` | the set's OSD settings (a 128-bit status word) |
| `logs/dnk/<Core>_<ID>/<game>.log` | the game's log, kept after exit (`/tmp/<game>.log` while it runs) |

`Scripts/danik_hybrid_ports.sh` (Danik's launcher daemon) watches `/tmp/CORENAME` and runs the set's
`danik_hybrid_launch.sh` whenever its menu entry is loaded. A new set folder therefore starts without any
registration; only the launcher's chooser screen needs the two list files updated.

Each game folder in this repository mirrors that layout, so `games/TekWar/games/dnk/jfSW_TEKWAR/` is exactly what
goes to `/media/fat/games/dnk/jfSW_TEKWAR/` on the card, minus the game data.

---

## The games

Core = the core the set runs on. State as of 2026-11-30; "unverified" means a build is installed on the SS1
but no play session has confirmed it yet.

### On the EDuke32 core (Duke Nukem 3D engine)

One shared EDuke32 binary serves NAM, WWII GI, Zombie Crisis, DukePlus, A.W.O.L. and the total conversions;
`fury` is the Ion Fury build of the same tree. All of them inherit the core's OSD Cheats page through the engine.
The core and the engine are `shared/EDuke32` and `shared/EDuke32/eduke32`.

| Folder | Set | Game | State |
|---|---|---|---|
| `games/IonFury` | `EDuke32_FURY` | Ion Fury (fury build; most build tools live here) | playing. Render thread, rumble, PGO build, map-state snapshots packed (RSS 236 to 201 MB). Open: "only half the You Died screen" (the engine flips between two modes). |
| `games/NAM` | `EDuke32_NAM` | NAM | playing, rumble verified |
| `games/WWIIGI` | `EDuke32_WW2GI`, `EDuke32_PLATOONL` | WWII GI, Platoon Leader | playing. Knife fix (gun not drawn during the quick kick) in upstream PR eduke32#2. Intros kept on purpose. |
| `games/ZombieCrisis` | `EDuke32_ZOMBIECRISIS` | Zombie Crisis | playing (its grpinfo needs `dependency 0`) |
| `games/DukePlus` | `EDuke32_DUKEPLUS` | Duke Nukem 3D with DukePlus 2.40 | playing. Deflated GRP preload fix. |
| `games/AWOL` | `EDuke32_AWOL` | A.W.O.L. | playing. Tutorial crash fixed; OpenGL-only art replaced by rendered sprites (`render_models.py`; since 2026-12-04 every model prop is a rotating sprite with eight views and a top view, anchored to the floor and shifted to the near edge of its footprint, picked in `mister/awol_views.con` when the sprite is drawn). Open: large slowdown with four enemies in a room (the CON A* path), a once-a-second flashing never pinned down, a CON-side crash family (the crash handler now prints the CON line). |
| `games/ElectricHighways` | `EDuke32_EHIGHWAYS` | Electric Highways (free) | playing but slow: 7.7 fps stock, 32 fps after `patch_ehperf.py` (the whole-map texture walk once per level). Still CPU-bound in its 2D overlay script. |
| `games/BorgNukem` | `EDuke32_BORGNUKEM` | Borg Nukem (free TC) | playing |
| `games/PlunderandPillage` | `EDuke32_PLUNDER` | Plunder and Pillage demo | playing |
| `games/AgeofEvil` | `EDuke32_AGEOFEVIL` | Age of Evil (TC) | playing; its in-game Game Controller Setup menu is the model for the other engines. Its GRP is packed from the game's files and Duke 3D's sounds (`build-tools/pack_grp.py`; the first pack left them out and the weapons were silent, fixed 2026-12-02) |
| `games/Liquidator` | `EDuke32_LIQUIDATOR` | Liquidator (with the fgsfds/Dzierzan modern-port pack) | playing; the player starts unarmed by design |
| `games/ExtremePaintbrawl` | `EDuke32_PAINTBRAWL` | Extreme Paintbrawl | experiment. The DOS game's CON scripts rebuilt for EDuke32 (`make_pbgame.py`, `make_pbmister.py`, `make_pbseason.py`: hits, splats, season rules read from the DOS executable with Ghidra, team AI, red-team markers). Team AI and markers unverified. |
| `games/DukeNukem3D` | `shared/EDuke32` (Danik's set) | Duke Nukem 3D | Danik's set as is; only an autoload pack and `duke3d.def` here |
| `DukeWorldTour` | - | Duke Nukem 3D World Tour | no set; the folder holds nothing tracked any more |

### On the jfSW core (JonoF's Build engine, Shadow Warrior core)

The core is `games/ShadowWarrior/jfSW_MiSTer`, the Build engine it and every port below share is `shared/jfbuild`. Each
game is its own port on the jfbuild "mister" branch: pad as keys, rumble, OSD Cheats page, OSD resolution
while running, 640-wide text fix, intro skip, wide mode.

| Folder | Set | Game | State |
|---|---|---|---|
| `games/TekWar` | `jfSW_TEKWAR` | TekWar (jftekwar, source in `games/TekWar/jftekwar`) | playing. L3 = Conceal Weapon. Upstream PR jonof/jftekwar#7. |
| `games/Witchaven` | `jfSW_WHAVEN` | Witchaven (jfwhaven, source in `games/Witchaven/jfwhaven`) | playing. Loader logo remade from the title screen. Upstream PR jonof/jfwhaven#2. |
| `games/Witchaven2` | `jfSW_WHAVEN2` | Witchaven II (ported here from Capstone's source onto the jfwhaven tree; repository WindyCityJess/jfwhaven2) | playing. DOS `rand()` range fixed (the jump-scare face fired every frame), orb-array overrun fixed, fancy-font crash fixed, FGSFDS level fixes. Open: a stutter report. |
| `games/Corridor8GalacticWars` | `jfSW_CORR8` | Corridor 8: Galactic Wars (the unfinished 1996 prototype, ported here; source in `games/Corridor8GalacticWars/jfcorr8`) | playing. All Doom leftovers replaced (Freedoom sounds, own art), hitscan-outside-the-map crash fixed, MIDI music through the core's synthesizer (unverified). Feedback through this repository's Issues. |
| `games/RiseoftheTriad` | `jfSW_ROTT` ("Rise of the Triad (rottexpr)"), `jfSW_ROTTTARA` ("Rise of the Triad (Taradino)") | Rise of the Triad: Dark War, two engines side by side (sources in `games/RiseoftheTriad/rottexpr` and `games/RiseoftheTriad/taradino`) | pad fixed twice (joystick opened before video; instance ids after a video re-init), OSD cheats, No Clipping = the fly powerup. Both unverified since the pad fixes. The 11/24 report measured 8 fps at 320x200 before them. |
| `games/Skilander` | `jfSW_SKILANDER` | Skilander (2024 scene skiing game) | ported: a new host written from the Ghidra decompile of maxbuild.exe (`build-tools/src`), Lua 5.3 and KDM sound on jfbuild. Runs on the SS1. No cheats exist in the game. |
| `games/RocknRollShaolin` | `jfSW_SHAOLIN` | Rock'n Shaolin: Legend of the Seven Paladins 3D (Accend, 1994, the first Build game; ported here from BuildGDX's Java reimplementation, source in `games/RocknRollShaolin/build-tools/src`) | ported 2026-12-02: the intro, the hub map and the levels draw on the SS1, sound effects and FM music play. Not yet played with a pad; no loader logo yet. |
| `games/Fate` | `jfSW_FATE` | Fate (DogBone Software's 1996 demo, rewritten in C from the Fate-RE reconstruction onto jfbuild; sources in `games/Fate/build-tools/src`) | runs on the SS1 (2026-12-02): the four demo maps, doors, crushers, weapons, pickups, the actors with the demo's navigation, sound and the soundtrack; no menus, inventory panel or saves yet. See `games/Fate/STATUS.md`. |
| `games/Turok` (test set) | `jfSW_TUROK` | Turok on the jfSW core, before its own core existed | kept as the fallback for the Turok core below |

### On the ECWolf core (Wolfenstein 3D engine)

| Folder | Set | Game | State |
|---|---|---|---|
| `games/Corridor7AlienInvasion` | `ECWolf_CORR7` | Corridor 7: Alien Invasion (EC7Wolf, source in `games/Corridor7AlienInvasion/ec7wolf`) | playing. Rumble, OSD cheats, OSD Stick/Mouse Sensitivity ported, a squared response curve on the turn axis (aiming was "impossible"). Aiming change unverified. Upstream PR jeddhor/EC7Wolf#36. |
| `games/Dune2` | `ECWolf_DUNE2` | Dune II (OpenDUNE, source in `games/Dune2/opendune`) | running. Audio click fixed (8-bit silence into a 16-bit device), own resampler with ramps, direct RGB565 draw, OSD cheats (God = no damage to your house, Give = 5000 credits, Next Level = mission won). Unverified; stall instrumentation in the log. |
| `games/Wolf3D` | `ECWolf` (Danik's set) | Wolfenstein 3D, Spear of Destiny | Danik's set; here: d-pad strafes and a Game Controller Setup menu (`patch_ecdpad.py`, `patch_ecpadmenu.py`) |

### Other cores

| Folder | Core / set | Game | State |
|---|---|---|---|
| `games/OutRun` | `ReNFS_OUTRUN` (the Need for Speed core) | OutRun (CannonBall, source in `games/OutRun/cannonball`) | running. Direct 320x240 render (two early crashes were the scaled software renderer), SE engine fixes ported, audio drift fixed (chips at 44400 Hz), Enhanced mode at 60 fps, OSD Turbo = frozen timer and Rally Tracks = Japanese tracks. Unverified in play. Hires mode is too slow for the ARM: keep it off. |
| `games/DarkForces` | `TheForceEngine` (Danik's set) | Dark Forces | only the engine binary is rebuilt here: L2 = quick thermal detonator (`patch_tfe_quickdet.py`). Unverified. |
| `games/Doom` | `CrispyDoom` | Doom, Doom II | the core and the engine are here (`games/Doom/core`, `games/Doom/crispydoom`), next to the sets' build tools; d-pad strafes in Doom and Doom II only (`patch_doomdpad.py`); Heretic, Hexen, Strife keep Danik's binaries |

### ItsDanik's cores (unchanged, from his distribution)

ItsDanik's own release, [dnk_Distribution_MiSTer](https://github.com/ItsDanik/dnk_Distribution_MiSTer) at commit
05d7030 (2026-12-06), copied in as it goes on the SD card: each game folder holds the core in `_Other/dnk/`, the
menu entries in `_Other/`, and the full set folder (engine program, launcher, licenses, logos, covers) in
`games/dnk/<Engine>/`. Everything is GPL (each set carries its LICENSE files; the sources are in
[Hybrid_MiSTer](https://github.com/ItsDanik/Hybrid_MiSTer)). The launcher, the chooser and the GeneralUser GS
SoundFont are in `shared/DanikDistribution`. ScummVM is left out. Where WindyCityJess rebuilt a program (ECWolf, The Force
Engine), the rebuilt one stays local and Danik's is not committed over it.

| Folder | Core | Games |
|---|---|---|
| `games/Quake` | ChocolateQuake | Quake, Scourge of Armagon, Dissolution of Eternity |
| `games/Quake2` | YQuake2 | Quake II, The Reckoning, Ground Zero |
| `games/HalfLife` | Xash3D | Half-Life, Opposing Force, Blue Shift |
| `games/Descent` | DXXRebirth | Descent, Descent II |
| `games/Carmageddon` | Dethrace | Carmageddon, Splat Pack |
| `games/MotoRacer` | OpenMotoRacer | Moto Racer |
| `games/Screamer` | OpenScreamer | Screamer, Screamer 2 |
| `games/NeedForSpeed` | ReNFS | The Need for Speed SE |
| `games/Doom` | CrispyDoom | Doom, Doom II, Final Doom, SIGIL, Heretic, Hexen, Strife |
| `games/Wolf3D` | ECWolf | Wolfenstein 3D, Spear of Destiny and its mission packs |
| `games/DukeNukem3D` (core in `shared/EDuke32`) | EDuke32 | Duke Nukem 3D and its add-ons |
| `games/Blood` (menu entries also in `games/RedneckRampage`, `games/PowerSlave`) | NBloodD | Blood, Cryptic Passage, Redneck Rampage, Rides Again, PowerSlave |
| `games/DarkForces` | TheForceEngine | Dark Forces |
| `games/ShadowWarrior` | jfSW | Shadow Warrior, Wanton Destruction, Twin Dragon |

### The two cores built here

Both were scaffolded from Hybrid_MiSTer's `new_core.sh` template (`core/<Name>.sv` around the Template_MiSTer
`sys/`, `build.sh`, `package.sh`, `tools/`, `package/games.txt`, `hybrid` linked to the framework) and both
FPGA cores compile with Quartus Prime Lite 17.0.2 on the PC, timing met.

| Folder | Core | Game | State |
|---|---|---|---|
| `games/Turok` | `games/Turok` | Turok: Dinosaur Hunter (turok-port, the PC port of the Nintendo 64 engine source, in `games/Turok/turok`) | **runs on its own core on the SS1** (`_Other/Turok_YYYYMMDD.rbf`, set `games/dnk/Turok`) with a software rasterizer written here (`games/Turok/mister/gfx_soft.cpp`, the GL fragment shader on the CPU) and a window manager over the hybrid SDL. Slow: 6 frames a second on the title screen after the first optimisation pass, being worked on. No audio (upstream lacks the sound sources). Needs the USA cartridge image as `baserom.us.v12.z64`. See `games/Turok/STATUS.md`, `games/Turok/NOTES.md`. |
| `games/UnrealTournament` | `SurrealEngine` | Unreal Tournament v436 on Surreal Engine (a reimplementation of Unreal Engine 1, in `games/UnrealTournament/surrealengine` with a software render device and a GPU-free `MISTER_HYBRID` build) | cross-builds for the MiSTer without Docker (`tools/build_mister.sh`); the engine's render test passes on the SS1 itself (a lit half-screen floor in 7.5 ms); installed as the test set `jfSW_UT` with the game's folders, not yet launched. Its own core compiles; the menus are laid out for 640x480 and the pad does not move their pointer yet. Upstream asks that AI-written changes are not sent as pull requests. See `games/UnrealTournament/BACKLOG.md`. |

### Reference only (no set)

`games/Blood`, `games/PowerSlave` and `games/ShadowWarrior/voxel` hold the readmes of voxel and music packs used with Danik's
NBlood and jfSW sets. `games/Fate` holds the 1996 Fate demo's readme, the Fate-RE byte-identical reconstruction
project's docs and tools, the port (`games/Fate/PORT_PLAN.md`, `games/Fate/STATUS.md`, `games/Fate/build-tools`: the demo on jfbuild, running on the SS1 since 2026-12-02) and the Doom total conversion's readme (`games/Fate/data/FateDoom-readme.txt`).
`extras/SkyboxReplacements` is empty in the repository (data only). Mala Petaka got no port (a Griddle, that is GZDoom 4.14, game: it needs OpenGL and 312 MB of data; its folder
was removed). `games/RocknRollShaolin` holds the port plan for Rock'n Shaolin: Legend of the Seven Paladins 3D (the first Build game;
a C translation of BuildGDX's reimplementation onto jfbuild, `games/RocknRollShaolin/PORT_PLAN.md`, not started).

---

## Layout

| Path | What |
|---|---|
| `ATTRIBUTION.md` | every source, fork, license and upstream pull request |
| `tools/MiSTer_Tools/Defaults.txt` | the wanted OSD and in-game defaults for every set |
| `tools/MiSTer_Tools/catalogue.txt` | a copy of the launcher's catalogue (the ports Danik's database knows) |
| `tools/PullRequests` | the per-upstream patches, `PR_NOTES.md` (what went where, PR text, status), regeneration scripts |
| `shared/Hybrid_MiSTer` | Danik's Hybrid Core Framework (branch mister-build: his main plus the triggers change of the open PR #1). `games/Turok/hybrid`, `games/UnrealTournament/hybrid`, `shared/EDuke32/hybrid`, `games/Doom/hybrid` and `games/ShadowWarrior/jfSW_MiSTer/hybrid` are symbolic links to it |
| `shared/jfbuild` | JonoF's Build engine, the "mister" line plus the pad changes (branch mister-pads). `games/TekWar/jftekwar/jfbuild` and `games/Witchaven/jfwhaven/jfbuild` link to it |
| `shared/EDuke32`, `shared/EDuke32/eduke32`, `shared/EDuke32/settings.cfg` | the EDuke32 core, the engine, the Ion Fury set's EDuke32 settings as they were on the card |
| `games/Doom`, `games/Doom/crispydoom` | the Crispy Doom core and engine (`games/Doom/crispydoom/quickcheck` is upstream's test-data submodule) |
| `games/ShadowWarrior/jfSW_MiSTer` | the jfSW core (`jfsw`, the Shadow Warrior engine, as a submodule pointer to Danik's) |
| `<Game>/<engine>` | the engine forked for a game, next to its set: `games/Turok/turok`, `games/UnrealTournament/surrealengine`, `games/Corridor7AlienInvasion/ec7wolf`, `games/OutRun/cannonball`, `games/Dune2/opendune`, `games/RiseoftheTriad/rottexpr` and `taradino`, `games/Corridor8GalacticWars/jfcorr8`, `games/TekWar/jftekwar`, `games/Witchaven/jfwhaven` |
| `tools/MiSTer_Tools` | the tools repository: `tools/update_all_check_first` (installed by Downloader), `tools/mappings` (the OSD cheats and gamepad spreadsheets and their generators), `tools/perf` (`PERF.md` and the diagnostic reports), `tools/ss1_osd` (`apply_defaults_v2.py`, `dnk_osd_autosave.py`: run on the card), `tools/hybrid_launcher` (reference copies of the launcher scripts), `ss1-game-recommendations` (best-of lists matched against the SS1 library) |
| `games/IonFury/fury.cfg` | the Ion Fury set's game config as it was on the card |

**Inside a game folder** (2026-12-05) every game follows the same layout; the engine projects (`games/Doom`, `shared/EDuke32`,
`games/Turok`, `games/UnrealTournament`, `shared/Hybrid_MiSTer`) keep their own:

| Path | What |
|---|---|
| `<Game>/README.md`, `NOTES.md`, `PORT_PLAN.md`, `STATUS.md` | the port's notes |
| `<Game>/build-tools/` | the scripts that make the set from the game data |
| `<Game>/games/dnk/<set>/` | the set as it goes on the card |
| `<Game>/_Other/` | the menu entry (`dnk-<Game>.mgl`) |
| `<Game>/<engine>/` | the engine fork, where the game has its own (list above) |
| `<Game>/data/` | the original game files, installers, patches and CD images; not in git (only the games' own readmes are) |
| `<Game>/manual/` | the manuals (PDF or scans); not in git |

The build scripts take the game folder as an argument: give them `<Game>/data` (for example
`patch_compass.py AWOL/data/awol.grp <set>`, `make_pbmister.py ExtremePaintbrawl/data <set>`).

The engines came in with their history where it was small (git subtree) and as plain trees where the fork
carried hundreds of megabytes of release zips (EDuke32, Crispy Doom, jfSW). Submodule pointers that remain
(`jfaudiolib` under jftekwar and jfwhaven, `jfsw`, `quickcheck`) are named in the root `.gitmodules`.

**Symbolic links.** The `hybrid` and `shared/jfbuild` entries above are git symlinks. A checkout needs symlink
support: on Windows, Git with `core.symlinks=true` and Developer Mode on (or an elevated shell); on Linux and in
WSL nothing special. Without it those entries come out as small text files holding the link target.

---

## How to use

### Put a set on a MiSTer

1. Install the engine's core and Danik's launcher as his README says (update_all with
   `downloader_danik_hybrid_ports.ini`, run **danik_hybrid_ports** once from the Scripts menu).
2. Copy the game folder's `games/dnk/<Core>_<ID>/` to `/media/fat/games/dnk/<Core>_<ID>/` and its
   `_Other/dnk-<Title>.mgl` to `/media/fat/_Other/`. Make the launcher and the program executable.
3. Put the game's data in the set folder as the set's `README.txt` or `MISTER_README.txt` says. A USB drive works
   too: `/media/usb0/games/dnk/<Core>_<ID>/` (programs stay on the SD card; USB is mounted noexec).
4. Build the program (`shared/EDuke32`, `fury`, `jftekwar`, `rott`, `opendune`, `cannonball`, `games/Turok`...) into the set
   folder. The build scripts are in each `build-tools/` or `tools/`; binaries are not in this repository.
5. Add the game to the launcher's lists: a line in `games/dnk/<Core>/games.txt` and in
   `Scripts/.danik_hybrid_ports/catalogue.txt`. update_all rewrites both files when the official ports
   update, so the lines have to be re-added afterwards.
6. Load the entry from the Other menu. The game's log is `/media/fat/logs/dnk/<set>/<game>.log`.

For a core built here (Turok, SurrealEngine) the `.rbf` goes to `/media/fat/_Other/` and the set folder is
named after the core (`games/dnk/Turok`); `games/Turok/tools/install_core_ss1.sh` does all of it for the SS1.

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
| `TUROK_SOFT_STATS=1`, `TUROK_FPS`, `TUROK_MISTER_MODE`, `TUROK_SOFT_BLUR=1` | Turok: the rasterizer's statistics line, a frame cap, the video mode, the PC port's menu blur (off by default) |
| `SURREAL_MISTER_MODE`, `SURREAL_ARGS` | Unreal Tournament: the video mode, extra engine arguments |

### OSD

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
  2026-12-04, Wolfenstein 3D (`games/Wolf3D/build-tools/patch_ecwolfquicksave.py`). Not yet: TekWar, Witchaven, Witchaven II and Corridor 8 (their
  saves are menus with a slot to pick), PowerSlave (no quick save in the game), Fate and Skilander (no saves at all),
  Dune II, OutRun and Unreal Tournament.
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
  `games/dnk/diagnostics/`. `games/IonFury/games/dnk/dnk-IonFury/build-tools/perf_report.py` turns those into the
  rows of `tools/MiSTer_Tools/tools/perf/PERF.md`.

### Controller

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

### Building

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

Python scripts that need Pillow or openpyxl run with `py -3.14`. The WSL build trees were clones of the former
forks; builds now read the trees in this repository (or a WSL-side copy of them for faster I/O).

---

## Forks and pull requests

The engines were consolidated into this repository on 2026-11-30 and ten forks were deleted (turok-port,
SurrealEngine_MiSTer, cannonball, OpenDUNE, rottexpr, taradino, jfcorr8, crispy-doom, CrispyDoom_MiSTer, and
the private ss1-game-recommendations). A fork stays on github.com/WindyCityJess only while a pull request from
it is open, because a GitHub pull request cannot change its source repository: the change is made here and
cherry-picked onto the fork's `mister-pads` branch. State on 2026-11-30:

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

Repositories that stay for other reasons: WindyCityJess/MiSTer_Tools serves the Downloader database from its
`db` branch (the source of its tools is `tools/MiSTer_Tools` here and is pushed back to it); jfwhaven2 and the
ecwolf forks were not moved. Details and the full fork table: `ATTRIBUTION.md`, `tools/PullRequests/PR_NOTES.md`.

---

## Performance

Target: 59.6 frames a second with 0% frames shown twice at 640x200 (15 kHz), without trading picture quality.
Witchaven and TekWar reach it. Ion Fury measured 52.6 fps before the render thread and PGO build. Electric
Highways went from 7.7 to 32 fps and is still CPU-bound in its scripts. Rise of the Triad measured 8 fps on
11/24 (before later fixes; to be measured again). Turok's software rasterizer does the title screen's 270,000
shaded pixels in 160 ms (6 fps): the pixel path is the whole frame, and specialised combiner loops and
span-wise interpolation are the next step. An LTO build of the EDuke32 engine is prepared but not installed,
pending an A/B test. The table of every report is in `tools/MiSTer_Tools/tools/perf/PERF.md`.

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
- **Turok**: 6 fps; silent; the title screen's PC-port blur is off; the core's OSD button names are still the
  template's "Action 1..7"; one GBI opcode (0xbe) is skipped. The game's own `memset` (returns nothing) must stay
  out of every port build: it broke the C++ runtime's startup on the MiSTer.
- **Unreal Tournament**: never run with game data yet; 320x240 menus laid out for 640x480, no pad pointer in them.
- **Main_MiSTer on the SS1** uses a whole CPU core even at the menu, with no core loaded, so a hybrid game has
  one CPU to itself. Not caused by any core here; unexplained.
- **OSD labels**: fixed in each core's bitstream. "No Clipping" flies in Rise of the Triad; OutRun's cheats wear
  Need for Speed's names; only the first three Cheats entries exist on the ECWolf core.
- **Launcher lists**: update_all rewrites `games.txt` and `tools/MiSTer_Tools/catalogue.txt`; the added games disappear from the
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
- Pull requests upstream are for fixes and features. Layout preferences (d-pad strafes, A/B swaps) stay in the
  build trees.
- Every source gets a row in `ATTRIBUTION.md` when it is added.
- The repository is public: no game data, no binaries, nothing personal; commits carry the noreply identity.
- An engine is edited here; a fork that still backs a pull request gets the change cherry-picked.

---

## Attribution

Hybrid core framework and the cores: [ItsDanik](https://github.com/ItsDanik). Engines: EDuke32, JonoF's jfbuild
and ports, ECWolf and EC7Wolf, Crispy Doom, The Force Engine, rottexpr and Taradino, OpenDUNE, CannonBall,
turok-port, Surreal Engine. Build engine: Ken Silverman (BUILDLIC.TXT applies to everything derived from it).
Every origin, commit and license: [ATTRIBUTION.md](ATTRIBUTION.md). The patches and scripts written here may be
released under GPL-2.0-or-later alongside the engines they modify.

This project was developed with the assistance of AI. See "Made with a massive amount of AI coding" at the top.

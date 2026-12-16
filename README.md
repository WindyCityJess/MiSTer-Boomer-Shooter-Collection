# MiSTer Boomer Shooter Collection

Classic PC shooters on MiSTer FPGA through ItsDanik's **hybrid
cores**: the game runs on the MiSTer's ARM CPU, a small FPGA core shows the picture, plays the sound and
reads the controllers. Everything here was made for one machine, WindyCityJess's Super Station One ("the SS1"),
and the repository is the working folder of that effort, checked in as it is. Since 2026-11-30 it is one
repository: the engines, the cores, the framework and the tools that used to be separate forks live here.

Not everything here is a shooter. The name stuck from where it started, and the collection grew: racers
(OutRun, Moto Racer, The Need for Speed SE, Screamer 1 and 2, Carmageddon), strategy (Dune II), an action
RPG (Diablo) and a MIDI player sit next to the shooters, built the same way.

## Made with AI coding
Handcrafted with love by your friendly neighborhood WindyCityJess, and written, for the most part, by an AI.
WindyCityJess decides what games gets built and how each should behave, tests every build on the real hardware, 
monitors test results and tries to play test each game to the end on normal difficulty (usually with some cheats enabled).

Many people have myriad opinions on the facets of AI.  We're not debating here: You are welcome here, I don't judge. 
- Treat the code as AI-written. It is tested on one machine, by one person, in the games I play. Bugs
  found here are as likely to be the AI's as anyone's.
- Pull requests from this work say so in their description. Projects that do not accept AI-written
  changes (Surreal Engine asks for that) get none.
- Every pull request description ends with "Developed with the assistance of AI.", and every README says so.

**What is here**

- one folder per game under `games/`: the files that turn a hybrid core into a new game "set" (launcher, switches, menu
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
- release zips and archives: ready-to-copy downloads are on the [Releases](https://github.com/WindyCityJess/MiSTer-Boomer-Shooter-Collection/releases) page.

**Compiled programs are here.** Since 2026-12-16 every check-in includes the programs and cores it built, in each
set folder as they go to the card; [BINARIES.md](BINARIES.md) lists each one with its checksum. ItsDanik's released
cores and set folders ("Danik's release" in the games table) are mirrored as he publishes them.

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

One folder per game under `games/`; each has a README with its layout, how it is built and what is open.
State as of 2026-12-06. "Danik's release" means ItsDanik's core and set as he publishes them, mirrored here
unchanged ([shared/DanikDistribution](shared/DanikDistribution/)).

| Game | Core · set | State |
|---|---|---|
| [Ion Fury](games/IonFury/) | EDuke32 · `EDuke32_FURY` | playing; open: half the You Died screen |
| [NAM](games/NAM/) | EDuke32 · `EDuke32_NAM` | playing |
| [WWII GI, Platoon Leader](games/WWIIGI/) | EDuke32 · `EDuke32_WW2GI`, `EDuke32_PLATOONL` | playing |
| [Zombie Crisis](games/ZombieCrisis/) | EDuke32 · `EDuke32_ZOMBIECRISIS` | playing |
| [Duke Nukem 3D with DukePlus](games/DukePlus/) | EDuke32 · `EDuke32_DUKEPLUS` | playing |
| [A.W.O.L.](games/AWOL/) | EDuke32 · `EDuke32_AWOL` | playing; open: slowdown with many enemies, CON crashes |
| [Electric Highways](games/ElectricHighways/) | EDuke32 · `EDuke32_EHIGHWAYS` | playing, 32 fps at best |
| [Borg Nukem](games/BorgNukem/) | EDuke32 · `EDuke32_BORGNUKEM` | playing |
| [Plunder and Pillage (demo)](games/PlunderandPillage/) | EDuke32 · `EDuke32_PLUNDER` | playing |
| [Age of Evil](games/AgeofEvil/) | EDuke32 · `EDuke32_AGEOFEVIL` | playing |
| [Liquidator](games/Liquidator/) | EDuke32 · `EDuke32_LIQUIDATOR` | playing |
| [Extreme Paintbrawl](games/ExtremePaintbrawl/) | EDuke32 · `EDuke32_PAINTBRAWL` | experiment; team AI unverified |
| [Duke Nukem 3D and its add-ons](games/DukeNukem3D/) | EDuke32 · Danik's `EDuke32` set | Danik's release, plus an autoload pack |
| [TekWar](games/TekWar/) | jfSW · `jfSW_TEKWAR` | playing |
| [Witchaven](games/Witchaven/) | jfSW · `jfSW_WHAVEN` | playing |
| [Witchaven II](games/Witchaven2/) | jfSW · `jfSW_WHAVEN2` | playing; open: a stutter report |
| [Corridor 8: Galactic Wars (1996 prototype)](games/Corridor8GalacticWars/) | jfSW · `jfSW_CORR8` | playing; music unconfirmed |
| [Rise of the Triad (rottexpr, Taradino)](games/RiseoftheTriad/) | jfSW · `jfSW_ROTT`, `jfSW_ROTTTARA` | running; pad fixes unverified |
| [Skilander](games/Skilander/) | jfSW · `jfSW_SKILANDER` | runs on the SS1 |
| [Rock'n Shaolin: Legend of the Seven Paladins 3D](games/RocknRollShaolin/) | jfSW · `jfSW_SHAOLIN` | runs; not yet played with a pad |
| [Fate (1996 demo)](games/Fate/) | jfSW · `jfSW_FATE` | runs; no menus, inventory panel or saves yet |
| [The Terminator: SkyNET, Future Shock](games/Terminator/) | jfSW · `jfSW_SKYNET`, `jfSW_FSHOCK` (own engine, xnengine) | playable since 2026-12-06: combat, robots, doors, missions, menus, sound, jeep and HK; sound and music checked by ear 2026-12-07 |
| [Shadow Warrior and its add-ons](games/ShadowWarrior/) | jfSW · Danik's `jfSW` set; the core is here | playing |
| [Corridor 7: Alien Invasion](games/Corridor7AlienInvasion/) | ECWolf · `ECWolf_CORR7` | playing; aiming change unverified |
| [Dune II](games/Dune2/) | ECWolf · `ECWolf_DUNE2` | running; unverified in play |
| [Wolfenstein 3D, Spear of Destiny](games/Wolf3D/) | ECWolf · Danik's `ECWolf` set | playing, with pad and menu changes |
| [Doom, Doom II, Final Doom, Heretic, Hexen, Strife](games/Doom/) | CrispyDoom · Danik's set; the core is here | playing |
| [Freedoom: Phase 1, Phase 2](games/Freedoom/) | CrispyDoom · Danik's set (`freedoom1.wad`, `freedoom2.wad`, the Doom house pad layout) | runs on the SS1 since 2026-12-08 |
| [OutRun (CannonBall)](games/OutRun/) | ReNFS · `ReNFS_OUTRUN` | running; unverified in play |
| [Dark Forces](games/DarkForces/) | TheForceEngine · Danik's set | Danik's release with a rebuilt engine (quick detonator) |
| [Blood, Cryptic Passage](games/Blood/) | NBloodD · Danik's set | playing; core rebuilt with cheats |
| [Redneck Rampage, Rides Again](games/RedneckRampage/) | NBloodD · Danik's set | Danik's release (menu entries here) |
| [PowerSlave (Exhumed)](games/PowerSlave/) | NBloodD · Danik's set | Danik's release (menu entry, pack readmes) |
| [Quake and its mission packs](games/Quake/) | ChocolateQuake · Danik's set | Danik's release |
| [Quake II and its mission packs](games/Quake2/) | YQuake2 · Danik's set | Danik's release |
| [Half-Life, Opposing Force, Blue Shift](games/HalfLife/) | Xash3D · Danik's set | Danik's release |
| [Descent, Descent II](games/Descent/) | DXXRebirth · Danik's set | Danik's release |
| [Carmageddon, Splat Pack](games/Carmageddon/) | Dethrace · Danik's set | Danik's release |
| [Moto Racer](games/MotoRacer/) | OpenMotoRacer · Danik's set | Danik's release |
| [Screamer, Screamer 2](games/Screamer/) | OpenScreamer · Danik's set | Danik's release |
| [The Need for Speed SE](games/NeedForSpeed/) | ReNFS · Danik's set | Danik's release |
| [Turok: Dinosaur Hunter](games/Turok/) | its own core, `Turok` | runs on the SS1, slowly (software rasterizer being optimized) |
| [Unreal Tournament (Surreal Engine)](games/UnrealTournament/) | its own core; test set `jfSW_UT` | installed; first launch pending |

---

## The Pinedra ports

61 menu entries run on [Pinedra](https://pinedra.ai), the MiSTer's fixed-function GPU core, next to their hybrid versions: the engines, the bridge that lets one program run on both cores, the shared OSD, the list of entries by engine, and the frame rates measured on the SS1. **[docs/PINEDRA.md](docs/PINEDRA.md)**

## Crispy Doom's enhancements

Crispy Doom's *Crispness* options (level stats, crosshair, colored HUD, extended automap, jumping, recoil, mirrored corpses, brightmaps...) are in Doom, Heretic, Hexen and Strife, on the hybrid core and on Pinedra. Which games have them, what each game has, and why the other engines cannot: **[docs/CRISPY.md](docs/CRISPY.md)**

## Quality of life enhancements

Every non-Pinedra game is held to one checklist of about 45 quality-of-life features (pad layout, quick save, comfort options, cheats in the OSD, ...). The checklist, the gamepad standard, where each game stands and how it is tested: **[docs/QOL.md](docs/QOL.md)**; the per-game sheet is [tools/qol/QOL_Status.xlsx](tools/qol/QOL_Status.xlsx).

## Layout

| Folder | What |
|---|---|
| `games/` | one folder per game: its menu entry (`_Other/`), set folder (`games/dnk/<set>/`), `build-tools/`, and where the engine was forked for it, the engine's source |
| `shared/EDuke32/` | the EDuke32 core and engine (NAM, WWII GI, Ion Fury and the other EDuke32 games build from it) |
| `shared/jfbuild/` | JonoF's Build engine, shared by the jfSW-core ports |
| `shared/jf-mister-tools/` | the build scripts the jfbuild ports share |
| `shared/Hybrid_MiSTer/` | ItsDanik's hybrid core framework (the cores' `hybrid` links point here) |
| `shared/DanikDistribution/` | the launcher, the SoundFont, and `update.py`, which re-clones Danik's distribution and refreshes his files in every game folder |
| `tools/MiSTer_Tools/` | the tools, OSD cheats and gamepad sheets, performance reports, the scripts that run on the card, `Defaults.txt` (the OSD defaults) and `catalogue.txt` (the launcher's list) |
| `docs/pull-requests/` | the material of the pull requests sent upstream (patches, notes, the scripts that regenerate them) |
| `tools/env.sh`, `tools/env.ps1` | the settings every build and deploy script reads: `EDUKE32` (this folder), `SS1_HOST`, `SCRATCH`; put this machine's values in `local.env` (git-ignored) |
| `docs/` | [using and building](docs/USAGE.md), [forks and pull requests](docs/PULL_REQUESTS.md), [performance](docs/PERFORMANCE.md), [known issues](docs/KNOWN_ISSUES.md) |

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
Hybrid core framework and the cores: [ItsDanik](https://github.com/ItsDanik) (his released cores and sets are mirrored unchanged in the game folders). The Terminator engine follows the format and game-logic notes of [skynet-sdl](https://github.com/nautilusbits/skynet-sdl) (MIT). Engines: EDuke32, JonoF's jfbuild
and ports, ECWolf and EC7Wolf, Crispy Doom, The Force Engine, rottexpr and Taradino, OpenDUNE, CannonBall,
turok-port, Surreal Engine. Build engine: Ken Silverman (BUILDLIC.TXT applies to everything derived from it).
Every origin, commit and license: [ATTRIBUTION.md](ATTRIBUTION.md). The patches and scripts written here may be
released under GPL-2.0-or-later alongside the engines they modify.

This project was developed with the assistance of AI. See "Made with AI coding" at the top.

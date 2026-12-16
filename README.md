# MiSTer Boomer Shooter Collection

Classic PC shooters (and a few racers and strategy games) on MiSTer FPGA through ItsDanik's **hybrid
cores**: the game runs on the MiSTer's ARM CPU, a small FPGA core shows the picture, plays the sound and
reads the controllers. Everything here was made for one machine, WindyCityJess's Super Station One ("the SS1"),
and the repository is the working folder of that effort, checked in as it is. Since 2026-11-30 it is one
repository: the engines, the cores, the framework and the tools that used to be separate forks live here.

## Made with AI coding
Handcrafted with love by your friendly neighborhood WindyCityJess, and written, for the most part, by an AI.
WindyCityJess decides what games gets built and how each should behave, tests every build on the real hardware, 
monitors test results and tries to play test each game to the end on normal difficulty (usually with some cheats enabled).

Many people have myriad opinions on the facets of AI.  We're not debating here: You are welcome here, I don't judge. 
- Treat the code as AI-written. It is tested on one machine, by one person, in the games I play. Bugs
  found here are as likely to be the AI's as anyone's.
- Pull requests from this work say so in their description. Projects that do not accept AI-written
  changes (Surreal Engine asks for that) get none.
- Every commit ends with "Developed with the assistance of AI." so the history is honest line by line.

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
- compiled binaries, release zips, archives, with one exception: ItsDanik's released cores and set folders
  (marked "Danik's release" in the games table), mirrored as he publishes them. Everything else is built from
  the trees here.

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

[Pinedra](https://pinedra.ai) is a fixed-function **GPU core** for the MiSTer: the FPGA draws triangles, and its ARM
driver gives a program OpenGL 1.x, with SDL2 for input and sound. A hybrid core only shows a picture the ARM CPU
has already drawn; on Pinedra the drawing itself moves to the FPGA, so a game with an OpenGL renderer has the CPU
left for its own logic. Pinedra and its own game collection are their author's work and are not in this repository;
what is here is the layer that lets this collection's games run on it, and the ports made with that layer.

**How a port keeps the collection's features.** A game here talks to its core through one small API (`MH_*`,
[shared/Hybrid_MiSTer/hps](shared/Hybrid_MiSTer/hps/)): the pad, the OSD's lines, rumble, messages, quick save on
L4 / R4. On Pinedra a **bridge** (`hps/mister_pinedra.c`) models the hybrid core in the program's own memory, so
the same game code finds the same things there; it reads Pinedra's control block and writes one word of it. A build
made for a hybrid core refuses to start while the Pinedra core is loaded (the two lay out memory differently).
Three kinds of port came out of it:

| Kind | How the picture gets to the screen | Games |
|---|---|---|
| OpenGL 1.x renderer | the game's own GL renderer on Pinedra's driver | Turok, Unreal Tournament (SurrealEngine with a GL1 device written for it), Carmageddon (Dethrace, BRender's GL renderer on a fixed-function path), Ion Fury and the EDuke32 games, Blood and the NBlood games, Half-Life (Xash3D) |
| Software renderer, shown through the GPU | the game's 8-bit or 16-bit frame as one texture (`pinedra/mister_pinedra_present.h`, or the SDL shim `pinedra/mister_pinedra_sdl.h`) | Wolfenstein 3D and its family, Rise of the Triad, Strife and the Doom sets, Shadow Warrior, TekWar, Witchaven, Corridor 7 and 8, Terminator: SkyNET and Future Shock, SiN, Alien Trilogy, Alien Resurrection, Dark Forces, Dune II, OutRun |
| Another port as it is | ItsDanik's hybrid ports on the shim | Moto Racer, The Need for Speed SE, Screamer, Screamer 2, Descent and Descent II |

On the SS1 they are 61 menu entries, `_Other/<name> (Pinedra).mgl`, next to the hybrid ones, listed in
`/media/fat/pinedra/cores.d/boomer_shooter_collection.txt` on the SD card. All of them load one core file: Pinedra's released 125 MHz core with
its OSD text replaced (no compile: the text is one memory block of the bitstream, rewritten with
[Mistral](https://github.com/Ravenslofty/mistral);
[shared/Hybrid_MiSTer/pinedra/corepatch](shared/Hybrid_MiSTer/pinedra/corepatch/)). That text gives every port the
same OSD: a Cheats page (God mode, No clipping, Give all, Full health, Infinite ammo, Next level), Game Speed,
Difficulty, Rumble strength, left and right stick sensitivity, View Bob, and Field of View with a "16:9 Wide" value.
A game acts on the lines it has an answer for; each game's `pinedra/run.sh` says which.

**The 61 Pinedra entries**, by the engine each one runs (Pinedra Collection's own entries are not counted):

| Engine | Entries |
|---|---|
| EDuke32 | [Ion Fury](games/IonFury/), A.W.O.L., Age of Evil, Borg Nukem, Duke Plus, Electric Highways, Liquidator, NAM, Extreme Paintbrawl, Plunder and Pillage, WWII GI, WWII GI Platoon, Zombie Crisis (13) |
| jfbuild ports (jfSW, jfwhaven, jftekwar and the others) | Shadow Warrior, Wanton Destruction, Twin Dragon, Witchaven, Witchaven II, TekWar, Corridor 8, Rock'n Shaolin, Skilander, Fate (10) |
| Crispy Doom / Crispy Strife | Freedoom Phase 1, Freedoom Phase 2, Doom SIGIL, SIGIL II, Doom II No Rest, Doom II Master Levels, Strife (7) |
| NBlood, Rednukem, PCExhumed | Blood, Cryptic Passage, Redneck Rampage, Redneck Rides Again, PowerSlave (5) |
| ECWolf | Wolfenstein 3D, Spear of Destiny, SoD Return to Danger, SoD Ultimate (4) |
| Xash3D | Half-Life, Opposing Force, Blue Shift (3) |
| DXX-Rebirth | Descent, Descent II (2) |
| xnengine | Terminator: SkyNET, Future Shock (2) |
| OpenScreamer | Screamer, Screamer 2 (2) |
| one engine each | [Turok](games/Turok/) (its own), [Unreal Tournament](games/UnrealTournament/) (SurrealEngine), [Carmageddon](games/Carmageddon/) (Dethrace), [SiN](games/SiN/), [Alien Trilogy](games/AlienTrilogy/), [Alien Resurrection](games/AlienResurrection/), Corridor 7 (EC7Wolf), Rise of the Triad (rottexpr), Dark Forces (The Force Engine), Dune II (OpenDUNE), OutRun (CannonBall), Moto Racer (OpenMotoRacer), The Need for Speed SE (ReNFS) (13) |

**Measured on the SS1** (each game's own log, 2026-12-16; DE10-Nano, CPU at 1000 MHz while a game runs):

| Game | Where | On Pinedra | On its hybrid core |
|---|---|---|---|
| Terminator: SkyNET | mission 1 | 60 fps | |
| Carmageddon | first race | 57 to 59 fps | |
| SiN | first level | 37 to 47 fps | |
| Unreal Tournament | DM-Deck16][, four bots | 16 to 21 fps | 8 to 9 fps |
| Alien Trilogy | level 1.1.1 | 28 to 30 fps | |
| Alien Resurrection | intro | 29.6 of its 30 fps | |

Profiling found, among others, an engine fault worth telling: Unreal Tournament's opening level ran at a frame a
second because the engine fired an actor's timer once for every period that had passed in a frame, where Unreal
fires it once a tick; the level's smoke generators then spawned a puff per period, and a slow frame fed itself
(2300 to 5700 puffs alive). One timer event a tick brought it to 6 to 32 fps. The tools for that are in the
tree: `MISTER_FPSLOG=1` (frame rate, level, most numerous actors), Pinedra's own sampling profiler `PND_PROF`, and
each engine's stage timers.

Where to read more: [PINEDRA.md](shared/Hybrid_MiSTer/docs/PINEDRA.md) (the bridge, the guard, how to build a
port), [PINEDRA_QOL.md](shared/Hybrid_MiSTer/docs/PINEDRA_QOL.md) (the checklist port by port, what was seen on the
SS1, the measurements), and each game's `pinedra/` folder (its build and run scripts). The test scripts that start
an entry, press the pad, walk the OSD and take screenshots are in
[shared/Hybrid_MiSTer/pinedra/tests](shared/Hybrid_MiSTer/pinedra/tests/).

---

## Crispy Doom's enhancements

[Crispy Doom](https://github.com/fabiangreffrath/crispy-doom) adds optional enhancements to Doom, all in its
*Crispness* menu (Options > Crispness): crosshairs, level stats, extended automap colors, translucency,
brightmaps, colored status bar numbers, free look, weapon recoil, jumping and more (the full list is in
[crispness.md](games/Doom/crispydoom/docs/crispness.md)). They work in the games that run on the CrispyDoom core,
because that core is built from Crispy Doom's source. Upstream, Heretic, Hexen and Strife got only part of the
menu. This collection is adding the rest wherever the game's engine allows it, with patch scripts in
[games/Doom/build-tools](games/Doom/build-tools) (`patch_crispy_*.py`, run by `build_crispy.sh`).

| Game | Crispness enhancements |
|---|---|
| Doom, The Ultimate Doom, Doom II, Final Doom (TNT, Plutonia), SIGIL, SIGIL II, No Rest for the Living, the Master Levels, Freedoom: Phase 1 and 2 | all of them, as in Crispy Doom |
| Heretic | Crispy Heretic's own, and since 2026-12-16 also Play Sounds in Full Length, the crosshair's Color Indicates Health and Highlight on Target, Extended Automap Colors, Level Stats Format, Colorize Status Bar, Randomly Mirrored Corpses, Weapon Recoil Pitch, Negative Player Health and Allow Jumping (a fourth Crispness page) |
| Hexen, Deathkings of the Dark Citadel | Crispy Hexen's own, and since 2026-12-16 also Play Sounds in Full Length, the crosshair's Color Indicates Health and Highlight on Target, Show Level Stats, Level Stats Format, Show Level Time, Report Revealed Secrets, Extended Automap Colors, Colorize Status Bar, Randomly Mirrored Corpses, Weapon Recoil Pitch and Negative Player Health |
| Strife | Crispy Strife's own, and since 2026-12-16 also brightmaps for walls and flats, Show Level Stats, Level Stats Format, Extended Automap Colors, Randomly Mirrored Corpses, Weapon Recoil Pitch, Negative Player Health and the crosshair's Highlight on Target |

Some of Doom's enhancements are already built into the other games: Heretic and Hexen draw smooth automap
lines, Hexen and Strife have jumping of their own, and in Heretic, Hexen and Strife the player passes over and
under monsters. Not added: Doom-only ones (its sound fixes, its colored blood), brightmaps for Strife's sprites and
weapons, a colorized status bar and crosshair shapes for Strife (its numbers have colored fonts of their own, and
its crosshair is a single picture) and the demo timers (no demo recording on the MiSTer). The full list per game is in
[games/Doom/README.md](games/Doom/README.md). The settings apply on the MiSTer as on the PC, except that
High Resolution, Widescreen and VSync are fixed by the core's resolution on the OSD.

Which cores can take them, core by core (checked 2026-12-16). Crispy Doom's enhancements are code inside its
id Tech 1 engine, so they go wherever a game runs on Crispy Doom's programs, and nowhere else:

| Core | Engine | Crispy Doom's enhancements |
|---|---|---|
| CrispyDoom (hybrid) | Crispy Doom, Heretic, Hexen, Strife | yes: the games above |
| Pinedra: Strife, Doom II Master Levels | Crispy Strife, Crispy Doom (the same source, `games/Doom/pinedra/build_strife.sh`) | yes, with the hybrid builds' new pages (2026-12-16) |
| Pinedra: Freedoom Phase 1 and 2, Doom SIGIL, SIGIL II, Doom II No Rest | moved from Pinedra's PrBoom+ to Crispy Doom on 2026-12-16 (`games/Doom/pinedra/run.sh`) | yes. These entries now start with the hybrid set's settings and saved games; PrBoom+'s saves stay where they were (`games/pinedra/doom/home`), and a line `engine=prboom` in the entry's own `pinedra/settings/<entry>.cfg` (or `PND_PRBOOM` in `games/dnk/Doom_PND/env.sh`) puts it back on PrBoom+ |
| Pinedra Collection's own Doom, Doom II, TNT, Plutonia | PrBoom+ (Pinedra Collection's port, not ours) | no: another engine with its own options; the same games have them on the CrispyDoom core |
| EDuke32, NBloodD, jfSW (Build engine games, Rise of the Triad, the Terminator's xnengine), ECWolf, TheForceEngine, ChocolateQuake, YQuake2, Xash3D, DXX-Rebirth, Dethrace, ReNFS, OpenMotoRacer, OpenScreamer, Turok, Surreal Engine | not id Tech 1 | no: Crispy Doom's code does not fit these engines. Comparable features (a crosshair, level stats, view bob off) are tracked per game under [Quality of life enhancements](#quality-of-life-enhancements) |

## Quality of life enhancements

Every non-Pinedra game here is held to one checklist of WindyCityJess's: about 45 quality-of-life features
modern console ports take for granted, in eight groups (controls and input; saving and progression; display;
navigation and information; inventory and world interaction; pacing; cheats and accessibility; audio and
settings), from twin-stick controls to quick saves and damage indicators. Each game
is checked against each item, and the result is kept in one spreadsheet,
[games/QOL_Status.xlsx](games/QOL_Status.xlsx) (made by `tools/qol/qol_sheet.py`): sheet *Details* has one row
per game and item (Yes / Partial / No / NA, with the evidence), *Matrix* the same as a colored grid, and *Tests*
every gamepad check on the real hardware.

### The checklist

Every item, in brief, with how many of the 56 spreadsheet rows have it (Yes / Partial / No / NA, where NA is a
game the item does not apply to: a racer has no free look, a music player no saves). The game-by-game answers,
with the evidence for each, are in **[games/QOL_Status.xlsx](games/QOL_Status.xlsx)**: sheet *Matrix* is the
checklist as a colored grid (games down, items across), *Details* the same with the evidence, *Tests* the
gamepad checks.

**Controls and input**

| Item | What it asks for | Yes | Partial | No | NA |
|---|---|---|---|---|---|
| Full button remapping | rebind every input, on pads and keyboards, not fixed presets | 15 | 37 | 0 | 4 |
| Twin-stick layout | move on the left stick, look on the right | 44 | 0 | 0 | 12 |
| Dedicated strafing | sideways movement on the left stick or on buttons | 44 | 0 | 0 | 12 |
| View centering | one button snaps the view back to the horizon (R3 here) | 35 | 4 | 2 | 15 |
| Free look and aim assist | full 3D camera control, with optional auto-aim | 27 | 14 | 0 | 15 |
| Inversion, sensitivity, dead zones | per-axis inversion and sensitivity, stick dead-zone tuning | 19 | 31 | 1 | 5 |
| Toggle or hold, auto-run | hold or toggle for run, crouch and aim; auto-run against hand fatigue (L3 here) | 29 | 15 | 0 | 12 |
| Rumble | feedback for hits, recoil and the world, with a strength setting and an off switch | 38 | 11 | 1 | 6 |
| Rumble strength in the OSD | that strength setting on the core's OSD | 15 | 32 | 4 | 5 |
| Stick sensitivity 25% to 300% | left and right stick sensitivity lines on the OSD, the same range in every core | 34 | 16 | 1 | 5 |
| Weapon wheel and quick swap | radial weapon choice, next / previous, a "last weapon" button | 6 | 37 | 0 | 13 |
| Target lock-on | the camera snaps to an enemy (3D action games) | 0 | 1 | 0 | 55 |
| Input buffering, coyote time | a jump pressed a little early still counts; a jump just after a ledge still works | 0 | 1 | 7 | 48 |

**Saving, loading and progression**

| Item | What it asks for | Yes | Partial | No | NA |
|---|---|---|---|---|---|
| Quick save and quick load | one button each, no menus (L4 / R4 here) | 39 | 3 | 2 | 12 |
| Autosaves and checkpoints | saves at level starts, after cutscenes, before bosses | 17 | 8 | 20 | 11 |
| Save slots with details | plenty of slots, each with a screenshot and a time | 3 | 39 | 3 | 11 |
| Save states and rewind | instant snapshots and a few seconds of rewind | 1 | 3 | 46 | 6 |
| Instant restart | back to the last checkpoint at once, after a death or on demand | 11 | 39 | 0 | 6 |
| Level select | replay any level already reached | 10 | 36 | 4 | 6 |
| Point-of-no-return warnings | a prompt before an action locks out earlier areas | 0 | 1 | 0 | 55 |

**Display and visuals**

| Item | What it asks for | Yes | Partial | No | NA |
|---|---|---|---|---|---|
| Full screen and HQ2x by default | the OSD defaults of every set | 48 | 4 | 0 | 4 |
| Launcher screenshot thumbnail | a picture of the game in the launcher | 14 | 0 | 38 | 4 |
| Full-color logo at start | the game's logo while it loads | 50 | 1 | 1 | 4 |
| True widescreen and FOV slider | a wider view, never stretched, and an adjustable field of view | 2 | 33 | 15 | 6 |
| Uncapped or interpolated frame rate | smoother than the original's frame cap | 14 | 27 | 9 | 6 |
| Custom HUD and crosshair | HUD elements switched on and off, HUD size, crosshair choices | 26 | 20 | 2 | 8 |
| Motion-comfort toggles | view bob, screen shake, motion blur and flashes switched off | 25 | 13 | 3 | 15 |
| Brightness, gamma, retro filters | calibration, CRT and scanline filters | 45 | 7 | 0 | 4 |

**Navigation and information**

| Item | What it asks for | Yes | Partial | No | NA |
|---|---|---|---|---|---|
| Detailed automap | keys, exits, objectives and found secrets marked | 16 | 27 | 5 | 8 |
| Fast travel, loop-back levels | warps between found areas, or shortcuts back at the end of a level | 2 | 0 | 0 | 54 |
| Objectives and mission log | the current goals and past instructions on demand | 6 | 4 | 2 | 44 |
| Damage direction indicators | where incoming attacks come from | 15 | 0 | 29 | 12 |
| End-of-level stats | kills, secrets and time at the end of a level | 33 | 5 | 12 | 6 |
| Subtitles and message history | readable text for dialogue and a log of recent messages | 1 | 40 | 2 | 13 |

**Inventory, loot and world interaction**

| Item | What it asks for | Yes | Partial | No | NA |
|---|---|---|---|---|---|
| Auto-open doors, auto-use keys | doors open on contact, keys are used from the inventory | 10 | 32 | 1 | 13 |
| Auto-pickup | ammo and items collected by walking over them | 46 | 0 | 0 | 10 |

**Pacing**

| Item | What it asks for | Yes | Partial | No | NA |
|---|---|---|---|---|---|
| Skippable cutscenes and logos | splash screens and cutscenes can be skipped | 46 | 5 | 0 | 5 |
| Pause anywhere | in play, in boss fights, in cutscenes | 47 | 5 | 0 | 4 |
| Fast-forward | a speed-up for slow travel, dialogue or repetitive scenes | 27 | 1 | 23 | 5 |
| Mid-game difficulty switch | change the difficulty without restarting | 5 | 26 | 17 | 8 |

**Cheats, accessibility, audio and settings**

| Item | What it asks for | Yes | Partial | No | NA |
|---|---|---|---|---|---|
| Cheat menu in the OSD | per-cheat toggles (health, god, slower game, lives) instead of typed codes | 43 | 6 | 1 | 6 |
| Separate audio sliders | music, effects and voices each with its own volume | 40 | 9 | 2 | 5 |
| Persistent per-game settings | controls, display and audio kept per game | 47 | 5 | 0 | 4 |

Counts as of 2026-12-15. The damage direction indicators count as Yes in Half-Life (its own HUD arcs) and the 12
EDuke32 rows (one shared binary, checked in NAM); Blood and Redneck Rampage follow once their builds are tested
on the SS1.

### The gamepad standard

The same layout on every core where the engine allows it (tested with an 8BitDo Pro 2 in D-input mode):

| Control | What it does |
|---|---|
| Left stick / right stick | move and strafe / turn and look (twin-stick), with the d-pad kept for menus |
| R3 | center the view on the horizon |
| L3 | toggle always-run |
| L3 + R3 | aim down the barrel (Build-engine games) |
| L4 / R4 (back paddles) | quick save / quick load |
| A / B | Menu OK / Menu Back in every menu, so a game can be started without a keyboard |
| Start | opens the game's menu in play. Known issue (2026-12-15): on some screens Start activated the highlighted item where A did not. Fixed so far in Dark Forces, Screamer and Moto Racer, where A alone now goes from the title to gameplay; the other games are being checked |
| OSD *Rumble* line | rumble strength (Off, On, Strong) for hits and recoil, in every core |
| OSD *L. Stick* / *R. Stick* lines | stick sensitivity from 25% to 300% |
| OSD *Cheats* page | per-cheat toggles (god, no clipping, full map, all weapons, keys, next level) instead of typed codes |

Every set also starts in full screen with the HQ2x filter, shows a full-color logo while it loads, keeps its
settings per game, and can skip its intro logos and cutscenes.

### Where things stand (2026-12-15)

Counts are out of the 56 rows of the spreadsheet (some are NA: music players, manuals kept for reference).

| Area | Done everywhere or nearly | Partly done | Not started |
|---|---|---|---|
| Controls | twin-stick layout and strafing (44 games), R3 view centering (35), rumble for hits and recoil (37), L3 auto-run (27), stick sensitivity lines (23) | full remapping, inversion and dead zones, weapon wheel | target lock-on, input buffering |
| Saving | L4 / R4 quick save and load (34), autosaves at level starts (17) | save slots with thumbnails, instant restart, level select | save states and rewind |
| Display | full screen + HQ2x defaults (43), full-color logos (50), brightness and filters (45), custom HUD and the projected crosshair (26) | widescreen and FOV, uncapped frame rates, motion-comfort toggles | |
| Navigation | end-of-level stats (33), automaps (16), damage direction indicators (15: the EDuke32 games, Blood, Redneck Rampage) | subtitles and message history, objectives | |
| Pacing | pause anywhere (47), skippable logos and cutscenes (46), Game Speed / fast-forward (26) | mid-game difficulty switch (29) | |
| Cheats and audio | OSD cheat pages (39), separate music / effects volumes (40) | | |

**Damage direction indicators** (2026-12-15): when an enemy hurts the player, a red arrowhead around the
crosshair points to where it stood for three quarters of a second: ahead is up, behind is down, up to four at
once. In the EDuke32 games (Duke Nukem 3D and its add-ons, NAM, WWII GI, Zombie Crisis, A.W.O.L., Age of Evil and
the rest of that family), Blood and Redneck Rampage. Checked on the SS1 in NAM and installed in all 13 EDuke32
sets; Blood and Redneck Rampage were checked the same way and are installed. In the EDuke32 games and Redneck Rampage the console command
`cl_damageindicator 0` turns it off.
Patches: [shared/EDuke32/build-tools/patch_damagedir.py](shared/EDuke32/build-tools/patch_damagedir.py),
[games/Blood/build-tools/patch_blooddmgdir.py](games/Blood/build-tools/patch_blooddmgdir.py),
[games/Blood/build-tools/patch_rrdmgdir.py](games/Blood/build-tools/patch_rrdmgdir.py).

**Game Speed and Difficulty** (2026-12-15): a Game Speed line on the OSD Cheats page (100%, 150%, 200%, 50%,
75%) runs the game's clock faster or slower while a level is played; menus, title pages and demos keep their
pace. In the EDuke32 games, Blood, Redneck Rampage, PowerSlave, Doom / Heretic / Hexen / Strife / Freedoom
(Crispy Doom), Wolfenstein 3D and Spear of Destiny (ECWolf) and Quake. Checked on the SS1: at 200% the EDuke32
games, Blood and Redneck Rampage log "game speed 240 tics a second", and every one of these games starts and
plays. A Difficulty line next to it (As chosen, 1-5) changes the skill during a game: in Blood at once (enemy aim,
speed, attacks and damage), in the EDuke32 games and Redneck Rampage the skill at once and the monsters from the
next level. Patches: [patch_gamespeed.py](shared/EDuke32/build-tools/patch_gamespeed.py),
[patch_middifficulty.py](shared/EDuke32/build-tools/patch_middifficulty.py),
[patch_nbloodspeed.py](games/Blood/build-tools/patch_nbloodspeed.py),
[patch_nblooddifficulty.py](games/Blood/build-tools/patch_nblooddifficulty.py),
[patch_doomspeed.py](games/Doom/build-tools/patch_doomspeed.py),
[patch_ecspeed.py](games/Wolf3D/build-tools/patch_ecspeed.py),
[patch_quakespeed.py](games/Quake/build-tools/patch_quakespeed.py).

**WindyCityJess's priority items, 2026-12-16** (motion comfort, auto-open doors, rumble, quick save):
- The jfSW core (Shadow Warrior, Rise of the Triad, Corridor 8, TekWar, Witchaven, Fate, Rock'n Shaolin, Turok,
  Terminator, the Alien games, SiN, Unreal Tournament) has Game Speed, Difficulty and a **View Bob** On/Off line for
  every game on it; Shadow Warrior, Rock'n Shaolin (head bob) and Fate (weapon bob) read View Bob, Shadow Warrior and
  Corridor 8 read Game Speed and Difficulty. Checked on the SS1: Shadow Warrior logs "game speed 200%".
- Walking into a closed door opens it in Wolfenstein 3D / Spear of Destiny, Corridor 7 and both Rise of the Triad
  ports ([patch_ecautodoor.py](games/Wolf3D/build-tools/patch_ecautodoor.py),
  [patch_rottautodoor.py](games/RiseoftheTriad/build-tools/patch_rottautodoor.py)); switches, secret walls and
  locked doors still need Use.
- PowerSlave rumbles for hits and shots ([patch_exrumble.py](games/Blood/build-tools/patch_exrumble.py)).
- L4 / R4 quick save and quick load in Descent / Descent II, TekWar and Fate.
- Game Speed is measured on the SS1: at 200% Doom, Heretic and Quake log "game clock 2.00x real".

**Corridor 8's menus in Freedoom's look** (2026-12-15): the menu items stay Corridor 8's own; the letters are
Freedoom's red menu font, the selected line has Freedoom's blinking skull and the sliders are its thermometers
(art made from `freedoom2.wad` by [make_freedoom_menu.py](games/Corridor8GalacticWars/build-tools/make_freedoom_menu.py);
Freedoom's BSD licence ships beside it). As in Freedoom, a recorded demo now plays behind the title menu
([patch_c8demo.py](games/Corridor8GalacticWars/build-tools/patch_c8demo.py): the game records a level with
`C8_DEMO_RECORD` and plays it back through its own lockstep input queue; the prototype had no demo at all).

**Launcher pictures** (2026-12-15): Console Mode shows a picture for every collection entry in `_Other`, taken
from each game's own screen on the SS1 ([tools/qol/consolemode_art_capture.sh](tools/qol/consolemode_art_capture.sh),
[consolemode_art_install.sh](tools/qol/consolemode_art_install.sh)).

**Menu and start-up fixes found by the gamepad tests**, among others:
- Descent / Descent II: the pad arrives both as a game controller and as a joystick, so one press reached two
  windows and the Select Starting Level page reopened itself; one press now acts in one window
  ([patch_dxx_menudouble.py](games/Descent/build-tools/patch_dxx_menudouble.py)).
- Screamer: two Enters in one frame read the old page's items and crashed the game; Half-Life, Quake and
  Electric Highways: A did nothing in some menus; Quake and Quake II: the Rumble and stick lines added to
  Danik's cores.
- The pad maps of Descent, Carmageddon, Dark Forces and Need for Speed put each game action on the button the
  core intends ([tools/qol/make_padmap.py](tools/qol/make_padmap.py)), after a generic map turned NFS's
  accelerator into the handbrake.

### How it is tested

On the SS1 itself, with nobody playing: `tools/qol/vpad.py` creates a second, virtual copy of the 8BitDo pad
(uinput) and presses its buttons and sticks from a script, `tools/qol/qol_run.sh` loads a game's menu entry,
runs the presses, takes MiSTer screenshots and goes back to the menu. A game passes when the screenshots show
legible menu text and the game started (a level, walked into) with the pad alone. 20 games pass so far; the
results and screenshots are in the *Tests* sheet. Open: Unreal Tournament ("Press Esc to begin" does not take a
pad button in the test).

---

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
| `tools/PullRequests/` | the material of the pull requests sent upstream |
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

# The Pinedra ports


[Pinedra](https://pinedra.ai) is a fixed-function **GPU core** for the MiSTer: the FPGA draws triangles, and its ARM
driver gives a program OpenGL 1.x, with SDL2 for input and sound. A hybrid core only shows a picture the ARM CPU
has already drawn; on Pinedra the drawing itself moves to the FPGA, so a game with an OpenGL renderer has the CPU
left for its own logic. Pinedra and its own game collection are their author's work and are not in this repository;
what is here is the layer that lets this collection's games run on it, and the ports made with that layer.

**How a port keeps the collection's features.** A game here talks to its core through one small API (`MH_*`,
[shared/Hybrid_MiSTer/hps](../shared/Hybrid_MiSTer/hps/)): the pad, the OSD's lines, rumble, messages, quick save on
L4 / R4. On Pinedra a **bridge** (`hps/mister_pinedra.c`) models the hybrid core in the program's own memory, so
the same game code finds the same things there; it reads Pinedra's control block and writes one word of it. A build
made for a hybrid core refuses to start while the Pinedra core is loaded (the two lay out memory differently).
Three kinds of port came out of it:

| Kind | How the picture gets to the screen | Games |
|---|---|---|
| OpenGL 1.x renderer | the game's own GL renderer on Pinedra's driver | Turok, Unreal Tournament (SurrealEngine with a GL1 device written for it), Carmageddon (Dethrace, BRender's GL renderer on a fixed-function path), Ion Fury and the EDuke32 games, Blood and the NBlood games, Half-Life (Xash3D) |
| Software renderer, shown through the GPU | the game's 8-bit or 16-bit frame as one texture (`pinedra/mister_pinedra_present.h`, or the SDL shim `pinedra/mister_pinedra_sdl.h`) | Wolfenstein 3D and its family, Rise of the Triad, Strife and the Doom sets, Shadow Warrior, TekWar, Witchaven, Corridor 7 and 8, Terminator: SkyNET and Future Shock, SiN, Alien Trilogy, Alien Resurrection, Dark Forces, Dune II, OutRun |
| Another port as it is | ItsDanik's hybrid ports on the shim | Moto Racer, The Need for Speed SE, Screamer, Screamer 2, Descent and Descent II |

On the SS1 they are 69 menu entries, `_Other/<name> (Pinedra).mgl`, next to the hybrid ones, listed in
`/media/fat/pinedra/cores.d/boomer_shooter_collection.txt` on the SD card. All of them load one core file: Pinedra's released 125 MHz core with
its OSD text replaced (no compile: the text is one memory block of the bitstream, rewritten with
[Mistral](https://github.com/Ravenslofty/mistral);
[shared/Hybrid_MiSTer/pinedra/corepatch](../shared/Hybrid_MiSTer/pinedra/corepatch/)). That text gives every port the
same OSD: a Cheats page (God mode, No clipping, Give all, Full health, Infinite ammo, Next level), Game Speed,
Difficulty, Rumble strength, left and right stick sensitivity, View Bob, and Field of View with a "16:9 Wide" value.
A game acts on the lines it has an answer for; each game's `pinedra/run.sh` says which.

Pinedra Collection's launcher lists them too, after its own games, each with its title screen as its picture: a
fork of the launcher, its patches and the 69 pictures are in
[shared/Hybrid_MiSTer/pinedra/collection_launcher](../shared/Hybrid_MiSTer/pinedra/collection_launcher/).

**The 69 Pinedra entries**, by the engine each one runs (Pinedra Collection's own entries are not counted):

| Engine | Entries |
|---|---|
| EDuke32 | [Ion Fury](../games/IonFury/), A.W.O.L., Age of Evil, Borg Nukem, Duke Plus, Electric Highways, Liquidator, NAM, Extreme Paintbrawl, Plunder and Pillage, WWII GI, WWII GI Platoon, Zombie Crisis, and Duke Nukem 3D's add-ons Duke in D.C., Life's a Beach, Nuclear Winter, Duke!ZONE II, Penthouse (18) |
| jfbuild ports (jfSW, jfwhaven, jftekwar and the others) | Shadow Warrior, Wanton Destruction, Twin Dragon, Witchaven, Witchaven II, TekWar, Corridor 8, Rock'n Shaolin, Skilander, Fate (10) |
| Crispy Doom / Crispy Strife | Freedoom Phase 1, Freedoom Phase 2, Doom SIGIL, SIGIL II, Doom II No Rest, Doom II Master Levels, Strife (7) |
| NBlood, Rednukem, PCExhumed | Blood, Cryptic Passage, Redneck Rampage, Redneck Rides Again, PowerSlave (5) |
| ECWolf | Wolfenstein 3D, Spear of Destiny, SoD Return to Danger, SoD Ultimate (4) |
| Xash3D | Half-Life, Opposing Force, Blue Shift, [Gunman Chronicles](../games/GunmanChronicles/) (its game libraries: the open Gunman Chronicles SDK) (4) |
| DXX-Rebirth | Descent, Descent II (2) |
| xnengine | Terminator: SkyNET, Future Shock (2) |
| OpenScreamer | Screamer, Screamer 2 (2) |
| one engine each | [Turok](../games/Turok/) (its own), [Unreal Tournament](../games/UnrealTournament/) (SurrealEngine), [Carmageddon](../games/Carmageddon/) and its Splat Pack (Dethrace), [SiN](../games/SiN/), [Alien Trilogy](../games/AlienTrilogy/), [Alien Resurrection](../games/AlienResurrection/), Corridor 7 (EC7Wolf), Rise of the Triad (rottexpr) and ROTT Taradino (taradino), Dark Forces (The Force Engine), Dune II (OpenDUNE), OutRun (CannonBall), Moto Racer (OpenMotoRacer), The Need for Speed SE (ReNFS) (15) |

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

Where to read more: [PINEDRA.md](../shared/Hybrid_MiSTer/docs/PINEDRA.md) (the bridge, the guard, how to build a
port), [PINEDRA_QOL.md](../shared/Hybrid_MiSTer/docs/PINEDRA_QOL.md) (the checklist port by port, what was seen on the
SS1, the measurements), and each game's `pinedra/` folder (its build and run scripts). The test scripts that start
an entry, press the pad, walk the OSD and take screenshots are in
[shared/Hybrid_MiSTer/pinedra/tests](../shared/Hybrid_MiSTer/pinedra/tests/).

---

Part of the [MiSTer Boomer Shooter Collection](../README.md). This project was developed with the assistance of AI.

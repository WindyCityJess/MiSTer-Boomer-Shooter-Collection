# Pinedra ports: quality-of-life checklist and status

The checklist is `QOL.txt` in the repository's root (WindyCityJess's standard list for every game core). This file
tracks it for the ports on the Pinedra GPU core. "yes" = in the build and seen working on the SS1; "built" = in the
build, not seen yet; "game" = the game's own menu has it; "-" = does not apply; blank = to do.
Started 2026-12-13; update it with every change.

## Ports on the Pinedra core

| Port | Engine | Menu entry | State |
|---|---|---|---|
| Turok | turok-port (Fast3D on GL 1.4) | Turok (Pinedra) | installed, 50 ms a frame |
| Unreal Tournament | SurrealEngine, GL1 device | Unreal Tournament (Pinedra) | installed, 52-60 ms |
| Carmageddon | Dethrace, BRender glrend GL1 | Carmageddon (Pinedra) | installed, 16.7 ms (60 fps) |
| Ion Fury | EDuke32, POLYMOST_GL1 | Ion Fury (Pinedra) | installed, 84 ms in level 2 |
| 12 EDuke32 sets (NAM, WWII GI, the mods) | the same, Duke game | `<name> (Pinedra)` | shared/EDuke32/pinedra; being tested |
| Blood, Cryptic Passage, Redneck Rampage, Rides Again, PowerSlave, Shadow Warrior (+2 add-ons) | NBlood tree, POLYMOST_GL1 | `<name> (Pinedra)` | games/Blood/pinedra; compiles, not run yet |

Not ported yet: Wolf3D family (ECWolf: Wolf3D, Corridor 7, Dune II), Rise of the Triad, Descent (DXX-Rebirth), Dark
Forces (TFE), Half-Life (Xash3D), Doom family beyond Collection's (Crispy: Freedoom...), Quake/Quake II (Collection has
them), jfSW-hosted games (Fate, Shaolin, Skilander, Corridor 8, TekWar, Witchaven 1/2, Terminator, SiN, Alien
Resurrection, Alien Trilogy), Moto Racer, Need for Speed / OutRun, Diablo, Capcom vs SNK 2.

## Checklist by port

| Item (QOL.txt) | Turok | UT | Carmageddon | Ion Fury |
|---|---|---|---|---|
| Button remapping | game (pad binds menu) | game (ini / menu) | game | game |
| Twin-stick layout, strafing | yes | yes | - | yes |
| View centering | yes (R3) | yes (R3) | - | yes (R3) |
| Free look + auto aim / aim assist | game auto aim | yes (pad aim assist) | - | built (cl_autoaim 1) |
| Inversion, sensitivity, deadzones | game (partly) | game (partly) | - | game |
| Toggle / hold, auto-run | walk toggle | | - | game |
| Rumble + intensity + off | yes (OSD Rumble line) | yes | yes | yes |
| Weapon next / previous / last | next, previous | yes (L4 / R4) | - | game |
| Quick save / quick load | yes (L4 / R4) | - (no saves) | - | yes (L4 / R4) |
| Autosaves / checkpoints | game | - | game | game |
| Launcher thumbnail, color logo | | | | |
| Widescreen / FOV | | | | game |
| Uncapped frame rate | yes | yes | 60 cap | yes |
| HUD / crosshair options | | game | game | game |
| Motion-comfort toggles | | game | | game |
| Gamma / filters | | | | game |
| Automap | game | - | game map | game |
| Skippable intros | | | | env (NOINTRO) |
| Pause anywhere | game | game | game | game |
| Mid-game difficulty | | | | |
| OSD cheat menu | mapped, needs the patched core | mapped, needs the patched core | mapped, needs the patched core | mapped, needs the patched core |
| Audio sliders | game | game | game | game |
| Per-game settings kept | yes | yes | yes | yes |

**The OSD cheat menu** needs Pinedra's core with our Cheats page (MiSTer_Tools `tools/pinedra_repatch`; the page is
in `pinedra-gpu` branch `windycityjess/cheats`). The SS1 runs Pinedra's stock core. Until the patched core is on it,
the ports' maps are tested with the bridge's `MISTER_HYBRID_PND_TESTPULSE`.

This project was developed with the assistance of AI.

# Smash T.V.: the quality-of-life list, item by item

The list is the collection's `QOL.txt` (its status for the Pinedra ports: `shared/Hybrid_MiSTer/docs/PINEDRA_QOL.md`).
This is every item of it for Smash T.V., a two-stick arena shooter, in the Pinedra build ("Smash TV (Pinedra)") and
the hybrid build, which are one program. "seen" = seen on the SS1; "PC" = checked on a PC or by script only;
"-" = does not apply to this kind of game.

## Controls and input

| Item | State |
|---|---|
| Full button remapping | not done (the layout is fixed; the MiSTer menu's own button map applies) |
| Modern twin-stick layout | yes: left stick or d-pad moves, right stick fires in its direction (the arcade's two sticks); the four face buttons fire too. Seen (hybrid build) |
| Dedicated strafing | yes by nature: moving and firing are independent |
| View centering, free look, aim assist, target lock-on | - (fixed top view) |
| Inversion, sensitivity, deadzones | - (the arcade sticks are 8-way switches; the stick's threshold is fixed) |
| Toggle / hold, auto-run | - (no run, crouch or aim) |
| Rumble, strength in the OSD | yes: a player's death rumbles; the OSD's Rumble line scales it; a pause stops it. Seen on the SS1 (the call logged); the quiet pause confirmed by WindyCityJess |
| Weapon wheel, quick swap | - (weapons are pickups); the cheat "Next weapon" gives the next one |
| Input buffering, coyote time | - (no jumps) |
| Stick sensitivity 25 to 300 % | - (digital directions) |

## Saving and progress

| Item | State |
|---|---|
| Quick save / quick load | yes: **L4 saves, R4 loads** (keyboard F5 / F8); the pause menu has the same as "Save game" and "Load saved game" for a pad without paddles. One slot per playfield and sound mode, a file on the card (`data/quick-*.sav`), so a saved game is still there after the MiSTer was off. Seen on the SS1 with a scripted pad: L4, R4, both menu lines, and R4 after a new start of the game loading the game saved before. PC: a loaded game continues frame for frame, also when loaded by a new run of the program |
| Autosaves, checkpoints | high scores and the game's adjustments are kept (CMOS file); the machine at the title page is kept for the fast start |
| Several slots with pictures | not done (one slot) |
| Save states and rewind | the quick save is a save state of the whole machine; no rewind |
| Instant restart | yes: Restart Game in the pause menu. PC |
| Level select | not done ("Call off the room's waves" gets through rooms) |
| Point-of-no-return warnings | - |

## Display

| Item | State |
|---|---|
| Skip maker's start-up animations | yes: the board's half-minute self test is skipped by the fast start; the game's own title and story stay. Seen |
| Full screen by default | yes: the entry's saved state, as the other Pinedra entries. HQ2x: the Pinedra core has no scandoubler |
| Launcher thumbnail | yes: the title page, `pictures/smash_tv.png`, installed |
| Full color logo at start | yes on the hybrid core (seen); the Pinedra bridge shows the loading text |
| True widescreen | yes: smashport's 16:9 playfield (547 x 256, a real wider arena), the default; Arcade 4:3 in the pause menu. Seen. A field-of-view slider does not apply |
| Uncapped frame rate | - (the arcade's 54.7 frames a second, every one shown) |
| HUD and crosshair | no crosshair (removed 2026-12-18: it did not point where the shots go) |
| Motion comfort | - (no view bob or shake to switch) |
| Brightness, gamma, filters | Picture in the pause menu: Sharp, Smooth, Enhanced (every line twice, then the GPU's blending: sharp and smooth; the default on Pinedra). Seen on the SS1: Enhanced and Sharp both show every frame (game work 15.8 to 16.9 ms and 13.5 to 14.3 ms of 18.3) |

## Navigation and information

| Item | State |
|---|---|
| Automap, fast travel, mission log, subtitles | - (the game shows its own room map between rooms) |
| Damage direction indicators | - (top view) |
| End-of-level stats | the game's own bonus pages; "Bonus skip" in the pause menu shortens them |

## World

| Item | State |
|---|---|
| Auto-open doors, auto-pickup | the game's own (prizes are picked up by touch) |

## Pacing

| Item | State |
|---|---|
| Skippable cutscenes and logos | fast start (above); Start skips the game's own pages as in the arcade |
| Pause anywhere | yes: Start during play; both stick clicks together anywhere, also in attract mode and on the pages where Start starts or joins a game; keyboard P. The whole machine stands still. Seen on the SS1: a pause in play, and both stick clicks of a scripted pad in attract mode, the menu walked to the Cheats page, God Mode switched, Start resuming |
| Fast-forward / turbo, slower speed | yes: Game Speed 50 to 200 % on the Cheats page. PC |
| Mid-game difficulty | not done (the game's operator menu has the difficulty: keyboard F2) |

## Cheats

| Item | State |
|---|---|
| Dedicated cheat menu with a switch per cheat | yes: the pause menu's Cheats page (God Mode, Unlimited Ammo, Infinite Lives, Game Speed, Next weapon, Call off the room's waves), and the MiSTer menu's Cheats page. The page seen on the SS1. [CHEATS.md](CHEATS.md) |

## Audio and settings

| Item | State |
|---|---|
| Separate audio sliders | yes with the recorded sound: Music, Effects, Voices in the pause menu. PC |
| Settings kept per game | yes: playfield, picture, new weapons, bonus skip, sound mode and the three volumes are files in the set's data folder |

---

Part of the [MiSTer Boomer Shooter Collection](../../../README.md).

This project was developed with the assistance of AI.

## The Xbox 360 release's entry ("Smash TV X360 (Pinedra)", 2026-12-19)

The items of QOL.txt that fit a twin-stick arcade shooter, and how this entry has them (tested on the SS1 by
script and with a pretend 8BitDo pad pressing the real buttons; not yet played by hand):

| Item | In this entry |
|---|---|
| C8 Rumble | a lost life (strong) and explosions (short); the console program has none of its own. Menu: Rumble on/off |
| C13 Stick sensitivity | the collection core's OSD lines, through the library (as every Pinedra entry) |
| S1 Quick save / load | L4 saves, R4 loads; also in the pause menu; one slot on the card |
| D1 Defaults | full screen, the picture smooth (the menu's Picture: sharp or smooth) |
| D4 Widescreen | the release's picture is the arcade's 400 x 256, shown over the whole screen |
| D8 Brightness | the pause menu's Brightness, 50 to 150 % |
| P1 Skippable logos | the console's logos and menus are stepped through fast by themselves |
| P2 Pause anywhere | Start in a game; both stick clicks anywhere; the MiSTer menu pauses too |
| A1 Cheat menu | the pause menu's Cheats page: God mode, Infinite lives, Unlimited ammo, Give next weapon, Next room |
| U2 Persistent settings | sound levels, picture, brightness, frame skip, rumble and the cheats are kept (save/x360.cfg) |

Not applicable to this game: C7 (run toggle), D7 (motion comfort), I1 / I2 (doors, pickups: walking over is the game).

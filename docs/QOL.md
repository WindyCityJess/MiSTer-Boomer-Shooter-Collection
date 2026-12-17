# Quality of life enhancements


Every non-Pinedra game here is held to one checklist of WindyCityJess's: about 45 quality-of-life features
modern console ports take for granted, in eight groups (controls and input; saving and progression; display;
navigation and information; inventory and world interaction; pacing; cheats and accessibility; audio and
settings), from twin-stick controls to quick saves and damage indicators. Each game
is checked against each item, and the result is kept in one spreadsheet,
[tools/qol/QOL_Status.xlsx](../tools/qol/QOL_Status.xlsx) (made by `tools/qol/qol_sheet.py`): sheet *Details* has one row
per game and item (Yes / Partial / No / NA, with the evidence), *Matrix* the same as a colored grid, and *Tests*
every gamepad check on the real hardware.

## The checklist

Every item, in brief, with how many of the 56 spreadsheet rows have it (Yes / Partial / No / NA, where NA is a
game the item does not apply to: a racer has no free look, a music player no saves). The game-by-game answers,
with the evidence for each, are in **[tools/qol/QOL_Status.xlsx](../tools/qol/QOL_Status.xlsx)**: sheet *Matrix* is the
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
| Instant restart | back to the last checkpoint at once, after a death or on demand | 35 | 15 | 0 | 6 |
| Level select | replay any level already reached | 11 | 35 | 4 | 6 |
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
| Motion-comfort toggles | view bob, screen shake, motion blur and flashes switched off | 26 | 12 | 3 | 15 |
| Brightness, gamma, retro filters | calibration, CRT and scanline filters | 45 | 7 | 0 | 4 |
| Company logos skipped | publisher, developer and maker logos at start skipped; story intros kept (each skip has a switch to bring the logo back) | 45 | 0 | 0 | 1 |

**Navigation and information**

| Item | What it asks for | Yes | Partial | No | NA |
|---|---|---|---|---|---|
| Detailed automap | keys, exits, objectives and found secrets marked | 16 | 27 | 5 | 8 |
| Fast travel, loop-back levels | warps between found areas, or shortcuts back at the end of a level | 2 | 0 | 0 | 54 |
| Objectives and mission log | the current goals and past instructions on demand | 6 | 4 | 2 | 44 |
| Damage direction indicators | where incoming attacks come from | 15 | 0 | 29 | 12 |
| End-of-level stats | kills, secrets and time at the end of a level | 33 | 6 | 11 | 6 |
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

## The gamepad standard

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

## Where things stand (2026-12-15)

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
Patches: [shared/EDuke32/build-tools/patch_damagedir.py](../shared/EDuke32/build-tools/patch_damagedir.py),
[games/Blood/build-tools/patch_blooddmgdir.py](../games/Blood/build-tools/patch_blooddmgdir.py),
[games/Blood/build-tools/patch_rrdmgdir.py](../games/Blood/build-tools/patch_rrdmgdir.py).

**Game Speed and Difficulty** (2026-12-15): a Game Speed line on the OSD Cheats page (100%, 150%, 200%, 50%,
75%) runs the game's clock faster or slower while a level is played; menus, title pages and demos keep their
pace. In the EDuke32 games, Blood, Redneck Rampage, PowerSlave, Doom / Heretic / Hexen / Strife / Freedoom
(Crispy Doom), Wolfenstein 3D and Spear of Destiny (ECWolf) and Quake. Checked on the SS1: at 200% the EDuke32
games, Blood and Redneck Rampage log "game speed 240 tics a second", and every one of these games starts and
plays. A Difficulty line next to it (As chosen, 1-5) changes the skill during a game: in Blood at once (enemy aim,
speed, attacks and damage), in the EDuke32 games and Redneck Rampage the skill at once and the monsters from the
next level. Patches: [patch_gamespeed.py](../shared/EDuke32/build-tools/patch_gamespeed.py),
[patch_middifficulty.py](../shared/EDuke32/build-tools/patch_middifficulty.py),
[patch_nbloodspeed.py](../games/Blood/build-tools/patch_nbloodspeed.py),
[patch_nblooddifficulty.py](../games/Blood/build-tools/patch_nblooddifficulty.py),
[patch_doomspeed.py](../games/Doom/build-tools/patch_doomspeed.py),
[patch_ecspeed.py](../games/Wolf3D/build-tools/patch_ecspeed.py),
[patch_quakespeed.py](../games/Quake/build-tools/patch_quakespeed.py).

**WindyCityJess's priority items, 2026-12-16** (motion comfort, auto-open doors, rumble, quick save):
- The jfSW core (Shadow Warrior, Rise of the Triad, Corridor 8, TekWar, Witchaven, Fate, Rock'n Shaolin, Turok,
  Terminator, the Alien games, SiN, Unreal Tournament) has Game Speed, Difficulty and a **View Bob** On/Off line for
  every game on it; Shadow Warrior, Rock'n Shaolin (head bob) and Fate (weapon bob) read View Bob, Shadow Warrior and
  Corridor 8 read Game Speed and Difficulty. Checked on the SS1: Shadow Warrior logs "game speed 200%".
- Walking into a closed door opens it in Wolfenstein 3D / Spear of Destiny, Corridor 7 and both Rise of the Triad
  ports ([patch_ecautodoor.py](../games/Wolf3D/build-tools/patch_ecautodoor.py),
  [patch_rottautodoor.py](../games/RiseoftheTriad/build-tools/patch_rottautodoor.py)); switches, secret walls and
  locked doors still need Use.
- PowerSlave rumbles for hits and shots ([patch_exrumble.py](../games/Blood/build-tools/patch_exrumble.py)).
- L4 / R4 quick save and quick load in Descent / Descent II, TekWar and Fate.
- Game Speed is measured on the SS1: at 200% Doom, Heretic and Quake log "game clock 2.00x real".

**Corridor 8's menus in Freedoom's look** (2026-12-15): the menu items stay Corridor 8's own; the letters are
Freedoom's red menu font, the selected line has Freedoom's blinking skull and the sliders are its thermometers
(art made from `freedoom2.wad` by [make_freedoom_menu.py](../games/Corridor8GalacticWars/build-tools/make_freedoom_menu.py);
Freedoom's BSD licence ships beside it). As in Freedoom, a recorded demo now plays behind the title menu
([patch_c8demo.py](../games/Corridor8GalacticWars/build-tools/patch_c8demo.py): the game records a level with
`C8_DEMO_RECORD` and plays it back through its own lockstep input queue; the prototype had no demo at all).

**Launcher pictures** (2026-12-15): Console Mode shows a picture for every collection entry in `_Other`, taken
from each game's own screen on the SS1 ([tools/qol/consolemode_art_capture.sh](../tools/qol/consolemode_art_capture.sh),
[consolemode_art_install.sh](../tools/qol/consolemode_art_install.sh)).

**Menu and start-up fixes found by the gamepad tests**, among others:
- Descent / Descent II: the pad arrives both as a game controller and as a joystick, so one press reached two
  windows and the Select Starting Level page reopened itself; one press now acts in one window
  ([patch_dxx_menudouble.py](../games/Descent/build-tools/patch_dxx_menudouble.py)).
- Screamer: two Enters in one frame read the old page's items and crashed the game; Half-Life, Quake and
  Electric Highways: A did nothing in some menus; Quake and Quake II: the Rumble and stick lines added to
  Danik's cores.
- The pad maps of Descent, Carmageddon, Dark Forces and Need for Speed put each game action on the button the
  core intends ([tools/qol/make_padmap.py](../tools/qol/make_padmap.py)), after a generic map turned NFS's
  accelerator into the handbrake.

## How it is tested

On the SS1 itself, with nobody playing: `tools/qol/vpad.py` creates a second, virtual copy of the 8BitDo pad
(uinput) and presses its buttons and sticks from a script, `tools/qol/qol_run.sh` loads a game's menu entry,
runs the presses, takes MiSTer screenshots and goes back to the menu. A game passes when the screenshots show
legible menu text and the game started (a level, walked into) with the pad alone. 20 games pass so far; the
results and screenshots are in the *Tests* sheet. Open: Unreal Tournament ("Press Esc to begin" does not take a
pad button in the test).

---

Part of the [MiSTer Boomer Shooter Collection](../README.md). This project was developed with the assistance of AI.

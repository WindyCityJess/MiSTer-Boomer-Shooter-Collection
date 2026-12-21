# Alien Syndrome: the port compared with the original running

Until 2026-12-20 everything in the port came from reading the game's program and data. On that day the original
was run in PCSX2 (USA disc, `AS.ELF`, CRC 61B25A84) next to the port's PC build, and the two were compared by
picture and by number. This document says how, what was found, and what was changed. The first part covers
stage 1, its boss and the screens around it; stages 2 to 7 follow in their own section. Sound, two players and
the ending scenes have not been compared yet (see the end).

## How the original was driven and measured

Nothing here sends keys to a window.

- **Memory**: PCSX2's PINE socket (port 28011) reads and writes the game's memory. The addresses are the ones
  in the other documents (`logic_stage_player.md`): game flags `0x3DFE24`, clock `0x3DFE2C`, the player
  structure at `*0x3E016C + 0xA0` (lives `+8`, hit points `+0x45C`, position `+0x3FC`, score `+0x3DC`,
  rescued `+0x3C8`, invulnerability timer `+0x440`), the enemy list at `*0x3E0170 + 4` (node `+4` next,
  `+0x1C` position, `+0x7C` hit points), the camera work at `*0x3E0164`.
- **Pad**: a patch file sends the game's one pad read per frame (`jal scePad2Read` at `0x126C88`) to a stub
  at `0xF8000` that copies the buttons and sticks from `0xF7F00`, which the test script writes, and counts
  its calls in `0xF7F10`. That count is the **game's frame number**, so pictures of the original and the
  port can be taken at the same frame.
- **Pictures**: `PrintWindow` on the emulator's window (software renderer, 4:3), scaled to 640 x 480.
- **Shortcuts through a stage**: the script keeps the invulnerability timer up, puts the player onto each
  prisoner (the places are the port's stage table: the same world coordinates), then into the exit box, and
  cuts the boss's hit points to 1.
- The port side: `data/cmp_*.sh` run the PC build with the same inputs, pictures at given frames
  (`AS_SHOTAT`) and one telemetry line per change (`AS_TELE=1`).

The scripts are not part of the repository (they hold local paths); the method above is all there is to them.

## What matched without change

| Checked | Original | Port |
|---|---|---|
| Walking speed | 7.0 per frame; stick right = +x, up = -z | the same |
| Stage 1, NORMAL: clock, quota, hit points | 10800 frames, 10 of 16, 85 | the same |
| Standing still from the start: damage | 10 per hit, one hit per 121 frames (120 frames of invulnerability) | the same |
| First hit, standing still | 718 frames after the clock starts (487 when firing left all the time) | 634 |
| Pink Slimes | 57, 3 hit points, radius 128, 5 per frame | the same |
| Rescue chain | 100, 200, ... 1000 = 5,500 for ten | the same |
| Time for the boss room | +2,700 frames | the same |
| Boss 1 | 100 hit points at (0, 110, 0), +100,000 | the same |
| Result | time 109,500 for 365 s left, rescue 200 each, kill 100, combo 100 each, rank A 200,000 | the same formula |
| Stage and boss room geometry, game camera in the stage, HUD positions | | within a pixel or two |
| Boss entry demo: cameras and their lengths (128 + 192 + 80 + 32 frames) | | the same |

## What differed, and what was done

| # | Original | Port before | Now |
|---|---|---|---|
| 1 | Rooms are dark: the files' vertex colors are used as they are | every vertex color doubled ("128 is full"): 1.7 times too bright | colors as they are; the floor's brightness now matches within about 3 % |
| 2 | Slimes shine: a second texture (`enm01AniA/B/C`) is added and scrolls; players, bosses and the stage 3 and 6 enemies have environment maps | none of it drawn | RenderWare material effects carried in the model files (trailer `MFX1`) and drawn as a second pass; slimes match by color statistics; the environment map at half its coefficient matches the boss 1 demo model (mean red 94.0 against 93.5) |
| 3 | Life icons are the spare lives (3 lives, 2 icons) | 3 icons | spare lives |
| 4 | 94 frames from a death to the new life | 121 | 94 |
| 5 | Out of lives: the view darkens, CONTINUE? with a count 9 to 0 (a second each) and PRESS START BUTTON, no HUD; both score fields read GAME OVER first; no answer: GAME OVER on black, then the title | GAME OVER / CONTINUE? YES NO and a small number | as the original, placed from the pictures |
| 6 | Continue: the game goes on where it stopped (enemies and clock as they were), 3 lives, score = number of continues | the stage started again | goes on in place (after a time over the stage still starts again: there is no clock left) |
| 7 | Stage start: the fly-by shows the red path walkers walking; the player kneels at the time bomb, stands up after the fly-by; then the HUD and THE TIME BOMB IS SET !; the clock starts 770 frames after the fly-by began (592 to the end of the intro flag, 178 more) | no enemies in the fly-by, the player stood (and blinked), no text, clock from frame 462 | walkers near the camera's view walk; animations `bomset01` / `bomset02`; text; the same frame counts |
| 8 | Boss entry demo of stage 1 shows the three rings of slimes around the boss | only the demo's own model | rings drawn |
| 9 | The demos' "overlay" is a trail: each finished picture is laid over the next | one held picture (a double image) | trail |
| 10 | Boss fight camera stands at about 2,400 from its target a second into the fight | had run out to its 5,000 limit during the demo: the boss looked half the size | starts from 1,800 after the demo; the framing now matches (even the first wave of balls is in the same places at frame 700) |
| 11 | Title, menus, pause: framed panels, slanted headers, hint bars; EASY / NORMAL / HARD only; ranking of eight per difficulty with a default table (5,000,000 MSR ... 250,000 A/S); TOP starts at 5,000,000 | plain bars placed by eye; RETRO and the mode menu always there; top five | rebuilt from the pictures and the game's own pieces; the extras show after the game has been finished once (`unlock.txt`) or with `AS_UNLOCK=1` |

## Seen in the original, not in the port yet

- The result screen's frame, lettering and name entry (in work).
- The boss gauge fills up from empty at the start of the fight.
- A rescue shows the prisoner's gift as a word over the points (`LIFE UP`), and a ring of light turns around
  the player.
- `GO TO THE EXIT` first appears in the middle of the screen and then settles above the gauge.
- The balls of boss 1 leave a pink haze behind them.
- A `NOW LOADING` screen between the scenes (the port loads without one).
- After a game over the original shows its memory card notice before the title; the port has no memory card
  screens by design.
- 2PLAYERS is gray without a second pad.

## Stages 2 to 7

The same procedure for every further stage: the start with no input (fly-by pictures at fixed frames, the first
hits), a tour by teleport (five places, the rescues, the exit), the boss's entry demo, a stretch of the fight,
the boss's death demo and the result screen.

Matched in every stage: the clock (10,800 on NORMAL), the quota of 10, the start position, the enemy kinds with
their hit points, radii and speeds, the rooms' geometry and brightness, ten rescues = 5,500, the cameras of the
boss demos frame for frame, and the result's formula (for example stage 2: time 104,100 + rescue 2,000 + kills
200 + combo 600 + rank A 200,000 = 306,900).

Differed, and changed:

| What | The original | The port had | Now |
|---|---|---|---|
| Grating and glass floors (one texture with transparent texels per stage map and in the boss rooms) | blended over what lies below: machinery and blue lamps under stage 2, stars under the glass of stage 4 | opaque over black; in stage 5 the player vanished under the glass | the scene format carries texture alpha (`build-tools/rw2bench.py`), drawn in a blended pass after the models (`AS_NOFLOORALPHA=1` turns it off). On the MiSTer no measurable cost (stage 2: 47.7 fps with, 47.3 without) |
| Stage start | 70 black frames, cuts at 160 / 250 / 340, last shot ends at 532, flag off 592, text from 650 to 770 | the shots ran 70 frames early; half brightness until the clock | lead-in of 70 frames, fade stepped |
| Enemies before the clock | they move from the end of the intro (stage 4: first hits at clock +159 / +280 / +423) | held until the clock (+337) | run from the intro's end, nobody is hurt before the clock (+158 / +279 / +434) |
| Boss beaten | the death demo starts 2 frames after the last hit point | 40 frames | 2 |
| Models with several separately bound parts (stage 4 nest, stage 6 boss in fight and demos) | a flower seen from above; the boss as in the fight | parts in the wrong places: the converter gave every bone the bind matrices of the last skinned part | `build-tools/rwchar.py` fixed, the models made again |
| Falling into a pit (stage 3) | 40 frames | 50 | 40 |
| Stage 2 boss: the parasite's bullets | small, dim yellow-green | the humans' purple | (192, 255, 64) at half strength |
| Stage 2 boss: death demo's blood | from the demo's first frame | after the shots | from the first frame (stages 1, 2, 5) |
| Stage 3 boss demos | the 80 eggs stand in both; a gray dust cloud; after the death demo's shots the boss is gone and the picture goes white-yellow | no eggs, a red cloud, the boss stayed | as the original |
| Stage 4 boss | the shell sits on the body | hung small beside the head | drawn with skeleton node 1 |
| Stage 5 boss | no white flash when it breaks through; blood bursts are a bright red haze; death demo 771 frames | a white flash; dark smoke; 1,000 frames | no flash, additive blood sprite, 740 frames |
| Stage 6 boss | the green sac is dark in the entry demo | bright | turned down in the entry demo |
| Stage 7 | clock 10,800; the entry demo has a lead-in of 45 frames with a fade; no result panel and no bonus after the boss: the empty room from above with the score and the name entry for about 730 frames, then the ending | 13,500; no lead-in; STAGE 7 CLEAR panel with 313,800 of bonuses | as the original |

Seen in stages 2 to 7 and still different:

- Stage 2: the lamps under the floor blink; the mortar's muzzle flash is larger; the blood cloud is brighter and
  wider.
- Stage 3: a cyan trail at the boss's eyes in its entry demo; the gray cloud is thicker; the eggs shine more; a
  dark red pole stands before the camera in the port's fly-by only.
- Stage 4: the death demo's rays reach the picture's edges; the port leaves red splashes on the floor at its start;
  the wide laser was seen but not compared.
- Stage 5: the blood burst is too strong in its first frames (mean red 178 against 91); the death demo's head has
  dark ridges; the pools glow brighter.
- Stage 6: the sac is bright early in the fight and dark later (rule not found); the boss jumps farther from the
  player early on (camera distance up to 4,416 against 3,201); the death explosion is a white silhouette in a dark
  red cloud; the vomit cloud was not compared.
- Stage 7: the fight's camera stands at 2,037 against the port's 2,215.
- The boss attacks were compared by a few pictures each, not attack by attack. The port's stage 3 boss was only
  seen through test switches, since the port's autopilot neither gets through stage 3 nor beats that boss.

## Not compared yet

The escape and ending scenes, the staff roll, two players, the sound (the emulator was muted; nothing was
listened to), and the opening scene frame by frame.

---

Part of the [MiSTer Boomer Shooter Collection](../../../README.md). This project was developed with the assistance of AI.

# Alien Syndrome: the port compared with the original running

Until 2026-12-20 everything in the port came from reading the game's program and data. On that day the original
was run in PCSX2 (USA disc, `AS.ELF`, CRC 61B25A84) next to the port's PC build, and the two were compared by
picture and by number. This document says how, what was found, and what was changed. The first part covers
stage 1, its boss and the screens around it; stages 2 to 7 follow in their own section; then the scenes between
the stages and the ending, two players, and the sound (compared by its events: nothing was listened to).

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

## The scenes between the stages, the ending and the staff roll

Reached in the original by writing the stage number at the player select, taking the quota by teleport and
cutting the boss's hit points; pictures every 10 or 20 game frames, set against the port's scene pictures at
the same frames.

The flow, in the original's frames: the result screen stays until a button (it was still up 5,290 frames in);
then about 220 frames of black with NOW LOADING, the escape (680 frames with its fades), about 70 black frames,
the approach to the next stage (1,000 frames, Start skips it: the music's fade-out call came 100 frames after the
tap), black and NOW LOADING again, the stage's start. After the last boss: the score screen 730 frames, loading,
ending scene 1 (636 frames and 60 of fade to black), about 120 black frames, ending scene 2 (504 frames, 180 of
fade to white, then about 330 more frames of white), the staff roll (11,050 frames), then the memory card
question and the title. Start, Circle and Cross change nothing in the two ending scenes (the staff roll began on
the same frame as in the untouched run). Start in the escape ends it and skips the approach after it; Start in
the staff roll ends it after a 120-frame fade; Circle, Cross, Triangle, Square and R1 held do not change the
roll's speed (the port's fast forward was its own and is gone).

| What | The original | The port had | Now |
|---|---|---|---|
| The escape's blast (frame 120) | rays for 30 frames, a white flash of a few frames, a ball of fire with dark debris that is white-yellow until about frame 400 and red-brown and gone by 470; the picture smears (the last picture laid over the new one); the bars stay black | the whole screen white, bars too, for 360 frames | the game's Explode effect (rays, glow, eight smoke bursts, debris triangles), the smear, a 4-frame flash; pictures match in shape and timing, with fewer debris pieces |
| The players' ship | two long, bright cyan exhaust trails and a large glow at the engines (approach, escape, the title's scene) | two small glows | a 32-point ribbon per engine and larger glows |
| Letterbox bars (every demo and scene) | 64 of the game's 448 lines: 68 of 480 | 56 of 480 | 68.6 |
| Ending scene 2 | through the window: space and a blue planet; the glass is a faint sheen | a gray-white sheet over the window: the scene file had lost the glass texture's alpha | `end2_w.bin` made again with texture alpha: the same picture |
| Ending scene 1's door | its two leaves slide apart as the camera reaches it and are seen at the picture's edges for about 30 frames | the door vanished 16 frames before the camera reached it (the port's culling of the figures took the three-node door for a figure) | drawn always: the scene matches at 8-frame steps (the door a slit at scene frame 259, half open at 267, the crowd in full at 299) |
| After ending scene 2 | about 330 frames of white before the staff roll | none | 330 |
| Staff roll: start | 120 white frames, 120 frames out of the white, the dedication typed out at mid-screen (a letter every 3 frames from counter 366, a cursor after it); at counter 720 the music, the picture fades over 180 frames, the roll starts | the lines came up from the bottom from frame 360, music at 360, the picture stayed | as the original |
| Staff roll: look | picture 640 wide (lines 64 to 384 of 448), all text white, lines only inside that band; from counter 2700 a faint, slowly brightening star field across the band | picture 512 wide, yellow headings, text over the whole screen, the second picture as a small square | as the original |
| Staff roll: end | the last two lines stop at mid-screen until counter 10800; no score lines; the music (BGM13) plays once | score lines added, the music started over | as the original |
| Result screen left alone | after 600 frames the name becomes SEG; the screen waits | took the letters as they stood after 3,600 frames and went on | SEG after 600; waits (test runs with a script or the autopilot still go on after 3,600) |
| Time over | (its first 236 frames were not caught) eight blasts in 60 frames while the picture goes white, then the stage starts again from its approach scene | TIME OVER for 180 frames, the stage put back at once | TIME OVER as before, then the blasts, the white and the approach |

Matched without change: the cameras and cuts of the approach (title from frame 60, message 200 to 900, cut at
696), the escape's camera and length, both ending scenes' cameras, cuts and figures frame for frame, the fades
(10 frames in and out; to black over 60; to white over 180), and the staff roll's speed (a line in 70 frames) and
end (counter 10800 and a 120-frame fade).

Still different: the escape's debris is 640 dark triangles in the original and 96 here (40 on the MiSTer), and
the port's ball of fire is a plain white inside where the original shows the debris against it; the loading
pauses between scenes (black with NOW LOADING) are not shown, and the first ending scene, whose clock in the
original starts 24 frames before its picture comes up, shows those frames here; the memory card question after
the staff roll is left out by design; the staff roll's hyphen and copyright sign are drawn by hand; the escape
scenes of stages 2 to 5 were not run in the original (stage 1's and stage 6's were).

## Two players

The original's second pad was fed through the same patch (a second buffer, chosen by the pad record's address).

Matched without change: 2PLAYERS, the difficulty, one player select for both (pad 1 chooses, player 2 gets the
other figure); player 2 starts 135 to player 1's right, in the stage and in the boss room; at the stage start
only one of them kneels at the bomb; the HUD's second panel is the mirror image of the first; the players are
held within 750 of their midpoint (1,501 apart at most); the camera goes from 1,500 (both close) to 2,500 as
they part (original 1500 / 1540 / 1867 / 2220 / 2401 / 2500 at 30-frame steps of walking apart, port 1500 / 1513
/ 1791 / 2136 / 2319 / 2420: within the error of the original's sampling) and back to 1,750 on the one player
left; rescues, chains, kills and scores count per player and the quota counts both; hurt and death voices are
0x02 / 0x03 for player 2.

| What | The original | The port had | Now |
|---|---|---|---|
| A player out of lives while the other plays on | his score field reads GAME OVER and his panel goes; from about 540 frames after his death PRESS START; Start puts him back beside the other player: 3 lives, full hit points, 120 frames of protection, score = his count of continues | he stayed out until both were out | as the original (Start is taken once PRESS START shows; whether the original takes it earlier was not tried) |
| Joining a one-player game (pad 2's Start) | at once, 135 to the right, 3 lives, score 00000001 (a join counts as a continue) | score 0 | score 1 |
| Result for two | player 1's panel on top, STAGE n CLEAR ! between, player 2's mirrored panel below; player 1's lines are counted first, then player 2's, then both names open; a rank bang for each | both counted at once; the line under both panels; guessed heights | as the original, placed from its pictures |
| Name entry | starts at AAA, down gives the next letter, no sounds | up gave the next letter; a voice sample as key sound | as the original |
| Both players out | one CONTINUE? count for both; Start on a pad brings back that pad's player only (the other stays out, his field reads GAME OVER, later PRESS START) | either Start brought both back | as the original |

Not settled: 2PLAYERS is gray in the original without a second pad (the port always offers it); in one run
player 2 did not answer his stick after player 1 had entered the exit, in the next runs he walked in as expected
(cause not found).

## Sound, by events

The emulator stayed muted. A patch at the entry of the game's sound functions (`hdAsSePlay`, `SePlayEx`, music
play, fade, stop, voice stop) wrote every request with the game frame into a ring buffer that the test scripts
read; the port prints the same from `AS_SELOG=2`. This shows which sample is asked for, when, how often and with
which volume and pitch words. **It does not show how anything sounds**: nothing was listened to, in the original
or in the port, and the port's mixing (levels, the pitch change by plain sample stepping, loop points) is
untested by ear.

What the original asks for, and what the port did:

| Event | The original | The port had | Now |
|---|---|---|---|
| Title | music track BGM14 | silence | BGM14 (new data file `bgm14.wav`) |
| Menus | cursor 0x46, OK 0x47 (also Start at the title), back 0x48; the player chosen: jingle 0x4F and the music fades | the voice sample 0x1E for every key | as the original (0x4F is the menus' bank: new data file `se_079.wav`) |
| Pause | no sound | 0x1E | none |
| Stage start | jingle JGL02, faded out over 30 frames when the shots end; the stage's music comes up over 60 frames when the intro flag ends; the voice 0x04 with THE TIME BOMB IS SET ! | stage music 60 frames early, no fades, no voice | as the original |
| Weapon 0 | 0x1F every shot; a shot that ends on a wall: 0x20, 0x21 or 0x22 at volume 0x400 | one of 0x1F..0x22 by chance per shot, nothing at the wall | as the original |
| Weapons 1, 2, 3, 5, option shot, option attack | 0x23; 0x27 thrown, 0x28 bounce, 0x29 blast; 0x2A; 0x2B launch, 0x2C hit; 0x2D; 0x2E | the same | - |
| Weapon 4 (flame) | 0x24 and the looping 0x25 while the stream runs, 0x26 when it ends | nothing | as the original |
| Pickups | a weapon: its name (0x16 + n) and the jingle 0x52; option 0x1C and 0x52; bonus 0x53; extra life 0x1D and 0x54 | no 0x52; 0x1D for every bonus | as the original |
| Rescue | the prisoner's voice by kind (0x14 or 0x15 at three pitches, 0x15 at volume 0x10FF) and the jingle 0x53 | 0x14 or 0x15, no jingle | as the original |
| Quota met | the voice 0x05 and the exit door's 0x43 | 0x43 twice | as the original |
| Doors, enemy hit (0x49), enemy killed (0x37), player hurt and dead (0x00 / 0x01, player 2 0x02 / 0x03) | | the same | - |
| Boss room, stage 1 | the looping hum 0x33 from the room's start, stopped at the boss's death | none | started at the room's start and when the boss walks, stopped when it attacks and at its death (as the boss document says) |
| Boss entry demo, stage 1 | 0x32 at volume 0x1000 and pitch 0x8F8 at frame 157 | 0x32 at its own pitch | with the game's volume and pitch (all demo sounds, from the demo document's table) |
| Boss death demo, stages 1, 2, 5 | the looping rumble 0x3F (volume 0x717, pitch 0x13E8), its volume falling by 8 a frame while the boss sinks, stopped at 0 (419 frames in); 0x2C at pitch 0x18C at frame 119; 0x2C at volume 0x1FFF and pitch 0xC4 every 20 frames | 0x3F once (2 s), plain 0x2C every 20 frames | as the original |
| Boss death demo, stages 3, 4, 6, 7 (logged in stage 7) | 0x23 at pitch 0x200 with the rays, 30 frames later 0x29 and 0x2B at pitch 0x400; nothing with the smoke | plain 0x2C every 20 frames | as the original |
| Result | the jingle JGL03; a bang (0x2C) when a rank letter lands; nothing else, the name entry is silent | key sounds in the name entry, no bang | as the original |
| Escape scene | no music (the result's jingle is faded out); the blast: 0x45 at pitch 0x800 | the jingle went on; 0x2C | as the original |
| Approach | BGM11, faded in, faded out at the end | BGM11, cut | faded |
| Ending | BGM12 and BGM15 with fades of 60 and 180 frames; the staff roll's BGM13 from counter 720, once | cut; BGM13 from 360, started over at its end | as the original |
| Continue | the count is spoken: 0x09 "nine" to 0x12 "zero", a second apart; the prompt ends 570 frames in; GAME OVER is spoken (0x13) 65 frames later and stands for about 380 frames | silent; 600 and 330 frames | as the original |
| Music at its end | BGM tracks go back to a loop point of the game's table; jingles, BGM12 and BGM13 play once | every track started over from its beginning | as the original |

The port's sound code now takes the game's volume and pitch words (`se_play_ex`), keeps handles for looping
samples (`se_loop_ex`, `se_stop`, `se_volume`; the loop starts are in the new data file `se_loops.txt`) and fades
the music. New data files: `se_079.wav`, `bgm14.wav`, `se_loops.txt` (made by `build-tools/make_port_data.py`).

Not done: the other bosses' looping samples (0x3C, 0x3E, 0x40 and the stage 2 boss's two loops) are still
played once, since their start and stop events were not logged; the HURRY UP message and its voice (0x07, in the
game's message table) are not in the port, and when the game shows it was not found; the enemies' own sounds
(0x2F, 0x31 and the like) were logged in the original but not set against the port event by event; fade lengths
other than those the documents give are guesses (the fade function's length is a float that the log does not
carry).

## Not compared yet

The opening scene behind the title frame by frame, and the options screen (which in the original takes input
only about 12 seconds after it opens).

---

Part of the [MiSTer Boomer Shooter Collection](../../../README.md). This project was developed with the assistance of AI.

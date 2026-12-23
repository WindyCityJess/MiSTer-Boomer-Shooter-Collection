# Alien Syndrome: the port compared with the original running

Until 2026-12-20 everything in the port came from reading the game's program and data. On that day the original
was run in PCSX2 (USA disc, `AS.ELF`, CRC 61B25A84) next to the port's PC build, and the two were compared by
picture and by number. This document says how, what was found, and what was changed. The first part covers
stage 1, its boss and the screens around it; stages 2 to 7 follow in their own section; then the scenes between
the stages and the ending, two players, and the sound (compared by its events: nothing was listened to). A last
pass closed most of what the earlier ones had left open (the rescue's words and lights, the large messages, the
clock's last minute, the time over, the loading screens, the boss fights' camera, the bosses' looping sounds), and a
third closed the rest (the moving textures of the rooms, the bosses' remaining effects, the opening's star field and
logo, the menus' openings and the options screen). A fourth pass took up what the third had listed as not matched
or not compared: the pole in stage 3's fly-by, the stage 5 boss's head, the demos' bursts and the boss death effect
(now read from the program), the bosses' attacks one by one, the escape scenes of stages 2 to 5 and the loop sounds
that had only been taken from documents. A fifth pass went through what was still listed as fitted, unverified or
not found and settled it by reading the game's program (RenderWare's material effect and UV animation code in the
game's executable, the model files' render settings, the boss and effect routines) and by reading the running
game's memory and its sound chip's registers out of save states: the environment maps' strength, the stage 6 sac,
the texture animations' rates and directions, the stage 3 boss's collapse, the wide laser, the escape's fire ball,
the sound's levels. A sixth pass added the original's save screens (the emulator was given a memory card) and set
the original's real sound against the port's: the emulator's own output was recorded (its process alone, nothing
else that played on the PC) and measured against the port's mix written to a file. A seventh pass went through every "left as it is" list:
the entries were settled by reading the game's code (the popup widget, the rescue and LIFE UP effects, the debris,
the fade calls with their lengths, the title task's tweens, the exit, the music's start, the save block's stage
records) or by a new run of the original (the moving textures seen with the camera turned, two players at the
exit, the save panel after RETURN TO TITLE and after the staff roll, the ranking's pages), and the port was
changed; its table is the section "Closed in the seventh pass" near the end. An eighth pass built the three
effects that were still missing, the score and menu rules that had been read but not built, and decided the three
questions that had been put off as needing a real console (the effect sprites' depth, sound 0x2F, the music's
start) from the game's own display list, code and data: "Closed in the eighth pass". A ninth pass emptied that
pass's list of what was left (the boss death's rays, stage 2's second form at its normal speed, the logo set
against pictures, the staff roll's font, the menus with locks, the name entries, the boss gauge, the depth rule for
every effect): "Closed in the ninth pass", the last section, which ends with the one list of what is left now.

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
| Stage and boss room geometry, game camera in the stage, HUD positions | | within a pixel or two (the geometry only near the picture's middle until the view angle was corrected: row 16 below) |
| Boss entry demo: cameras and their lengths (128 + 192 + 80 + 32 frames) | | the same |

## What differed, and what was done

| # | Original | Port before | Now |
|---|---|---|---|
| 1 | Rooms are dark: the files' vertex colors are used as they are | every vertex color doubled ("128 is full"): 1.7 times too bright | colors as they are; the floor's brightness now matches within about 3 % |
| 2 | Slimes shine: a second texture (`enm01AniA/B/C`) is added and scrolls; players, bosses and the stage 3 and 6 enemies have environment maps | none of it drawn | RenderWare material effects carried in the model files (trailer `MFX1`) and drawn as a second pass; slimes match by color statistics. The environment map's strength was first fitted (half its coefficient matched the boss 1 demo model: mean red 94.0 against 93.5); in the fifth pass it was read from the game's PS2 code: the map is added times the first pass's vertex color times the coefficient (the fitted half was that model's vertex colors, about half bright); see "Closed in the fifth pass" below |
| 3 | Life icons are the spare lives (3 lives, 2 icons) | 3 icons | spare lives |
| 4 | 94 frames from a death to the new life | 121 | 94 |
| 5 | Out of lives: the view darkens, CONTINUE? with a count 9 to 0 (a second each) and PRESS START BUTTON, no HUD; both score fields read GAME OVER first; no answer: GAME OVER on black, then the title | GAME OVER / CONTINUE? YES NO and a small number | as the original, placed from the pictures |
| 6 | Continue: the game goes on where it stopped (enemies and clock as they were), 3 lives, score = number of continues | the stage started again | goes on in place (after a time over the stage still starts again: there is no clock left) |
| 7 | Stage start: the fly-by shows the red path walkers walking; the player kneels at the time bomb, stands up after the fly-by; then the HUD and THE TIME BOMB IS SET !; the clock starts 770 frames after the fly-by began (592 to the end of the intro flag, 178 more) | no enemies in the fly-by, the player stood (and blinked), no text, clock from frame 462 | walkers near the camera's view walk; animations `bomset01` / `bomset02`; text; the same frame counts |
| 8 | Boss entry demo of stage 1 shows the three rings of slimes around the boss | only the demo's own model | rings drawn |
| 9 | The demos' "overlay" is a trail: each finished picture is laid over the next | one held picture (a double image) | trail |
| 10 | Boss fight camera stands at about 2,400 from its target a second into the fight | had run out to its 5,000 limit during the demo: the boss looked half the size | starts from 1,800 after the demo; the framing now matches (even the first wave of balls is in the same places at frame 700) |
| 11 | Title, menus, pause: framed panels, slanted headers, hint bars; EASY / NORMAL / HARD only; ranking of eight per difficulty with a default table (5,000,000 MSR ... 250,000 A/S); TOP starts at 5,000,000 | plain bars placed by eye; RETRO and the mode menu always there; top five | rebuilt from the pictures and the game's own pieces; the extras show after the game has been finished once (`unlock.txt`) or with `AS_UNLOCK=1` |
| 12 | The result screen has its own frame and lettering and a name entry; the boss gauge fills up from empty when the fight starts | plain text; a full gauge at once | the game's panel and name entry; the gauge fills over about 200 frames |
| 13 | A rescue shows the prisoner's gift as a word in its own color at the place: `LIFE UP` (pink), `TIME+30` (green), `NO DAMAGE` (red), `SHOT!` (light blue), and `1UP` with the extra life; the word comes up under the points and is past them half a second later. A round blue glow stands on the prisoner for about 90 frames and blue streaks rise around him for about 120. `LIFE UP` adds thin green-white lines that circle for about 70 frames and green sparks until about 110 | the points alone; two tall glows and 32 streaks for 60 frames | the words from the game's popup table (`0x2E4BA0`); the glow and the streaks with the original's times; the circling lines and the sparks (their paths were the port's own until the seventh pass read the game's effects: "Closed in the seventh pass" below) |
| 14 | `GO TO THE EXIT` comes up in the middle of the screen (with a copy of itself that grows and fades), fades out, and from then on blinks over the gauge: 60 frames up, 60 down, strongest at 0.7 | a steady, slowly pulsing text over the gauge | the game's message element (`0x1A9D10`, `0x1AA120`), frame for frame: mid-screen for 90 frames, over the gauge from then, the same triangle |
| 15 | The clock's last minute: digits yellow under 60 seconds and red under 30, the panel 1.2 and 1.5 times its size; at 30 seconds `CAUTION!` (voice 0x06) and a siren (the looping 0x44, louder at 15, 10 and 5 seconds), and the whole picture pulses red; at 20 seconds `HURRY UP!` (voice 0x07); the two messages take turns with `GO TO THE EXIT` over the gauge, 120 frames each, and say their voice again every 180 frames of their own turns; from 11 seconds on the seconds left are shown large in mid-screen and spoken ("ten" 0x08 to "zero" 0x12) | red digits under 30 seconds, nothing else | all of it, from the game's clock element (`0x1A8CC0`) and message table (`0x2DE680`); the voices fall on the original's frames (0x06 at 1800 and 331 frames later; 0x07 at 1200, then 331, 419 and 301 frames apart; the count 36 frames after each second begins) |
| 16 | The game camera's view window is (0.5, 0.375): 20.556 degrees up and down (read from the running game's camera, and confirmed by the boss fights' camera distances, below) | 20 degrees: the picture 3 % too large (a stage picture's edges 5 to 6 pixels out) | 20.556 degrees; the picture's edges within a pixel |
| 17 | 2PLAYERS is dark while no second pad is connected, and the cursor steps over it | always offered | dark and stepped over unless a second pad is there (the MiSTer's cores are not told how many pads there are, so the gamepads are counted from Linux's input devices; not yet tried on the hardware: `AS_PADLOG=1` prints at the start which devices are counted) |
| 18 | A black screen with `NOW LOADING` (a strip along the bottom) while the next scene or stage is read: about 3 seconds each time | nothing: the picture stood still | the same strip, shown for exactly as long as the port's own reading takes (a blink on a PC) |
| 19 | The bombs of boss 1 leave a dim pink haze behind them (the game's blood jet effect in the bomb's color at half strength) | nothing | a pink puff every other frame of the flight |
| 20 | Textures of the rooms move: RenderWare UV animations on world materials. Under stage 2's floor lamps run along their strips and the whole pattern repeats every 96 frames (a 2 second animation stepped by 1/48 s a frame); the same kind of animation runs along the stage 2 boss room's walls, in the pools of the stage 5 boss room and on walls of stages 4, 6 and 7 | every room texture stood still (the lamps were steady lines) | the scene files carry the animations (`build-tools/rw2bench.py`, a trailer `UVA1`) and the port moves the texture matrix by them; in stage 2 the port's lamps repeat every 96 frames with the same course of differences between pictures as the original's. Only stage 2's period was measured. Stage 4 (fourth pass): its one animation turns a huge dome under the stage once in 50 seconds; the stars seen through the glass at the stage's start stand still in the original over 240 frames and in the port too (they are another, unanimated layer), so the turning dome was not caught in a picture. Stage 6's animated texture lies under the walkways and is not in view from the start either. Fifth pass: rate, direction and turning were read from the game's code instead (below): the rooms' animations are stepped by 1/48 s a frame by the stage's own task, a key moves the coordinates by u' = u * scale + move (the port's convention), a turn is about the texture's middle and goes the short way round between keys: the dome turns once in 50 seconds in one sense (the port had turned it about the texture's corner and swung it back in the second half) |
| 21 | The models' own moving textures (the slimes' glow, the bosses' second textures) run at 1/48 s of animation a frame for every part ("atomic") of the model that is drawn: 1/48 s for a model of one part, N/48 s for one of N. The stage 6 boss's sac (one part) goes bright and dark every 96 frames: its 4 second animation zooms into the added texture and back, and the texture is bright at both ends of the zoom and dark halfway, so a bright-dark cycle is 2 seconds of animation | 1/60 s a frame | 1/48 s a frame times the model's number of parts (the model files carry the number). The third pass had set 1/24, taking the sac's 96 frames for the whole 4 seconds; the fifth pass read the rule from the game (a model instance's step is 0.5 / 24 s and its render callback adds it once per part drawn) and measured it in the running game's memory: two one-part models gain 1/48 s a frame, a six-part model 6/48 s. The boss demos' models run theirs on the demo's clock, also 1/48 s a frame for each part |

## Left as it is in this part, with the reason

Nothing is left in this part. The memory card notices are in (the section "The save screens" below); the gift
words' motion and the rescue's effects were read and seen in the seventh pass ("Closed in the seventh pass" below:
the word does not climb past the points at all; it hangs on the player while the points hang on the prisoner).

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
| Boss fight camera (every boss) | the camera's target is the floor under the middle of the subjects' places on the screen (players and the boss's camera point, each at its own height: 128 for stage 2's boss, 31 to 910 for stage 6's as it jumps, 130 for the last one), and the distance grows by what sticks out of the screen less 128 / 96 pixels. Stage 7: target (-84.4, 0, 107.8), distance 2,037, standing still | the middle of the places in the world, everything at the players' height: 2,215 in stage 7; stage 6's jumps did not move the camera | the game's rule (`hdAsCameraProc` 0x18C1D0): 2,037 in stage 7, 2,590 against 2,595 at rest in stage 6. A model of the rule gives the original's distances and targets in four measured cases to 0.1 % |
| Stage 4 boss: the wide laser | 120 frames of charge with the sound 0x23 at pitch 0x200, then the beam with 0x29 (pitch 0x200) and the looping 0x3C for 180 frames; SMG 160 frames into the fight, the laser's charge 180 after it, the next SMG 842 after the first | the beam at once, with no charge and none of its sounds (a frame counter was tested for a value it never had); 180 / 360 / 840 | as the original |
| Stage 4 boss: death demo | about forty rays that reach the picture's edges; a clean floor | short thin rays; red blood marks around the boss | long rays (20 on the MiSTer); the effects of the fight are cleared when a death demo starts |
| Stage 5 boss: death demo's blood burst | the picture is no redder at the burst's frame than before (mean red 96 in the band), 127 sixty frames later, then 121, 119, 100 | 178 at the burst's frame | first: each sprite fades in over 90 frames: 96, 119, 112, 108, 96; in the fourth pass the game's own jet (below) |

Closed in the third pass (the original's pictures were taken at the events themselves: the mortar's firing sound,
the demos' frames):

| What | The original | The port had | Now |
|---|---|---|---|
| Stage 2: the lamps under the floor and along the boss room | they run (see row 20 of the stage 1 table) | steady lines | they run, with the original's period |
| Stage 2 boss: the mortar's muzzle flash | 9 to 23 frames after the firing sound (0x3B) a yellow flash as wide as the head, then yellow-green drops flying off it: the shell effect's launch burst (`0x134FC0`: 16 sprites of the drops picture, 384 to 480 across, 20 frames, added as light), the same burst again where the shell lands | nothing at the muzzle; 30 small sparks at the landing | the game's burst at both places (8 sprites on the MiSTer) |
| Stage 2 boss (and stages 1, 5): the death demo's blood | a bright, torn red cloud with streaks that fills the picture from frame 80 to about 300 and is gone by 460 (mean red of the picture 58, 63, 51, 69, 46, 35, 19 at frames 60, 100, 160, 240, 300, 340, 460) | a dull red ball near the boss: the enemies' fountain doubled, with half the pieces living half as long as the demo's own numbers | the demo's numbers (`0x2A1200`: 16 squirts of 60 to 90 frames, 32 drops of 50 to 60), no new pieces after the shots: mean red 55, 51, 56, 66, 41, 39, 18 at the same frames. The pieces' strength (180 of 255) is fitted to the pictures; half the pieces on the MiSTer. Measured in stage 2; stages 1 and 5 use the same code |
| Stage 3 boss entry demo: the eyes | cyan flames stand over the two eyes and a pale streak lies behind them as they fly (the demo's set-up `0x2A22F0`: a 32-point ribbon and a stream of sprites on each eye's node) | two round glows | the ribbon and the sprite stream with the game's sizes and colors |
| Stage 3 boss demos: the dust cloud | thick enough to hide the boss's middle | thinner | first made denser by its alpha; in the fourth pass with the game's own numbers (below) |
| Stage 5 boss demos: the head | a ridged pattern all over the head, with little shine | a plain glossy white (the environment map at the strength that fits the stage 1 boss) | first the map at a tenth of that strength; in the fourth pass the real cause was found (below) |
| Stage 5 boss room: the pools | their pattern swells and shrinks (a UV animation, row 20) | stood still | moves; the pools' brightness in the entry demo's first shots is the same in both |
| Stage 6 boss: the sac | bright and dark by turns, 96 frames a cycle (the earlier "bright early, dark later" was this cycle seen at a few frames) | 240 frames a cycle | 96 (row 21) |
| Stage 6 boss: death | when the boss bursts, a dark red cloud of blood with brighter drops fills the picture for about 40 frames, the white of the explosion showing through; then the white-yellow ball | the ball alone | first a blood cloud made from the pictures; in the fourth pass the game's effect itself (below) |

Closed in the fourth pass. The effects in this table were read from the program (the decompiled listing, and the
raw code where the listing drops the arguments passed on the stack) and then checked against the original's
pictures; "fitted" is said where a number was set by the pictures instead.

| What | The original | The port had | Now |
|---|---|---|---|
| Stage 3's fly-by: the pole before the camera | none. The PS2 does not cut a triangle at the screen's edge: the game leaves a room's triangle out whole when one of its corners is behind the camera or outside the graphics chip's guard band. The pole is the crane's hanging rod (7 wide, 1000 long, two triangles a side) seen from beside it, its upper corners behind the camera. Measured in play with the game camera's distance written: at 1750 and 1500 the rod shows; at 1100 (its top in front, but 24.6 half screens above the middle) and from 900 down (its top behind the camera) it is gone while everything around it stays | OpenGL cuts the triangles and drew the part in view | the rooms' triangles with an edge over 200 are tested each frame as the PS2 does (a corner nearer than 6, or more than 6.4 half screens sideways or 9.1 up or down: 2048 pixels) and left out whole. In the fly-by pictures of all six stages only the pole changes (stage 3: nothing else in the picture differs; the other five stages are the same to the pixel). The guard band's size was first taken from the chip's coordinate range (the measurement only says it lies between 4.3 and 24.6 half screens); the fifth pass read it: the camera set-up (`0x28EF78`) gives the pipelines the distance from the screen's middle to the nearer end of the chip's coordinate range, 2047.94 pixels both ways (read back from a save state too, with a 640 x 448 picture and the near plane at 6): 6.40 half widths and 9.14 half heights, the numbers used |
| Stage 5 boss: the head | the brain's ridges show through a see-through dome: the dome's 204 triangles have vertex alpha 127 of 255 and a one-color texture with alpha 190, about 0.37 in all, with the highlight of an environment map on top | the dome drawn solid (a plain cream cap over the brain); the environment map was never the cause | a model part whose texture has one alpha under 255 in every texel is drawn blended, after the model's other parts, with the file's vertex alpha: the ridges show as in the original's demos. The same rule now draws the fight model's dome and a prisoner's lenses (which the alpha test had thrown away) |
| Stage 5 boss room: sparks from the pools | thin pale sparks rise from all twelve pools through the entry demo and the fight: twelve of the game's `FireLine` effects (32 lines in each large pool, 16 in each small one), started by the boss task before anything else | none | the same lines with the game's numbers (`0x138A90`): a line starts under the pool in a chance direction, is pulled toward a point 512 or 768 above it and fades over 30 to 60 frames; drawn as quads a pixel wide (the game draws lines) |
| Stage 5 boss: the blood burst of its two scenes | a jet of 32 sprites added as light from the floor under the boss, straight up, 120 frames long (`VfxBloodBurst 0x142460`): a bright red column with a pale foot. In the entry demo the picture's mean red goes from 69 to 117 six frames after it starts, stays at 120 to 147 and is back at 36 after 126 frames | a cloud of 16 dim sprites that came up over 90 frames, fitted to the death demo alone: in the entry demo it showed next to nothing (mean red 59 to 62) | the game's jet at the demo model's place: 121, 133, 122, 117, 117, 113, 161, 151, 125, 73, 36 against the original's 117, 139, 135, 128, 127, 122, 147, 142, 128, 91, 36 (every 12 frames from 96). In the death demo's slow motion the effects now run at half speed, as the game's do: 115, 129, 121, 120, 96 against 96, 127, 121, 119, 100 (frames 480 to 720) |
| Stage 3 boss demos: the dust; stages 1 and 6: the gray "big burst" | 64 gray smoke sprites (32 in stage 6's entry), 256 to 480 across and growing 2 to 4 a frame, that live 150 to 180 frames (110 to 120); in stage 3's entry also a gray jet (the blood burst's effect with its color overwritten) and everything 1.5 times as large | the same count, but 200 to 360 across and gone after 30 to 44 frames: that was the "thinner" cloud | the game's numbers |
| Death demos of stages 1, 2 and 5: the burst every 20 frames | 64 small dark red smoke sprites added as light around the boss (64 to 128 across, 50 to 80 frames), rising | 64 large blended sprites at a chance place for 30 to 44 frames | the game's numbers, at the demo model's node 1: the stage 1 demo's pictures now show the same red puffs around the sinking boss (frames 300 and 420). Stage 2's mean red stays as it was fitted before: 57, 61, 64, 76, 42, 37, 18 against the original's 58, 63, 51, 69, 46, 35, 19 at frames 60, 100, 160, 240, 300, 340, 460 |
| Boss death of stages 3, 4, 6 and 7 | the game's `VFXND_Boss06Death` (`0x129380`): 48 rays whose far ends run out by 128 to 256 a frame, white at the boss and orange with no alpha at the far end, fading over 60 frames; 30 frames later the model goes, a 4-frame white flash, four smoke bursts of 16 sprites added as light (960 to 1600 across, 300 to 360 frames, pale pink to deep orange) and sixteen blood jets of 48 blended sprites each (256 across and growing, 120 frames, red); then nothing more. The white smoke hides the blood behind it, the blood before it lies over the white; the blood's marks stay on the floor to the demo's end | fitted rays of a fixed length, a smoke burst every 20 frames for 200 frames, camera shakes, and for stage 6 alone a blood cloud made from the pictures | the game's effect, once: rays, burst, jets, floor marks that do not fade while the demo runs; no camera shake (the game asks only for pad vibration). Stage 6's pictures at the same frames show the same sequence (rays; at 300 the red cloud with the white behind; red pieces over the white until about 400; white to 500; gone by 600). Stage 3's mean color at 240 / 360 / 420 / 480 / 540: original 163, 153, 138 / 170, 142, 108 / 143, 77, 60 / 55, 28, 33 / 45, 24, 31; port 166, 164, 163 / 167, 153, 140 / 151, 99, 84 / 69, 41, 42 / 44, 24, 31. Stage 4's mean green: 89, 49, 180, 193, 186, 120, 70 against the port's 98, 102, 166, 180, 176, 118, 69 (frames 240 to 600) |

The bosses' attacks, one by one (fourth pass). Each fight of the original was watched for 2,400 frames with no
input and no damage taken, with a burst of pictures at every kind of sound request and a picture every 60 frames;
the port's fights were logged and pictured the same way. The sound requests are in the sound section; the looks:

| What | The original | The port had | Now |
|---|---|---|---|
| The "screen fade" of several attacks (stage 2's second form: the dash; stage 4: the wide laser; stage 5 and the last boss: the flame; stage 6: the vomit) | the game's blur overlay: the picture before is laid over the new one (192 or 224 of 255, falling to nothing over 60 to 300 frames; set again every frame while a flame burns), so everything that moves drags a smear. The picture does not go white: its mean stays where it was | a white flash over the whole picture for the dash, the laser and the last boss's flame (the documents' name for the call had been taken at its word) | the same overlay as the demos' trails (`trail()`), on the PC build. On the MiSTer the fights have no trail: it costs a copy of the screen and a full-screen blended layer every frame |
| Stage 4 boss: the wide laser | a white beam about 700 across with a purple rim (128 overlapping quads of the round glow, 1024 wide, in purple: so many added layers go white), which is also where it kills (within about 350 of its middle line); while it charges, thin pale streaks stand around the muzzle like a star | a line about 100 across, a seventh of the deadly width, and a growing purple glow for the charge | first a beam of the game's width in purple layers under narrower white ones whose share was fitted to the pictures; in the fifth pass the game's own sum (below); and 48 thin streaks drawn into the muzzle (24 on the MiSTer; where each stands is the port's own) |
| Stage 5 boss: the flame | purple at the mouth, pink-white in its middle, orange at its end: every puff goes from (96, 32, 255) to (255, 128, 16) over its 128 frames | orange all along, every third puff | the game's colors, every puff (every third on the MiSTer) |
| Stage 5 boss: the fireballs | yellow-orange flame tongues that drag long violet trails (a stream of sprites and a 60-point ribbon on each ball) | a round orange glow | an orange sprite and a violet streak a frame behind each ball (every second frame on the MiSTer); the ring at the launch came in the eighth pass (below) |
| Stage 6 boss: the vomit | a bright green-yellow glowing pool about 700 across that stays for three seconds: every blob is a sprite, then a floor quad twice its size across, added as light in (64, 255, 32) at an alpha that falls from 128 over 180 to 240 frames | small blended drops and darker flat puddles of fixed size that lasted 135 to 180 frames | the game's rule for flight, growth, alpha and the hurting time (while the alpha is over 32); on the MiSTer every third puddle and every second flying blob, stronger. The splash of 32 short lines where a blob lands came in the eighth pass (below) |

Closed in the fifth pass. Everything in this table was read from the game's program or files; where the running
original was measured as well, the numbers are given. "Read" means the routine was followed in the decompiled or
disassembled code; nothing in this table is fitted.

| What | The original, as read | The port had | Now |
|---|---|---|---|
| Environment maps (the stage 3 eggs, the bosses, the players' armor, the ships) | RenderWare's PS2 material effect code: the map pass's vertex color is the color the first pass left in the vertex buffer (the model's own lit color) times the material's coefficient, clamped (VU1 program: `LQ.w` of the coefficient, `MUL`, `MINI 255`), and the pass is added at full strength (blend register `0x8000000068`: source times 1 plus destination). So: map times vertex color times coefficient | map times coefficient times a fitted half, with no vertex color: right on average for the stage 1 boss, whose vertex colors are about half bright, too dark on brightly colored models: the eggs shone less | the game's rule. The stage 1 boss demo comes out as before (whole-picture mean red 88.3 against 86.9 with the old half). The eggs in stage 3's entry demo: mean color of their band 73.9 / 112.4 / 111.7 against the original's 77.3 / 111.4 / 112.1 (before: 67.3 / 107.2 / 106.1) |
| Material effects on the boss demos' models (stage 6's sac in the entry demo; the stage 5 boss's head and the stage 3 and 4 bosses in their demos) | five demo models draw NO effect pass at all: their model part is skinned and carries a "right to render" setting for the plain skin pipeline (plugin `0x116`, type 1). The game's model reader first lets the skin plugin pick the skin-with-effects pipeline (the part has effects enabled) and then applies that setting, which puts the plain pipeline back (`0x1D3818`, `0x1CBC50`, `0x1CBD20`, `0x1CC488`). The 49 other skinned parts with effects in the game's files have type 2 and keep them. The sac of stage 6's death demo is a part of its own without the setting: bright green there, as seen | the sac's added texture turned down by a fitted factor (0.05) in the entry demo, and the environment maps of those demo models drawn | the converter leaves the effects of such parts out (five demo model files made again). The sac in the entry demo's second shot: 1,100 to 1,300 green pixels of mean green 97 to 109, against the original's 1,450 to 1,925 of 87 to 100 (before: 6,800 dim ones; 13,700 at full strength) |
| Stage 6 boss: where it jumps | the destination is a chance point of the square -1024..1024 around the room's middle, not aimed at a player (the boss only turns toward the nearest player in the air). Logged in the original: 15 landings in 9,000 frames with the player standing at (-150, 1000): spread of x 709 and of z 566 (a uniform square: 591), mean distance to the player 1,153 (uniform: 1,204), a fifth of the landings within 700 of him | the same rule | nothing to change. The port's 34 landings (two runs): spread 593 and 560, mean distance 1,148, a fifth within 700. (The earlier "beside the player in the port, far from him in the original" was chance) |
| UV animations: how they are stepped, which way they move | rooms: the stage's task adds 0.5 / 24 s to its map's animations every frame (`0x15E140` calling `0x14C080`); a key's matrix is scale and move (u' = u * scale + move), then a turn about the texture's middle; between keys the angle goes the short way round (`0x1CFDF8`, `0x1CFFB8`). Models: see row 21 of the stage 1 table | scale and move as the game; a turn about the texture's corner, before the scale, with the angle interpolated plainly (stage 4's dome swung back in the second half of its 50 seconds); models at 1/24 s a frame | the game's matrix and angle rule; models at 1/48 s a frame times their number of parts. Five model files made again with the number |
| Stage 3 boss: the collapse | when the last leg is gone the looping 0x3F starts and the boss changes to its collapse animation through a blend during which the new animation stands at its start: 32 frames, then the animation's 60: 92 frames, then the loop stops and the first eye flies. Logged in the original with the legs' hit points written to 0: 0x3F on, off 92 frames later on the frame of the first eye's 0x3C, the second eye 29 frames after it. (The blend rule, `0x14F9D0`, holds for every change of animation in the game: a blend of rate r takes floor(1 / r) + 2 frames in which the new animation does not run) | 60 frames | 92 frames (the port's run with the legs taken off: loop on, off 92 frames later, eyes 29 apart) |
| Stage 4 boss: the wide laser's picture | 128 quads of the round glow, added as light, each 768 long and 1024 times the width wide, 23.4 apart along the beam, the glow's middle four fifths, color (128, 32, 255); the width flickers by a tenth while it fires (and that width is the one that hurts) | fitted white and purple layers of a steady width | the sum of the 128 layers, worked out once into a small picture as the PS2's chip adds them and drawn as one added quad; the flicker. On one picture row the white core is 110 to 119 pixels wide and the purple 229 to 252, against the original's 124 to 128 and 218 to 225 (one frame each; the color scale of the game's quads is taken as RenderWare's usual one and was not read in the driver) |
| The escape's fire ball | the Explode effect (`0x129DF0`) makes its eight smoke bursts in one frame: 16 sprites each, the even bursts blended and the odd ones added as light, colors (255, 192, 192), (255, 192, 128), (255, 128, 32), (255, 64, 16) by the burst's number, all living 300 to 360 frames; and a glow burst of 32 sprites | bursts 10 frames apart, all added, six sprites each held at full strength by a fitted alpha | the game's numbers on the PC build. Mean color of the picture, original / port now / port before, at scene frames 200, 280, 360, 400, 440: 119, 105, 86 / 137, 125, 108 / 117, 111, 104; 148, 126, 99 / 164, 149, 127 / 168, 159, 144; 167, 134, 95 / 176, 155, 122 / 193, 157, 87; 159, 108, 65 / 166, 129, 81 / 160, 75, 31; 82, 47, 31 / 68, 44, 30 / 69, 29, 13. The course is the original's now; the port's ball is 10 to 25 units paler throughout. The MiSTer keeps three sprites a burst, held at full strength (a stand-in, not measured on the hardware) |

Left as it is in stages 2 to 7, with the reason:

- The wide laser's spirals, the fireballs' launch ring and the vomit's landing splash were built in the eighth pass
  (below), each from its own routine and set beside pictures of the original.
- The fights' motion trail is left out on the MiSTer on purpose (cost, above); it was not tried on the hardware.
- The escape's fire ball and the boss death's blood and smoke: closed in the eighth pass (below). How the graphics
  chip is set for these sprites was read in the display list the game builds: depth is written only by pixels of
  at least half alpha. With that rule the fire ball is within 10 units of the original and the boss death's blood
  lies over and under the smoke as in the original's picture.
- Stage 7's death demo: the white does not last longer in the port (seventh pass); the rays' first frames were
  brighter in the port (eighth pass): the rays' picture, read and corrected in the ninth pass (below).
- MiSTer only: the death demos' effects are drawn lighter than on the PC build (the scenes ran at 42 to 44 frames a second): the boss death of stages 3, 4, 6 and 7 with 2 smoke sprites and 3 round glows for the white ball (the PC build: 64 smoke sprites), 96 blood sprites (768) and half of their floor marks; the gray cloud with 10 sprites (64), the blood jet with 6 (32). About half the blended area a frame of the MiSTer's level before (stage 6: 15.1 to 7.9 screens, stage 4: 17.7 to 8.4; the PC build's full effect 52 and 41). The ball is rounder and smoother, the floor's red patchier. `AS_FULLFX=1` draws the full effects there; `AS_LIGHTFX=1` shows the MiSTer's on the PC build. The frame rate with it was not yet measured on the hardware.
- The port's stage 3 boss was at first only seen through test switches: in the flow check the test autopilot
  never left stage 3. Cause (sixth pass): it walked toward the middle of the exit's box, which in stage 3 lies
  behind a wall across the exit passage, so its search found no way and it stood at the nearest pit's edge. The
  exit takes a player anywhere in its box; the autopilot now heads for the box's nearest reachable cell and plays
  stage 3 through its boss, the death demo and the result into stage 4 like the other stages. The game was not
  changed.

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
| Time over | no text. From the clock's 0 on, for 300 frames: a blast every 5 to 10 frames somewhere around the players (38 of them: an explosion, black smoke, debris; sound 0x2C at volume 0x1FFF and a chance pitch), the HUD gone after about 40 frames, the picture smeared and going white (9 % at 100 frames, 22 % at 150, 40 % at 200, 65 % at 250, white at 300); black within 26 frames from 302; then loading and the stage's approach scene again | TIME OVER for 180 frames, the stage put back at once (then, after the first comparison had caught only the end: TIME OVER for 236 frames and the blasts in the last 60) | the game's sequence (`VFXND_TimeBomb` 0x12ADB0): no text, 38 blasts in 300 frames, the white by the square of the time, black from 302 |
| Loading | black with `NOW LOADING` before the escape, before the approach's stage and before a boss room | no sign | shown while the port reads (see the stage 1 table) |

Matched without change: the cameras and cuts of the approach (title from frame 60, message 200 to 900, cut at
696), the escape's camera and length, both ending scenes' cameras, cuts and figures frame for frame, the fades
(10 frames in and out; to black over 60; to white over 180), and the staff roll's speed (a line in 70 frames) and
end (counter 10800 and a 120-frame fade).

Closed in the third pass: the players' ship has the game's engine glow (a stream of seven shrinking sprites at
each engine, `0x29FE40`, in place of two round glows: the ball at the nozzle is as large and bright as in the
original's opening); the time over's blasts leave black scorch marks on the floor (the mark's size is the port's:
the game's was not read).

Left as it is, with the reason: on the MiSTer the escape's debris stays at 160 flat pieces (its lighter effects, on
purpose; the PC build draws the game's 640 triangles since the seventh pass). Everything else that stood here was
closed in the seventh pass (below): the debris, the first ending scene's 24 frames before its picture, the save
panel after the staff roll, and the staff roll's hyphen and copyright sign.

The escape scenes of stages 2 to 5 and the approaches after them were run in the original in the fourth pass
(pictures every 10 frames) and set against the port's. Each stage's own ship, its pose and the players' ship are
the same in both at the same scene frames. The blast's course in mean color (red, green, blue of the picture
between the bars; original / port; stage 2, the other three stages run alike): frame 160: 108, 95, 76 / 95, 95,
90; 200: 119, 105, 86 / 117, 111, 104; 280: 148, 126, 99 / 168, 159, 144; 360: 167, 134, 95 / 193, 157, 87; 440:
82, 47, 31 / 69, 28, 13: the port's ball was a little paler and brighter in its middle part (its few sprites were
held at full strength to stand for the game's many: fitted). In the fifth pass the fire ball was made by the game's
own numbers (the table "Closed in the fifth pass" above). The approaches, with the engines' sprite
glow of the third pass: the pictures' mean colors agree to two or three units at every frame tried (for example
32, 24, 26 / 32, 25, 26 at frame 400 and 12, 17, 20 / 13, 18, 21 at frame 880 of stage 3's approach), and the
glow and trail of the distant ship look the same.

## Two players

The original's second pad was fed through the same patch (a second buffer, chosen by the pad record's address).

Matched without change: 2PLAYERS, the difficulty, one player select for both (pad 1 chooses, player 2 gets the
other figure); player 2 starts 135 to player 1's right, in the stage and in the boss room; at the stage start
only one of them kneels at the bomb; the HUD's second panel is the mirror image of the first; the players are
held within 750 of their midpoint (1,501 apart at most); the camera goes from 1,500 (both close) to 2,500 as
they part (original 1500 / 1540 / 1867 / 2220 / 2401 / 2500 at 30-frame steps of walking apart, port 1500 / 1501
/ 1737 / 2130 / 2359 / 2480 with the camera rule of the boss fights' section: within the error of the original's
sampling, which was a few frames late each time) and back to 1,750 on the one player left; rescues, chains, kills and scores count per player and the quota counts both; hurt and death voices are
0x02 / 0x03 for player 2.

| What | The original | The port had | Now |
|---|---|---|---|
| A player out of lives while the other plays on | his score field reads GAME OVER and his panel goes; from about 540 frames after his death PRESS START; Start puts him back beside the other player: 3 lives, full hit points, 120 frames of protection, score = his count of continues | he stayed out until both were out | as the original (Start is taken as soon as he is out, before PRESS START shows: tried in the ninth pass) |
| Joining a one-player game (pad 2's Start) | at once, 135 to the right, 3 lives, score 00000001 (a join counts as a continue) | score 0 | score 1 |
| Result for two | player 1's panel on top, STAGE n CLEAR ! between, player 2's mirrored panel below; player 1's lines are counted first, then player 2's, then both names open; a rank bang for each | both counted at once; the line under both panels; guessed heights | as the original, placed from its pictures |
| Name entry | starts at AAA, down gives the next letter, no sounds | up gave the next letter; a voice sample as key sound | as the original |
| Both players out | one CONTINUE? count for both; Start on a pad brings back that pad's player only (the other stays out, his field reads GAME OVER, later PRESS START) | either Start brought both back | as the original |

Time over with two players (the original's clock written to 240 frames in the two-player state): both players lose
one life at the clock's 0 (3 to 2 each), then the same sequence as for one player (blasts for 300 frames, flag
0x800 at 302, the stage's approach scene again; its music is asked for 719 frames after the clock's 0). The port
does the same (both lives fall, the same blasts and white, the stage again; with the last lives CONTINUE? and GAME
OVER): nothing had to be changed.

Nothing is left here. The one run of the original in which player 2 did not answer his stick after player 1 had
entered the exit was followed up in the seventh pass (below): the exit's code holds nobody but the player who is in
it, and in a new run player 2 walked freely for 180 frames while player 1 was in the exit. The two players' camera
follows the game's rule (above): 1500 / 1501 / 1737 / 2130 / 2359 / 2480 / 2500 at 30-frame steps of walking apart.

## Sound, by events

The emulator stayed muted. A patch at the entry of the game's sound functions (`hdAsSePlay`, `SePlayEx`, music
play, fade, stop, voice stop) wrote every request with the game frame into a ring buffer that the test scripts
read; the port prints the same from `AS_SELOG=2`. This shows which sample is asked for, when, how often and with
which volume and pitch words. **It does not show how anything sounds**: nothing was listened to by a person, in
the original or in the port (the sixth pass recorded and measured both: "The real sound, recorded" below). In the fifth pass the levels, the pitch handling and the
samples' loop points were settled without playing anything, from the sound chip's own registers and memory (the
section "The sound chip's registers" below).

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
| The clock's last half minute | the siren 0x44, a looping sample, from 30 seconds on (volume 0x57F, then 0xD72, 0x1565 and 0x1D59 at 15, 10 and 5 seconds), stopped at 0; `CAUTION!` 0x06 at 30 seconds and `HURRY UP!` 0x07 at 20, each said again after 180 frames of its own turns on the screen (0x06 331 frames after the first; 0x07 331, 419 and 301 frames apart); the seconds spoken from "ten" 0x08 to "zero" 0x12 | nothing | as the original, on the same frames |
| Time over | 38 blasts 0x2C (volume 0x1FFF, a chance pitch 0x400..0x7FF) in the 300 frames after the clock's 0, 5 to 10 frames apart; the music fades 349 frames in | 8 blasts in 60 frames, 236 frames late | as the original |
| Doors, enemy hit (0x49), enemy killed (0x37), player hurt and dead (0x00 / 0x01, player 2 0x02 / 0x03) | | the same | - |
| Boss room, stage 1 | the looping hum 0x33 from the room's start, stopped at the boss's death | none | started at the room's start and when the boss walks, stopped when it attacks and at its death (as the boss document says) |
| Boss entry demo, stage 1 | 0x32 at volume 0x1000 and pitch 0x8F8 at frame 157 | 0x32 at its own pitch | with the game's volume and pitch (all demo sounds, from the demo document's table) |
| Boss fights: the looping samples | stage 2: 0x33 while the boss glides (183 frames on, off while it aims, fires and turns away; 0x3F while its first form sinks); stage 3: 0x3C at volume 0x8CC and pitch 0xCCC for each eye's flight (29 frames apart, 418 frames each; 0x3F for the 92 frames of the collapse); stage 4: 0x3C for the wide laser's 180 frames, with 0x23 and 0x29 at pitch 0x200 for its charge and firing; stage 5 and the last boss: 0x3E at volume 0x15FE while the flame burns (360 frames in stage 5); stage 6: none. 0x40 is never asked for | each played once (and stage 4's laser silent) | started, kept going and stopped as the original: the port's fights show the same lengths (183, 418, 180, 360 frames). Logged in the fourth pass: stage 2's second form (0x33 asked once when the form starts and kept through its coming out and first glides, then a loop for every round of glides, stopped before each attack), the 0x3F of the first form's collapse (179 frames) and the last boss's flame (0x3E at volume 0x15FE for 180 frames): the port's code already did all three. Stage 3's collapse loop was logged in the fifth pass (the legs' hit points written to 0): 0x3F at volume 0xAFF from the collapse's first frame, stopped 92 frames later, not the 60 the port had (the collapse animation waits 32 frames of blend before it runs): corrected |
| Boss fights: the attacks' own sounds (fourth pass: every request of 2,400 frames of each fight, with no input) | stage 3: the steps 0x34 at volume 0x57F and pitch 0x999, the maggots' 0x31 at volume 0x57F; stage 5: 0x32 at volume 0x57F for every rise, the boss's and each worm's, the worms' shot 0x31 at volume 0x699, the fireballs 0x3B with a plain 0x2A on the same frame; stage 6: 0x2F with every blob of the vomit (one every 2 frames) and 0x3D with every blob that lands; stage 2's second form: no 0x30 with the swipe that ends a dash (five dashes, none) | stage 3's at full volume and pitch; stage 5: 0x32 for the boss alone, at full volume, no 0x2A; stage 6: 0x2F every 8 frames and 0x3D for every fourth landing; 0x30 after every dash | as the original. The orders and times of the attacks agree where chance does not decide them (stage 2: the helper every 240 frames, the mortar's landing 89 frames after its shot, 183 frames of the glide loop; stage 3: the same 14 steps of the walk at the same frames, a maggot every 30 frames, the eyes 29 apart for 418 frames; stage 4: charge, shot and loop on the same frames; stage 5: the worms' first rise, the boss's 165 frames later, the flame 170 after that for 360 frames) |
| Stage 4 boss: SMG | each of the two guns asks for 0x4B with every bolt: 16 requests a burst | 8 | 16 |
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

The enemies' own sounds in the stages were set against the original event by event: 1,800 frames at each stage's
start with no input and no damage, three runs of the original for stages 1 and 2 and several of the port with
different chance numbers. The ids, volume and pitch words and the events behind them are the same (stage 1: 0x2F
for a Purple's bite and for one born from a split, 0x31 for a Yellow's ball; stage 2: 0x32 for a lunge and from
the nest, 0x31 for a shot; stages 3 and 6: 0x31; stages 4 and 5: none), and the counts lie in the same range
(stage 1: 0x2F 61 / 49 / 79 in the original, 56 / 97 / 84 in the port; 0x31 17 / 13 / 0 against 22 / 16 / 17;
stage 2: 0x32 96 / 117 / 90 against 82 / 89; stage 3: 0x31 27 against 24; stage 6: 10 against 5). Nothing was
changed. (A first table had the port at half the original's bites in stage 1: its test had left out the 178 frames
in which the enemies already move before the clock starts.)

### The sound chip's registers (fifth pass)

A recording of the original's sound could not be made without breaking the rules of the comparison: the emulator
stays muted, its own audio capture can only be started by a menu action or a hotkey (there is no command line
switch and no remote command for it), its wave log exists only in development builds, and a recording of the PC's
output is silence while the emulator is muted. So nothing was recorded and nothing was played. Instead the sound
chip itself was read: a save state holds the chip's registers and its two megabytes of sample memory, and save
states can be asked for through the same memory socket as everything else. The game was driven through stage 1
(the start, 40 frames of fire, the rescues to the quota, the boss room, the clock written low) and five states
were read.

What the game's code does (read): its two sound calls write the request's volume word straight into the voice's
left and right volume registers and the pitch word into its pitch register, take the sample's address from a table
and key the voice on; every voice has the same envelope (full at once); the master volume is 0x3FFF, full. The
music is a PCM file streamed into the chip's input, whose volume the game sets to 0x3FFF of 0x8000: half.

| What | In the chip (read from the states) | The port had | Now |
|---|---|---|---|
| Volume and pitch words | every voice holds exactly the words of the request log: 0x0AFF / 0x1000 for a plain request; wall hits 0x0400; the rescue voices 0x10FF and pitches 0x0D00 / 0x1300; the stage 1 boss demo's 0x1000 / 0x08F8; the siren at 0x1D59 with 5 seconds left; envelope at full | the same words | - |
| The samples | the 24 sounds found in the voices, decoded from the chip's memory, are the port's files sample for sample (largest difference 0); all 135 sounds of the three banks are 48 kHz, so pitch 0x1000 is a sample's own rate | - | - (the port's pitch stepping, pitch / 0x1000, is the chip's) |
| Loop points | the hum 0x33 and the siren 0x44 go back to their second block (sample 28), as their files' loop flags say | sample 28 (`se_loops.txt`) | - |
| Levels | an effect: sample times volume / 0x4000 (0.172 for 0x0AFF); the music: sample times 0.5 | effects 0.352 for 0x0AFF, music 0.43: the effects 2.4 times (7.6 dB) too loud against the music | the chip's two gains. Written to a file by SDL's disk driver (not played) and measured by correlation with the source files, the port's mix now holds the stage music at 0.497 and the shots at about 0.19 (several overlap; 0.172 expected) |

Levels per event, as RMS of the sample times its gain, in dB below full scale (the original and the port now / the
port before): the voice at the stage's start -27.2 / -21.0; a shot -30.7 / -24.4; a shot's wall hit -50.7 / -44.5; a
rescue voice -25.7 / -19.5; the quota voice -26.2 / -20.0; "ten" -26.4 / -20.2; the siren at its loudest -20.0 /
-13.8; the stage 1 boss room's hum -45.4 / -39.2; the stage's music -24.0 / -25.3; the boss music -22.1 / -23.5.

One thing the chip's memory showed that no log could: the sound 0x2F (a Purple's bite, a launched Zako, every blob
of the stage 6 boss's vomit) is not its file there. In both sound banks the chip's area for it holds the file's
first 1,024 bytes fifteen times over, without an end mark, so that a voice playing it runs on through the next
sound's sample (0x30): 0.56 seconds of a 37 millisecond piece repeated, then 0.67 seconds of sound 0x30. Every
other sound of both banks is its file. A console does the same: it is a slip in the game's own loading code, with
no timing in it (decided in the eighth pass by reading the loader and simulating it over the bank files: "Closed in
the eighth pass"); the port played the file as it is until the sixth pass (below).

### The real sound, recorded (sixth pass)

With the emulator's sound switched on, its output was recorded without sending it a key: Windows' application
loopback (a capture of one process's sound, here the emulator's; a small recorder written for this) at 48 kHz
stereo, while the game was driven through memory as before and its sound requests were logged against the game's
frame counter. Three recordings: stage 1 from its start demo with no input for 128 seconds; fire, ten rescues, the
exit, the boss's entry and 300 frames of the fight, the clock written low; and the stage's last half minute (the
clock written to 1,900). The port's mix was written to a file by SDL's disk driver for the same events (now at
the game's own pace: `AS_REALTIME=1`). Both were measured the same way: each sound file is looked for in the
recording by correlation around its request; the gain is how strongly the file is in the recording (1 = as in
the file), left and right apart. The emulator stretches its sound a little to keep step with the picture, which
costs a few percent of a correlation; and nothing here is a person's ear.

| What | The original's recording | The port's mix | |
|---|---|---|---|
| Music level | the title's BGM14 0.496 left / 0.491 right; the stage's BGM02 0.481 / 0.472; the boss room's BGM09 0.474 / 0.471; the start jingle 0.458 | 0.500 | the same (the chip's half) |
| Effect level | a plain request (volume word 0x0AFF, 0.172 by the chip's rule): the voices 0x04 0.167, 0x05 0.170, 0x06 0.161 to 0.187, 0x07 0.160 to 0.180, the count 0.148 to 0.191 (two voices that fell on each other read 0.23 and 0.24, the one after them 0.13); a shot 0.163 / 0.170; a rescue's voice 0x14 0.162, 0x15 at 0x10FF 0.242 to 0.281 (0.266 by the rule); the rescue jingle 0x53 0.162; the hit 0x49 0.168 / 0.153; the kill 0x37 0.168; the quota's door 0x43 0.154 / 0.140; the boss room's hum 0x33 0.164 to 0.181 | 0.172 for 0x0AFF (the voice 0x04 0.172, the hum 0.172, shots 0.16 to 0.20 where they overlap) | the same: the fifth pass's levels, read from the chip's registers, are what comes out |
| The siren 0x44 | from the request on (with CAUTION, at 30 seconds), its loop's gain 0.086 to 0.090, from 15 seconds 0.20 to 0.22, from 10 seconds 0.33 to 0.345, from 5 seconds 0.449 to 0.453, off at 0 | 0.081, 0.20 to 0.21, 0.30 to 0.35, 0.46 | the same four steps (0.086, 0.210, 0.334, 0.459 by the volume words) |
| Left and right | equal for every effect, also for the 424 bites of enemies all over the screen (0.161 +- 0.007 left, 0.162 +- 0.007 right): the game does not place effects by position (its two sound calls write one volume word to both sides: read) | every effect in the middle | the same |
| Pitch | a rescue voice asked at pitch 0x1300 fits its file played at 0x1300 (quality 0.62) and not at 3 % more or less (0.39, 0.45) or unpitched (0.19) | pitch / 0x1000 | the same |
| The stage music's loop | BGM02's start is found twice, 102.792 seconds apart | 102.7914 seconds apart (4,933,985 sample frames, the game's table) | the same: the table's loop point is what is heard |
| When a request sounds | 0.100 seconds after the request's frame (CAUTION, HURRY UP and every count voice, to the millisecond) | at once (plus the output's own buffer) | - |
| Sound 0x2F (a Purple's bite and so on) | the recording holds the chip's content: the file's first 37 milliseconds fifteen times over, then sound 0x30 (gain 0.161 / 0.162 over 424 requests, quality up to 0.50); the file itself beyond its first 37 milliseconds is not there (0.025, quality 0.06) | the file as it is, 0.56 seconds | the port's `se_047.wav` is now what the game puts out: 1.23 seconds, the repeated piece and then 0x30 (`build-tools/make_port_data.py` builds it that way; equal to the chip's content sample for sample). A console does the same (eighth pass: the loader's own slip, proved on the bank files) |
| The jingles (stage start JGL02, boss entry JGL07, result JGL03) | the start jingle is in the recording at 0.458, its first sample 80 frames into the start demo | not in the mix at all: the three jingle files are mono and the music player took only stereo files, so no jingle had ever played; and the start jingle was asked for at the demo's frame 0 | mono files play (each sample to both sides); the start jingle begins at frame 80: in the port's mix now at 0.500 from frame 80 |

Found and left, with the reason:

- The boss room's music: in the original its first sample comes about 3 seconds after the request at the fight's
  start, in the port at once. Decided in the seventh pass by reading the music's start (below): the game's code
  has no wait of its own there; the 3 seconds are the sound processor closing the entry jingle's file and opening
  and reading the next one, which is the emulated drive's time. The eighth pass read the stream player itself and
  worked out a console's drive time from its rules: 32 to 100 frames; the port now waits the middle, 66 (below).
- The stage's music after the start demo: its first sample lies at about frame 618 of the demo in the original, at
  591 in the port. The same: the game asks for the fade-in at 596 and the stream's seek and first read take 14 to
  22 frames in the emulator; drive time: 12 to 24 frames on a console by the player's rules (eighth pass), and the
  port now waits 18.
- In the boss room, with the clock written from 7,605 to 700 in one step, the siren was not heard until about 2.5
  seconds after its request. Read in the seventh pass: the clock's code starts the siren and sets its volume in
  one call, with no path that delays or restarts it. The eighth pass found the cause one level up: the boss room's
  entry turns the sound effects off while it loads and sends the room's sound bank, and a request in that window
  is refused and asked again every frame; the clock had been written inside that window. Nothing to copy.
- The time over's blasts (0x2C at chance pitches, 38 of them over each other) and the boss demo's 0x32 were not
  measured one by one (too many sounds at once for the correlation).
- The boss entry's and the result's jingles were not looked for in the recordings (they now play in the port; their
  start frames are the port's as before).

Left as it is, with the reason (the fade lengths that stood here as guesses were all read in the seventh pass:
below): stage 2's second form had been logged with its hit points held at 1, where it moves at twice its speed,
and the close swipe's own sound 0x30 (a player nearer than 600) and the stage 5 worms' swipe had not been seen in
the logged fights. All three were run in the ninth pass (the second form at its normal speed, the player kept near
the boss, the player kept beside a worm's hole): "Closed in the ninth pass".

## The attract sequence and the options screen

The original was left alone at its title and watched through one whole round (pictures every 20 frames).

| What | The original | The port had | Now |
|---|---|---|---|
| When the opening scene plays | after the two company logos (860 frames) and before the title: 1,570 frames; the title then stands for 180 seconds and the round starts again. The scene is never behind the title | behind the title's logo and PRESS START, from 20 idle seconds on, until a button | the program starts with the opening (the company logos are left out on purpose), then the title; after 180 idle seconds the opening again; any button ends it |
| The opening scene | between the black bars of every scene: space, the ship crossing with its two exhaust trails; the story in three text pictures (`op_txt_01..03`, layers of one block 539 x 219 at 40, 132) that come in 190, 610 and 1,030 frames into the scene and go together at 1,240 to 1,330; music BGM11, faded out from 1,360; the scene fades in over about 120 frames and out at its end | no bars, no text, the title's music | bars, the three text pictures at the original's place and times (lines at the same rows), BGM11 with its fade (new data files `op_txt1..3.bin`) |
| The opening's space | a dense field of stars, with a few thin light streaks passing beside the ship | nearly black with a few streaks: the sheet that carries the streaks, see-through in the game, was opaque black in the port's scene file (made before the format carried texture alpha) and hid the star sphere; no black bars | `op_w.bin` made again; the sheet is blended over the ship; bars as in every scene. The whole picture's mean color is 12 / 16 / 15 in the original and 12 / 15 / 15 in the port at the same shot |
| The ship's engines | a bright white-cyan ball just behind each nozzle (the game's sprite stream, seven shrinking sprites an engine) and the trail | one large dim and one small bright glow | the sprite stream (four sprites an engine on the MiSTer); the trail's brightness was already the original's (band means 29 / 65 / 77 against 27 / 62 / 77) |
| After the scene: the logo | on black: 13 white letter pieces fly in one after the other, one every 11 frames, each from three times its size in 9 frames, landing with the shot sound 0x1F; then a red pattern comes up behind the letters over 120 frames while the white fades (music BGM01); 210 frames later the bevel comes up over 120; the picture goes white over 90 frames, stays white 150, and the title comes out of the white (music BGM14) | the title's finished logo fading in | the game's sequence from its title task (`0x1A6BD0`), its element table and its four pictures (new data files `logo_a1.bin` to `logo_a4.bin`): the pieces are in the same places as the original's at the same frames (pictures every 2 frames). The tweens are taken as straight lines |
| Menus: how they open | the main menu's header comes in over frames 4 to 16 after Start, its items over 28 to 44, the cursor lights at about 84 and input is taken from about 100 (a press 50 frames in is ignored). OPTIONS: the menu fades out, the picture goes white from 60 to 156 frames, the options panel comes out of the white by about 200; input from about 180; the title's music is faded out. EXIT: white from 28 to 80 frames, then the bare title picture and the memory card notice, and the title's music again | at once | the same three transitions with these times and the same waits (scripted tests skip the waits); after EXIT the save panel on the bare title picture, then the main menu opens again ("The save screens" below) |
| Options: BGM TEST | twelve numbers 00 to 11 that wrap (left from 00 gives 11); the game's table gives the tracks BGM01, 14, 11, 02, 03, 04, 05, 06, 07, 09, 08, 10; leaving the row or Triangle fades the music | the files 02 to 15 by their own numbers | 00 to 11 with the game's table |
| Options: sounds | 0x46 for up and down and for left and right on SOUND and VIBRATION, nothing for left and right on BGM TEST, Circle answers only on EXIT (0x47) | 0x46 for every left and right, 0x47 for every OK | as the original |

Left as it is, with the reason: the two company logos before the opening are left out on purpose. (The logo's
tweens were read in the seventh pass: they are straight lines; what the port lacked was elsewhere: below.)

## The save screens

The original keeps one save on its memory card and shows a panel every time it touches the card. The comparison
copy of the emulator was given an emulated card of its own (a blank, unformatted 8 MB card at first) and every
panel that a working card can bring up was run, with the save task's states read from the game's memory each frame
(its work area at `*0x3E0184`), pictures, and the sound request log.

What the program does (read: the save task `0x2A3560`, its state table `0x39CF30`, the message table `0x3CE330`,
the callers in the main loop `0x1436C0` and in the options' exit `0x160580`):

- Three save points: the program's start (the card is checked; a save is loaded, or made when the card has none);
  leaving the OPTIONS screen; and the end of a game (the main loop's state 5, reached after a game over and after
  the staff roll; the pause menu's RETURN TO TITLE ends the game the same way: read and run in the seventh pass),
  where the save is written.
- Fourteen message pictures (`system_message_01` to `14` of `UI.TXD`, 256 x 128, drawn 376 x 176) on one panel
  with the header CAUTION. With a working card five can come: 13 "Now loading from the memory card ...", 6 "Now
  saving ...", 12 "Now creating a save file ..." (the card has no save yet), and on a blank card 2 "... is
  unformatted. Format memory card ...?" with YES / NO, then 11 "NOW formatting ..." or 14 "Format cancelled. ...
  press the O button". The other eight are for no pad, no card, a full card, a changed card, damaged data and a
  failed save.
- The save itself (`0x3E01D0`, 9,636 bytes, with a CRC-32 in its last word, `0x2A67F0`): the TOTAL SCORE ranking
  (four difficulties of eight places), the STAGE ATTACK rankings (four difficulties, four kinds, six stages, eight
  places), the sound and vibration options, and the top score (5,000,000 to begin with).

What was measured (frames; the emulator's card answers at once, a console's is slower, so the busy panels'
lengths are the emulator's):

| Where | The original |
|---|---|
| The panel | fades in over 7 frames and out over 8; no sound for the cursor or for an answer (nothing in the request log); left / right move between YES and NO (NO is under the cursor at first), Circle answers; up, down and Cross do nothing |
| Start, a save on the card | on black: the loading panel from frame 69 of the program, standing 17 frames, gone at 95; then the logos |
| Start, a blank card | on black: the question at frame 43. NO: 12 frames later "Format cancelled", which waits for Circle; then the logos. Nothing is saved, and the question comes again at the next save point |
| The question answered YES | (run after the options screen) the formatting panel 26 frames after the answer, standing 92; the creating panel 29 frames after it has gone, standing 128; the title's music is asked for when it has gone |
| After OPTIONS | out of the white onto the dark title picture alone; the save task starts 156 frames after EXIT, the saving panel 26 frames later (the question 11 later, on a blank card), standing 38; when it has gone the music (track 0x11) is asked for and the main menu opens again as it does after Start |
| After a game over | GAME OVER, black, NOW LOADING for about 190 frames, black; the saving panel 32 frames after the main loop's state changes, standing 37; then the title comes out of the black over about 60 frames, with its music |

The port (`pinedra/as_save.h`): the same panel from the same pieces of the UI sheet and the game's message pictures
(new data files `sysmsg02.bin`, `06`, `11`, `12`, `13`, `14`), at the same three save points, with these times. Laid
over the original's picture of the question, every part of the panel (header, word, brackets, box, message, YES /
NO) lies within half a pixel of the original's. "The card" is one file, `as_save.txt`, in the data folder: sound,
vibration, the cleared-game extras, the top score, the four TOTAL SCORE tables and (since the seventh pass) the
stage records, as text, closed by the game's own CRC-32 of the text. No file is the original's blank card: the question; YES makes the file (formatting,
creating), NO keeps nothing until the question is answered YES at a later save point. With a file, a score that
enters the ranking is also written at once (the console writes only at its save points; a MiSTer is switched off
without leaving a game). The older `hiscore.txt` and `unlock.txt` are read when there is no save and carried into
it. `AS_NOSAVESCREENS=1` leaves the panels out (the file is read, written and made as before); scripted tests and the
autopilot leave them out unless `AS_MENUWAIT=1`. Port runs (`data/cmp_save.sh`, `data/cmp_saveend.sh`): the question,
both answers, formatting and creating, loading (the title's music 98 frames after the program's start; the original
leaves its save task at 95), saving after the options (the music 232 frames after EXIT; the original 231) with the
changed sound option in the file, and saving after a game over.

Left as it is, with the reason: the eight panels for a missing pad or card, a full or changed card, damaged data
and a failed save cannot happen with a file and are left out on purpose; the busy panels stand as long as in the
emulator, which is shorter than on a console (an emulator against console question, not measurable here); the port
takes A, R or Start for the original's Circle (its pad). The stage records and the panel after the staff roll and
after RETURN TO TITLE were closed in the seventh pass (below).

## Closed in the seventh pass

Every entry of the "left as it is" lists was taken up again. "Read" means the routine was followed in the game's
code (the decompiled listing, with the raw code for arguments that travel in float registers or on the stack);
"run" means a new run of the original with numbers or pictures. Where a reading and the original's pictures
disagreed, the pictures won, and that is said.

| What | The original (read / run) | The port had | Now |
|---|---|---|---|
| The gift words and the points | read (the popup widget, class 0x28, per frame `0x1AD660`; table `0x2E4BA0`) and run (pictures every 5 frames around a LIFE UP rescue): a popup keeps a pointer to a place and draws its text centered on that place raised by an offset in world units: 150, then +45, +27, +16.2 ... (a step that shrinks by 0.6 a frame) to 257; alpha up by 42.5 a frame for 6 frames. The points hang on the prisoner's place, the word on the PLAYER (his place is read every frame): the word stands over the player and does not pass the points (what looked like climbing in the first pass's pictures was the player walking). In the pictures both are full until 44 frames after the rescue and gone by 51 (the code's own count read as 37; the pictures were taken) | the word climbed 45 pixels past the points in half a second at the prisoner's place; no fade; 60 frames | the game's widget: place pointer, offset, alpha, 50 frames. The port's pictures at the same frames show word and points as the original's |
| The rescue's glow and streaks | read (`VFXND_Forward` `0x133240`): added as light in (64, 128, 255). Two flat quads of the round glow on the FLOOR, corners 256 out; alpha up over 16 frames, 60 frames, then shrinking to nothing over 30. 32 streak slots; from frame 16 to 106 up to four start a frame: half width 16..32, length 128..256, rising 32..48 a frame for 10..20 frames, full at the head and nothing at the tail | three upright glows for 95 frames; one slow streak a frame (8..15 a frame, 24..32 frames) | the game's effect (16 slots on the MiSTer) |
| LIFE UP's lines and sparks | read (`VFXND_Cure` `0x1305E0`, `VFXND_PlayerAura` `0x132A30`): 6 strands of 16 one-pixel segments that hang on the player: each point takes the place of the one before it, the head flies on at 10..20 a frame and bends back toward the player; a dead strand starts again during the first 60 frames. 36 round glows in (64, 255, 128) along nine bones, up to alpha 128 over 60 frames, then drifting upward, shrinking and fading over 60 | two circling chains of streaks and 18 climbing glows of the port's own | the strands by the game's rule; the 36 glows along a standing figure's trunk, arms and legs (the port has no bone places at hand in the effect code: the one thing here that is not the game's), every second one on the MiSTer |
| A rescued prisoner | run: gone between 85 and 90 frames after the rescue. Read: his release animation (80 frames) comes through a blend of rate 0.5, which holds it at its start for 4 frames | 80 | 84 |
| Animation changes through a blend | read (`0x14F7B0` with its blend flag; all 73 calls of the change function looked at): only a few changes blend, and those hold the new animation at its start for floor(1 / rate) + 2 frames: the stage 1 boss's cast (3 frames) and change of form (2), its ring slimes' death (3), the deaths of stage 1's walkers, the pink humans, the first spitter and the twisters A and B (3), a twister's shot (3), the rescued prisoner (4), the stage 3 boss's collapse (32, in the port since the fifth pass). Every other change is set at once (among them all of the stage 2, 5, 6 and last bosses'). Confirmed in the running original on two of them: the collapse (92 frames) and the prisoner | the holds missing except the collapse's | the holds at the places listed. The stage 1 boss's first cast now falls at fight frame 173 (the original's lies between 173 and 181 on the port's count) |
| Stage 6 boss: the round | read: every state's length from the boss task and its animation callback (no blend in this boss): from a choice, the crouch 120 frames, the flight 61, the landing 24 to the next choice; the vomit 304 with a blob every 2 frames of the vomit task's own timer from frame 91 to 279; the helpers at frames 21, 45, 69, 93, 117 of 176; the walk 242. Round 1,132 | each timed state one frame long, the walk one short, the blobs on the frame counter's even frames: 1,135 | the game's counts. The port's sound log now reads as the original's: first take-off 122, landing 183, first blob 298; round 1,132; last blob to take-off 145; last helper to take-off 421 |
| The death demos' blood fountain (stages 1, 2, 5) | read (`VFXND_Death00` `0x136B30` with the demo's values): color (255, 0, 0, 255). A squirt does not fade in time: it is full at its near end and has no alpha at its far end, and it narrows to nothing over its life. A drop fades from 255 over its life | one alpha along a squirt, and the strength fitted at 180 | the game's 255 with the squirt's own gradient (the enemies' fountain too). Stage 2's death demo, mean red of the picture at frames 60, 100, 160, 240, 300, 340, 460: 58, 62, 64, 75, 41, 37, 18 against the original's 58, 63, 51, 69, 46, 35, 19: what the fit had given |
| Floor marks; the scorch mark | read (`0x1417A0`): a mark's size word is its half DIAGONAL (the corners lie that far out on the mark's own axes). The time bomb's scorch mark: black, 960..1216, alpha 255 falling by 1 a frame | the size word taken as the half side (every blood mark twice the area); the scorch 280..420 at alpha 192 | marks by the half diagonal; the game's scorch mark (the MiSTer keeps its smaller one) |
| The escape's debris | read (16 `VFXND_Fragment` effects of 40, `0x13EC70`): 640 untextured triangles; each effect one gray 64..127; a triangle's corners 16..32 * S out in its own plane; three angles turning up to 4 degrees a frame; 0.5..4 * S a frame from within 512 * S of the middle; fading over 480..600 frames | 360 flat pieces facing the camera, one gray, 4..24 * S a frame | the game's 640 on the PC build (the MiSTer keeps 160 of the old kind). Mean color between the bars, original / port now / port before, at scene frames 200, 280, 360, 400, 440: 119, 105, 86 / 129, 116, 100 / 137, 125, 108; 148, 126, 99 / 159, 140, 119 / 164, 149, 127; 167, 134, 95 / 172, 148, 117 / 176, 155, 122; 159, 108, 65 / 158, 123, 78 / 166, 129, 81; 82, 47, 31 / 57, 41, 29 / 68, 44, 30 |
| The sprites' fade rule | read (`VFXND_ScatterSprite` `0x13E280`, `VFXND_Blood00` `0x1383D0`): a straight line from the start alpha to nothing over the life, no fade-in; the color scale to the chip is 255 -> 1.0 for textured sprites | the same | nothing to change. (Read besides: the effect pass sets depth writes on and sorts a buffer far to near. Drawn that way the fire ball comes out dark and torn, mean red 74 against the original's 148: that reading is wrong somewhere and was not kept; test switch `AS_EXPDEPTH`) |
| Stage 7's death demo | run with pictures every 20 frames: mean color original / port at 280: 255, 254, 234 / 252, 244, 220; 360: 255, 253, 213 / 253, 237, 187; 420: 250, 201, 123 / 235, 175, 105; 460: 139, 90, 56 / 140, 91, 58; 520: 40, 36, 29 / 41, 34, 27 | - | nothing to change: the white does not last longer in the port |
| UV animations seen in a picture | run with the game camera's pitch and distance written into its work area (the port has the same two test switches): stage 4's star dome under the stage: the stars move (+18, -1), (+18, -2), (+21, +1) pixels in three boxes over 16 frames; the port (+18, -1), (+18, -2), (+16, +4). Stage 6's veined surface in the pits: the picture repeats after 96 frames in both. The last boss room's starry bowl: (0, +3) pixels every 8 frames in both | - | nothing to change: sense and rate are the game's, so the vertex program's product is the one the port uses. (At such a view the original drops the dome's huge triangles in and out, and the port shows a wall's back that the original does not: views the game never has) |
| The fade lengths | read: all 26 calls of the music fade (`hdAsSoundFade` `0x15D000`, length in a float register) and every caller of the screen fade (`0x18BB30`). Music: boss music in over 15 frames; the result's jingle in over 5; the boss entry's jingle in over 10; the stage start's jingle in over 30; at the exit out over 30; at a death demo's start out over 30; leaving a stage (result done, time over, game over) out over 20; after the approach out over 30, waited for; the opening's music at full level from its start; cut at once (no fade) when the player is chosen, when the options open and in BGM TEST; the staff roll's music plays on through the 120-frame screen fade and is cut after it (run: the cut came 122 frames after Start). Screen: black over 10 frames at the exit; the demos' fade-ins 10 | boss music, result and entry jingles at once; start jingle at once; exit 45 / 45; no fade at the death demo; 45 and 60 where the game has 20; approach cut; opening's music in over 30; 30 and 60 frame fades where the game cuts; the staff roll's music faded over 120; demos' fade-in 20 | the game's lengths at every place |
| The music's start | read (`hdAsSoundProc` `0x15D380`, the request `0x15D110`): no frame count and no wait anywhere; a request opens the file, a fade-in call seeks, preloads and starts it, each step waited for from the sound processor. So the 3 seconds before the boss music and the 14 to 22 frames before a stream's first sample are the drive's time (in the emulator), not the game's; the siren has no delayed path | - | not copied in this pass; the eighth pass worked out a console's drive time and set it (below) |
| Two players at the exit | read (`hdAsGameUpdate` `0x144A90`): the player who enters is hidden and made inactive; nothing is written to the other, who plays on; the stage ends when nobody is active. Only an active player's Start pauses. Run (the two-player state): with player 1 in the exit, player 2 walked 7 a frame left, right and down for 60 frames each; when he entered too, the music's fade was asked for on that frame and the boss room came 92 frames later | the same; but a player already in the exit could pause | only a player in play can pause |
| The opening logo | read (title task `0x1A6BD0`, tween engine `0x153F80`): every tween is a straight line. What differed: the pieces are added as light and fade by the square of their fade; the red pattern's tiles are 65.016 apart and the pattern waves sideways (12 pixels, a wave every 50 lines, 480 frames a cycle); a gleam runs down the bevel (a band of 64 lines, 1.0667 lines a frame, again after 336); the white-out's color rises with its alpha (gray halfway, as the original's pictures show) | blended pieces, a still pattern at 64, no gleam, a white layer | as read |
| The staff roll's text | read (font table `0x2D9980`, character list `0x2D9380`): the roll uses font 1, the UI sheet's 10 x 16 cells, which has the copyright sign (in the cell of '^') and the hyphen; in the game's fonts '.' and '-' sit in each other's ASCII places | the roll in the other font, with the hyphen and the copyright sign drawn by hand; text() showed a '.' for a '-' | the roll in the game's font from the UI sheet the port already has; text() takes the two cells the right way round |
| The first ending scene's first 24 frames | (seen earlier: the picture comes up 24 frames into the scene's clock) | shown | black, then the fade-in |
| The save panel after the staff roll and after RETURN TO TITLE | read (pause UI `0x1B7DD0` sets game flag 2; `hdAsCtlProc` leaves with result 1 as after a game over; the staff roll's widget ends into the same main loop state) and run with the memory card from a clean boot: RETURN TO TITLE: the music's fade on the next frame, black from frame 16, the main loop's save state at 320 (the emulator's loading), the saving panel 31 frames later, open for 30, gone at 397, the title at 399. Staff roll: Start, the 120-frame fade, the save state at 128, the panel 29 later, gone at 201, the title at 205. The same panel as after a game over both times. (A loaded save state makes the game take the card for a changed one: card runs need a clean boot) | the panel at both places; RETURN TO TITLE cut to it at once | RETURN TO TITLE: the music out over 20 frames, the picture black over 10, then the panel |
| The stage records (STAGE ATTACK ranking) | read (save block `0x3E01D0` from +0x180, init `0x2A68A0`, place search `0x1B1BF0`, insert `0x1B1960`, result task `0x1AE9D0`, the ranking screen's definitions `0x2E2EF0..`) and run (the ranking's CLEAR TIME page pictured): four kinds for each difficulty and each of the first six stages, eight places with a rank letter: STAGE SCORE (the score earned in the stage), CLEAR TIME, the kills, the highest combo; defaults 1,000,000..300,000, 3'30"..4'40", 150..80, ranks S S A A B B C C. They are filled after every stage's result, in STORY too: when one of a player's four values makes its table the result's name entry opens, and all four go in with the stage's rank. RANKING: L1 / R1 through five kinds, left / right through the stages. STAGE ATTACK is one stage without an approach scene; after its result the save and the title. The HUD's TOP is one value for all difficulties | no stage records; the result's name entry only for the TOTAL SCORE table; STAGE ATTACK went on to the next stage; TOP = the difficulty's first place | the records with the game's defaults and rule, in the save file (lines `S ...`); the name entry opens for them; the ranking's five pages with the game's title words, stage box, rank column and letters (the fire stick left / right or Select changes the kind; since the eighth pass also the pad's L and R shoulders); STAGE ATTACK ends after its stage; one top score, kept in the save. The port's CLEAR TIME page lies on the original's picture (`m_o6_rank_o2`, `m_o6_rank_p`) |

What this pass had read but not rebuilt (the TOTAL SCORE table's own name entry, STAGE ATTACK's game over, the mode
menu's place and locks, the stage 4 boss's firing pose, the player select's pose time) was taken up in the eighth
pass, below.

## Closed in the eighth pass

This pass took what the document still listed: the three effects that had never been built, the menu and score
screen rules that had been read but not built, and the three questions that had been put off as needing a real
console. Those three were decided from evidence instead: the graphics chip's settings were read out of the display
list the game builds in memory (save states taken at the effect's frame), the sound bank's upload was followed in
the game's code and then simulated over the bank files, and the music player's module was read whole. "Read",
"run" and "seen" mean what they meant in the seventh pass; where a reading and a picture disagreed, the picture
won, and that is said.

| What | The original (read / run / seen) | The port had | Now |
|---|---|---|---|
| Depth and blending of the effect sprites (the escape's fire ball, the boss death's blood and smoke) | read in the display list of two save states (the escape 160 frames after the blast's sound; stage 4's death demo at frame 300): through the whole effect pass the depth test is on (nearer or equal), depth writing is on, and textured sprites are drawn with the chip's alpha test set to "at least 64 of 128, else picture only": a pixel under half alpha goes to the picture and leaves the depth alone, a pixel from half alpha on also writes its depth. Untextured batches (the debris triangles, the spark lines) have no alpha test: every pixel writes depth. Blending is per batch: normal or added. The batches come in the order the effects were made (escape: eight smoke bursts, blended and added by turns, the glow burst, sixteen debris batches, the lines; boss death: the four smoke bursts, then the sixteen blood jets), each sorted far to near | every layer added or blended with no depth written (and for the boss death a plane through the burst's middle to order blood and smoke); the seventh pass's test wrote depth for every pixel, which was wrong in the threshold | the chip's rule on the PC path: buffers in the game's order, each sprite's pixels under half alpha drawn without depth and the rest with it, debris with depth. The escape's fire ball, mean color between the bars, original / port now / port before, at scene frames 200, 280, 360, 400, 440: 119, 105, 86 / 127, 113, 95 / 129, 116, 100; 148, 126, 99 / 155, 134, 109 / 159, 140, 119; 167, 134, 95 / 167, 138, 98 / 172, 148, 117; 159, 108, 65 / 152, 106, 67 / 158, 123, 78; 82, 47, 31 / 54, 39, 28 / 57, 41, 29: within 10 units except at the very end (the last sprites die a little early). Stage 4's death at frame 300 (whole picture): original 104, 59, 48; port now 105, 62, 58; before 112, 74, 68. The MiSTer's lighter effects are untouched (the rule is off there; `AS_EXPDEPTH=0` turns it off on the PC) |
| Sound 0x2F in the chip | read (the bank loader `0x1B6640`) and proved on the data: a bank is an FBC file of whole VAG samples; the loader sends each sample to the sound chip through one 1,024-byte buffer on the sound processor: a sample whose size is not a multiple of 1,024 goes in one transfer of its whole size, one whose size is a multiple goes in 1,024-byte pieces, and the loop that does that never moves its source pointer on, so every piece is the sample's first 1,024 bytes. Sound 0x2F (15,360 bytes = 15 x 1,024) is the only sample of all three banks with such a size. Run over the three bank files, that loop gives the chip's memory of all ten save states byte for byte | the chip's content, built by `make_port_data.py` | nothing to change: the content follows from the game's own data and code with no timing in it, so a console holds the same and the port's `se_047.wav` is right |
| The music's start | read (the stream player `BGM.IRX`, Sony's sample player, disassembled whole): open reads the 44-byte header, a preload is two reads (307,200 bytes for a stereo file), the start begins the transfer at once; no timer and no fixed wait; the game opens a file (with a first preload) and, at the fade-in, seeks back and preloads again. The disc is a DVD. With a console's drive (2.2 to 5.5 MB a second, seeks of 0.1 to 0.3 s) that gives 12 to 24 frames for the stage's music (its file is open since before the start demo; the emulator's 14 to 22 lies inside) and 32 to 100 frames for the boss room's (stop and close of the entry jingle, open, preload, seek, preload; the emulator's 180 lies above) | at once | the middle of each range: the stage's music 18 frames after it is asked for, the boss room's 66 (`AS_NOMUSWAIT=1`: at once) |
| The siren that came late in the boss room | read: sound effects and the music go to two separate drivers on the sound processor, so an effect never waits behind a music start. The cause is the room change: entering the boss room stops all 24 voices, turns the effects off, loads and sends the boss room's sound bank (1.46 MB), and turns them on again; a request in that window is refused and the clock's code asks again every frame, so the siren starts on the first frame after the upload | - | nothing to copy: the port has no such window (its sounds are all loaded), and the measurement had written the clock inside it |
| Stage 4 boss: the wide laser's spirals | read (`0x16DB10`): not ribbons but lines one pixel wide, added as light: 32 slots of 8 segments; one new spiral a frame while the laser fires or fades: its head circles the beam at 480 to 544 times the beam's width, 10 to 18 degrees a frame either way, and runs out along it at 20 to 116 a frame; each point takes the place of the one before and is pushed away from the head; pink-white at the head to purple at the tail; 30 to 60 frames. Seen (a burst of pictures at the firing sound): thin pale loops around the muzzle and the beam's root | left out | built by that rule (16 slots, a new one every second frame, on the MiSTer); side by side with the original: `m_o7_laser` |
| Stage 4 boss: the machine guns' bolts | seen in the same pictures: short orange dashes (the boss document's color, 255, 128, 32) | the purple bead trail of the humans' shots | orange (the trail's length is still the port's enemy shot's) |
| Stage 5 boss: the fireballs' launch ring | read (`0x1746F0`, the Ring effect `0x13CC30`): one for each ball at the place it starts from, in the plane across its direction: 32 untextured quads added as light, orange (255, 160, 16) at the outer edge and blue with no alpha at the inner; a disc 128 across that opens into a ring about 480 across and 32 wide while it fades over 60 frames. Seen: thin orange rings around the boss | left out | built by that rule (16 segments on the MiSTer): `m_o7_ring` |
| Stage 5 boss: how the fireballs leave | seen in those pictures: two tight groups of three, one along each arm. Read (the boss document, `0x1742FC`): a ball starts along the line from its arm's root to its own node, in space, is steered in space toward the player (never under 32 high) and loses 0.2 of speed a frame | a flat fan of 200 degrees, steering in the plane, 0.1 a frame | the game's rule; the port's pictures show the same two groups |
| Stage 6 boss: the vomit's landing splash | read (`0x176E7C`, the SparkLine effect `0x13FB70`): every blob that lands throws 32 lines one pixel wide, added, green (64, 255, 32) at alpha 128: upward within a wide cone, 24 to 32 long, 16 to 32 a frame, pulled down by 0.05 a frame, gone in 30 frames. Seen: a fringe of short green lines around the pool | left out | built by that rule (8 stronger lines a landing on the MiSTer): `m_o7_splash` |
| The TOTAL SCORE table's own name entry | read (widget class 0x39, `0x1B3950`; the HUD panel `0x1ABEE0`) and run (the score written to 3,333,333, the last life taken; pictures every 10 frames: `m_o7_go_o`, `m_o7_go2_o`): when the last life is gone and the score makes the difficulty's table, the player's life panel goes and under his score stand a yellow HI-SCORE! and ONE red letter, A; up and down step through 47 characters and two signs, BACK (a return arrow) and END (a small "ED"); Circle takes the letter and opens the next place with A (a fourth place offers only BACK and END), on END it finishes; Cross steps back; a '_' takes turns with the letter every 50 frames; 600 frames without a key finish it; with no letter taken the name is SEG. CONTINUE? waits until the entry is done (its count began 43 frames after the entry was finished); a continue afterwards cuts the score, the table's entry stays. Not asked in STAGE ATTACK. The same entry on the last stage's score screen, which closes as soon as no entry is open. Nothing else writes that table | the name from a stage result's entry (or "AAA"), written at every result, at RETURN TO TITLE and at a continue | the game's entry at the game's two places, with its characters, keys and times (`data/cmp_goentry.sh`, sheet `m_o7_go_p`); a stage's result, RETURN TO TITLE and a continue only raise the HUD's TOP. The last stage's screen ends 90 frames after the last name, or after 130 frames with none (the 730 frames seen earlier were an entry left alone). BACK and END are drawn with stand-in glyphs of the port's font, and the last stage's screen still takes its name by the result screen's three-letter rule |
| STAGE ATTACK: out of lives | read (`0x145400`: the join and continue test answers no in that mode; `0x1B7AA0`) and run (the mode word written at the player select; `m_o7_sa_o`): the HUD has no 2UP field; 103 frames after the death GAME OVER comes up while the picture goes black, the voice 28 frames later, black 314 frames after the voice, then the save and the title. No CONTINUE, no count, nobody can join; the mode is for one player | CONTINUE? as in the story; a second player could join | GAME OVER at once (spoken), 300 frames or until Start, the save, the title; no join, no 2UP prompt (the black comes at once, not over 30 frames) |
| The menus' order and locks | read (menu tree `0x3A37E0`, rules `0x1A7DD0`): 1PLAYER -> MODE (shown once any difficulty has been finished) -> difficulty -> stage (STAGE ATTACK) -> PLAYER SELECT; 2PLAYERS goes straight to the difficulty; the fourth difficulty opens once NORMAL or HARD has been finished; the difficulty's cursor stands on NORMAL every time; in STAGE ATTACK a difficulty with no cleared stage is gray and stepped over and only the stages cleared on the chosen difficulty are listed; Cross goes back one level, and does nothing in the main menu and in PLAYER SELECT | the mode after the difficulty with a stage number beside it; one unlock mark for everything; back from PLAYER SELECT and from the main menu | the game's order, places and locks; the save keeps a cleared word for each difficulty (a save from before counts as NORMAL finished) |
| PLAYER SELECT: the pose | read: no counter; the pose animation's end (2.0 seconds) starts a white-out. Run (pictures every 6 frames from the OK): the picture stands unchanged for 120 frames, then its mean rises in a straight line to white in about 105 frames and the loading cuts in: 224 frames from the OK to the game's mode change | 80 frames and a 10-frame white-out | 120 and 105 (scripted tests keep the short ones) |
| RANKING: the kind switch and the rows | read (list class 0x33, `0x1B20F0`, `0x1B2A30`): on every change of kind, stage or difficulty the rows come in again: row n from 48 pixels to the right and from no alpha over 6 frames, 3 frames after the row above; on a change of kind the two title words too (from the left with R1, from the right with L1); changes are taken while the rows move; Cross leaves, once the last row stands; Circle and Start do nothing | the pages changed at once; the fire stick or Select for the kind; A, R or Start left the screen | the slide-in as read; the pad's L and R shoulders are the game's L1 and R1 (the pad layer has both; the fire stick and Select stay as other ways); only B leaves. `data/cmp_rank2.sh`, sheet `m_o7_rank_p` |
| Stage 4 boss: the pose while its guns fire | seen (pictures 24 to 41 frames after the first bolt's sound) and set beside the port's at the same fight frame: the same pose, head down toward the player, shell on the body (`m_o7_laser`, lower row) | - | nothing to change |
| LIFE UP's green glows | (read in the seventh pass: along nine bone pairs of the player's skeleton) | along a standing figure at the player's place | on the player's own posed bones, the game's nine pairs (`m_o7_aura_p`) |
| Stage 1 boss: the first cast, measured on its own | run: counted from the entry demo's first frame the first launch's sound (0x2F) comes at frame 605 (the demo's flag stands 445 frames in the original, 13 more than its cameras' 432; the fight's own count read 160) | 605 on the same count (its fight count 173 starts 13 frames earlier) | nothing to change: the earlier "between 173 and 181" was the two counts' different starts |

What this pass still listed as left (the last boss's death demo rays, stage 2's second form at its normal speed
and the two swipes, the logo's wave and gleam, the staff roll's font, the fireballs' trail, the machine guns'
bolts, the life panel beside the name entry, STAGE ATTACK's black, the BACK and END signs, the last stage's and the
result's name entry) was taken up in the ninth pass, below; the one list of what is left now stands at its end.

## Closed in the ninth pass

Every entry of the eighth pass's list, and what other sections still called open. "Read", "run" and "seen" as
before; "pictured" means pictures of the original and of the port at the same frames, set side by side or
measured. Where a new run of the original corrected an older number, that is said.

| What | The original (read / run / pictured) | The port had | Now |
|---|---|---|---|
| The boss death's rays (stages 3, 4, 6, 7) | read (`VFXND_Boss06Death` `0x129380`, `Flash3D` `0x13D290`; the last stage calls it as the others, scale 2): 48 rays made at once, alpha 255 falling by 255 / 60 a frame, no fade-in; the ray's picture is not the shot's but `flame00` (32 x 8), whole, its 32 texels ACROSS the ray: soft edges, mean alpha one half | the solid middle of the shot picture: 1.43 times the light | the game's picture. Last boss, mean red before the flash: original 77, 75, 74 (demo frames 150, 161, 167), port 76, 75, 73 (140, 150, 160). After the flash the picture is the burst's four smoke clouds and sixteen blood jets, whose places are chance: three runs of the port with other chance numbers give 126, 104, 90 five frames after the flash and 133, 125, 103 thirty-five after it; the original's one run (120 and 106) lies inside. The earlier "port brighter" was the rays' picture and that chance |
| The escape's fire ball at its end | run again with a picture every 10 frames from the blast's sound (scene frame 120): mean color between the bars at 400, 410 ... 480: 158, 97, 60; 146, 81, 50; 119, 65, 41; 87, 48, 31; 60, 34, 24; 36, 22, 18; 17, 13, 14; 7, 8, 11; 3, 7, 10. The eighth pass's "82, 47, 31 at 440" was a picture taken about 8 frames early (it is this run's 430). Read (`ScatterSprite` `0x13E280`): a sprite is drawn once with its first values before it is stepped, lives until its alpha reaches 0 and is never dropped for its size; the Explode effect also throws 512 white lines one pixel wide (8 batches of 64, 360 to 420 frames) | the sprites stepped once before their first picture; sprites under alpha 3 not drawn; no lines | as read. Port at the same frames: 153, 108, 67; 143, 93, 59; 123, 76, 49; 91, 58, 39; 61, 41, 29; 36, 27, 20; 17, 16, 14; 5, 8, 9; 3, 6, 8; and 124, 112, 93 / 150, 133, 107 / 165, 138, 100 against 122, 112, 96 / 157, 140, 114 / 171, 141, 98 at 200 / 280 / 360: within 11 units everywhere |
| Stage 5 boss: the fireballs' trails | read (launch `0x174484`, `DischargeSprite` `0x13AC30`, the ribbon `0x13B460`): a stream sprite's four channels all step from (255, 160, 16, 255) to (16, 16, 255, 0) over its 31 frames; the ribbon is 32 half wide at the head and nothing at its 60th point, the same two colors along it | orange sprites to their end; a violet streak of one width | the color course of sprite and ribbon; pictured beside the original (`m_o8_fx_p`, `m_o7_ring`): orange tongues with violet tails in both. The MiSTer keeps its pair every second frame |
| Stage 4 boss: the machine guns' bolts | read (`0x170E70`): a bolt is one quad of the shot picture, 256 long and 32 half wide, (255, 128, 32), full at its head and nothing at its tail, 48 a frame for 60 frames, with no trail effect | the enemy shot's 15 glows (720 long) and a purple puff a frame | the game's quad (also on the MiSTer: one quad in place of eight glows) |
| The depth rule's reach | read (the camera's draw `0x1493D0`, the effect draw `0x1501E0`): depth test and depth write are set once for the whole effect pass 1 and no effect kind sets a state of its own, so the rule of the eighth pass (a textured pixel under half alpha goes to the picture only, from half alpha on it also writes depth; buffers in the order the effects were made, sorted far to near inside) holds for every sprite effect: the demos' bursts, the blood, the time bomb's blasts. A second pass without depth (the bomb, the charge, the wide laser, the last boss's flame) follows | the rule for the escape's explosion and the boss death only | every sprite burst is a buffer of its own in the order made, drawn by the rule, on the PC path (not in the MiSTer's lighter effects). Stage 2's death demo, mean red at frames 60, 100, 160, 240, 300, 340, 460: 54, 53, 60, 68, 43, 38, 18 against the original's 58, 63, 51, 69, 46, 35, 19 (before: 58, 62, 64, 75, 41, 37, 18) |
| Stage 2 boss, second form, at its normal speed | run (the first form shot down, then the second form's hit points put back to 100; frames from the first form's fall): the hum 0x33 stops at 333 (emerge 240, glide 93); the long attack's 0x32 77 frames after its turn ends and the hum again 123 after that (200 frames); a dash: 0x3B, the hum 160 to 162 later (39 frames still, about 37 moving, the swipe's 84), no 0x30; a close swipe (the player within 600): 0x30, the hum 80 later; glide 93 frames every round. Read (`0x165F20`): no bullets, no helpers; everything times `2 - hit points / 100` | 0x32 one frame early and the long attack three frames long (0x32 to the hum 126); the turn one frame short | the game's frame counts: hum off at 333, 0x32 to the hum 123, glide 93 (`data/cmp_formb.sh`). The close swipe's 0x30 follows the same clock (its 4th frame); it did not come up in the port's logged runs |
| Stage 5 boss: a worm's swipe | run (the player kept 250 from a worm's hole): the swipe's 0x30 121 frames after the worm's rise sound, that is on the swipe's 41st frame; the player is not hit. Read (`0x174B30`): the choice goes by the distance in space (the player 135 high) of 320 / 640; from the 41st frame the head hurts (45) within 40.5 of the path its tip and its base sweep | 0x30 at the swipe's start; 45 to everybody within 320 of the hole | the sound on the 41st frame; the hit by the worm's posed head (a worm off the screen hurts nobody). The port's run at the same place: 0x30 on the 41st frame, no hit |
| The opening logo | pictured every 5 frames through the sequence (159 pictures) and set against the port's every 4. The logo stands 16 lines higher than the element table's numbers say (lit rows 119 to 327 of 480 in the original, also in the third pass's pictures; the seventh pass's rebuild had put it at 136 to 344). With that corrected the port's pictures fit the original's best at a time shift of 0 through the pieces, the red pattern (mean difference 3.95, 15 before, rising to 8 at 60 frames either way: the wave's and the scroll's phases are the game's) and the bevel with its gleam. The white-out: the black around the logo rises by the square of the time in both (pixel by pixel: 5, 18, 40, 68, 108, 162, 210, 255 against 5, 19, 38, 69, 112, 162, 216, 255), but the layer is ADDED: the original's logo goes pink and white under it | 16 lines low; a thin line of the pattern along the stencil's top and bottom edges; a blended white layer | the sequence 16 lines up, the pattern's strips inside the stencil, the white layer added |
| The staff roll's font | pictured (the dedication with its hyphens, SHIN-YA TAKAGI, KEN-ICHI HASHIMOTO, the brackets, the ampersand, and the two last lines with the copyright sign and the slash) beside the port's roll at the same counters: the same glyphs, size (10 x 16 cells) and spacing (text from column 211 to 498 in both); the port's lines stood two rows high | - | two rows lower (the last lines rest at rows 217 to 256) |
| The MODE and STAGE menus with locks | pictured with the save block's cleared bytes written (EASY: stages 1 and 3; NORMAL: everything; HARD and RETRO: nothing) through 26 presses, and the port with the same state (`AS_CLEARED=5,127,0,0`) and presses (`data/cmp_menu9.sh`; sheets `m_o8_menu_o`, `m_o8_menu_p`, `m_o8_menu_cmp`): MODE with STORY / STAGE ATTACK (the cursor wraps); the four difficulties with HARD and RETRO gray and stepped over; STAGE 1 to 6, or with EASY only STAGE 1 and STAGE 3, the third still in the THIRD row; Cross back one list with the cursor kept. A list opens with its outlines traced in thin white lines over 24 frames, fades in from frame 19 and takes input from 31; closing, it stands 24 frames and fades over 12. The cursor's 0x46 sounds only when the cursor moves | the same lists and places; the cleared stages packed into the first rows; the digit of STAGE n 3 pixels off; no opening or closing; 0x46 for every up and down | rows as the game's; word and digit as the game's item; the opening and closing; 0x46 only for a move. The 27 sound requests of the run are the same in both, one for one |
| BACK and END | read (the entry's character list `0x3A3B20`: codes 8 and 4 = font cells 65 and 66 of the UI sheet, at (10, 64) and (20, 64)): a return arrow and a small slanted END | stand-in glyphs | the game's two cells |
| The last stage's score screen; a result's name entry | pictured every 10 frames with a score that makes the table: only "1UP" and the score (fading in from 75 frames into the screen) and, 100 frames in, the game over's entry: HI-SCORE! and one red A; after END the field reads GAME OVER and the screen ends 37 frames later; the floor is clean. Read: the result panel's entry is that same widget (the two-player result picture of the first passes shows it with three letters taken and END in the fourth place: it had been read as "AAA") | three letters "AAA" at both places; the last stage's screen 90 frames after the name; the death's blood marks still on the floor | the one entry at all three places (`data/cmp_s7entry.sh`: name taken, the screen's end 38 frames after END); a clean floor |
| The life panel at a game over | read (HUD panel `0x1ABEE0`, its close `0x1ACEF0`): when the last life is gone the life panel and the combo close, sliding 30 pixels outward over 30 frames | stayed beside the name entry | slides out and goes (without the fade) |
| The boss gauge at a fight's start | read (fill `0x1B43A0`): the shown value moves 2 gauge units a frame toward the boss's, up at the start and down after damage (the piece in between red); full is 100, and 200 for stage 2's two forms; green above 0.4 of full, yellow above 0.2, red below. Pictured in stage 2 every 5 frames from the entry demo's end: lit columns 0 at frame 65, 53 (red) at 80, 110 (yellow), 163, 216 (green), 273, 330, 405, 440 at 174 | every gauge over 200 frames from frame 45; other thresholds | the game's rule; the port's gauge at the same frames: 0, 53, 110, 163, 220, 273, 330, 405, 440, in the same colors |
| STAGE ATTACK's GAME OVER | read (`0x1B7830`, `0x1A9750`): GAME OVER slides in from 16 above over 30 frames while its alpha rises, the picture is shaded to black over the same 30 frames, then the voice and 300 frames | black and the words at once | as read |
| Music fades are heard in steps | read (the stream player): a volume command is only stored; the player's thread writes it to the chip when a half buffer has been played: every 19,200 sample frames of a stereo file (24 game frames), 21,760 of a mono one. Recorded (the stage music's fade-in at stage 1's start, the emulator's own sound): the file's gain in 0.4 second windows from its first sample: 0.01, 0, 0.06, 0.19, 0.32, 0.44, 0.49: plateaus 0.4 s apart | a smooth ramp | the volume is taken once every half buffer, counted from the stream's start |
| A player out of lives while the other plays on: when Start counts | run (two players, player 2's last life taken): he is out 93 frames after his death, and Start 171 frames after it puts him back at once, long before PRESS START shows (about 540) | Start only once PRESS START showed | Start as soon as he is out |

Pictures of the MiSTer: a test switch holds the rescue's effects on the screen. `AS_RESCUELOOP=<frames>` starts
them again at player 1 every so many frames of play (the floor glow and the streaks, the points, the word LIFE UP
with its green strands and glows; no sound, no score). With `AS_STAGE=0 AS_DIFF=1 AS_GOD=1 AS_NOTITLE=1
AS_NODEMO=1 AS_RESCUELOOP=36` the stage starts at once and a full word and the effects are on the screen at every
moment (tried on the PC build with these switches alone).

What is left after the ninth pass.

Left out on purpose:

- The two company logos before the opening: the port starts with the game's own opening.
- The eight memory card failure panels (no pad, no card, a full or changed card, damaged data, a failed save):
  they cannot happen with a save file.
- The MiSTer's lighter effects: fewer sprites in the death demos and the escape, the fights without the motion
  trail, every second or third piece of several effects, and none of the depth rule: the full effects cost the
  frame rate there (`AS_FULLFX=1` draws them).

Not settled, and why:

- The music fade's steps are in, but in the one recording the whole ramp also ran 1.5 times as long as the fade
  call's 60 frames and began 0.6 seconds after the stream's first sample (the fade task waits for the sound
  processor's answer to every volume command): that stretch depends on the answer's time, was measured once in the
  emulator and is not copied.
- The time over's 38 overlapping blasts, the boss demo's 0x32 and the boss entry's and the result's jingles were
  not measured in a recording (too many sounds at once for the correlation; the jingles' requests and fade
  lengths are the game's by its log and its code).
- The busy save panels stand as long as in the emulator; a console's card is slower (not measurable here).
- A worm's swipe hurts by the worm's posed bones: a swiping worm outside the picture hurts nobody in the port
  (the game poses it all the same). The menus' cursor frame is brighter in the port's pictures than in the
  original's at the frames compared (it pulses in both; its course was not measured).
- STAGE ATTACK's GAME OVER: the title comes 287 frames after the voice in the port (PC build and MiSTer alike:
  voice at frame 1433, title at 1720 of the test run), where the entry above says "the voice and 300 frames";
  from which frame the game counts its 300 was not read again.

Tried on the MiSTer (2026-12-23, the SuperStation one at 1000 MHz, the program's own pictures at given logic
frames; 330 pictures, test switches as in the entries above). Of the 17 entries of this pass, 15 show there as
written: the boss death's rays (stages 3, 4 and 7 to the frame, stage 6 in one picture), the machine guns' bolts,
the second form's frame counts (hum off at 333, 0x32 to the hum 123, glide 93), the worm's swipe (0x30 on the
41st frame, no hit), the opening logo (lit rows 119 to 327, the added white layer), the staff roll's font (rows
217 to 256, columns 211 to 497), the MODE and STAGE menus with locks (all 26 states, the 27 sound requests), BACK
and END, the last stage's score screen and name entry (38 frames after END), the life panel sliding out, the boss
gauge's fill, STAGE ATTACK's GAME OVER, the music fade's plateaus 0.4 s apart (in the program's mixed sound
written to a file), and Start putting a player back before PRESS START shows (the player put out by a test
switch, Start from the scripted pad). The other two exist only with `AS_FULLFX=1`, as "left out on purpose"
says: the stage 5 fireballs' color course (seen with the switch: orange tongues with broad violet tails) and the
depth rule. The escape's fire ball is about half as bright and fades about 30 frames sooner with the MiSTer's
lighter effects; with `AS_FULLFX=1` it is within 10 units of the PC's numbers (at 5.9 to 10.5 frames a second
during the blast). The logic frames equal the PC build's to the frame in every run without chance. Runs with
chance part ways after a while: the lighter effects draw from the game's chance numbers (the PC build with
`AS_LIGHTFX=1` follows the MiSTer's log far longer). Not tried there: stage 6's rays to the frame, the depth rule
in stage 2's death demo, the second form's close swipe, a rejoin after a real death, the staff roll's dedication,
brackets and ampersand. Nothing was heard.

## The stage 4 boss's damage rules, checked against the game's code

The question was whether this fight is fair to a player who moves. Every number that decides whether an attack
hits was read again in the decompiled routines (`0x1717A0` the boss, `0x16DB10` the wide laser, `0x170E70` the
machine guns, `0x16F3C0` the spark bomb, `0x18EF00` / `0x18F020` the players' line and sphere tests, `0x1968F0`
the player's hit) and set beside the port. Nothing was run in the original for this. Six rules differed, most of
them against the player (the laser that came on already aimed, the bolts' double reach, the beams' tight turn, the
blast's wider reach); all are now the game's.

| What | The original (read) | The port had | Now |
|---|---|---|---|
| Wide laser: where the boss faces | The boss turns only in the 120 frames the beam fires, by 1.25 % of the angle left a frame, after the player who was nearest in the frame the beam came on (dropped if that player dies, not replaced). It does not turn while the laser charges (120 frames in phase 1, 60 in phase 2) or while the beam fades: the beam comes on straight ahead of the boss and then swings slowly | turned toward the nearest player through the whole charge, the firing and the fade: when the beam came on it was already 78 % of the way to a player who had not moved (53 % in phase 2), and it kept following during the fade | as the original |
| The boss's facing between attacks | back to straight ahead by 2.5 % of the angle a frame, in the two idle states only | 1.25 % a frame in every state but the laser's | as the original |
| Wide laser: the hit test | every frame the beam is on (180): the player's middle (height 135) within 0.3 x 135 + 512 x 0.6 x width = 40.5 + 307.2 x width of the line from the muzzle (height 164) to 3,000 ahead, measured in space. Width: exactly 1 in the frame the beam comes on; 1 with a chance tenth either way in each of the 120 firing frames (317 to 378); then 59 fading frames of 59/60 down to 1/60 with a chance twentieth either way. Damage 100 | the same line, radius formula, damage and frame count; the chance tenth also in the first frame, the chance twentieth around a full width in the frame after the firing, and a width under nothing set to nothing | the game's widths frame by frame (the picture's width still stops at nothing) |
| Machine gun bolts | a bolt is a line 256 long; a player within 0.3 x 135 = 40.5 of that line is hit (20); it ends when the way from its old tail to its new head meets a wall. 8 bolts a gun, 8 frames apart, 48 a frame, 60 frames, 3 degrees of spread | a ball of 83.5 around the bolt's tail: twice the game's reach to either side, and the visible head did not count; the wall test at the tail | the game's line and reach |
| Homing beams | the player nearest to the beam's start; it leaves along its bone (nearly straight ahead, a little upward); speed 20 falling by 0.25 a frame to 2 (72 frames), then 2, 0, 2, 4, 6 ... (it gains 2 a frame); it steers by 0.045 a frame at every speed; never under height 135; a player within 40.5 + 32 = 72.5 of the frame's path takes 50; 240 frames | a player picked by chance; sent steeply upward; the speed fell by 0.5 a frame (36 frames); steered four times as hard (0.18) once it sped up; flew down toward the player's height; the same reach and damage | as the original |
| Spark bomb | the player nearest when it leaves; speed 24 falling by 0.4 a frame to 5; a player who can be hurt within 259.5 of it in space takes 50 and sets it off; the blast hurts within 67.5 + 0.4 x size (477 shrinking to 67.5 over 120 frames) of its middle, measured in space from the bomb's height (about 266) | a player picked by chance; the speed fell by 0.25 a frame (180 farther in its first 76 frames); the touch set it off without the test for a player who can be hurt; the blast measured on the floor plan (19 to 60 farther out than in space) | as the original |

The same in both, checked: the laser's damage 100, its length and muzzle; the bolts' damage 20, count, pace and
speed; the beams' and the bomb's damage 50 and their reaches; the body's touch (20 within 0.1 x 135 + 0.9 x 300 =
283.5); the 120 frames in which a player who was hit cannot be hit again; the players' hit points (100 / 85 / 70 /
1 by difficulty).

Still different, and easier than the original, not harder: the seven touch spheres along the boss's head and tail
(20 each) are not in the port; only the body hurts by touch.

Whether the fight is fair, tried with the test autopilot on the PC build under the real rules (damage taken, the
clock running, NORMAL: 85 hit points a life), three starts of the chance numbers each (they hardly change a
fight): standing still where the fight starts; with a dodge that steps out of what a player sees coming (the
laser's line from the first frame of its charge, the bolts' lines, the beams, the bomb) and keeps its distance
(`AS_AUTODODGE=1`); and walking in plain circles (`AS_AUTODODGE=2`). Lives lost in the fight:

| Boss | Weapon | Standing | Dodging | Circling |
|---|---|---|---|---|
| Stage 4 | weapon 5, six times the damage (`AS_WEAPON=5 AS_DMG=6`) | 4, 4, 4 (7 hits each; boss dead after about 3,140 frames) | 0, 0, 0 (0, 1, 0 hits; dead after about 2,200) | 1, 1, 1 |
| Stage 4 | the starting weapon, plain damage | 12, 11, 12 in 11,500 frames, the boss still alive | 0, 0, 0 (2 hits each; dead after about 5,600) | 5, 5, 5 (dead after about 7,900) |
| Stage 5 | weapon 5, six times the damage | 1, 1, 1 (5 hits each) | 0, 0, 1 (2, 2, 3 hits) | 2, 1, 1 |
| Stage 5 | the starting weapon, plain damage | 6, 4, 4 (19, 13, 13 hits; dead after about 5,800 frames) | 3, 2, 2 (9, 8, 8 hits; dead after 9,300 to 10,400) | not run to the end |

So the stage 4 boss punishes standing still (every wide laser kills the player who stays in its line) and does
almost nothing to a player who steps aside when the charge starts; the stage 5 boss costs a moving player a third
to a half of what it costs a standing one. The dodge for stage 5's room looks at the flame's puffs, the fireballs
and the worms that are up. These numbers are the port's with the rules above; the original was not played for them.

---

Part of the [MiSTer Boomer Shooter Collection](../../../README.md). This project was developed with the assistance of AI.

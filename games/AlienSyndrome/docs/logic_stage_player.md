# Alien Syndrome (PS2): stage, player, items, doors

Findings from reading the decompiled `AS.ELF` listing (`data/ghidra/annotated`) and dumping tables with
`build-tools/elf_table.py`. Nothing here was verified by running the game.

Two later passes extend this document: [logic_stage_player_2.md](logic_stage_player_2.md) (camera, enemy paths,
doors, how enemies hit players, combo scoring, map terminals, and a spot check that confirmed 24 of this
document's numbers) and [logic_weapons.md](logic_weapons.md) (weapons 1-6 and the options). Their corrections
are applied below; where the three differ, the later documents are right.

Conventions:

- Each claim carries a confidence in brackets: **[H]** high (the code shows it directly), **[M]** medium (the
  code shows the mechanics, the meaning is inferred), **[L]** low (a guess that fits).
- `(0x......)` after a claim is the function the claim comes from.
- Offsets are in bytes unless written as `word N` (32-bit word index, as the decompiler shows `p[N]`).
- "dt" is the frame scale `(60.0 / *0x3DA098) * *0x3DA0A0`; all per-frame speeds and timers are multiplied by it,
  so the constants below are per 1/60 s. `0x3DA0A0` is probably a time scale [L].
- Every task has a per-task user word at task `+0x2E0`. It holds the task's work pointer, and is also used as an
  "alive" flag: a parent clears it to ask the child to end, or the child clears it when done [H]
  (0x15E140, 0x15F1E0, 0x194EE0). `0x147F40` returns the current task [H].

## Globals found or corrected

| Address | Meaning |
|---|---|
| `0x3DFE20` | main mode of the outer loop in 0x1436C0 (3 = in game) [M] |
| `0x3DFE24` | game flags, see table below |
| `0x3DFE28` | difficulty **0-3** (four entries in every per-difficulty table; 3 behaves like an "original" mode: 1 hit point, special prisoners give no effect) [H for 0-3, M for the meaning of 3] (0x198620, 0x15FE10, 0x15ECC0) |
| `0x3DFE2C` | float, stage time left in 1/60 s [H] (0x1B8280, 0x1B7FC0) |
| `0x3DFE30` | prisoners needed to open the exit [H] (0x1A7FE0, 0x15FE10) |
| `0x3DFE34` | stage 0-6 |
| `0x3DFE38` | **number of active players** (not an enemy spawn counter) [H] (0x194BE0, 0x1967C0, 0x1A7FE0) |
| `0x3DFE3C`, `0x3DFE40` | player 0 / player 1 active flag [H] |
| `0x3DFE44`, `0x3DFE48` | character model index per player [M] (0x197D00, 0x198430) |
| `0x3DFE50`, `0x3DFE58` | fade task and a second screen-effect task; fade work word 0 is its state (1 = start, 6 = finished, 3 = idle) [M] (0x144A90, 0x143C60) |
| `0x3E0164` | camera work: `+0x10` unit vec3 from the target to the eye, `+0x38` yaw in degrees, `+0xA0` RenderWare world/camera handle used when showing objects [M] |
| `0x3E0168` | stage work (section 1) |
| `0x3E016C` | player-control work (section 2) |
| `0x3E0170` | enemy-control work: `+4` head of enemy list, `+0x6C90` float enemy time scale, `+0x6C98` "boss defeated" [M] |
| `0x3E017C` | hdAsRDemoProc work (real-time demos), `0x3E0180` in-game UI work |
| `0x3E0188` | resource slots (`0x153180`): `+0` Players.fbc, `+8` stage file, `+0x18` Op, `+0x20`, `+0x28` UI.txd, ... [H] |
| `0x3D9DD0 + port*100` | pad record: `+0` u16 button word, `+4` pointer to a u16 button word (both active low) [H]; the pointed word is the current frame and `+0` the previous one [M] |
| `0x3DF6A0` | pool of 32 hit records, 0x3C bytes each (section 4) [H] (0x152EB0) |

Game flags `0x3DFE24`:

| Bit | Meaning | Source |
|---|---|---|
| `0x1`, `0x8` | pause-like states: when either is set, players, items, doors and weapons only draw [M] | 0x194EE0, 0x15F630, 0x145210 |
| `0x2`, `0x4` | set by a UI menu (0x1B7DD0); `0x2` ends the stage loop (quit) [M] | 0x143C60 |
| `0x10` | boss defeated, clear demo started [H] | 0x144A90 |
| `0x20` | result screen finished; `0x30` together = go to the next stage [H] | 0x1B7B90, 0x143C60 |
| `0x40` | prisoner quota met, exit door opens [H] | 0x15FE10, 0x15F1E0 |
| `0x80` | all players out of lives (continue prompt) [M] | 0x1967C0 |
| `0x100` | game over chosen / continue refused [M] | 0x1B75B0, 0x1B7900 |
| `0x200` | in-game UI closed [H] | 0x1B7320 |
| `0x400` | time over [H] | 0x1B7FC0 |
| `0x800` | set by the control task while it waits after time over [M] | 0x143C60 |
| `0x1000` | boss fight running [H] | 0x144A90 |
| `0x2000` | all players have left through the exit, fading out [H] | 0x144A90 |
| `0x4000` | boss room, boss enemies and demo are ready [H] | 0x144A90 |
| `0x8000` | boss phase (stage task swaps the map) [H] | 0x144A90, 0x15E140 |
| `0x100000` | stage start intro [M] | 0x143C60, 0x15BD00 |
| `0x200000` | at least one player has entered the exit [H] | 0x144A90 |
| `0x8000000` | stage running (enables 0x144A90) [H] | 0x143C60 |
| `0x10000000`, `0x20000000` | game mode chosen in the menu (value 2 skips the story screens) [M] | 0x1A7FE0, 0x143C60 |

## 1. hdAsStageProc (0x15E140)

### What it loads

- Stage file name table `0x2D3870`: 7 records of two pointers `{stage file, boss room file}`:
  `host0:data\AS\stage\StageNN.fbc` and `BStageNN.fbc`. Stage 6 has only `BStage06.fbc` [H] (0x153180).
- `0x153180(slots, op, mask, which)`: op 1 = load, 2 = free, 0 = clear. Mask `0x10` = stage file, with
  `which` 0 = stage, 1 = boss room. Mask `0x1` = `player\Players.fbc`, `0x10000` = `UI\UI.txd` [H].
- At start the task loads the stage file (boss file directly when stage == 6), calls `0x15E570` to build the
  work area, and publishes it in `0x3E0168` [H].
- `0x15E570` clears the work area, calls `0x15E640` to instance the models, frees the file again, then starts
  the door task (`0x15F030`) and the item/prisoner task (`0x15ECC0`) when their models were present [H].
- `0x15E640` walks the top-level groups of the .fbc file. By group index [H for the mechanics, M for meanings]:
  - group 0: stage models, one handle per entry in work words 1.., count in word 4, sets flag `0x1`. Entry 0 is
    the drawn map; entry 1 is the wall collision model (used by 0x15DCE0 and 0x15DE50); entry 2 is the floor
    model (used by 0x15DBE0 for the pit test).
  - group 1 and group 2: item and prisoner models as (model, animation) pairs, appended to the 16 handles at
    work words 0xE..0x1D (count word 0x1E). Group 1 starts with two shared entries. Flag `0x4` is set only when
    both groups exist.
  - group 3: N records of 0x18 bytes in an allocated array (word 5 = count, word 6 = pointer), flag `0x8`;
    freed with 0x1483E0. These are the enemy patrol paths (`Path.fbc`, closed splines), read by the slime0,
    human0, SpitterA and TwistA group tasks [H, second pass].
  - group 4: door models, handles at words 7.., count word 9, sets flag `0x2`.

### Stage work area (0x90 bytes on the task's stack)

| Word | Meaning |
|---|---|
| 0 | flags: `0x1` map loaded, `0x2` door task alive, `0x4` item task alive, `0x8` group-3 data, `0x10` boss room loaded, `0x80000000` terminate request |
| 1..3 | map model handles (drawn, walls, floor); word 4 = count |
| 5, 6 | group-3 count and array |
| 7, 8 | door model handles by door type; 9 = count |
| 0xB | number of doors; 0xC door task; 0xD door array (0x150 bytes each) |
| 0xE..0x1D | 16 item model handles indexed by item type 0-14; handle 15 is the prisoner's second object |
| 0x1E | number of item model handles |
| 0x1F | pointer to the first type-100 record in the placement table |
| 0x20 | number of items + prisoners; 0x21 number of prisoners |
| 0x22 | array of prisoner second objects (0x140 bytes each) |
| 0x23 | item task; 0x24 item array (0x160 bytes each) |

All [H] (0x15E570, 0x15F030, 0x15ECC0).

### Each frame

- If the map is loaded, `0x14C080(0.5, map)` advances the map model's own animation [H for the call, L for
  what the animation is]. Nothing else: no timer, no exit test, no prisoner count is in this task [H].
- When game flag `0x8000` (boss phase) is seen and the boss room is not loaded yet: clear the user word of the
  door and item tasks (they end and free their data), free group-3 data and the map models, load the boss
  file (`which` = 1), run `0x15E570` again and set flag `0x10` [H].
- On terminate (`0x80000000` in word 0): the same teardown, wait for the child tasks to clear flags `0x2` and
  `0x4`, clear `0x3E0168`, exit [H].

### How a stage ends (code outside the stage task)

The per-frame logic is `0x144A90`, called every frame from the main loop `0x1436C0` while `hdAsCtlProc` runs.

1. **Time limit.** The UI init (`0x1B8280`) sets time = `table 0x3A6370[difficulty] * 60` frames: 240, 180,
   150, 180 seconds. The UI main state (`0x1B7FC0`) subtracts dt per frame while its "timer running" bit is set
   and sets game flag `0x400` at zero [H]. Prisoner type 11 adds 30 s (0x15FE10) [H]. When the boss room is
   ready (flag `0x4000`, stage < 6) the time gains `table 0x3A6380[difficulty]` seconds: 60, 45, 30, 45 [H].
2. **Time over** (`0x400`): `hdAsCtlProc` sets player flag `0x80` on active players (each loses a life,
   0x194470 and 0x195CB0), waits, then restarts the same stage if lives remain, else game over [M] (0x143C60).
3. **Prisoner quota.** `0x3DFE30` = `table 0x3A6390[difficulty]`: 10, 10, 12, 16 (0x1A7FE0) [H]. Each rescue
   adds to the player's count; when player 0 count + player 1 count >= quota, flag `0x40` is set (0x15FE10)
   [H]. Flag `0x40` opens every type-1 door (0x15F1E0) [H].
4. **Exit zones.** Table `0x2E4B40[stage]` holds trigger boxes, 48 bytes each, ended by id 0:
   `{ id, mode, float max[3], float min[3], float extra[4] }` [H] (0x15D9B0, box test 0x263580).
   Mode: 1 = any active player inside, 2 = exactly one, 3 = all active players, 6 = player 0 inside,
   7 = player 1 inside, 4/5/8 = exact player masks 1/2/3 [H]. Ids seen: 1 = camera zone used by
   hdAsCameraProc (extra = 1500, 325) [M]; 4 = exit for player 0 (mode 6); 5 = exit for player 1 (mode 7) [H].
   The exit box sits behind the type-1 door, so the door is what enforces the quota [M].
   Triggers are ignored during the boss phase and the start intro [H].
5. A player inside his exit box is hidden and made inactive, gets player flag `0x20000`, and game flag
   `0x200000` is set (0x1948C0) [H]. When no active player is left: flag `0x2000`, fade out [H].
6. **Boss room transition.** When the fade is finished: weapons are told to drop their shots (0x194560),
   effects are cleared, music 2 starts (`0x15CE00(2,1)`), the players are moved to the boss room start point
   (`0x193C70(1)`), and flag `0x8000` is set [H]. The stage task swaps the map (above), the enemy task loads
   the boss table, and when stage flag `0x10`, enemy flag `0x100` and demo flag `0x1` are all set, flag
   `0x4000` is set and boss demo 2 starts with a fade in. After that fade: flag `0x1000`, players shown and
   unfrozen (0x194650, 0x1945F0, 0x194A10) [H]. The players are made active again by `0x1947D0`, which is
   called from `0x2A14C0` (not followed) [M].
7. **Boss defeated.** Boss routines set enemy work `+0x6C98`; `0x144A90` then freezes the players, plays demo
   3 and sets flag `0x10`. The UI result state (`0x1B7B90`) sets `0x20`. `hdAsCtlProc` tears everything down
   and increments the stage; after stage 6 it plays the ending [H/M] (0x143C60).
8. Stage 6 starts directly in the boss room with flags `0x20A040` already set [H] (0x143C60).

Start points (`0x193E10`), x/z with y = 0 [H]: stages 0-6: (0, 225), (-600, 222), (-300, 427), (5, 2210),
(10, 230), (-1990, 2730), (0, 800). Boss rooms 0-6: (-150, 1000), (-150, 1000), (-150, 2100), (-150, 1000),
(-150, 0), (-150, 1000), (-150, 600). Player 1 starts 135 units to the +x side (0x193C70).

## 2. Players

### hdAsPlayerCtlProc (0x194BE0)

- `0x197D00` builds the work area on the task's stack (0x9B8 bytes), instancing models from `Players.fbc`
  through `0x198040` and `0x198430`, then frees the file [H].
- It creates two tasks named `_hdAsPlayerProc 0` and `_hdAsPlayerProc 1`, function `0x194EE0`, priority
  `0x7FFF`, stack `0x8000`; each task's user word points at its player structure [H].
- Each frame it averages the positions of the active players (sum divided by `0x3DFE38`) into work words 1-3
  [H]. Players are kept within 750 units of it (below). The camera does not use it: it builds its own target
  (second pass, "Camera").
- On terminate it sets `0x80000000` in each player's flags, waits for both tasks, and destroys 26 model
  handles (work words 0xC..0x25) [H].

Player-control work area:

| Offset | Meaning |
|---|---|
| `0x00` | flags: `0x10`, `0x20` start-intro sequencing, `0x80000000` terminate [M] |
| `0x04` | vec3, average position of active players [H] |
| `0x10` | 7 words copied from `0x2D7190` = 2000, 2000, 2000, 2000, 2000, 3000, 2000: the body node each weapon model is attached to [H, weapons pass] |
| `0x30` | 26 model handles [H] |
| `0x98`, `0x9C` | pointer to each player's model block [H] |
| `0xA0` | player 0 structure, `0x48C` bytes; player 1 at `0x52C` [H] |

### Player structure (0x48C bytes; "P")

`0x193B30(pos)` returns the nearest active player's P [H]. Offsets relative to P:

| Offset (word) | Meaning | Conf. |
|---|---|---|
| `0x000` (0) | player index 0/1 | H |
| `0x004` (1) | state flags, table below | H |
| `0x008` (2) | lives, starts at 3, max 9 | H |
| `0x00C`, `0x010` (3, 4) | camera yaw latched for the move stick / the fire stick | M |
| `0x014`, `0x018` (5, 6) | move angle, fire angle, degrees, after adding the latched yaw | H |
| `0x01C`, `0x020` (7, 8) | previous raw move / fire angle, to detect a change | M |
| `0x024` (9) | float, time left for timed weapon 6 | H |
| `0x028` (10) | effect object for the weapon 6 timer | M |
| `0x02C` (0xB) | float, time left for the shield | M |
| `0x030` (0xC) | effect object for the shield | M |
| `0x034` (0xD-0xF) | vec3, last good position (used for wall test and respawn after a fall) | H |
| `0x040` (0x10) | float, vertical speed while falling (starts 0.8, gravity 5.0 per frame) | M |
| `0x044` (0x11) | current weapon 0-6 | H |
| `0x048` (0x12) | previous weapon (restored when timed weapon 6 ends) | H |
| `0x04C` (0x13) | 7 weapon slots, 0x70 bytes each | H |
| `0x35C` (0xD7) | option structure, 0x58 bytes | H |
| `0x3B4` (0xED) | statistics, 16 words (below) | H |
| `0x3F4` (0xFD) | common entity header "E", see section 4 | H |
| `0x3FC` (0xFF) | E position vec3 | H |
| `0x408` (0x102) | E rotation vec3 in degrees; `0x40C` = facing yaw | H |
| `0x414` (0x105) | E forward direction (unit vec3) | H |
| `0x420` (0x108) | E radius = 135.0 | H |
| `0x424`, `0x430` | gun muzzle position and direction, copied from the weapon model each frame | M |
| `0x440` (0x110) | E invulnerability timer (120 frames after a hit, respawn or join) | H |
| `0x444` | name, 15 chars: "Ricky" / "Marry" from `0x2D7170` | H |
| `0x45C` (0x117) | E hit points | H |
| `0x460` (0x118) | maximum hit points: 100 / 85 / 70 / 1 by difficulty | H |
| `0x464` (0x119) | current move speed per frame | H |
| `0x468` (0x11A) | damage multiplier for the player's shots: 1.2 / 1.0 / 0.8 / 1.0 by difficulty | H (0x1A2030) |
| `0x46C` (0x11B) | fire input magnitude 0..1 | H |
| `0x47C` (0x11F) | E list of pending hit records | H |
| `0x480`, `0x484` | pointers into the control work (`+0x10` table, `+0x2C`) | H |
| `0x488` (0x122) | model block (0xDC0 bytes): body object at 0, weapon objects at `0x140 * (1 + weapon)`, extra object for weapon 4 at `0xA00`, option objects at `0xB40` and `0xC80` | H (0x198430) |

Statistics block (P `+0x3B4`, set up by `0x198740(stats, mode)`; mode 0 reset, 1 option used, 2 hurt,
3 death, 4 continue):

| Word | P offset | Meaning | Conf. |
|---|---|---|---|
| 0 | `0x3B4` | kills | H (second pass) |
| 1-4 | `0x3B8..0x3C4` | hit combo, highest combo, combo timer (max 180 frames), the timer's peak | H (second pass) |
| 5 | `0x3C8` | prisoners rescued this stage (compared with the quota) | H |
| 6 | `0x3CC` | rescue chain; cleared on hurt, death and continue | H |
| 7, 8, 9 | `0x3D0..0x3D8` | continues, option uses, deaths | M |
| 10 | `0x3DC` | score, max 99,999,999 (0x1937F0); the last digit counts continues: on continue score = score % 10 + 1, max 9 | H |
| 12 | `0x3E4` | score gained in this stage | M |
| 13, 14, 15 | `0x3E8..0x3F0` | "no damage", "no death", "no continue" flags, start at 1 | M |

Lives and statistics are carried between stages by `0x1939C0` (save) and `0x1938E0` (restore) [M].

Player flags (P `+4`):

| Bit | Meaning | Conf. |
|---|---|---|
| `0x1` / `0x2` | walking / running this frame | H |
| `0x4` | firing | H |
| `0x8` | firing with Cross (facing does not snap to the fire angle) | M |
| `0x10` | hidden phase of the blink | H |
| `0x20` / `0x40` | fire input / move input disabled | H |
| `0x80` | kill request (time over) | H |
| `0x100` | was hurt | M |
| `0x200` | cannot be hurt and no pit test (demos, option attack) | H |
| `0x400` | blinking invulnerability while the E timer runs | H |
| `0x800` | respawn request (set at the end of the death animation) | H |
| `0x1000` | dead or dying | H |
| `0x2000` | falling into a pit | H |
| `0x4000` | frozen: no input, movement or animation | H |
| `0x8000` | hidden | H |
| `0x10000` | extra weapon-4 object shown | H |
| `0x20000` | has left through the exit | H |
| `0x40000` | checked by the UI for the continue/join display | L |
| `0x80000` | option attack in progress | M |
| `0x100000` | stage start intro | M |
| `0x1000000` | timed weapon 6 active | H |
| `0x2000000` | shield active (no damage) | M |
| `0x20000000` | out of lives | H |
| `0x40000000` | in play (required by 0x193B30 and by the main loop) | H |
| `0x80000000` | terminate | H |

### Per-player task (0x194EE0)

Order each frame while active and not paused [H]:

1. `0x196D40` input and timers.
2. `0x195CB0` movement, damage, collision, death, animation choice.
3. `0x195980` copies position and yaw (+180 degrees) to the body model, advances the body animation by
   `0.5 * dt` on two tracks, attaches the weapon model to a hand bone, reads the muzzle bone back into P, and
   passes muzzle position, direction, facing and camera vector to the current weapon slot (`0x1A3DF0`) and
   the option structure (`0x1A3D10`).
4. `0x1B6A50(radius * 0.5, position)` requests a blob shadow.

At start the task creates the 7 weapon tasks (`0x1A3E60`) and the option task (`0x1A3D70`).

### Pad input (0x196D40, 0x1977D0, 0x1976B0, 0x126280)

- Buttons are active low. Bits used (standard PS2 layout [M]): `0x10` up, `0x20` right, `0x40` down,
  `0x80` left, `0x800` R1, `0x2000` Circle, `0x4000` Cross, `0x8` Start (continue, in 0x143C60).
- `0x126280(port, stick, &centered, &magnitude, 55)` reads an analog stick with a dead zone of 55 around 128
  and returns its angle in degrees and a magnitude clamped to 1. Stick 0 (axes 0x12, 0x13) is the move stick,
  stick 1 (axes 0x10, 0x11) the fire stick [H]; left = move and right = fire is inferred [M].
- **Move**: the D-pad overrides the stick with magnitude 3.0 and angle up 0, left 90, down 180, right 270
  (diagonals averaged) [H]. Magnitude > 0 and < 0.5 = walk, speed 3.0 per frame; otherwise run, speed 7.0 per
  frame [H]. So the D-pad always runs.
- The angle is relative to the camera: move angle = input angle + camera yaw. The yaw is latched when the stick
  is released or its raw angle changes, so turning the camera does not bend a held direction [M].
- Forward vector = (0, 0, -1) rotated about the axis at `0x39FCE0` by the move angle [H]; position +=
  forward * speed (0x195CB0) [H].
- **Fire**: fire stick magnitude > 0 fires at the stick angle (twin-stick). Circle or Cross fires along the
  current facing with magnitude 1; Cross also sets flag `0x8` [H]. Firing sets bit `0x2` in the current
  weapon slot's flags and bit `0x1` in the option flags; the weapon tasks do the rest [H]. For weapon 2 the
  fire magnitude is copied into the slot's `+0x54` field [H].
- Facing yaw: the move angle while moving; the fire angle while firing without Cross [H]. While firing and
  moving the legs animation gets a strafe offset 0-3 from `(move - fire + 90) / 90` [H].
- **R1** (newly pressed, option stock > 0, not difficulty 3): starts the option attack: both players get flags
  `0x20 | 0x40 | 0x200`, the enemy time scale (`enemy work + 0x6C90`) is set to 0, and all is undone when the
  option task clears its busy bit (then both players get 120 frames of invulnerability) [H for the mechanics,
  M for calling it a bomb-like attack].
- Timers: weapon 6 and shield times count down by dt; when weapon 6 runs out the previous weapon returns [H].

### Movement and collision (0x195CB0)

- Group leash: unless game flag `0x1000` is set, a player more than 750 units from the average position is
  pulled back to 750 [H].
- Walls: a line from the last good position to `position + direction * radius` is tested with `0x15DCE0`
  (wall model, then every door model). On a hit the player is pushed along the hit normal by
  `radius - distance` [H]. Then `0x15DE50(radius, 0, position, 0, 1)` does a sphere test against the wall
  model and the doors and pushes the position out along the returned normal with y ignored [H].
- Pits: a line from `y + radius` to 1000 below is tested against the floor model with `0x15DBE0`; no floor
  means a fall: flags `0x3000`, hit points 0, a life lost, animation 0x1F, the character's voice [H].
- Height: position y is 0 during the update and raised by the radius afterward, so E's position is the
  sphere center [M] (0x194EE0, 0x195980).
- Animations (`0x196B80(model, legs, body, blend)`): legs 0 idle, 10 walk, 20 run (+ strafe 0-3), 0x1E death,
  0x1F fall; body = legs + `(weapon + 1) * 50` [H].

### Damage, death, respawn

- `0x1968F0(E, port)`: if E has a pending hit record and the E timer is <= 0, hit points -= record damage,
  a hit effect is spawned (0x196A10), and the result is 1 (hurt) or 2 (dead). Voice ids come from
  `0x2D71B0` = {0, 1, 2, 3}: hurt = character * 2, death = character * 2 + 1 [H].
- It is skipped while flags `0x2000000`, `0x400` or `0x200` are set [H]. Hit records are freed every frame
  (`0x152E20`) [H].
- Hurt: flag `0x100`, E timer = 120, flag `0x400` (blink every other frame) [H].
- Dead: flag `0x1000`, death animation with end callback `0x1967C0`, lives - 1; at 0 lives flag `0x20000000`
  [H]. `0x1967C0`: with lives left set `0x800` (respawn); otherwise make the player inactive, hide him, and
  if nobody is active and no exited player has lives, set game flag `0x80` [H].
- Respawn (`0x800`): hit points = maximum; after a fall the position is the last good position and input is
  locked for 60 frames; 120 frames of blinking invulnerability [H] (0x194EE0).
- Join/continue: `0x193FE0(player)` activates a player with 3 lives next to the other player, trying four
  offsets 90 degrees apart until one is over floor [M].

### Weapons

Table `0x2D71C0`, 7 records of 0x28 bytes: `{ u32 proc; char name[0x20]; u32 arg }`. `arg` is passed as
TaskCreate's 4th parameter [H] (0x1A3E60).

| # | Proc | Name | arg |
|---|---|---|---|
| 0 | `0x1A2030` | hdAsWeapon00_Proc | 0x1000 |
| 1 | `0x1A1070` | hdAsWeapon01_Proc | 0x200 |
| 2 | `0x19FA20` | hdAsWeapon02_Proc | 0x1000 |
| 3 | `0x19E1A0` | hdAsWeapon03_Proc | 0xC00 |
| 4 | `0x19B650` | hdAsWeapon04_Proc | 0x1C00 |
| 5 | `0x19A3F0` | hdAsWeapon05_Proc | 0x400 |
| 6 | `0x199480` | hdAsWeapon06_Proc | 0x400 |

Weapon slot (0x70 bytes, P `+0x4C + 0x70 * n`), parameters set by `0x1A3EE0`:

| Offset | Meaning | Conf. |
|---|---|---|
| `0x08` | flags: `0x1` selected/visible, `0x2` trigger held, `0x4` end request, `0x8` drop all shots, `0x10` task ended | H |
| `0x0C` | maximum shots alive | H (weapon 0) |
| `0x10..0x1C` | sound ids | H |
| `0x20`, `0x2C` | muzzle position, muzzle direction | H |
| `0x38` | owner rotation vec3 (`+0x3C` yaw) | H |
| `0x44` | camera direction | M |
| `0x50` | weapon task | H |
| `0x54` | shot speed per frame | H (weapon 0) |
| `0x58` | damage per hit, multiplied by the owner's `E + 0x74` | H (weapon 0) |
| `0x5C` | frames between shots | H (weapon 0) |
| `0x60` | shot lifetime in frames | H (weapon 0) |
| `0x64` | owner's E header; `0x6C` world handle | H |

| # | Max shots | Speed | Damage | Delay | Life | Sounds |
|---|---|---|---|---|---|---|
| 0 | 16 | 48 | 0.6 | 6 | 20 | 0x1F-0x22 |
| 1 | 2 | 64 | 4.0 | 12 | 60 | 0x23 |
| 2 | 3 | 1.0 (replaced by fire magnitude) | 1.0 | 20 | 90 | 0x27-0x29 |
| 3 | 4 | 24 | 1.7 | 10 | 90 | 0x2A |
| 4 | 1 | 0 | 1.0 | 5 | 1 | 0x24-0x26 |
| 5 | 5 | 16 | 0.75 | 16 | 180 | 0x2B, 0x2C |
| 6 | 8 | 64 | 2.0 | 0 | 16 | 0x1F |

The column meanings hold for weapon 0. Several weapons use the fields differently (weapon 2 speed and life,
weapon 4 max shots, speed, delay and life, weapon 6 max shots, delay and life). The weapons are: 0 normal
shot, 1 piercing laser, 2 grenade, 3 fireball, 4 flame thrower, 5 homing missile, 6 eight-shot fan. See
[logic_weapons.md](logic_weapons.md).

Weapon 0 shot record (0x38 bytes) [H] (0x1A2030): word 0 active; 1-3 position (starts at muzzle +
direction * 128); 4-6 tail position; 7-9 direction (muzzle direction with a random yaw of up to +/-0.05 rad);
10 speed; 11 length 128; 12 width 24; 13 life. Each frame: position += direction * speed * dt; test against
enemies with `0x190CF0(0, position, tail, hit)`, then against walls and doors with `0x15DCE0`; either hit
ends the shot.

Changing weapon: `0x197AA0(P, weapon)` hides the old weapon model, shows the new one, moves flag `0x1` between
slots, and handles the weapon 6 timer and the extra weapon-4 object [H]. Players start with weapon 0 [H].

Option structure (P `+0x35C`, task `HdAsOption_Proc` 0x198860): `+4` flags (`0x1` fire, `0x2` add one option,
`0x4` use request, `0x8` busy, `0x10` end request, `0x20` hidden, `0x40` clear stock, `0x100` ended), `+8`
maximum 2, `+0xC` stock, `+0x10` the player's current weapon (it only picks the options' firing formation)
[H, weapons pass]. Option flag `0x80`, set by `0x194560`, moves the options onto the player.

## 3. Items, prisoners and doors

### Placement tables

| Table | Per stage | Record | End |
|---|---|---|---|
| `0x2E4B00[stage]` | items, prisoners, type-100 points | 40 bytes: `{ int type; float pos[3]; float rot[3]; float scale[3] }` | type -1 |
| `0x2E4B20[stage]` | doors | 28 bytes: `{ int type; float pos[3]; float rot[3] }` | type -1 |
| `0x2E4B40[stage]` | trigger boxes (section 1) | 48 bytes | id 0 |

All [H] (0x15ECC0, 0x15F030, 0x15D9B0). Stage 6 points at stage 0's tables but never uses them. Stage 0 has
35 item records (16 prisoners, 12 items, 7 type-100 points), 3 doors and 5 triggers.

Note for a port: `0x15ECC0` allocates one 0x160-byte slot per item or prisoner but advances the slot index
for every record, including type 100. It is harmless only because the type-100 records come last [H].

### Item types and pickup effects (0x15FE10)

| Type | Effect | Score | Conf. |
|---|---|---|---|
| 0-5 | switch to weapon 0-5, sound `0x16 + type` | 200 | H |
| 6 | switch to weapon 6 (no table entry uses it) | 200 | H |
| 7 | add one option (sets option flag `0x2`, stock max 2), sound 0x1C | 200 | M |
| 8 | bonus: if the score without its last digit is >= 100,000 and an exact multiple of 100,000, an extra life (max 9) and 500 points; otherwise points from table `0x2D3D00` | table | H |
| 9, 10 | plain prisoner (two looks, sounds 0x14 / 0x15) | chain | H |
| 11 | prisoner, +30 seconds | chain | H |
| 12 | prisoner, hit points back to maximum | chain | H |
| 13 | prisoner, weapon 6 for 15 seconds | chain | H |
| 14 | prisoner, shield for 15 seconds | chain | M |
| 100 | not an object: while the nearest player is within radius + 64 of the point, UI request 6 (`0x1B7180(6)`) | - | H; that this is a map terminal is a guess [L] |

- Difficulty 3: types 11-14 only count as prisoners (no effect), and a type 5 item is replaced by type 8 [H]
  (0x15FE10, 0x15ECC0).
- Bonus table `0x2D3D00` (16 ints): 10000, 5000, 5000, 3000 x4, 1000 x2, 500 x4, 100 x3. The index starts at
  0 and steps backward, wrapping, `(seconds left % 10) + prisoners rescued` times [H].
- Prisoner score: the chain counter goes up by one per rescue; score = chain * 100 up to 10, after that
  `(chain % 10 + 1) * 1000` [H].
- Each rescue adds 1 to the player's stage count and sets game flag `0x40` when both players' counts reach
  the quota [H].

### hdAsItemPrisCtlProc (0x15F630)

- Item slot (0x160 bytes): word 0 type; word 1 flags (`0x1` rescued, playing the release animation; `0x2`
  gone; `0x10` animation finished; `0x20` faded out); `+0x10` model object (position at slot word 7, rotation
  word 10, scale word 13) [H].
- Each prisoner also has a second object (0x140 bytes, model handle 15) at the same place. It is hidden at
  the moment of rescue, so it is probably the capsule holding the prisoner [M].
- Each frame, per slot: project the position to the screen (`0x1463C0`) and test it against a 64-unit margin
  (`0x148A20`). Off screen: the object is hidden and skipped. On screen: shown, and tested for pickup [H].
- Pickup rule: nearest in-play player (`0x193B30`), horizontal distance (x and z only) <= player radius (135)
  + 64 [H].
- Item: apply the effect, show a score popup (`0x1B7070(0, pos, score)`), hide, set flag `0x2` [H].
- Prisoner: spawn an effect (0x142030), apply the effect, show the score, play animation 1 with an end
  callback at `0x15FDF0`, hide the second object, set flag `0x1`. When flag `0x10` appears, alpha is lowered
  by 10 per frame on every material until all are 0, then the slot is hidden with flags `0x22` [H].
- The task ends when its user word is cleared; it destroys the model handles, frees both arrays and clears
  stage flag `0x4` [H].

### hdAsDoorCtlProc (0x15F1E0)

- Door slot (0x150 bytes): word 0 type; word 1 state (`0x8` closed, `0x1` opening, `0x2` open, `0x4`
  closing); `+0x10` model object [H]. The animation starts with rate -0.7 and an end callback `0x15F5B0`
  that turns opening into open and closing into closed [H].
- Type 0 (normal door): if the nearest in-play player is within radius + 150 (x and z only) and the door is
  closed, reverse the animation rate, state = opening, sound 0x43. If no player is that close and the door
  is open, the same with state = closing [H].
- Type 1 (exit door): opens once game flag `0x40` is set, and never closes [H].
- The animation only advances while the game is not paused [H].
- Every door model is part of the wall collision for players and shots (0x15DCE0, 0x15DE50) [H]. Whether an
  open door's collision moves with the animation was not determined.
- Door counts: stage 0 has two type-0 doors and the exit door at (0, -10, -4400); stages 2 and 5 have only
  the exit door [H].

## 4. Shared entity structures

### Common header "E" (players at P `+0x3F4`, enemies at node `+0x14`)

| Offset | Meaning | Evidence |
|---|---|---|
| `0x00` | kind: character index for players, enemy type for enemies [M] | 0x197D00, 0x1968F0 |
| `0x04` | index (player number) [H] | 0x197D00 |
| `0x08` | position vec3 (sphere center) [H] | 0x193B30, 0x190CF0 |
| `0x14` | rotation vec3 in degrees, `+0x18` yaw [H for players] | 0x195980 |
| `0x20` | forward unit vec3 [H for players] | 0x195CB0 |
| `0x2C` | collision radius; the only collision shape is a sphere [H] | 0x190CF0, 0x190F20, 0x15F630 |
| `0x30`, `0x3C` | muzzle position / direction [M, players] | 0x195980 |
| `0x4C` | invulnerability timer [H for players] | 0x1968F0 |
| `0x50` | name, up to 15 chars [H for players] | 0x198620 |
| `0x68` | hit points; an enemy can only be hit while this is > 0 [H] | 0x1968F0, 0x190CF0 |
| `0x6C` | maximum hit points [H for players] | 0x198620 |
| `0x70` | speed [H for players] | 0x195CB0 |
| `0x74` | damage multiplier [H for players] | 0x1A2030 |
| `0x88` | head of the list of pending hit records [H] | 0x1968F0, 0x190CF0 |

That enemies use the same layout is shown only for the fields the hit functions touch (position, radius,
hit points, hit list); the rest is assumed [M].

### Enemy list node

From `0x190CF0` and `0x190F20` [H]: `enemy work + 4` is the list head; node `+4` next, `+0xC` nonzero when in
use (probably the task), `+0x10` flags (`0x4` = cannot be hit), `+0x14` the E header.

### Hit records

- Pool `0x3DF6A0`, 32 records of 0x3C bytes: `+0` list links, `+8` in use, `+0xC` kind, `+0x10` damage,
  `+0x14`, `+0x18` shot speed, `+0x1C` position, `+0x28` vector, `+0x34` attacker's E, `+0x38` [H] (0x152EB0).
- An attacker fills a 0x30-byte description and calls `0x152EB0(&target E + 0x88, description)`; the target
  applies it in its own update and frees its list with `0x152E20` [H].
- `0x190CF0(mode, point, tail, hit)`: shot against enemies, a segment-to-sphere test (`0x1459D0`) with the
  enemy radius. Mode 0 hits only the nearest enemy, mode 1 every enemy touched [H].
- `0x190F20(radius, single, point, hit)`: area hit, every enemy whose center is within its radius + `radius`
  [H].
- The function enemies use to hit players was not followed.

### Other shared pieces

- Model object (0x140 bytes, used for players, weapons, items, doors): `+0x08` flags, `+0x0C` position,
  `+0x18` rotation in degrees, `+0x24` scale, `+0xA8` current animation [M]. `0x14E0E0` creates one from a
  model handle, `0x14D2E0` shows it in the world, `0x14D250` hides it, `0x14CC00` updates and draws it,
  `0x14CF50` draws without animating [M].
- Effects come from `0x147A40(kind, 0)`, which returns a parameter block (floats at `+0x50..`, colors at
  `+0xC0..`); these are visual only [M].
- `0x1B5C70(id)` plays a sound effect [M]; `0x1B7070(kind, pos, value)` shows a popup (0 = score, 1 = extra
  life, 2-5 = prisoner effects) [M]; `0x1B7180(n)` sends a request to the in-game UI [M].

## Not determined

Everything first listed here was answered by the two later passes: group 3 (enemy paths), open doors (the
leaves move, so they stop blocking), table `0x2D7190` (body nodes), statistics words 0-4 (kills and hit
combo), weapons 1-6 and the option attack, the six functions enemies use to hit players, the fire angle (the
camera yaw is always 0, so adding it does nothing), and the type-100 points (map terminals). What is still
open is listed at the end of [logic_stage_player_2.md](logic_stage_player_2.md) and
[logic_weapons.md](logic_weapons.md).

## Proposed names

```
0015e570	hdAsStageInit	clear stage work, instance models, start door and item tasks
0015e640	hdAsStageSetupModels	walk the stage .fbc groups: map, items, group 3, doors
0015f030	hdAsDoorInit	read door table 0x2E4B20[stage], create hdAsDoorCtlProc
0015f5b0	hdAsDoorAnimEnd	animation callback: opening->open, closing->closed
0015ecc0	hdAsItemPrisInit	read item table 0x2E4B00[stage], create hdAsItemPrisCtlProc
0015fe10	hdAsItemPickup	(type, player) apply item/prisoner effect, return score
0015d9b0	hdAsStageTriggerTest	(id) test trigger boxes 0x2E4B40[stage] against players
00263580	PointInBox	(box max/min, point)
0015dce0	hdAsStageLineHitWalls	line vs wall model and doors
0015de50	hdAsStageSphereHitWalls	(radius, result, pos, useY, apply) sphere push-out vs walls and doors
0015dbe0	hdAsStageLineHitFloor	line vs floor model (pit test)
00153180	hdAsResource	(slots, op 0 clear/1 load/2 free, mask, which)
00153640	hdAsGlobalsInit	reset game globals
001436c0	hdAsMainProc	outer mode loop; runs hdAsCtlProc and the per-frame game update
00144a90	hdAsGameUpdate	per frame: exit, boss room transition, boss defeated, pause changes
00147f40	TaskGetCurrent	returns the running task
00147e40	TaskExit	end of a task
00194ee0	hdAsPlayerProc	per-player task
00197d00	hdAsPlayerCtlInit	build player-control work and both player structures
00198430	hdAsPlayerModelCreate	body, 7 weapon models, option models (0xDC0 block)
00198620	hdAsPlayerStatusInit	name, hit points and damage multiplier by difficulty
00198740	hdAsPlayerStatsEvent	(stats, mode) 0 reset, 1 option, 2 hurt, 3 death, 4 continue
00196d40	hdAsPlayerInput	pad to move/fire angles, timers, option attack
001977d0	hdAsPadMove	(out angle, port) move stick or D-pad, returns magnitude
001976b0	hdAsPadFire	(facing, out angle, port, out button) fire stick or Circle/Cross
00126280	PadStickAngle	(port, stick, out centered, out magnitude, dead zone) returns degrees
00195cb0	hdAsPlayerMove	movement, damage, wall/pit collision, death, animation choice
00195980	hdAsPlayerUpdateModel	place model, read muzzle, feed weapon and option
001968f0	hdAsPlayerTakeHit	(E, port) apply pending hit: 0 none, 1 hurt, 2 dead
00196a10	hdAsPlayerHitEffect	hit spark and pad vibration
001967c0	hdAsPlayerDeathEnd	death animation callback: respawn request or drop out
00196b80	hdAsPlayerSetAnim	(model, legs, body, blend)
00197960	hdAsPlayerShow	(player, show) show or hide body, weapon, option
00197aa0	hdAsPlayerSetWeapon	(player, weapon)
00193b30	hdAsPlayerNearest	(pos) nearest in-play player or 0
001937f0	hdAsPlayerAddScore	(player, points) cap 99,999,999
001938e0	hdAsPlayerRestore	restore statistics and lives at stage start
001939c0	hdAsPlayerSave	save statistics and lives at stage end
00193c70	hdAsPlayerPlaceAtStart	(room 0 stage/1 boss)
00193e10	hdAsStageStartPos	(out vec, room) start point per stage
00193fe0	hdAsPlayerJoin	(player) activate with 3 lives next to the other player
00194470	hdAsPlayerKillAll	set kill request on active players (time over)
001944e0	hdAsPlayerSetInPlay	set flag 0x40000000 on active players
00194560	hdAsPlayerClearShots	tell weapons and options to drop their shots
001946f0	hdAsPlayerHide	(player) hide and stop blinking
00194650	hdAsPlayerUnhide	(player)
001947d0	hdAsPlayerReenter	(player) make an exited player active again
001948c0	hdAsPlayerExitStage	(player) hide, deactivate, flag 0x20000
00194a50	hdAsPlayerSetNoDamage	(player) set flag 0x200
00194a10	hdAsPlayerClearNoDamage	(player) clear flag 0x200
00194ac0	hdAsPlayerFreeze	(player) stop firing, set flag 0x4000
001945f0	hdAsPlayerUnfreezeAll	clear flag 0x4000
00194b60	hdAsPlayerInputEnable	(player, fire, move)
00194b40	hdAsPlayerAddOption	set option flag 0x2
001a3e60	hdAsWeaponCreate	(index, slot, owner E, 0, world) create task from table 0x2D71C0
001a3ee0	hdAsWeaponSetParams	(index, slot) max shots, speed, damage, delay, life, sounds
001a3df0	hdAsWeaponSetAim	(slot, muzzle pos, muzzle dir, rot, camera dir)
001a2030	hdAsWeapon00_Proc	from table 0x2D71C0
001a1070	hdAsWeapon01_Proc	from table 0x2D71C0
0019fa20	hdAsWeapon02_Proc	from table 0x2D71C0
0019e1a0	hdAsWeapon03_Proc	from table 0x2D71C0
0019b650	hdAsWeapon04_Proc	from table 0x2D71C0
0019a3f0	hdAsWeapon05_Proc	from table 0x2D71C0
00199480	hdAsWeapon06_Proc	from table 0x2D71C0
001a3d70	hdAsOptionCreate	create HdAsOption_Proc
001a3d10	hdAsOptionSetAim	(option, weapon, pos, rot, camera dir)
00190cf0	hdAsEnemyHitByLine	(mode 0 nearest/1 all, point, tail, hit)
00190f20	hdAsEnemyHitBySphere	(radius, single, point, hit)
00152eb0	HitRecordAdd	(list head, description) pool 0x3DF6A0
00152e20	HitRecordFreeList	(list)
00146810	AngleWrap360	wrap degrees to 0..360
00157a70	TimeToMinSecCenti	(frames, out min, out sec, out 1/100)
001b8280	hdAsUiGameInit	in-game UI init; sets the stage time limit
001b7fc0	hdAsUiGameMain	in-game UI main state; counts the time down, sets time over
001b7b90	hdAsUiGameClear	result screen state; sets flag 0x20
001a7fe0	hdAsApplyMenuOptions	players, mode, difficulty, prisoner quota, start stage
001b7070	hdAsUiPopup	(kind, pos, value) score and effect popups
001b7180	hdAsUiRequest	(n) request to the in-game UI
001b5c70	hdAsSePlay	(id) sound effect
001b6a50	hdAsShadowRequest	(size, pos) blob shadow
```

---

Part of the [MiSTer Boomer Shooter Collection](../../../README.md).

This project was developed with the assistance of AI.

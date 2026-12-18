# Alien Syndrome (PS2) game logic notes

What has been worked out about `AS.ELF` (SLUS-21009). Addresses are virtual addresses; the file offset is the
address minus `0xFFF80`. Code is `0x100000-0x2D3000`, data follows.

## How to get a readable listing

Ghidra with the `ghidra-emotionengine-reloaded` extension (the program loads as `r5900:LE:32:default`).

1. Auto-analysis misses most game functions, because tasks are only reached through pointer tables.
   `build-tools/ghidra/CreateMissingFunctions.java` adds a function at every `addiu sp,sp,-N` prologue outside
   a known function (3,008 added; 3,775 functions in total).
2. `build-tools/ghidra/ExportDecompile.java` writes every function's decompiled C to `data/ghidra/decomp`.
3. `build-tools/annotate_decomp.py` names functions and shows strings, writing `data/ghidra/annotated`.
   Hand-made names go in `docs/symbols.tsv`.

Both Ghidra scripts run with `analyzeHeadless ... -process AS.ELF -noanalysis -postScript <script>`; the
project must not be open elsewhere.

## Task system

The game is a set of cooperative tasks, each with its own stack, that run once per frame and call a yield
function when done for the frame.

| Address | Name | Notes |
|---|---|---|
| `0x147EA0` | `TaskCreate(func, priority, stackSize, arg, name)` | the name strings give the original function names |
| `0x147D80` | `TaskYield()` | |
| `0x147E40` | task exit | called at the end of a task |
| `0x143C60` | `_hdAsCtlProc` | game control: per stage, creates the tasks below and waits for each to come up |

Tasks created per stage, in order: `hdAsCameraProc` (`0x18C1D0`), `hdAsStageProc` (`0x15E140`),
`hdAsPlayerCtlProc` (`0x194BE0`), `hdAsEnemyCtlProc` (`0x191BA0`), `hdAsShadowProc` (`0x1B6AC0`). Others found by
name: `hdAsItemPrisCtlProc` (`0x15F630`), `hdAsDoorCtlProc` (`0x15F1E0`), `hdAsSoundProc`, `hdAsRDemoProc`,
`NowLoadingProc`, `FadeProc`, the UI tasks, and one task per boss attack. The full list is written to
`data/ghidra/annotated/auto_symbols.tsv`.

## Globals seen so far

| Address | Meaning (confidence) |
|---|---|
| `0x3DFE34` | stage number 0-6 (high: indexes the per-stage tables; 6 is treated as boss-only) |
| `0x3DFE28` | difficulty 0-3 (every per-difficulty table has four entries) |
| `0x3DFE24` | game state flags (bits `0x8000` boss phase, `0x100000` stage starting; the full bit table is in [logic_stage_player.md](logic_stage_player.md)) |
| `0x3DFE38` | number of active players; enemy spawning stops while it is 0 |
| `0x3DA098` | frame rate; timers are scaled by `60 / rate` (medium) |
| `0x3E0164`..`0x3E0180` | pointers to the camera, stage, player-control, enemy-control, shadow task work areas |

## Enemy types

Table at `0x3A26E0`: 54 records of 48 bytes, `{ u32 proc; char name[...]; ... }`, indexed by enemy type.

| Types | Stage | Routines |
|---|---|---|
| 0-4 | 0 | slime0, slime1, slime2, slime2 ball, boss00 |
| 9-13 | 1 | human0, human1 (x2), human Gen, boss01 (+19, 20: boss01 Zako, boss01 2) |
| 21-25 | 2 | Frog0 (x2), Frog2, Frog Eye, boss02 (+29, 30: Maggot, Egg) |
| 34-36 | 3 | Ctpl, Ctpl Gen, Boss03 |
| 38-42 | 4 | SpitterA (x2), SpitterB, SpitterGen, Boss04 |
| 44-50 | 5 | TwistA, TwistB, TwistC, Crow, TwistBullet, TwistCGen, Boss05 (+52: Boss05Zako) |
| 53 | 6 | Boss06 |

## Enemy spawning (`hdAsEnemyCtlProc`)

- Placement tables: `0x2D3E30[stage]` for the stage, `0x2D3E50[stage]` for its boss room. Each is a list of
  60-byte records (15 words) ended by a record whose first word is `0x3C`. The control task makes one spawner
  per record. Word 0 is a type, words 2 and 4 are floats that fit the map's X and Z range, words 8-10 are `0x1F`.
  Stage 0 has a single record of type 3 at the origin; stage 1 has type `0xC` at the origin plus eight type
  `0xF` records at fixed positions. The record layout is not fully understood yet.
- A wave timer starts at 300 frames. When it runs out, `0x192570` spawns, and the timer restarts at
  60, 30 or 15 seconds depending on difficulty.
- When the boss phase flag is set, all stage enemies are removed and the boss table is loaded.

## Stage, players, items, doors

Written up separately in [logic_stage_player.md](logic_stage_player.md): the stage task, stage end rules (time
limit and prisoner quota by difficulty), the exit and boss room transition, the player structure and input,
weapons, items and prisoners, doors, and the shared entity header. None of it has been checked against the
running game.

## Not done yet

Each enemy's behavior, the bosses, weapons 1-6, the option attack, how enemies hit players, and the camera.

---

Part of the [MiSTer Boomer Shooter Collection](../../../README.md).

This project was developed with the assistance of AI.

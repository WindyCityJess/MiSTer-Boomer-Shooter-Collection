# Alien Syndrome (PS2, SLUS-21009): the demos

The scripted scenes between the playable parts: stage approach, in-stage start, boss entry, boss defeated,
stage escape, the two ending scenes, and what follows them. Conventions as in `GAME_LOGIC.md` and
`logic_stage_player.md`: addresses are ELF addresses, times are 1/60 s frames (the game multiplies every
duration by `60 / fps`, `fps` at `0x3DA098`, and by the time scale at `0x3DA0A0`), confidence marks
[H] read directly in the listing or the data, [M] inferred from it, [L] guess. "Verified" below means read in
`data/ghidra/annotated` or in raw MIPS; file facts were measured with scripts on the unpacked containers.

Not repeated here: stage flow and game flags (`logic_stage_player.md` sections on `hdAsCtlProc` 0x143C60 and
`hdAsGameUpdate` 0x144A90), boss start / end conditions (`logic_boss00.md` .. `logic_boss06.md`), the `.FBC`
container (`FORMATS.md`), the skinned model and `.anm` reader (`build-tools/rwchar.py`).

## 0. Short version

- Every demo is a **real-time RenderWare scene**: one camera clump animated by a 1-node `.anm`, plus models
  with their own `.anm` / delta-morph / UV animations, plus a small **script table in the ELF** (records of
  start time and three function pointers) for cuts, effects, sounds and the end condition. There is no
  demo-specific data format: no key file with text or sound cues. All cues are code [H].
- Two players of the same script engine exist: `hdAsRDemoProc` (0x15BD50, runs inside a stage: demos 1, 2,
  3) and `hdAsSinglePlayRDemoProc` (0x15C250, runs between stages with nothing else loaded: stage approach,
  stage escape, the two ending scenes) [H].
- All animations advance **1/48 s of animation time per game frame** (0.5 authored frames of a 24 per second
  clock), so `frames = seconds * 48` [H: 0x149200 stores 0.5 and 0.0208333; 0x29F340].

## 1. Inventory

### 1.1 The demos

| Name used here | When | Started by | Player task | Script (table `0x39CC80`) | Container (resource id) |
|---|---|---|---|---|---|
| Stage approach ("INST") | before every stage 0..6, also after a continue (result 3), unless game mode 2 | `hdAsCtlProc` 0x143C60: `0x15C0F0(stage, 1)` | SinglePlay | [0] = `0x3C9F00` | `INST0n.FBC` (id `stage`, 0..6) |
| Stage start (demo 1) | first frames of stages 0..5, players already in the map | `hdAsCtlProc`: `hdAsRDemoStart(1)` 0x15BBC0 then `0x15BD00` | RDemo | [1] = `0x3C9AE0` | `RDEMO0n.FBC` (id `stage + 0xE`) |
| Boss entry (demo 2) | boss room loaded and ready (flag `0x4000`), all stages 0..6 | `hdAsGameUpdate` 0x144A90: `hdAsRDemoStart(2)` | RDemo | [2] = `0x39CD40[stage]` | `BRDEMO0n.FBC` (id `stage + 0x15`), models `DEnm` slot 0, cameras 0..3 |
| Boss defeated (demo 3) | enemy work `+0x6C98` set | `hdAsGameUpdate`: `hdAsRDemoStart(3)` | RDemo | [3] = `0x39CD60[stage]` | same container, model `DEnm` slot 1, cameras 4..7 |
| Stage escape ("OUTST") | after the result screen of stages 0..5, unless game mode 2 | `hdAsCtlProc`: `0x15C0F0(stage + 7, 1)` | SinglePlay | [4] = `0x3CA300` | `OUTST0n.FBC` (id `stage + 7`) |
| Ending scene 1 | after stage 6 is cleared | `hdAsCtlProc`: `0x15C0F0(0x1C, 0)` | SinglePlay | [5] = `0x3CDF20` | `EDEMOS1.FBC` (id 0x1C) |
| Ending scene 2 | right after scene 1 | `hdAsCtlProc`: `0x15C0F0(0x1D, 0)` | SinglePlay | [6] = `0x3CDF20` (same record) | `EDEMOS2.FBC` (id 0x1D) |
| Staff roll | `hdAsCtlProc` result 2 | `hdAsMainProc` 0x1436C0 state 4: `0x29F030` | UI state task (table `0x39CC60`) | - | `STFROLL\STFROLL.TXD` |
| Save dialogs | after the staff roll and after game over | `hdAsMainProc` state 5: `0x2A3560(0x20000000)` | UI state task (table `0x39CF30`) | - | `UI\UI.TXD`, `MC\MC.FBC` |

All [H] (calls and tables read in the listing). Notes:

- The "screens 0x1C and 0x1D" of `logic_boss06.md` are these two ending scenes: the numbers are resource ids
  of 3D scenes, not 2D screens [H].
- Stage 6 has an approach demo (`INST06.FBC`, a short one without text) but no demo 1, no escape demo
  (id 0xD points at `OutSt00.fbc` and is never requested) [H].
- `0x15C0F0`'s second argument = 1 makes the demo skippable; the ending scenes pass 0 [H].
- Skipping the escape demo also skips the next stage's approach demo: `hdAsCtlProc` only runs
  `0x15C0F0(stage + 1, 1)` when the escape demo returned "not skipped" [H].
- In `hdAsSinglePlayRDemoProc` ids 0xE..0x14 (the `RDEMO` files) map to script [1]; no caller passes them [H].
- The attract / title sequence (`OP\OP.FBC`: `OP_camera.dff/.anm`, `ship01.rp2`, `op_space.rp2`,
  `Title.txd`) uses the same kind of data (camera clump + 1-node animation) but its own tasks
  (`hdAsOpCamProc` 0x1BB570, `hdAsOpMdlProc` 0x1BB200, started by 0x1BA7D0); it is not played by the script
  engine described here and was not decoded [H for the files and tasks, nothing more].

### 1.2 Resource ids (table `0x2D38B0`, used by `hdAsResource(0x3E0188, 1, 0x100, id)` 0x153180) [H]

| Id | File | Id | File |
|---|---|---|---|
| 0x00..0x06 | `rdemo\InSt00..06.fbc` | 0x0E..0x14 | `rdemo\RDemo00..06.fbc` |
| 0x07..0x0C | `rdemo\OutSt00..05.fbc` | 0x15..0x1B | `rdemo\BRDemo00..06.fbc` |
| 0x0D | `rdemo\OutSt00.fbc` (unused) | 0x1C, 0x1D | `rdemo\EDemoS1.fbc`, `rdemo\EDemoS2.fbc` |

### 1.3 Container layout (loader `0x15C620`) [H]

The outer `.FBC` has up to four slots, taken by position, not by name:

| Outer slot | Name in the files | Content | How it is loaded |
|---|---|---|---|
| 0 | `DCam.fbc` | pairs (`camN.dff`, `camN.anm`), pair index = camera index | new camera animation set (`0x149000`), per pair `0x148EC0` (clump, room for 8 animations) and `0x148EA0` (animation); set pointer at work `+0x1450` |
| 1 | `DMdl.fbc` or `DEnm.fbc` | models | see below; handles at work `+0`, instances at work `+0x50 + 0x140 * n` |
| 2 | `DMdl2.fbc` | triples (textures `.rp2`, `.dff`, `.anm`) | textures (`0x151B60` mask 0x410), then model (mask 0x7F0), then animation (mask 0x80) |
| 3 | `terop.txd` | 2 textures | texture dictionary handle at work `+0x1458` |

Slot 1 has two layouts [H]:

- `DMdl.fbc` (INST, OUTST, EDEMOS; the loader is called with no shared textures): pairs (first entry empty,
  second entry a `.rp2`). The `.rp2` is read twice, first for its texture dictionary, then for everything
  else. A file whose model is a world (BSP) is added to the scene as the backdrop and kept at work `+0x1454`;
  any other is instanced.
- `DEnm.fbc` (BRDEMO; the loader gets the two texture dictionaries of the boss room's enemy container,
  enemy work `+0x28` and `+0x2C`): single entries, each one `.rp2` without textures. Entry 0 is the boss
  entry model, entry 1 the boss defeated model. They use the textures of `BOSSST0n.FBC`.

What each container holds (from `build-tools/fbc_list.py`):

| Container | Cameras (slot 0) | Models |
|---|---|---|
| `INST00..05` | `NN_demoOPcam0`, `NN_demoOPcam1` | `space.rp2` (world), `demoOP.rp2` (ship `spaceship_07`, HAnim ids 21 22 23 10 20), `NN_demoOP.rp2` (the stage's ship, textures `spaceship_0S_a/_b`); slot 3 `terop.txd` = `evtxt_0S`, `evtit_0S` (S = stage + 1) |
| `INST06` | `06_demoOPcam0` | `space.rp2`, `demoOP.rp2` (ids 21 22 10 20); no stage ship, no text |
| `OUTST00..05` | `NN_demoENDcam0` | `space.rp2`, `demoEND.rp2` (escaping ship, ids 21 22 20 10), `NN_demoEND.rp2` (the stage's ship in pieces, 22 nodes, ids 1000..1009 and 10..120) |
| `RDEMO00..06` | `dcam_c00..c04` (static), `dcam_m00..m02` (moving) | none |
| `BRDEMO00..06` | `dcam_b0S_00..07` | `B0SDEnm00.rp2`, `B0SDEnm01.rp2` |
| `EDEMOS1` | `scene01cam`, `scene01cam2` | `scene01map.rp2` (world), `scene01_pris00..06.rp2` (7 prisoners, 25 bones each), `scene01map_d.rp2` (door, 3 nodes); slot 2: `p1_tex.rp2` + `scene01_P1.dff/.anm`, `p2_tex.rp2` + `scene01_P2.dff/.anm` |
| `EDEMOS2` | `scene02cam` | `scene02map.rp2` (world with a UV animation); slot 2: `p1_tex.rp2` + `scene02_P1.dff/.anm`, `p2_tex.rp2` + `scene02_P2.dff/.anm` |

The camera files of `INST00..05` are identical byte for byte across the six stages, and so are those of
`OUTST00..05` (MD5 compared); only the stage ship model and the text differ.

## 2. File formats

There are only standard RenderWare 3.6 streams (version stamp `0x1803FFFF`). Chunk header everywhere: u32
type, u32 size of the payload, u32 version; little endian.

### 2.1 Camera clump `*.dff` (368 bytes; all 134 of them have this layout and the same frame 1) [H]

| Offset | Content |
|---|---|
| 0x000 | Clump (0x10), payload 356 |
| 0x00C | Struct: 0 atomics, 0 lights, 1 camera |
| 0x024 | FrameList (0x0E); its Struct at 0x030: u32 frame count = 2, then 2 frames of 56 bytes |
| 0x040 | frame 0 (root): f32 right[3], up[3], at[3], pos[3], s32 parent = -1, u32 flags. **This is the camera's base placement in world units** |
| 0x078 | frame 1 (the animated node, parent 0): always right (-1, 0, 0), up (0, 1, 0), at (0, 0, -1), pos 0 = half a turn about Y |
| 0x0B0 | Extension of frame 0 (empty), 0x0BC Extension of frame 1 with HAnimPLG (0x11E) at 0x0C8: version 0x100, node id 0, 1 node, flags 0, key size 36, node record (id 0, index 0, flags 1) |
| 0x0F4 | empty GeometryList |
| 0x110 | Struct: s32 1 = the camera hangs on frame 1 |
| 0x120 | Camera (0x05); its Struct at 0x138: f32 view window x, y; view offset x, y; near; far; fog; u32 projection (1 = perspective) |

The game does **not** use the Camera chunk's numbers [M: `0x149200` builds the animation entry from the clump
and its hierarchy only and never reads the camera object; the view window stays what the game camera has].
The game renders with its own value 0.5, aspect 4:3 (53.13 degrees horizontal, 41.11 vertical), near 6.0,
far 1000000 (`0x1251B0`: `0x1496F0(6.0, 1e6, 0.5, 1.3333, camera 0x3D9F70, ...)`) [H]. The only demo that
changes it is ending scene 2: view window 0.9 (83.97 degrees horizontal), set by hand in the script and set
back to 0.5 at its end (`0x149670`) [H].

View window x stored in the files (y = x * 0.75), for a port that prefers the authored framing:

| Value (horizontal angle) | Files |
|---|---|
| 0.4142 (45.0) | `RDEMO00..06`, `BRDEMO00..02`, `INST00..05` |
| 0.3640 (40.0) | `BRDEMO03`, `BRDEMO05`, `INST06`, `OUTST00..05` |
| 0.3600 (39.6) | `BRDEMO06` |
| 0.5143 (54.4) | `BRDEMO04`, `EDEMOS1` |
| 0.9000 (84.0) | `EDEMOS2` (the one value the code repeats by hand, which is why the others are taken as unused) |

### 2.2 Animation `*.anm` (chunk 0x1B) [H, format as in `rwchar.py`]

| Offset | Content |
|---|---|
| 0x00 | chunk header (type 0x1B) |
| 0x0C | s32 version 0x100, s32 scheme 1 (standard key frames), s32 key count, s32 flags 0, f32 duration in seconds |
| 0x20 | keys, 36 bytes each: f32 time, f32 quaternion x y z w, f32 position x y z, u32 byte offset (from 0x20) of the previous key of the same node (junk in the first key of each node) |

Keys are stored in playback order; the first N keys with time 0 are one per node, in hierarchy order. A
camera file has 1 node. Interpolation is linear for the position and normalized-linear for the quaternion
(shorter arc) between the two keys around the time [M: standard RpHAnim behavior, used so by `rwchar.py`].

Matrix from a key (rows right, up, at, pos; row-vector convention, `rwchar.quat_mat`):

```
right = (1-2(yy+zz), 2(xy+wz),   2(xz-wy))
up    = (2(xy-wz),   1-2(xx+zz), 2(yz+wx))
at    = (2(xz+wy),   2(yz-wx),   1-2(xx+yy))
```

**Camera matrix = key matrix x root frame matrix** (the node's local matrix times frame 0 of the `.dff`)
[M: the game takes the local-to-world matrix of the hierarchy's frame, `0x148DE0` -> `0x1C1DE0`, and the
renderer `0x1493D0` replaces the camera frame with it each frame while a set is attached]. The camera looks
along **at**, with **up** as given; position = **pos**. There is no separate target, roll or field of view
track: roll is whatever the rotation holds (it is under 6 degrees everywhere, 0 in the boss demos), field of
view is constant (2.1).

Units and axes are the game's world units and axes (y up; the boss rooms are centered on the origin, see the
boss documents). In the tables below yaw = atan2(at.x, at.z) and pitch = asin(at.y) in degrees: yaw 180 looks
toward -z, a negative pitch looks down.

Rates: an attached animation advances `0.5 * 0.04167` = 1/48 s per game frame (`0x149200`, `0x148DE0`);
models use the same 0.5 step (`0x29F340` writes `0.5 * time scale` to every model layer and to the camera
set). Key times are irregular in the files (see 2.3), so sample by time, not by key index.

End of an animation: each entry has a callback (`0x148E80`). The demos set flag 1 on the entry, which makes
the animation **hold its last frame** (`0x149310` sets the time back to the end) and then calls the
callback, which either adds 1 to the demo state (`0x29F320`) or sets it to 0xFFFE = end (`0x29F330`) [H for
the code, M for "hold"].

### 2.3 Worked example 1: a static camera, `RDEMO00.FBC` / `dcam_c00`

`dcam_c00.dff`: frame 0 at 0x40 = right (1.000, 0.000, -0.004), up (-0.002, 0.810, -0.586), at (0.003,
0.586, 0.810), pos (1613.619, 1491.168, -297.216), parent -1. Frame 1 at 0x78 = the half turn. Camera struct
at 0x138 = view window (0.4142, 0.3107), near 23.98, far 7194.0 (not used).

`dcam_c00.anm` (428 bytes = 12 + 20 + 11 keys x 36):

```
0000: 1B 00 00 00  A0 01 00 00  FF FF 03 18   type 0x1B, payload 0x1A0, version
000C: 00 01 00 00  01 00 00 00  0B 00 00 00   version 0x100, scheme 1, 11 keys
0018: 00 00 00 00  00 00 80 3F                flags 0, duration 1.0 s = 48 game frames
0020: 00 00 00 00                             key 0: time 0
0024: 33 EC 3C 2E  00 00 80 3F  16 8D 6D 32  29 86 82 2E   quaternion (4e-11, 1.0, 1e-8, 6e-11)
0034: BD 49 2F 38  5A 4C D1 37  87 0C 0E 37   position (4e-5, 2e-5, 8e-6)
0040: 98 D1 53 E9                             previous-key offset: junk (first key)
0044: 0E 74 DA 3A ...                         key 1: time 0.001667, same pose, previous = 0x00
...   keys at 0.005, 0.0283, 0.0317, 0.0333, 0.0817, 0.1783, 0.855, 0.9517, 1.0 s, all the same pose
```

Key matrix = half turn about Y; times the root frame: right = -root right, up = root up, at = -root at =
(-0.003, -0.586, -0.810), pos = (1613.6, 1491.2, -297.2). So: a fixed camera 1491 units up, looking toward
-z and 35.9 degrees down. The animation exists only to give the shot a clock.

### 2.4 Worked example 2: a moving camera, `INST00.FBC` / `00_demoOPcam0`

`.dff` frame 0 at 0x40: right (0.997, 0.000, 0.077), up (0.021, 0.963, -0.267), at (-0.075, 0.268, 0.961),
pos (-3260.912, 826.350, 2552.852). `.anm`: 1401 keys, duration 15.0 s = 720 game frames; key 1 at 0x44:
time 0.0027, position (0.06, 0.01, 0.00); key 2 at 0x68: time 0.0080, position (0.54, 0.12, -0.01). Sampled
and multiplied by the root frame:

| Time (s) | Game frame | Position | Yaw | Pitch | Roll |
|---|---|---|---|---|---|
| 0.00 | 0 | (-3261, 826, 2553) | 176 | -16 | 0 |
| 7.50 | 360 | (-1808, 1286, 1951) | 155 | -28 | 0 |
| 15.00 | 720 | (2288, 974, 2553) | -178 | -19 | 0 |

(The stage approach starts this animation at 0.5 s, see 3.4.)

### 2.5 Model files `*.rp2` [H]

A `.rp2` is a plain sequence of RenderWare chunks, read in order by `0x151B60` (mask bits select what to
keep): optional UVAnimDict (0x2B), TexDictionary (0x16, PS2 native textures), then inside chunk groups
(0x29 / 0x2A) one Clump (0x10) or one World (0x0B), optional DeltaMorphAnim (0x1E), one Anim (0x1B). After
loading, `0x15CC00` starts whatever is there: delta-morph animation 0 (0x1E), skeleton animation 0 with
blend time 0.02 (0x1B), UV animation (0x2B). Every demo model has exactly one animation; it starts at time 0
(0.5 s in INST / OUTST) when the scene starts and runs at 1/48 s per frame. Whether a model animation loops
or holds when it is shorter than its scene was not determined [L: the boss models' lengths match their demos,
see 4.3].

Example, `BRDEMO00.FBC` / `B00DEnm00.rp2` (465542 bytes): 0x000 UVAnimDict (244 bytes payload), 0x124 Clump
(1 atomic, 2 frames, 1 HAnim node id 0, geometry with morph targets), 0x6ECF6 DeltaMorphAnim (11488 bytes),
0x71A06 Anim: 1 node, 2 keys, 9.25 s = 444 frames. So boss 0's entry is a delta-morph performance on a
one-bone model; the skeleton animation only carries the clock.

### 2.6 Text: `terop.txd` [H for the files, M for the order]

Two PS2 textures per stage approach: `evtit_0S` 512x32 (one title line, for stage 1:
`[STAGE 1] "ATAVAS" - "SFEA2" Transport Ship -`) and `evtxt_0S` 512x128 (the distress message, 5 lines and a
"Last message received" date line). They are pictures; there is no text string and no font use. The loader
fills a 2-entry texture array (`0x152750`); entry 0 goes on the 560x50 strip and entry 1 on the 520x200 block
(3.4), so entry 0 must be the title, which is the reverse of the file order [M].

## 3. The player

### 3.1 Script records and the engine [H]

A script is an array of 32-byte records ended by a record with kind 3:

| Offset | Field |
|---|---|
| 0x00 | kind: 1 = `run` is called once when the time is reached; 2 = `run` is called every frame from that time on; 3 = end of table |
| 0x04 | f32 start time in frames (scaled by `60 / fps` when copied) |
| 0x08 | unused (0) |
| 0x0C | `start(ctx, rec)`: called for every record once, at set-up, in table order (0 = none) |
| 0x10 | `run(ctx, rec)` |
| 0x14 | `end(ctx, rec)`: called for every record once at the end, in table order |
| 0x18 | record index (filled at set-up), 0x1C call counter |

Engine functions: `0x29F710` copies the script into the context and sets the frame step; `0x29F6A0` calls all
`start`; `0x29F5D0` is one frame (call due `run` functions, then `time += step`); `0x29F550` sets the time
scale back to 1.0 and calls all `end`; `0x29F340(scale)` changes the time scale (global `0x3DA0A0`, the
context's step, all model and camera animation steps).

Context (`ctx`, 0x620 bytes on the task's stack): `+0x04` time, `+0x08` step (1.0), `+0x0C` pointer to the
demo work, `+0x10` script, `+0x20..0x21F` scratch variables of the script functions, `+0x220` the records.

Demo work (`W`, pointer at `0x3E017C` for `hdAsRDemoProc`): `W+0x00` control flags (bit 0 = boss demo data
loaded, bit 31 = finished / asked to end), `W+0x04` **state**, `W+0x10` model handles (0-terminated),
`W+0x60 + 0x140 * n` model instances, `W+0x1460` camera animation set, `W+0x1464` world, `W+0x1468` text
textures, `W+0x1470` demo number (1, 2, 3 in a stage; 0, 4, 1, 5, 6 between stages; -1 idle).

State `W+0x04`: 0 = requested; 1 = set up, waiting for the go; 0x8000.. = running (the scripts count shots
with it: every animation-end callback adds 1); 0x8064 = final hold timer running (boss demos); 0xFFFE = end
now; 0xFFFF = ended.

### 3.2 `hdAsRDemoProc` 0x15BD50 (demos 1, 2, 3) [H]

1. At task start: stages 0..5 load `RDEMO0n.FBC` (id `stage + 0xE`) into the work (cameras only); stage 6
   loads `BRDEMO06.FBC` (id 0x1B) at once and sets bit 0.
2. Every frame: when the enemy task has loaded the boss table (enemy flag `0x100`), game flag `0x8000` is
   set and bit 0 is clear: load `BRDEMO0n.FBC` (id `stage + 0x15`) with the boss textures, set bit 0. (That
   bit is one of the three conditions `hdAsGameUpdate` waits for before demo 2.)
3. `hdAsRDemoStart(n)` (0x15BBC0, called by the game): writes the demo number and state 0, sets enemy
   control flag `0x10` (enemies paused) and the player flag for the demo (1: `0x100000`, 2: `0x200000`, 3:
   `0x400000` in both players' flag words), then waits until the state is 1.
4. State 0: pick the script (`0x39CC84` for demo 1, `0x39CC80[n][stage]` for 2 and 3), `0x29F710`,
   `0x29F6A0` (all `start` functions), state = 1.
5. `0x15BD00` (called by the game when it wants the demo to move): state 1 -> 0x8000 and game flag
   `0x100000` (demo running) set. For demo 1 this is called at once; for demo 2 only after the 10-frame
   fade-in from black that follows the room load; for demo 3 at once.
6. State 0x8000..0xFFFD: `0x29F5D0` each frame.
7. State 0xFFFE: `0x29F550` (all `end` functions; they block until their fades are done); after demo 1 the
   stage camera set is freed; `0x29F2C0`: demo number -1, game flag `0x100000` and enemy flag `0x10`
   cleared; state 0xFFFF. The caller, waiting in `0x15BB60` for flag `0x100000` to clear, goes on.
8. Control bit 31 (set by `0x15BAF0` at stage end): free models and camera set (`0x15C550`), end the task.

There is **no skip** for demos 1, 2 and 3 [H: no input test in the task or its scripts].

### 3.3 `hdAsSinglePlayRDemoProc` 0x15C250 and its starter 0x15C0F0 [H]

`0x15C0F0(id, skippable)`: creates the task, hands it a two-word block {flags, id}, and each frame, if
`skippable`, sets flag bit 0 when an active player newly presses Start (pad bit 8; player active flags
`0x3DFE3C` / `0x3DFE40`). Returns after the task set bit 4, plus 3 frames; result = "was skipped".

The task: load the container `id` with no shared textures; script index = 0 for ids 0..6, 4 for 7..0xD, 1
for 0xE..0x14, 5 for 0x1C, 6 for 0x1D; letterbox bars on (1 frame); set-up and all `start` functions;
**fade in from black over 10 frames**; wait for that fade; then per frame: if running and skip bit set ->
state 0xFFFE; if running -> `0x29F5D0`; if state 0xFFFE -> `0x29F550`. The `end` function sets bit 31; then
free everything (`0x15C550`), set bit 4, end.

### 3.4 Script [0]: stage approach, and script [4]: stage escape (shared code) [H]

Records: both start with {kind 2, t 0, start `0x2A0B80`, run `0x2A0920`, end `0x2A0040`}.

`0x2A0B80` (start): camera = the default camera object `0x3D9F70`; state 0x8000; camera animation 0 at time
**0.5 s** with the "+1" end callback; every non-world model is shown and its animation 0 set to time 0.5 s;
the world is the backdrop; if text textures exist, two sprite tasks ("TeropProc0/1", the code of `FadeProc`
0x18BB30) are created, invisible; `0x29FE40`: two exhaust effects on the first model (`demoOP` /
`demoEND`), at the HAnim nodes with ids 10 and 20: per node one `VFXND_TraceVEC3` (kind 8, texture
`*0x3DFE78`, 0x20 points, width 54, color (128, 255, 255, 255) to (32, 128, 255, 0)) and one
`VFXND_DischargeSprite` (kind 9, texture `*0x3DFE64`, 8 sprites); for stages 0..5 the index of the node with
id 1000 in the second model is looked up (it exists only in `NN_demoEND`). Hold timer = 480 frames for the
escape (demo number 4, stages 0..5), else 0.

`0x2A0920` (run, every frame):

- Approach, stages 0..5: when camera 0 ends (state 0x8001): camera 1 at time 0 with the "end" callback
  (state 0xFFFE when it ends). Length = (15.0 - 0.5) * 48 + 6.333 * 48 = 696 + 304 = **1000 frames**.
- Escape, and the approach of stage 6: when camera 0 ends: callback off, then the hold timer counts down and
  at < 0 sets state 0xFFFE. Escape = (4.333 - 0.5) * 48 + 480 = 184 + 480 = **664 frames**; approach of stage
  6 = (3.333 - 0.5) * 48 = **136 frames**.
- Each frame: advance the camera, step the world's UV animation by 0.5, update every model.

`0x2A0040` (end): text sprite tasks ended; both pads' vibration reset; camera set detached; **fade to black
over 10 frames**; wait; bars reset; blur overlay off; camera shake cleared; work bit 31 set.

One-shot records of the approach (script [0]) - the text [H: raw MIPS at 0x2A0390, 0x2A02A0, 0x2A0230; these
three are not functions in the Ghidra export]:

| Time | Code | What |
|---|---|---|
| 60 | 0x2A0390 | sprite 0 (title, `evtit`): size 560 x 50, top left (40, 384) on the 640 x 448 screen (center = (280 + 40 * W/640, 25 + 384 * H/448)); color (255, 255, 255), alpha 0 -> 255 over 60 frames |
| 200 | 0x2A02A0 | sprite 1 (message, `evtxt`): size 520 x 200, top left (40, 184); alpha 0 -> 255 over 60 frames |
| 840 | 0x2A0230 | sprite 1: alpha 255 -> 0 over 60 frames (the title stays to the end) |

Records of the escape (script [4]):

| Time | Code | What |
|---|---|---|
| 120 | 0x2A0760 | `VFXND_Explode` (kind 0x18, size 17.0) on the stage ship at its node id 1000; **the stage ship model is hidden**; blur overlay (255, 255, 255, 0) -> (255, 255, 255, 220) over 30 frames; camera shake (0, 1.3) for 120 frames; vibration 120 frames, strength 100 / 100 |
| 240.. (every frame) | 0x2A0480 | first call: blur overlay alpha 220 -> 0 over 240 frames, camera shake (-1.0, 0) for 170 frames; then vibration pulses whose strength starts at 100 and drops by 1 while their spacing grows by 1 frame every second pulse [M for the pulse pattern] |

Music is not started by these scripts. `hdAsCtlProc` plays track 0xE (`BGM11.wav`, slot 0, volume fade-in 10
frames) before the approach and fades it out over 30 frames after it; before the escape it only loads sound
bank 1, so the escape runs without music unless the result screen's track is still playing [H for the
calls].

### 3.5 Script [1]: stage start, demo 1 [H]

One record {kind 2, t 0, start `0x29FC70`, run `0x29FA40`, end `0x29F830`}. Camera = the game camera object
(`*(0x3E0164) + 0xA0`), cameras from `RDEMO0n.FBC`.

- Start: reseed, pick two **different random cameras a, b from 0..3**; shot list = a, b, 4, 5; camera a at
  time 0; bars on (1 frame); cut times 90, 180, 270 (a fourth, 360, is never reached); music track 0x13
  (`JGL02.wav`) on slot 1, volume fade-in 30 frames.
- Run: at 90 -> camera b, at 180 -> camera 4 (`dcam_c04`), at 270 -> camera 5 (`dcam_m00`) with the "end"
  callback. Every cut starts the blur overlay (255, 255, 255, 255) -> (255, 255, 255, 0) over 40 frames,
  which works as a **cross-dissolve** from the old shot [M]. Length = 270 + 192 = **462 frames**
  (`dcam_m00` is 4.0 s in every stage).
- End: the same 40-frame dissolve back to the game camera (`hdAsCameraReset`), slot 1 music faded out over
  30 frames, bars faded out over 10 frames; waits for the dissolve, the bars and the jingle to finish.
- Around it (`hdAsCtlProc`): screen fade-in from black over 10 frames at the start; after the demo the stage
  music fades in over 60 frames and UI requests 4 and 3 are made.
- The players during demo 1 (`hdAsPlayerProc` 0x194EE0, flag `0x100000`): no hits, input off; the player
  holds animation 0x28 (set 0x5A) while the demo runs, then plays 0x29 (set 0x5B) once, then animation 0 and
  UI request 1, then 120 more frames without control [H for the calls, M for what the two animations show:
  arriving / standing up]. In a two-player game only one player performs this, the other just stands.
- `dcam_m01` and `dcam_m02` (indexes 6, 7) are never selected [H: the start function writes the constants 4
  and 5].

### 3.6 Scripts [2] and [3]: boss entry and boss defeated (shared code) [H]

Common records: {kind 2, start `hdAsRDemoStepStart` 0x2A18F0, run `hdAsRDemoStepRun` 0x2A1720, end
`hdAsRDemoStepEnd` 0x2A14C0} plus one "tail" record {kind 2, run 0x2A1200 or 0x2A1160}.

- Start: demo 2: first camera 0, model 0, music track 0x15 (`JGL07.wav`) on slot 1 with a 10-frame volume
  fade-in. Demo 3: first camera 4, model 1. Camera = game camera; camera animation at time 0 with the "+1"
  callback; the model is placed at **(0, 0, 0)**, its skeleton animation 0 and delta-morph animation 0 set
  to time 0, shown; bars on (1 frame).
- Run: each time a camera animation ends, the next camera index starts (hard cut, no dissolve); after the
  fourth one ends the callback is removed and the state becomes 0x8008. In state 0x8064 a timer counts down
  and ends the demo. Each frame: advance camera, update the model.
- Tail 0x2A1200 (stages 0, 1, 4 for demo 3; all stages for demo 2):
  - demo 3, first frame: `VFXND_Death00` (kind 0xE, texture `*0x3DFE80` twice, 0x10 / 0x20 counts, color
    (255, 0, 0, 255)) at the model's node 1, sound 0x3F (`SE034.vag`, volume 0x717, pitch 0x13E8, kept as a
    handle), hold timer = 420;
  - state 0x8008 -> 0x8064. For demo 2 the timer is 0, so the demo ends on the next frame;
  - demo 3 in state 0x8064: the model's y goes down 1 unit per frame (it **sinks**, up to 420 units), the
    death effect is told to finish, the sound's volume drops by 8 per frame and it is stopped at 0.
- Tail 0x2A1160 (demo 3 of stages 2, 3, 5, 6): at state 0x8008: `VFXND_Boss06Death` (kind 0x1C; arguments
  2.0, stage number, the model, 3), state 0x8064, timer + 420. No sinking.
- End, demo 2: dissolve overlay 30 frames; `hdAsEnemySetBossDemoDone` (the real boss appears, see the boss
  documents); demo model hidden; both players re-entered and hidden (the game update un-hides them);
  camera reset; jingle faded out; bars out over 10 frames; waits for bars and jingle.
  End, demo 3: camera flag `0x20` set (the game camera stops following), dissolve 30 frames, bars out over
  10 frames. The demo model is not hidden here; it goes when the task frees its models at stage end.
- Around demo 3 (`hdAsGameUpdate`): players hidden, frozen, no damage; music faded out over 30 frames before,
  `hdAsMusicSelect` (track 0x14 `JGL03.wav`) with a 5-frame fade-in after.

### 3.7 Overlays, sounds, effects used by the scripts [H unless marked]

| Thing | Task / function | Notes |
|---|---|---|
| Screen fade | `FadeProc` 0x18BB30, task pointer `0x3DFE50` | full-screen quad; `0x143370(frames, rgb, rgb)` = from alpha 255 to 0 (fade in), `0x143440` = alpha 0 to 255 (fade out); state 6 = done, written back to 3 = idle |
| Letterbox bars | `CinematicTagProc` 0x18B700, task pointer `0x3DFE54` | two full-width quads, each 64 of 448 lines high, at the top and bottom edge; `0x1432B0` = alpha 0 to 255 (bars in), `0x1431E0` = 255 to 0 (bars out); black (`0x39FB90`) |
| Blur / dissolve overlay | `hdMBlurProc` 0x18AC80, task pointer `0x3DFE4C` | draws the previous frame over the new one with the given color and alpha; `0x1435B0` on, `0x1435D0(frames, rgba from, rgba to, 0)` ramp and switch off at the end, `0x143650` ramp and stay, `0x143590` off. The boss documents call these `ScreenFadeOn / Start / Off`; with alpha 255 -> 0 it is a dissolve, with 220 -> 0 a motion trail [M] |
| Camera shake | `CameraShake` (strength a, strength b, frames, step, camera, flag) | as in the boss documents |
| Vibration | `0x142FA0(frames, step, pad, small, large, flag)` per pad; `hdAsPadVibrate` 0x18CD60 both pads | skipped for pads without an active player |
| Sound effects | `SePlayEx(id, volume, pitch)` 0x1B5A30 | ids are slots of the loaded bank (`SE_BANK3.FBC` in a boss room): 0x1F `SE001`, 0x24 `SE006`, 0x29 `SE011`, 0x2C `SE015`, 0x31 `SE020`, 0x32 `SE021`, 0x3F `SE034` |
| Music | `hdAsMusicPlay(track, slot, wait)` 0x15D110, table `0x3A0820` (0x4C bytes per name) | 0xE `BGM11.wav` (approach), 0xF `BGM12.wav` (ending scene 1), 0x10 `BGM13.wav` (staff roll [M]), 0x12 `BGM15.wav` (ending scene 2), 0x13 `JGL02.wav` (stage start), 0x14 `JGL03.wav` (boss defeated), 0x15 `JGL07.wav` (boss entry) |
| Shadows | `hdAsShadowRequest(size, position)` | blob shadow under a model node, per frame |

Effect kinds named from the table `0x2D3230` (0x30 bytes per kind): 3 `VFXND_ScatterSprite`, 8
`VFXND_TraceVEC3`, 9 `VFXND_DischargeSprite`, 0xE `VFXND_Death00`, 0x18 `VFXND_Explode`, 0x1C
`VFXND_Boss06Death`; `VfxBloodBurst` 0x142460 and `VfxSlaver` 0x142830 as in the boss documents.

## 4. Per stage and per demo

### 4.1 Lengths

| Demo | Frames | Skippable |
|---|---|---|
| Stage approach, stages 0..5 | 1000 (+ 10 fade in, + 10 fade out) | Start |
| Stage approach, stage 6 | 136 (+ fades) | Start |
| Stage start (demo 1), stages 0..5 | 462 (+ about 40 for the last dissolve) | no |
| Boss entry / boss defeated | table below | no |
| Stage escape, stages 0..5 | 664 (+ fades) | Start |
| Ending scene 1 | 192 + 384 + 60 = 636, then 60 fade out | no |
| Ending scene 2 | 384 + 120 = 504, then 180 fade to white | no |
| Staff roll | 10800 at most | Start, from frame 720 |

| Stage | Demo 2 cameras 0-3 (frames) | Demo 2 total | Demo 3 cameras 4-7 (frames) | Demo 3 total (cameras + 420) |
|---|---|---|---|---|
| 0 | 128 + 192 + 80 + 32 | 432 | 48 + 48 + 48 + 48 | 612 |
| 1 | 96 + 136 + 72 + 64 | 368 | 72 + 56 + 32 + 96 | 676 |
| 2 | 61 + 99 + 128 + 72 | 360 | 96 + 16 + 16 + 16 | 564 |
| 3 | 64 + 64 + 96 + 192 | 416 | 128 + 32 + 32 + 32 | 644 |
| 4 | 32 + 128 + 192 + 160 | 512 | 112 + 80 + 32 + 96 | 740 |
| 5 | 128 + 128 + 128 + 3 | 387 | 64 + 64 + 64 + 64 | 676 |
| 6 | 128 + 128 + 128 + 128 | 512 | 64 + 64 + 2 + 2 | 552 |

Frame counts are the sums of the camera animations at 48 frames per second of animation; a cut can cost one
extra frame [M].

### 4.2 Space scenes (stage approach, stage escape) and the ending cameras

| Container | Index | File | Seconds | Frames | Keys | Position (x, y, z); yaw, pitch: start -> middle -> end |
|---|---|---|---|---|---|---|
| `EDEMOS1.FBC` | 0 | `scene01cam.anm` | 4.000 | 192 | 20 | (-18, 231, 205); yaw 0, pitch -15 -> (254, 231, 339); yaw -40, pitch -16 -> (260, 231, 492); yaw -149, pitch -13 |
| `EDEMOS1.FBC` | 1 | `scene01cam2.anm` | 8.000 | 384 | 28 | (0, 193, 592); yaw 180, pitch -0 -> (0, 193, -642); yaw 180, pitch -0 -> (0, 193, -642); yaw 180, pitch -0 |
| `EDEMOS2.FBC` | 0 | `scene02cam.anm` | 8.000 | 384 | 1201 | (78, 196, 80); yaw -150, pitch -13 -> (45, 196, 203); yaw -173, pitch -6 -> (1, 196, 366); yaw 180, pitch -3 |
| `INST00.FBC` | 0 | `00_demoOPcam0.anm` | 15.000 | 720 | 1401 | (-3261, 826, 2553); yaw 176, pitch -16 -> (-1808, 1286, 1951); yaw 155, pitch -28 -> (2288, 974, 2553); yaw -178, pitch -19 |
| `INST00.FBC` | 1 | `00_demoOPcam1.anm` | 6.333 | 304 | 761 | (374, 82, 26931); yaw -23, pitch 8 -> (631, 454, 19673); yaw -104, pitch -33 -> (862, 524, 13797); yaw -171, pitch -3 |
| `INST06.FBC` | 0 | `06_demoOPcam0.anm` | 3.333 | 160 | 409 | (-7048, 3659, 1269); yaw 100, pitch -27 -> (-4319, 965, -748); yaw -42, pitch -44 -> (-10545, 715, -317); yaw 60, pitch -49 |
| `OUTST00.FBC` | 0 | `00_demoENDcam0.anm` | 4.333 | 208 | 651 | (15952, 1507, -4306); yaw -86, pitch -9 -> (15952, 1507, -6070); yaw -86, pitch -9 -> (15952, 1507, -7835); yaw -86, pitch -9 |

What the space scenes show, from the animation tracks (positions are node translations in the model's own
space; the models sit at the origin) [H for the numbers, M for the wording]:

- Approach, stages 0..5: backdrop `space.rp2` (a box of 550214 units half size with one star texture). The
  players' ship (`demoOP.rp2`, texture `spaceship_07`, 4 atomics) comes in along +z toward the origin: its
  node id 22 goes from z = 33461 to z = 1292 over the 26.667 s (1280 frame) animation (z = 6720 at half
  time), with the exhaust effects on nodes 10 and 20. The stage's ship (`NN_demoOP.rp2`) hangs at the origin
  and only turns slightly (stage 0: an 18 unit drift). Camera 0 travels along the stage ship from x = -3261
  to x = 2288 at z about 2550, looking at it (toward -z, 16..28 degrees down); camera 1 starts far out at
  z = 26931 beside the incoming ship and ends at z = 13797 looking back toward -z. The title appears at
  frame 60, the message from 200 to 840 (900 faded).
- Approach, stage 6: no stage ship; the players' ship's node id 22 moves from x = -1 to x = -10501 in 168
  frames; one camera sweeping from (-7048, 3659, 1269) past (-4319, 965, -748) to (-10545, 715, -317).
- Escape, stages 0..5: the players' ship (`demoEND.rp2`) leaves: node id 22 from (-1245, -64, -4279) through
  (6711, 677, -4188) to (17091, 1364, -8656) in 192 frames (121 keys). The stage ship (`NN_demoEND.rp2`) is
  built of 8 atomics on 22 nodes; its node id 1000 (at (162, 930, 67) in stage 0) is where the explosion is
  placed at frame 120, and the ship is hidden in the same frame. The camera sits at x = 15952, y = 1507 and
  slides from z = -4306 to z = -7835, looking toward -x (yaw -86) and 9 degrees down, then holds for 480
  frames while the blur and the rumble fade.

### 4.3 Stage start cameras (`RDEMO0n.FBC`)

| Container | Index | File | Seconds | Frames | Keys | Position (x, y, z); yaw, pitch: start -> middle -> end |
|---|---|---|---|---|---|---|
| `RDEMO00.FBC` | 0 | `dcam_c00.anm` | 1.000 | 48 | 11 | static (1614, 1491, -297); yaw -180, pitch -36 |
| `RDEMO00.FBC` | 1 | `dcam_c01.anm` | 1.000 | 48 | 11 | static (-2267, 1437, 3347); yaw -180, pitch -24 |
| `RDEMO00.FBC` | 2 | `dcam_c02.anm` | 1.000 | 48 | 11 | static (-3356, 270, -507); yaw 172, pitch -10 |
| `RDEMO00.FBC` | 3 | `dcam_c03.anm` | 1.000 | 48 | 11 | static (1440, 687, 3367); yaw 142, pitch -20 |
| `RDEMO00.FBC` | 4 | `dcam_c04.anm` | 1.000 | 48 | 11 | static (-461, 621, -2485); yaw 161, pitch -17 |
| `RDEMO00.FBC` | 5 | `dcam_m00.anm` | 4.000 | 192 | 609 | (-329, 573, -171); yaw 39, pitch -46 -> (300, 573, 458); yaw -126, pitch -46 -> (-557, 573, 226); yaw 89, pitch -37 |
| `RDEMO00.FBC` | 6 | `dcam_m01.anm` | 4.000 | 192 | 601 | (-69, 158, 612); yaw 170, pitch -14 -> (88, 547, -208); yaw -12, pitch -50 -> (-69, 158, 612); yaw 170, pitch -9 |
| `RDEMO00.FBC` | 7 | `dcam_m02.anm` | 4.000 | 192 | 601 | (407, 265, -31); yaw -61, pitch -25 -> (-222, 265, 599); yaw 150, pitch -21 -> (9, 265, -259); yaw 1, pitch -21 |
| `RDEMO01.FBC` | 0 | `dcam_c00.anm` | 4.000 | 192 | 11 | static (1054, 330, 1181); yaw 171, pitch -4 |
| `RDEMO01.FBC` | 1 | `dcam_c01.anm` | 4.000 | 192 | 11 | static (2811, 468, -2315); yaw -124, pitch -13 |
| `RDEMO01.FBC` | 2 | `dcam_c02.anm` | 4.000 | 192 | 6 | static (-3117, 714, 3526); yaw 164, pitch -18 |
| `RDEMO01.FBC` | 3 | `dcam_c03.anm` | 4.000 | 192 | 6 | static (4439, 1304, 3732); yaw -111, pitch -25 |
| `RDEMO01.FBC` | 4 | `dcam_c04.anm` | 4.000 | 192 | 11 | static (285, 895, -1159); yaw -180, pitch -19 |
| `RDEMO01.FBC` | 5 | `dcam_m00.anm` | 4.000 | 192 | 609 | (-941, 511, -278); yaw 34, pitch -39 -> (-311, 511, 351); yaw -112, pitch -53 -> (-1169, 511, 120); yaw 76, pitch -35 |
| `RDEMO01.FBC` | 6 | `dcam_m01.anm` | 4.000 | 192 | 601 | (-707, 158, 612); yaw 168, pitch -15 -> (-550, 547, -208); yaw -10, pitch -48 -> (-707, 158, 612); yaw 168, pitch -10 |
| `RDEMO01.FBC` | 7 | `dcam_m02.anm` | 4.000 | 192 | 601 | (-256, 385, -63); yaw -54, pitch -38 -> (-885, 385, 567); yaw 143, pitch -33 -> (-653, 385, -291); yaw 6, pitch -31 |
| `RDEMO02.FBC` | 0 | `dcam_c00.anm` | 4.000 | 192 | 11 | static (1054, 330, 1181); yaw 171, pitch -4 |
| `RDEMO02.FBC` | 1 | `dcam_c01.anm` | 4.000 | 192 | 11 | static (-2267, 1437, 3347); yaw 162, pitch -23 |
| `RDEMO02.FBC` | 2 | `dcam_c02.anm` | 4.000 | 192 | 6 | static (-2709, 714, 4114); yaw 128, pitch -15 |
| `RDEMO02.FBC` | 3 | `dcam_c03.anm` | 4.000 | 192 | 6 | static (1322, 687, 3627); yaw 138, pitch -10 |
| `RDEMO02.FBC` | 4 | `dcam_c04.anm` | 4.000 | 192 | 11 | static (-2163, 1170, -1159); yaw 156, pitch -24 |
| `RDEMO02.FBC` | 5 | `dcam_m00.anm` | 4.000 | 192 | 609 | (-590, 442, 41); yaw 39, pitch -37 -> (40, 573, 670); yaw -126, pitch -46 -> (-818, 573, 439); yaw 89, pitch -37 |
| `RDEMO02.FBC` | 6 | `dcam_m01.anm` | 4.000 | 192 | 601 | (-376, 158, 733); yaw 168, pitch -15 -> (-219, 547, -87); yaw -10, pitch -48 -> (-376, 158, 733); yaw 168, pitch -10 |
| `RDEMO02.FBC` | 7 | `dcam_m02.anm` | 4.000 | 192 | 601 | (72, 265, 90); yaw -54, pitch -26 -> (-557, 265, 720); yaw 143, pitch -22 -> (-326, 265, -138); yaw 6, pitch -19 |
| `RDEMO03.FBC` | 0 | `dcam_c00.anm` | 2.000 | 96 | 6 | static (0, 230, 1303); yaw 180, pitch -2 |
| `RDEMO03.FBC` | 1 | `dcam_c01.anm` | 2.000 | 96 | 6 | static (-2667, 391, 3409); yaw -173, pitch -8 |
| `RDEMO03.FBC` | 2 | `dcam_c02.anm` | 2.000 | 96 | 6 | static (-3109, 714, -951); yaw 169, pitch -17 |
| `RDEMO03.FBC` | 3 | `dcam_c03.anm` | 2.000 | 96 | 6 | static (3286, 687, 2747); yaw -145, pitch -19 |
| `RDEMO03.FBC` | 4 | `dcam_c04.anm` | 2.000 | 96 | 6 | static (3278, 521, -1664); yaw -156, pitch -14 |
| `RDEMO03.FBC` | 5 | `dcam_m00.anm` | 4.000 | 192 | 610 | (-316, 200, 1829); yaw 39, pitch -12 -> (314, 573, 2458); yaw -126, pitch -46 -> (-544, 573, 2226); yaw 89, pitch -37 |
| `RDEMO03.FBC` | 6 | `dcam_m01.anm` | 3.000 | 144 | 451 | (-34, 206, 1761); yaw 3, pitch -19 -> (445, 381, 2167); yaw -84, pitch -35 -> (6, 500, 2633); yaw -178, pitch -45 |
| `RDEMO03.FBC` | 7 | `dcam_m02.anm` | 2.000 | 96 | 6 | static (419, 270, 2097); yaw -73, pitch -28 |
| `RDEMO04.FBC` | 0 | `dcam_c00.anm` | 2.000 | 96 | 6 | static (35, 230, 410); yaw 180, pitch -2 |
| `RDEMO04.FBC` | 1 | `dcam_c01.anm` | 2.000 | 96 | 6 | static (-820, 391, -2111); yaw 138, pitch -7 |
| `RDEMO04.FBC` | 2 | `dcam_c02.anm` | 2.000 | 96 | 6 | static (-873, 714, -678); yaw -142, pitch -14 |
| `RDEMO04.FBC` | 3 | `dcam_c03.anm` | 2.000 | 96 | 6 | static (2974, 542, 2894); yaw -132, pitch -13 |
| `RDEMO04.FBC` | 4 | `dcam_c04.anm` | 2.000 | 96 | 6 | static (3200, 1326, 635); yaw 180, pitch -36 |
| `RDEMO04.FBC` | 5 | `dcam_m00.anm` | 4.000 | 192 | 609 | (-323, 270, -238); yaw 34, pitch -22 -> (306, 270, 391); yaw -112, pitch -31 -> (-551, 270, 159); yaw 76, pitch -15 |
| `RDEMO04.FBC` | 6 | `dcam_m01.anm` | 2.000 | 96 | 6 | static (402, 270, 75); yaw -73, pitch -28 |
| `RDEMO04.FBC` | 7 | `dcam_m02.anm` | 2.000 | 96 | 301 | (371, 265, 332); yaw -110, pitch -27 -> (228, 265, 532); yaw -145, pitch -24 -> (23, 265, 625); yaw -176, pitch -21 |
| `RDEMO05.FBC` | 0 | `dcam_c00.anm` | 2.000 | 96 | 6 | static (1893, 632, 1466); yaw 163, pitch -17 |
| `RDEMO05.FBC` | 1 | `dcam_c01.anm` | 2.000 | 96 | 6 | static (-669, 854, 1546); yaw 141, pitch -16 |
| `RDEMO05.FBC` | 2 | `dcam_c02.anm` | 2.000 | 96 | 6 | static (-3177, 552, -256); yaw 180, pitch -12 |
| `RDEMO05.FBC` | 3 | `dcam_c03.anm` | 2.000 | 96 | 6 | static (1554, 1245, 2868); yaw -145, pitch -36 |
| `RDEMO05.FBC` | 4 | `dcam_c04.anm` | 2.000 | 96 | 6 | static (-394, 437, 1295); yaw -179, pitch -8 |
| `RDEMO05.FBC` | 5 | `dcam_m00.anm` | 4.000 | 192 | 601 | (-1567, 401, 2749); yaw -96, pitch -40 -> (-1856, 401, 3052); yaw -158, pitch -44 -> (-2468, 401, 2617); yaw 80, pitch -37 |
| `RDEMO05.FBC` | 6 | `dcam_m01.anm` | 2.000 | 96 | 6 | static (-1557, 270, 2577); yaw -73, pitch -28 |
| `RDEMO05.FBC` | 7 | `dcam_m02.anm` | 3.333 | 160 | 501 | (-2334, 270, 2217); yaw 34, pitch -22 -> (-1645, 270, 2658); yaw -80, pitch -29 -> (-2398, 270, 2967); yaw 119, pitch -19 |
| `RDEMO06.FBC` | 0 | `dcam_c00.anm` | 4.000 | 192 | 11 | static (1054, 330, 1181); yaw 171, pitch -4 |
| `RDEMO06.FBC` | 1 | `dcam_c01.anm` | 4.000 | 192 | 11 | static (-2267, 1437, 3347); yaw 162, pitch -23 |
| `RDEMO06.FBC` | 2 | `dcam_c02.anm` | 4.000 | 192 | 6 | static (-2709, 714, 4114); yaw 128, pitch -15 |
| `RDEMO06.FBC` | 3 | `dcam_c03.anm` | 4.000 | 192 | 6 | static (1322, 687, 3627); yaw 138, pitch -10 |
| `RDEMO06.FBC` | 4 | `dcam_c04.anm` | 4.000 | 192 | 11 | static (-2163, 1170, -1159); yaw 156, pitch -24 |
| `RDEMO06.FBC` | 5 | `dcam_m00.anm` | 4.000 | 192 | 609 | (-614, 270, -124); yaw 34, pitch -22 -> (16, 270, 505); yaw -112, pitch -31 -> (-842, 270, 273); yaw 76, pitch -15 |
| `RDEMO06.FBC` | 6 | `dcam_m01.anm` | 4.000 | 192 | 601 | (-376, 158, 733); yaw 168, pitch -15 -> (-219, 547, -87); yaw -10, pitch -48 -> (-376, 158, 733); yaw 168, pitch -10 |
| `RDEMO06.FBC` | 7 | `dcam_m02.anm` | 4.000 | 192 | 601 | (72, 265, 90); yaw -54, pitch -26 -> (-557, 265, 720); yaw 143, pitch -22 -> (-326, 265, -138); yaw 6, pitch -19 |

Demo 1 uses two random ones of indexes 0..3 for 90 frames each (the static files are 48, 96 or 192 frames
long; when one is shorter than 90 frames it simply holds), then index 4 for 90 frames, then index 5 to its
end. Index 5 (`dcam_m00`) orbits at a fixed height (stage 0: y = 573) while turning through more than a full
circle of yaw, presumably around the players' start point [M].

### 4.4 Boss demo cameras (`BRDEMO0n.FBC`)

Indexes 0..3 = boss entry, 4..7 = boss defeated. The boss room is centered on the origin and the demo model
stands at the origin.

| Container | Index | File | Seconds | Frames | Keys | Position (x, y, z); yaw, pitch: start -> middle -> end |
|---|---|---|---|---|---|---|
| `BRDEMO00.FBC` | 0 | `dcam_b00_00.anm` | 2.667 | 128 | 25 | (0, 610, 1987); yaw 180, pitch -13 -> (0, 207, 996); yaw 180, pitch 23 -> (0, 207, 996); yaw 180, pitch 23 |
| `BRDEMO00.FBC` | 1 | `dcam_b00_01.anm` | 4.000 | 192 | 11 | (-851, 172, 1217); yaw 142, pitch 6 -> (-851, 172, 1217); yaw 142, pitch 7 -> (-851, 172, 1217); yaw 142, pitch 7 |
| `BRDEMO00.FBC` | 2 | `dcam_b00_02.anm` | 1.667 | 80 | 6 | static (523, 1600, 1590); yaw -160, pitch -39 |
| `BRDEMO00.FBC` | 3 | `dcam_b00_03.anm` | 0.667 | 32 | 6 | static (523, 1600, 1590); yaw -160, pitch -39 |
| `BRDEMO00.FBC` | 4 | `dcam_b00_04.anm` | 1.000 | 48 | 6 | (-1364, 556, 804); yaw 121, pitch -14 -> (-1364, 556, 804); yaw 121, pitch -12 -> (-1364, 556, 804); yaw 121, pitch -10 |
| `BRDEMO00.FBC` | 5 | `dcam_b00_05.anm` | 1.000 | 48 | 6 | static (358, 446, 1743); yaw -169, pitch -3 |
| `BRDEMO00.FBC` | 6 | `dcam_b00_06.anm` | 1.000 | 48 | 29 | (-1150, 172, 622); yaw 113, pitch 11 -> (-1150, 172, 622); yaw 113, pitch 3 -> (-1150, 172, 622); yaw 113, pitch 3 |
| `BRDEMO00.FBC` | 7 | `dcam_b00_07.anm` | 1.000 | 48 | 6 | static (415, 1266, 1145); yaw -156, pitch -45 |
| `BRDEMO01.FBC` | 0 | `dcam_b01_00.anm` | 2.000 | 96 | 6 | (1139, 578, 2019); yaw -149, pitch -12 -> (924, 539, 1477); yaw -145, pitch -15 -> (708, 501, 936); yaw -139, pitch -20 |
| `BRDEMO01.FBC` | 1 | `dcam_b01_01.anm` | 2.833 | 136 | 6 | (0, 515, 1360); yaw 180, pitch -16 -> (0, 577, 1433); yaw 180, pitch -17 -> (0, 638, 1506); yaw 180, pitch -18 |
| `BRDEMO01.FBC` | 2 | `dcam_b01_02.anm` | 1.500 | 72 | 6 | (1138, 351, 77); yaw -90, pitch -7 -> (1040, 351, 446); yaw -108, pitch -7 -> (942, 351, 816); yaw -126, pitch -7 |
| `BRDEMO01.FBC` | 3 | `dcam_b01_03.anm` | 1.333 | 64 | 6 | static (0, 421, 757); yaw 180, pitch -37 |
| `BRDEMO01.FBC` | 4 | `dcam_b01_04.anm` | 1.500 | 72 | 6 | (893, 710, 1082); yaw -140, pitch -20 -> (730, 710, 1080); yaw -146, pitch -21 -> (566, 710, 1078); yaw -152, pitch -23 |
| `BRDEMO01.FBC` | 5 | `dcam_b01_05.anm` | 1.167 | 56 | 6 | static (-551, 74, 872); yaw 144, pitch 12 |
| `BRDEMO01.FBC` | 6 | `dcam_b01_06.anm` | 0.667 | 32 | 6 | (-1334, 710, 446); yaw 109, pitch -20 -> (-1334, 710, 446); yaw 109, pitch -20 -> (-1334, 710, 446); yaw 109, pitch -20 |
| `BRDEMO01.FBC` | 7 | `dcam_b01_07.anm` | 2.000 | 96 | 11 | static (369, 823, 1032); yaw -161, pitch -33 |
| `BRDEMO02.FBC` | 0 | `dcam_b02_00.anm` | 1.267 | 61 | 6 | static (0, 1003, 2199); yaw 179, pitch -22 |
| `BRDEMO02.FBC` | 1 | `dcam_b02_01.anm` | 2.067 | 99 | 29 | (0, 638, 1506); yaw 180, pitch 16 -> (0, 638, 1506); yaw 180, pitch -18 -> (0, 638, 1506); yaw 180, pitch -18 |
| `BRDEMO02.FBC` | 2 | `dcam_b02_02.anm` | 2.667 | 128 | 11 | (0, 638, 1506); yaw 180, pitch -18 -> (0, 638, 1506); yaw 180, pitch -18 -> (0, 479, 689); yaw 180, pitch -15 |
| `BRDEMO02.FBC` | 3 | `dcam_b02_03.anm` | 1.500 | 72 | 6 | static (0, 479, 689); yaw 180, pitch -15 |
| `BRDEMO02.FBC` | 4 | `dcam_b02_04.anm` | 2.000 | 96 | 11 | static (-447, 658, 934); yaw 149, pitch -30 |
| `BRDEMO02.FBC` | 5 | `dcam_b02_05.anm` | 0.333 | 16 | 6 | static (0, 425, 1312); yaw 180, pitch -14 |
| `BRDEMO02.FBC` | 6 | `dcam_b02_06.anm` | 0.333 | 16 | 6 | static (0, 425, 1312); yaw 180, pitch -14 |
| `BRDEMO02.FBC` | 7 | `dcam_b02_07.anm` | 0.333 | 16 | 6 | static (0, 425, 1312); yaw 180, pitch -14 |
| `BRDEMO03.FBC` | 0 | `dcam_b03_00.anm` | 1.333 | 64 | 6 | static (-1, 609, 1496); yaw 180, pitch -20 |
| `BRDEMO03.FBC` | 1 | `dcam_b03_01.anm` | 1.333 | 64 | 6 | static (-1, 609, 1496); yaw 180, pitch -20 |
| `BRDEMO03.FBC` | 2 | `dcam_b03_02.anm` | 2.000 | 96 | 6 | (-1, 609, 1496); yaw 180, pitch -20 -> (-1, 911, 1818); yaw 180, pitch -23 -> (-1, 1212, 2139); yaw 180, pitch -25 |
| `BRDEMO03.FBC` | 3 | `dcam_b03_03.anm` | 4.000 | 192 | 601 | (-1896, 970, 463); yaw 108, pitch -21 -> (-285, 1183, 1957); yaw 172, pitch -25 -> (1676, 1441, 978); yaw -124, pitch -31 |
| `BRDEMO03.FBC` | 4 | `dcam_b03_04.anm` | 2.667 | 128 | 6 | static (-1469, 800, 1812); yaw 141, pitch -15 |
| `BRDEMO03.FBC` | 5 | `dcam_b03_05.anm` | 0.667 | 32 | 2 | static (-1469, 800, 1812); yaw 141, pitch -15 |
| `BRDEMO03.FBC` | 6 | `dcam_b03_06.anm` | 0.667 | 32 | 2 | static (-1469, 800, 1812); yaw 141, pitch -15 |
| `BRDEMO03.FBC` | 7 | `dcam_b03_07.anm` | 0.667 | 32 | 2 | static (-1469, 800, 1812); yaw 141, pitch -15 |
| `BRDEMO04.FBC` | 0 | `dcam_b04_00.anm` | 0.667 | 32 | 6 | static (0, 700, 800); yaw 180, pitch -38 |
| `BRDEMO04.FBC` | 1 | `dcam_b04_01.anm` | 2.667 | 128 | 6 | (350, 475, -750); yaw -57, pitch -36 -> (350, 475, -750); yaw -57, pitch -25 -> (350, 475, -750); yaw -57, pitch -13 |
| `BRDEMO04.FBC` | 2 | `dcam_b04_02.anm` | 4.000 | 192 | 6 | static (0, 232, 100); yaw -139, pitch 2 |
| `BRDEMO04.FBC` | 3 | `dcam_b04_03.anm` | 3.333 | 160 | 15 | (0, 702, 350); yaw -153, pitch -34 -> (0, 702, 350); yaw -153, pitch -52 -> (0, 702, 350); yaw -153, pitch -53 |
| `BRDEMO04.FBC` | 4 | `dcam_b04_04.anm` | 2.333 | 112 | 6 | static (300, 100, -400); yaw -76, pitch 14 |
| `BRDEMO04.FBC` | 5 | `dcam_b04_05.anm` | 1.667 | 80 | 15 | (-400, 300, 400); yaw 180, pitch 0 -> (-400, 300, 400); yaw 180, pitch -1 -> (-400, 300, 400); yaw 180, pitch -14 |
| `BRDEMO04.FBC` | 6 | `dcam_b04_06.anm` | 0.667 | 32 | 6 | (0, 400, 0); yaw -127, pitch -32 -> (0, 400, 0); yaw -127, pitch -36 -> (0, 400, 0); yaw -127, pitch -39 |
| `BRDEMO04.FBC` | 7 | `dcam_b04_07.anm` | 2.000 | 96 | 6 | static (210, 900, 110); yaw -135, pitch -57 |
| `BRDEMO05.FBC` | 0 | `dcam_b05_00.anm` | 2.667 | 128 | 43 | (0, 500, 1300); yaw 180, pitch 0 -> (0, 500, 1300); yaw 180, pitch 0 -> (0, 500, 1300); yaw 180, pitch -17 |
| `BRDEMO05.FBC` | 1 | `dcam_b05_01.anm` | 2.667 | 128 | 29 | (693, 598, 945); yaw -128, pitch -16 -> (693, 598, 945); yaw -128, pitch -19 -> (693, 598, 945); yaw -128, pitch -22 |
| `BRDEMO05.FBC` | 2 | `dcam_b05_02.anm` | 2.667 | 128 | 6 | static (-600, 500, 1000); yaw 135, pitch -13 |
| `BRDEMO05.FBC` | 3 | `dcam_b05_03.anm` | 0.067 | 3 | 7 | static (-600, 500, 1000); yaw 135, pitch -13 |
| `BRDEMO05.FBC` | 4 | `dcam_b05_04.anm` | 1.333 | 64 | 6 | static (1200, 500, 900); yaw -120, pitch -8 |
| `BRDEMO05.FBC` | 5 | `dcam_b05_05.anm` | 1.333 | 64 | 6 | static (1200, 500, 900); yaw -120, pitch -8 |
| `BRDEMO05.FBC` | 6 | `dcam_b05_06.anm` | 1.333 | 64 | 6 | static (1200, 500, 900); yaw -120, pitch -8 |
| `BRDEMO05.FBC` | 7 | `dcam_b05_07.anm` | 1.333 | 64 | 6 | static (1200, 500, 900); yaw -120, pitch -8 |
| `BRDEMO06.FBC` | 0 | `dcam_b06_00.anm` | 2.667 | 128 | 6 | static (0, 400, 1500); yaw 180, pitch -5 |
| `BRDEMO06.FBC` | 1 | `dcam_b06_01.anm` | 2.667 | 128 | 6 | static (1000, 400, 1300); yaw -148, pitch -4 |
| `BRDEMO06.FBC` | 2 | `dcam_b06_02.anm` | 2.667 | 128 | 24 | (700, 500, 1600); yaw -158, pitch 2 -> (700, 500, 1600); yaw -158, pitch 13 -> (700, 500, 1600); yaw -157, pitch -12 |
| `BRDEMO06.FBC` | 3 | `dcam_b06_03.anm` | 2.667 | 128 | 6 | static (400, 400, 1600); yaw -165, pitch -1 |
| `BRDEMO06.FBC` | 4 | `dcam_b06_04.anm` | 1.333 | 64 | 6 | static (300, 400, 1300); yaw -169, pitch -5 |
| `BRDEMO06.FBC` | 5 | `dcam_b06_05.anm` | 1.333 | 64 | 6 | static (0, 1300, 1200); yaw 180, pitch -35 |
| `BRDEMO06.FBC` | 6 | `dcam_b06_06.anm` | 0.033 | 2 | 6 | static (0, 400, 1500); yaw 180, pitch -5 |
| `BRDEMO06.FBC` | 7 | `dcam_b06_07.anm` | 0.033 | 2 | 6 | static (0, 400, 1500); yaw 180, pitch -5 |

### 4.5 Boss demo models

| Stage | Entry model (`DEnm` 0) | Animation | Defeated model (`DEnm` 1) | Animation |
|---|---|---|---|---|
| 0 | `B00DEnm00`: 1 bone, delta morph (11488 bytes), UV animation | 444 fr | `B00DEnm01`: 1 bone, delta morph | 444 fr |
| 1 | `B01DEnm00`: 1 bone, delta morph, UV animation | 736 fr | `B01DEnm01`: 1 bone, delta morph | 240 fr |
| 2 | `B02DEnm00`: 38 nodes (ids 201..236, 100, 200), UV animation | 360 fr | `B02DEnm01`: 36 bones, 2 atomics | 240 fr |
| 3 | `B03DEnm00`: 1 bone, delta morph | 320 fr | `B03DEnm01`: 63 bones | 100 fr |
| 4 | `B04DEnm00`: 47 bones, 8 atomics | 520 fr | `B04DEnm01`: 40 bones, 8 atomics | 520 fr |
| 5 | `B05DEnm00`: 49 bones, 6 atomics, UV animation | 384 fr | `B05DEnm01`: 43 bones, 2 atomics | 384 fr |
| 6 | `B06DEnm00`: 1 bone, delta morph, UV animation | 512 fr | `B06DEnm01`: 1 bone (root frame at z = -350), delta morph | 192 fr |

The root node never translates in any of them: every boss performs in place at the origin and all the motion
is bones or morph targets. The lengths match the entry demos (4.1) for stages 0, 2, 4, 5, 6.

### 4.6 Extra script records per stage [H]

Times are script frames from the go. "Burst" = `0x2A0EA0`: `VFXND_ScatterSprite` (texture `*0x3DFE6C`, 0x40
sprites, color (128, 0, 0, 255)) at the model's node 1, dissolve overlay alpha 220 -> 0 over 20 frames,
camera shake 0.75 for 20 frames, vibration 10 frames (0x20 / 0x40), sound 0x2C (`SE015`, volume 0x1FFF,
pitch 0xC4). "Big burst" = `0x142990` scatter burst (texture index 3, 0x40 sprites, gray (96, 96, 96, 160))
with sound 0x2C at pitch 0x18C.

| Stage | Demo | Script | Records besides the common ones |
|---|---|---|---|
| 0 | 2 | `0x3CA720` | t 158 (0x2A1C70): overlay alpha 220 -> 0 over 100 frames, sound 0x32 (`SE021`, 0x1000, pitch 0x8F8), camera shake 0.5 for 120 frames, vibration 120 frames (0x40); every frame (0x2A1E10): shadow, size 512, under node 0x1A |
| 0 | 3 | `0x3CAB20` | t 120 (0x2A1AC0): big burst at node 0x1A, shake 0.7 for 180 frames, vibration 180 frames (0x60); t 140, 160, .. 480 (18 times): burst; tail 0x2A1200 |
| 1 | 2 | `0x3CAF20` | none |
| 1 | 3 | `0x3CB320` | t 0 (0x2A1E40): sound 0x24 (`SE006`, 0x1FFF, pitch 0x80); bursts at t 0, 20, 40, 40, 60, .. 400 (22 times); tail 0x2A1200 |
| 2 | 2 | `0x3CB720` | at set-up (0x2A22F0): trail + discharge effect pairs on the nodes with ids 100 and 200 (kinds 8 and 9, texture `*0x3DFE78` / `*0x3DFE80`, color (96, 255, 192, 255)); t 88 (0x2A2060): blood burst size 1.5 and big burst at node 0, overlay 220 -> 0 over 120 frames, shake 0.7 for 120 frames, vibration 120 frames (0x60); t 230 (0x2A1E80): the four effects told to finish; every frame (0x2A24E0): shadow 512 under node 1 |
| 2 | 3 | `0x3CBB20` | t 70 (0x2A1EB0): big burst at node 0, shake 0.5 and vibration (0x40) for 120 frames; shadow 512 under node 1; tail 0x2A1160 |
| 3 | 2 | `0x3CBF20` | t 212 (0x2A2580): screen fade to black over 10 frames; t 222 (0x2A2510): fade in from black over 10 frames (a blink over the cut from camera 2 to camera 3, which falls at frame 224 [M]) |
| 3 | 3 | `0x3CC320` | none; tail 0x2A1160 |
| 4 | 2 | `0x3CC720` | t 90 and t 420 (0x2A28A0): blood burst size 1.6 at node 1, sounds 0x29 (`SE011`, 0x1FFF, pitch 0x63C) and 0x31 (`SE020`, 0x1000, pitch 0x800), 1-frame overlay flash; t 255 (0x2A2700): overlay alpha 210 -> 0 over 100 frames, sound 0x32 (pitch 0x8F8), shake 0.5 and vibration (0x40) for 120 frames |
| 4 | 3 | `0x3CCB20` | t 90 (0x2A26C0): sound 0x32 (`SE021`, 0x1FFF, pitch 0x200); t 110, 130, .. 390 (15 times): burst; t 480: 0x2A28A0 as above and 0x2A25C0: **time scale 0.5** (slow motion to the end) with a ring burst (`VfxRingBurst`, color (255, 128, 128, 160)) at node 1, y = 10; tail 0x2A1200 |
| 5 | 2 | `0x3CCF20` | at set-up (0x2A2BA0): three `VfxSlaver` strands (random length 8..16, width 8..24 [M for which argument is which], color (64, 255, 32, 255)); from t 150 every frame (0x2A2B20): their ends follow node 0x2F at the offsets (20, 0, 10), (10, 0, 0), (20, 0, -10) [M for reading the offset table `0x39CE20`]; at the end (0x2A2B00) they are told to finish; t 87 (0x2A2990): camera shake 2.0 for 30 frames, `hdAsPadVibrate(30, 1.0, 0x7F)`, sound 0x1F (`SE001`, 0x1FFF, pitch 0x400), big burst at node 0 (0x20 sprites, alpha 128) |
| 5 | 3 | `0x3CD320` | none; tail 0x2A1160 |
| 6 | 2 | `0x3CD720` | none |
| 6 | 3 | `0x3CDB20` | none; tail 0x2A1160 |

## 5. The ending and what follows

### 5.1 Ending scenes: script record `0x3CDF20` {start 0x2A3290, run 0x2A3080, end 0x2A2DA0} [H]

- Start: music on slot 0: track 0xF (`BGM12.wav`) for scene 1, 0x12 (`BGM15.wav`) for scene 2, volume
  fade-in 15 frames. Camera = default camera, animation 0 at time 0. All models shown, their animations
  running from time 0. Two shadow anchors: node 1 of the second-to-last model (player 1) and node 2 of the
  last model (player 2); a shadow task is created. Scene 2 only: state starts at 0x8002 (single camera),
  view window 0.9, hold timer 120. Scene 1: hold timer 60.
- Run: scene 1: when camera 0 (192 frames) ends, camera 1 (384 frames) starts; when the last camera ends,
  the hold timer runs, then state 0xFFFE. Each frame: camera, world UV animation, all models, two shadows of
  size 130.
- End, scene 1: music fade-out 60 frames, **screen fade to black 60 frames**, bars kept. End, scene 2: music
  fade-out 180 frames, **screen fade to white (255, 255, 255) over 180 frames**, bars faded out over 180
  frames. Both: wait for fade, bars and music; shadow task ended; view window back to 0.5.
- Input: none (not skippable). Letterbox bars are on during both scenes (3.3).

Content from the data [H numbers, M wording]:

- Scene 1 (`EDEMOS1`): a room, world box x -567..567, y -9..545, z -1820..1020, textures `map07_1`,
  `map07_2` and the prisoners' skins. Seven prisoner models (25 bones, 480-frame animations) stand around
  z = -1100..-1290, x = -153..203. A door model (3 nodes, 368 frames): its two leaves slide from x = 0 to
  x = +300 and -300 and the frame rises 5 units. Player 1 (38 nodes, 288 frames) has its hip track going
  from (-43, 99, 688) to (-67, 95, -375); player 2 (42 nodes, 288 frames) has a track from (-85, 94, -700)
  to (-83, 92, 636). Camera 0 (192 frames) pans from (-18, 231, 205) yaw 0 around to (260, 231, 492) yaw
  -149; camera 1 (384 frames) dollies from z = 592 to z = -642 at height 193 looking toward -z during its
  first 2 s and then holds: the players meeting the freed crew [M].
- Scene 2 (`EDEMOS2`): world box x -2300..2300, y -304..3110, z -2296..203 with textures `map05B_A`, `all`,
  `CloudMap`, `map07_3` and a UV animation (moving clouds [M]). The two players (384-frame animations, hips
  near (64, 100, -9) and (3..35, 95, 16..2), about 50 units apart) and one camera (1201 keys, 384 frames)
  that drifts from (78, 196, 80) yaw -150 to (1, 196, 366) yaw 180, pitch -13 to -3, at the wide 84 degree
  view. The picture `ending_bg_01` of the staff roll (two figures embracing at a window to space) is the
  same moment [M].

### 5.2 After the scenes [H for the calls]

1. `hdAsCtlProc` returns result 2. `hdAsMainProc` (0x1436C0) state 4: loads `StfRoll\StfRoll.txd`
   (resource mask `0x200000`), starts the staff roll task (`0x29F030`: UI state task with the state table
   `0x39CC60` = {0x29F200 set-up, 0x29F100 run, 0x29F0C0, 0x29F070 clean-up}), waits for it, frees the
   textures.
2. State 5: loads `UI\UI.txd`, shows the loading mark, runs `0x2A3560(0x20000000)`: the memory card save
   dialogs (state table `0x39CF30`, 12+ states, message ids from the table `0x3CE330`). Not decoded here.
3. State 1: title (`Title\TitleDat.fbc`). There is no separate score-entry screen on this path in
   `hdAsMainProc` [H: states 4 -> 5 -> 1].

### 5.3 Staff roll (set-up 0x29F200, run 0x29F100, widget update 0x29E8F0) [M: read once, widget internals not followed]

`STFROLL.TXD` holds three textures: `UI_001A` 512 x 512 (the game's font and UI sheet), `ending_bg_01`
512 x 256 and `ending_bg_02` 256 x 256 (sepia pixel-art pictures). The text is not a picture: 135 line
strings (82 non-empty) from the pointer table `0x39C6E0` (ends at `0x39C8FC`; first line
`-DEDICATED TO THE PLAYER AND DEVELOPER OF THE ORIGINAL GAME-`, last line `^SEGA/3D-AGES 2004`), drawn with
the UI font by a set of line widgets.

The run function waits 120 frames, then creates UI widget type 0xF (`0x1A4140(0xF, 0, 0)`, task 0x29E840)
and waits until it closes. The widget's timeline (its own frame counter):

| Counter | What |
|---|---|
| 0 | UI fade color white, fade in over 120 frames (the picture comes out of the white of ending scene 2) |
| 240 | the line widgets are placed at x = 20, y = 200 + 24 * line, z = 4 |
| 360 | the first lines get their strings |
| 720 | a 180-frame fade of the picture layer, music request 0x10 (`BGM13.wav`), **scrolling starts** |
| 2700 | second picture: the first is switched off, the other moves 256 pixels in x over 5120 frames and fades over 9240 frames |
| 9960, 10800 | end states; at 10800: fade to black over 120 frames, then the widget closes |

Scrolling: every frame each line's y goes down by 0.342857 pixels (24 pixels = one line every 70 frames);
5 times that (1.714286) while flag bit 1 of `gp-0x7210` is set and 0 while bit 0 is set (fast forward and
pause; what sets the bits was not followed). A line that reaches y <= 40 takes the next string and jumps
down by 384 pixels (16 lines). After the last string, scrolling stops when that line reaches y = 224.
Input: Start (pad bit 8, either pad) between counter 720 and 10800 jumps to the fade-out.

## 6. Minimum plan for a port

Needed (in this order of value):

1. **Loader**: reuse the `.FBC` walker; slot rules of 1.3. Camera = 2.1 / 2.2: read frame 0 of the `.dff`
   and the keys of the `.anm`; camera matrix = key matrix x frame 0; view = (pos, at, up); fixed field of
   view (view window 0.5, 4:3). Advance every animation by 1/48 s per frame and hold at the end.
2. **Boss entry and boss defeated** (they are part of the fight's flow and cannot be skipped in the
   original): letterbox bars; cameras 0..3 or 4..7 in order with hard cuts; the demo model at the origin
   with its skeleton animation (stages 2..5 mostly) or delta-morph animation (stages 0, 1, 3 entry, 6:
   needs the delta-morph reader `rwchar.read_dma` and a morph-target player; without it the model stands
   still, which is acceptable for a first version); `JGL07.wav` during the entry; at the end of the entry
   swap to the real boss (`EW + 0x6C94 = 1`); for "defeated" hold 420 frames after the last camera, sink the
   model 1 unit per frame in stages 0, 1, 4, then go on to the result screen with `JGL03.wav`.
3. **Stage start (demo 1)**: 3 static shots of 90 frames (two random of cameras 0..3, then camera 4), then
   camera 5 for 192 frames, `JGL02.wav`, bars, then hand the camera back. No models needed, only the stage.
4. **Stage approach**: backdrop world, two ship models with their animations, two cameras (696 + 304
   frames, starting at 0.5 s), the two text textures as sprites with the three alpha ramps of 3.4, `BGM11`,
   Start to skip, 10-frame fades.
5. **Stage escape**: same scene type, one camera, hide the stage ship at frame 120, hold 480 frames, Start
   to skip (and then also skip the next approach).
6. **Ending**: the two scenes back to back (two cameras / one camera, view window 0.9 in the second, fade to
   black / to white), then the staff text scroll over `ending_bg_01` / `ending_bg_02` with `BGM13`, then the
   title.

Can be left out without changing the flow: the blur / dissolve overlay (use hard cuts or a plain cross
fade), camera shake and vibration, all the bursts, trails, blood, slaver strands and the exhaust effects,
the per-stage extra records of 4.6 except their sounds, the stage 3 blink, the stage 4 slow motion, blob
shadows, UV animation of the backdrops, the exact staff roll picture moves, fast forward of the staff roll.
A port that is short of time can replace the approach and escape by the two text sprites over black: all
story text is in `terop.txd`.

## 6a. The opening scene behind the title (`OP\OP.FBC`) [H, read after the rest of this document]

Two tasks, `hdAsOpCamProc` 0x1BB570 and `hdAsOpMdlProc` 0x1BB200, with the files `OP_camera.dff/.anm`,
`ship01.rp2` and `op_space.rp2` (a world).

- `hdAsOpCamProc` only sets up a camera work area (distance 1000, angle 90, target from `0x39FD10`) and keeps
  the game camera object alive each frame; it has no timeline of its own.
- `hdAsOpMdlProc` builds two model instances from the container (ship and space) and runs a small state value
  that the title code sets: 1 = attach camera animation 0 at time 0 with its end flag cleared (so it goes
  round instead of holding), show both models, add the two engine exhaust effects to the ship (`0x29FE40`, the
  same as in the stage approach), then state 2; 2 = every frame step both models and the camera by
  `0.5 * dt` (1/48 s of animation per frame); 3 = hide both models and detach the camera, then state 4 (idle).
- The ship's animation is set to mode `0x10` ("once", blend 0.02) by `0x14C8F0`: it plays once and holds.

So the attract picture is: space, the ship flying its one animation, the opening camera going round, with the
title logo and menu drawn over it by the title's own UI code (not read here).

## 7. Not determined

- Whether model animations loop or hold when shorter than their scene (ending scene 1: players 288 frames in
  a 576-frame scene; boss 1 defeated 240 frames in 676), and what the 0.02 / 0x10 arguments of `0x14C8F0`
  mean.
- The delta-morph animations' content (which targets, when); only their presence and sizes were read.
- The exact picture of the blur overlay (`hdMBlurProc` was read only far enough to see that it draws the
  frame buffer back with a color), and the vibration pulse pattern of the escape.
- `VFXND_Boss06Death` (kind 0x1C) and `VFXND_Explode` (kind 0x18) themselves; only their parameters.
- Which player animation numbers 0x28 / 0x29 show during demo 1.
- The actors' paths in the ending scenes beyond the root tracks listed; which node is which bone.
- The staff roll widget's internals (layer order, the two pictures' rectangles, who sets the fast / pause
  bits), and the save dialogs after it.
- The title's own UI over the opening scene (logo and menu timing); the scene itself is in 6a.
- Sound for the escape demo: no music call was found; the explosion effect may play its own sound.

## 7a. Settled by running the original (2026-12-21, see compare_original.md)

- The escape's sound: the Explode effect plays 0x45 (`SE040`) through `SePlayEx` with volume 0xAFF and pitch
  0x800 at script frame 120; there is no music (the result's jingle is faded out when the result is left).
- The blur overlay of the escape is a smear of the picture, not a white screen; the fire stands until about
  frame 400 and is gone by 470.
- Letterbox bars measure 68 of 480 picture lines (64 of 448), in the scenes and in the boss demos.
- The two ending scenes take no input: Start, Circle and Cross changed nothing. After scene 2's fade to white
  the screen stays white for about 330 frames before the staff roll's own 120.
- Staff roll: the text shows only inside the pictures' band (lines 64 to 384); the dedication is typed out from
  counter 366 or so, a letter every 3 frames; the first picture is drawn 640 x 320; the second (a star field)
  comes up slowly from counter 2700; Circle, Cross, Triangle, Square and R1 do not change the speed; Start
  ends it after a 120-frame fade; after it the memory card question, then the title (music track 0x11,
  `BGM14.wav`). No score or ranking screen follows.
- Music requests seen: 0xE with the approach (faded out when it ends or is skipped), the stage's track loaded at
  the start demo and faded in when the intro flag ends, 0x13 / 0x15 / 0x14 on slot 1 as described above, 0xF and
  0x12 in the ending, 0x10 at the staff roll's counter 720, 0x11 at the title.
- Boss defeated, tail 0x2A1160 (logged for stage 6): `SePlayEx(0x23, 0x1FFF, 0x200)` with the rays and, 30 frames
  later, 0x29 and 0x2B at pitch 0x400; tail 0x2A1200 (stage 0): 0x3F stopped 419 frames in (192 of shots + 0x717 / 8).
- Time over: `VFXND_TimeBomb` gives eight `SePlayEx(0x2C, 0x1FFF, pitch 0x400..0x7FF)` in about 60 frames while
  the screen goes white; the stage then starts again from its approach scene.

## 8. Symbols

```
0015bbc0	hdAsRDemoStart	(n) 1 stage start, 2 boss entry, 3 boss defeated; waits for state 1
0015bd00	hdAsRDemoGo	state 1 -> 0x8000, game flag 0x100000
0015bb60	hdAsRDemoWaitEnd	wait until game flag 0x100000 is clear
0015baf0	hdAsRDemoKill	set work bit 31, wait for the task to end
0015bd50	hdAsRDemoProc	in-stage demo task
0015c0f0	hdAsSinglePlayRDemo	(resource id, skippable) run a between-stage demo; returns skipped
0015c250	hdAsSinglePlayRDemoProc	between-stage demo task
0015c620	hdAsRDemoLoad	(work, container, tex dict A, tex dict B) cameras, models, text
0015c550	hdAsRDemoFree	(work)
0029f710	RDemoScriptInit	(step, ctx, work, script)
0029f6a0	RDemoScriptStart	call every record's start
0029f5d0	RDemoScriptStep	one frame
0029f550	RDemoScriptEnd	time scale 1.0, call every record's end
0029f340	RDemoSetTimeScale	(scale, ctx)
0029f2c0	RDemoClearFlags	demo number -1, flags off
0029f320	RDemoCbNextState	animation end: state + 1
0029f330	RDemoCbEnd	animation end: state = 0xFFFE
0029fc70	RDemo1Start	stage start demo
0029fa40	RDemo1Run
0029f830	RDemo1End
002a0b80	RDemoSpaceStart	stage approach / escape
002a0920	RDemoSpaceRun
002a0040	RDemoSpaceEnd
0029fe40	RDemoShipExhaust	(model, mode) effects on HAnim ids 10 and 20
002a0390	RDemoTeropTitleIn	raw MIPS, t 60
002a02a0	RDemoTeropTextIn	raw MIPS, t 200
002a0230	RDemoTeropTextOut	raw MIPS, t 840
002a0760	RDemoEscapeExplode	t 120
002a0480	RDemoEscapeRumble	t 240..
002a1200	RDemoBossTailSink	boss demo tail: death effect, sink, 420-frame hold
002a1160	RDemoBossTailFx	boss demo tail: effect kind 0x1C, 420-frame hold
002a0ea0	RDemoBurst	scatter burst + dissolve + shake + sound 0x2C
002a3290	RDemoEndingStart	ending scenes
002a3080	RDemoEndingRun
002a2da0	RDemoEndingEnd
0029f030	hdAsStaffRollStart	UI state task, table 0x39CC60
0029e8f0	StaffRollWidgetUpdate	timeline and scrolling
002a3560	hdAsSaveDialogStart	(flags) UI state task, table 0x39CF30
00148e70	CameraAnimAttach	(camera, set)
00148e60	CameraAnimDetach	(camera)
00148d40	CameraAnimSetTime	(time, camera, 0) on the current entry
00148de0	CameraAnimAdvance	(camera) add one step, update matrix pointer
00148e80	CameraAnimSetCallback	(camera, fn, arg)
00148ce0	CameraAnimSetStep	(step, camera) all entries
00149670	CameraSetViewWindow	(w, camera)
001432b0	LetterboxIn	(frames, rgb, rgb, 0)
001431e0	LetterboxOut	(frames, rgb, rgb, 0)
00143370	FadeIn	(frames, rgb, rgb, 0) alpha 255 -> 0
00143440	FadeOut	(frames, rgb, rgb, 0) alpha 0 -> 255
00143650	BlurRamp	(frames, rgba, rgba, flag) like ScreenFadeStart but stays on
00142fa0	PadVibrate	(frames, step, pad, small, large, flag)
```

Part of the [MiSTer Boomer Shooter Collection](../../../README.md).
This project was developed with the assistance of AI.

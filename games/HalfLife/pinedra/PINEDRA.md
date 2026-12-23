# Half-Life on the Pinedra GPU core

Half-Life, Opposing Force and Blue Shift as programs on Pinedra Collection's core: Xash3D FWGS (the Xash3D_MiSTer
fork's engine tree) with its OpenGL renderer (`ref_gl`, fixed-function OpenGL 1.x) against the Pinedra runtime's
SDL2, instead of the hybrid build's software renderer. Started 2026-12-13.

- `build.sh`: a copy of `~/xash3d-mister/xash3d` into `~/xash3d-pinedra`, configured without `--mister-hybrid` and
  without `--static-linking` (a static build looks for the games' libraries in its own table and found none:
  "can't initialize client"). Output `~/xash3d-pinedra/out/pkg`: `xash3d`, `libxash.so`, `libref_gl.so`,
  `libmenu.so`, `filesystem_stdio.so`.
- `run.sh <valve|gearbox|bshift>`, `sets.txt`, `install_on_ss1.sh`: as the other Pinedra ports. On the SS1 the
  program is in `games/dnk/Xash3D_PND/`, the data is the hybrid set's (`games/dnk/Xash3D`, read-only through
  `XASH3D_RODIR`), this build's settings and saves in `games/dnk/Xash3D_PND/data/<game>` (the games' libraries are
  copied there).

## State (2026-12-14, the SS1)

The menu at 11.4 ms a frame (88 fps); `+map c1a0` at 14-16 ms (about 70 fps), c1a2 at 21-26 ms, at 640x480 with
lightmaps: the hybrid build draws 320x200/240 in software. Opposing Force and Blue Shift are installed, not yet run.

The hybrid build's MiSTer code runs on the library's Pinedra bridge (`--mister-hybrid`, `-DMISTER_PINEDRA`,
`patch_pinedra.py`; the library is `libmh_pnd.so` beside the engine):

- the pad's layout (3 on Pinedra): R3 levels the view, L4 quick save, R4 quick load (`MH_ReadPaddles`), the
  flashlight on d-pad down. Seen with the virtual 8BitDo: fire, L4 "Saved...", R4 loads; R3 is bound, not seen.
- rumble on shots, damage, explosions (seen: the hornet gun's pulses, `MISTER_HYBRID_RUMBLELOG=1`).
- Pinedra Collection's Cheats page (the run script's bit map): God mode, No clipping, Give all. Seen with
  `MISTER_HYBRID_PND_TESTPULSE`: "give all weapons", "god mode on". The page itself needs our patched Pinedra core.

Open: the rest of `QOL.txt`, Opposing Force and Blue Shift runs, a hand test.

This build was developed with the assistance of AI.

## The pointer at the top left of the menus (2026-12-19)

The arrow at the top left of the menus and the console was the MiSTer engine's own pointer (`cl_view.c`,
`V_MiSTerCursor`: the hybrid core has no pointer of the system, so the engine draws one with `FillRGBA` where the
mouse is), at 0,0 on the SS1, which has no mouse. Found by logging every 2D picture the renderer drew (none was it)
and a preloaded library that kept SDL's cursor hidden (no change). `patch_pinedra.py` now draws it only once the
mouse has moved. Checked on the SS1: Half-Life's and Gunman Chronicles' main menus without it (`libxash.so` md5
42102750; the one before kept as `Xash3D_PND/libxash.so.b1219`).

## Speed: the world in batches, the bridge's thread on CPU1 (2026-12-22)

Measured on Gunman Chronicles' heavy maps (`games/GunmanChronicles/PINEDRA.md`, "Speed on the heavy maps"); the
engine is this build's, so Half-Life, Opposing Force and Blue Shift get both:

- `patch_perf.py` (run by `build.sh` after `patch_pinedra.py`): ref_gl drew each world polygon with its own
  `glBegin(GL_POLYGON)`; the plain polygons of a texture chain, of a brush entity and of a lightmap chain now go into
  one indexed `GL_TRIANGLES` draw per texture, with the very triangles the driver makes of a `GL_POLYGON`, in the
  same order: the same picture, a third less work for the driver thread (city3a 18.5 -> 12.5 ms a frame).
  `PND_WORLD_BATCH=0` draws as before; `PND_WORLD_BATCH_AB=S` switches every S seconds (an A/B in one run).
- The hybrid library's bridge thread on CPU1 (`shared/Hybrid_MiSTer/hps/mister_pinedra.c`): it woke every
  millisecond on CPU0, the game's. `MISTER_HYBRID_PND_BRIDGE_CPU=any`, `MISTER_HYBRID_PND_BRIDGE_AB=S`.

Installed: `libref_gl.so` md5 53bacb26, `libmh_pnd.so` fcc9d390 (the ones before kept as `Xash3D_PND/*.b1222`); the
other four files are unchanged (`libxash.so` 42102750, `xash3d` 7e2473e6, `libmenu.so` 0d31af46,
`filesystem_stdio.so` c1aca442). The build's six files are in `games/HalfLife/games/dnk/Xash3D_PND/`. Half-Life's
own `c1a0` with batching on and off: see the Gunman notes (checked after the install).

Dynamic lights marked in the visible set only (2026-12-22, `patch_perf.py`): the world's light marks are read only
while drawing a surface, so the light push comes after `R_MarkLeaves` and skips world nodes the view cannot see; every
drawn surface gets the same marks. Gunman Chronicles rust1: frames over 20 ms 80 -> 65, the game's thread 0.1 ms a
frame less. `PND_DLIGHT_PVS=0` as before, `PND_DLIGHT_PVS_AB=S` switches. Installed `libref_gl.so` 5a2acdaa (53bacb26
kept as `Xash3D_PND/libref_gl.so.b1223`); the other five files unchanged.

Studio models' light colors once per normal (2026-12-23, `patch_perf.py`): with no local light on a model, a strip
vertex's color is its normal's light value as bytes; those bytes are now made once per normal with the same
expression. `PND_STUDIO_FAST=0` as before, `_AB=S` switches, `=check` compares both ways (17.8 million colors in
Gunman Chronicles' city3a, 0 different). city3a: the game's thread 0.1-0.5 ms a frame less. Installed `libref_gl.so`
2b4abacb (5a2acdaa kept as `Xash3D_PND/libref_gl.so.b1223b`).

## The node graph's guards in the game libraries (2026-12-23)

Valve's SDK `nodes.cpp` can hand the monsters' route search a node past the end of the graph (Gunman Chronicles'
rust6a: node 173 of 90, a crash in `CGraph::FindShortestPath`; `games/GunmanChronicles/pinedra/patch_arm.py`). Half-Life,
Opposing Force and Blue Shift use the same code, so their game libraries are rebuilt with the same guards:

- `patch_nodes.py <tree> [tag]`: the guards for any SDK tree (both `if( x )` and `if (x)` spacing). Valid graphs take
  the same path as before; a bad node becomes "no node" / "no path" / "no route", logged once on stderr.
- `build_gamelibs.sh [patched|plain]`: hlsdk-portable as Danik's Xash3D release built it (the same branches and
  flags, Debian bullseye's arm-linux-gnueabihf GCC 10.2.1-6). `plain` gives Danik's files byte for byte, which shows
  the build matches his; `patched` adds the guards.
- The libraries are in `games/HalfLife/games/dnk/Xash3D_PND/gamelibs/<game>/dlls/` (valve `hl_armv7hf.so` 184e6145,
  gearbox `opfor_armv7hf.so` a7e10fc6, bshift `hl_armv7hf.so` and `bshift_armv7hf.so` 6185e02c). `run.sh` copies a
  library from `Xash3D_PND/gamelibs` over the set's when present, compared by content (the guarded build can have the
  same size). `install_on_ss1.sh` does not copy `gamelibs`; put the folder in `Xash3D_PND/` by hand.
- Only this build's `Xash3D_PND` uses them; Danik's hybrid core (`Xash3D/<game>`) is unchanged.

Checked on the SS1: 3 fights each in c2a5, of2a5 and ba_yard4 (game_agent), no crash, no engine error. Installed
2026-12-23; the files before are kept as `.b1223h` beside them in `Xash3D_PND/data/<game>/dlls/` and `run.sh.b1223h`.

Dynamic lights in the visible set, checked in Half-Life, Opposing Force and Blue Shift (2026-12-23): a paused level
with `PND_DLIGHT_PVS_AB` switching, 6 screenshots with it on and 6 with it off in c2a5, c1a1, of2a5, of1a1, ba_yard4
and ba_security1, the flashlight on (not in Opposing Force: its key is night vision, which moves): all 72 pictures
identical within each level.

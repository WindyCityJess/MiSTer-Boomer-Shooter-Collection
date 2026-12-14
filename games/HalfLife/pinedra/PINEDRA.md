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

The menu at 11.4 ms a frame (88 fps); `+map c1a0` (the tram ride) at 14-16 ms (about 70 fps) at 640x480 with
lightmaps: the hybrid build draws 320x200/240 in software. Opposing Force and Blue Shift are installed, not yet
run. Open: the pad (SDL's game controller only: no rumble, L4/R4, OSD lines yet), the checklist of `QOL.txt`.

This build was developed with the assistance of AI.

# Turok core: status (2026-11-29)

Scaffolded with `hybrid/new_core.sh Turok "Turok - Dinosaur Hunter"`. Game source: colbyshores/turok-port (master, da8f3ae).

Verified (PC, cross compiler only):
- All 77 game files and 13 port files compile for ARMv7 hard-float (tttapa gcc 14), `tools/build_game_arm.sh`.

Not done:
- Renderer: the port draws through OpenGL. A software backend for `port/fast3d/gfx_rendering_api.h`
  plus a window manager for `gfx_window_manager_api.h` (frames to `MH_` video) has to be written.
- Audio: upstream's build needs `turoksnd/abi/*.c`, which is not in its repository. Only
  `port/src/audio_lib_stub.c` (silence) can be linked until that source is supplied.
- Nothing is linked or run yet. Input, OSD (`CONF_STR`), cheats, launch script `GAME:` lines, logos: template TODOs.
- FPGA core (`core/build_core.sh`) needs Quartus; not built here.
- The game's fork as submodule `turok/` on branch `mister`.

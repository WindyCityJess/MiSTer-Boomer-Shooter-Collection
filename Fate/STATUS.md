# Fate on the MiSTer: status

The port of the 1996 demo onto jfbuild for the jfSW hybrid core (set `jfSW_FATE`), after
`PORT_PLAN.md`. Sources in `build-tools/src/`, built by `build-tools/q_fate.sh` (ARM) and
`q_fate.sh host` (x86, SDL2 dummy drivers, `FATE_CAPTURE_FRAME=n FATE_CAPTURE_PATH=f.ppm`
`FATE_CAPTURE_EXIT=1` for a frame to a file).

## 2026-12-01: milestone 1, the scaffold renders

- `fate.c`: the program after the demo's main and game loop (120 Hz timer, 60 Hz frames, the
  40 Hz input records consumed one by one, the view interpolated between steps), the level
  load (START by default, or the map name on the command line), the frame capture.
- `fplayer.c`: `collect_input` and `update_player_motion` translated from Fate-RE's
  `collect_input.asm` and `player_motion.asm` (the key table of `key_binding_defaults.asm`;
  clipmove 128/3000/5000, pushmove 128/1024, getzrange 127, the eye target floor-9216 or the
  room's midpoint, jump and crouch, the knock-back, crushers, switches (wall lotag 7, tiles
  0x5a/0x5b), tagged walls (lotag 2) and sprites (lotag 4), the weapon keys). Fate-RE's
  `near_sprite`/`near_wall` are the engine's neartag wall and sprite the other way round, and
  its `floor_z`/`ceiling_hit` are getzrange's ceilhit and florz: the names in the port follow
  the engine.
- `mister_port.c`: the hybrid glue (the Witchaven port's), no-ops on the host.
- `patch_hostbuild.py`: guards in the MiSTer-branch sdlayer2.c so it builds for the PC.
- The host build renders START.MAP: the prison cell with its door and torches.

Not yet: everything else (sprite sequences, actors, weapons, panels, menus, sound, music).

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

## 2026-12-02: the game runs on the SS1

The set `jfSW_FATE` is on the SS1 (`/media/fat/games/dnk/jfSW_FATE`, menu entry
`_Other/dnk-Fate.mgl`); the binary ran through the launcher for 30 seconds at 55 MB of memory
and the SS1 came back to its menu. Jess played it on 2026-12-02 evening: fire sat on X while R
strafed ("I could not draw and fire") and Start (Esc) left the game. Since then (patch_fatepad.py):
R fires, B opens, A jumps, L ducks, Y the next weapon the player has (a scan code of our own, 0x5b,
that collect_input turns round the weapons: the demo only has the number keys), X smashes or
punches, Select the map, Start pauses ("PAUSED" in the middle of the screen; the input queue is
drained meanwhile). The sticks: the left strafes, the right turns. No screenshot taken on the MiSTer
yet. Still to hear from Jess: whether the use key opens what he meant by buttons (the wall switches,
lotag 7, and the tagged walls, lotag 2, are in fplayer.c; the cell door of START is meant to be
smashed or bypassed through the duct, as the demo's readme says).

Ported since milestone 1 (sources in `build-tools/src`):
- `fseq.c`: the sprite templates and GET_ICON/GET_TYPE, the object sequences (the 74
  sequences of init_object_sequences.c as `data/fdata_sequences.c`: tile strips, debris
  spawns, sounds), the listed sprites (barrels and crates pushed and falling), the moving
  sprite physics (bounces off walls, impacts), the floating effects, the trap sprites, blasts,
  pickups (the tile table of interact_with_sector_sprites), move_sprite, the punch.
- `fsector.c`: activate_sector (lotag 6/7/8 ceilings and floors, 16 and 0xa1..0xa3 sliding
  walls, the keyed 0x3d.., 0x47.., 0x51.. kinds; the sounds and the key messages), the
  per-step environment (sector triggers, pulsing and scrolling sectors, spinning sprites,
  drifting and rotating sectors, the lotag 10 teleport), the panning sectors, the teleport
  terminals (the table of terminal_and_inventory_defaults.asm), hit events, the crushers
  (Fate-RE's C, lotag 100..114, with their shade ramp and the view kick), Ken's animations.
- `fweapon.c`: the weapon animation from weapon_animation_tables.asm, the player's shot and
  its three projectiles, projectiles in flight and their hits, the health and the armor.
- `fhud.c`: TEXT.DAT messages, the status panel (tile 0x82c), the weapon in hand.
- `fsound.c`: SOUNDS (the 4 KB index at its end, 164 unsigned 8-bit 11025 Hz samples) through
  SDL2_mixer with the demo's distance volume and angle pan; the soundtrack from Music/.
- `fboard.c`: the loaders' sector, wall and sprite scans (doors, pans, movables, traps,
  switches), update_gameplay and the movement step, the level change through the terminals.
- `factor.c`: the 115 actors of board_actor_initialization.asm (run through `factors.py` into
  `data/fdata_actors.c`), their sprites, the dispatcher, the shared hit and death code, the
  zone and waypoint navigation of sprite_navigation_data.asm (the route tables of the four
  demo boards transcribed from sprite_path_variants.asm), the behaviors the demo's boards use
  (profile one modes 2 to 6, profile two modes 2 to 5: shooters, patrols, posted guards),
  the actors' shots, the START hook and the POWER2 script.
- The data tables come from the NASM files by `fdata.py` (byte blobs with the original
  layout); `factors.py` runs the actor initializer's register moves in a small x86 model.

Not ported: the melee brute (profile one mode one, profile two mode one: not on the demo's
boards), the inventory panel and its grid, the overhead map overlays, the menus, save and
load, the intro, the palette fades, the lotag 12/14 bounds the original recorded for the
drifting sectors (approximated), network play. The actor route tables cover the four demo
boards only.

Cheats: the demo's F8 (god mode on and off, with its messages) and the core's OSD Cheats page
(God Mode; Give All = the demo's inventory override: the three guns with ammo, the keys, the
locator; Next Level = the four maps in order).

Open: a screenshot on the MiSTer, pacing measurements, Jess's word on the pad after the 2026-12-02 fix.

## 2026-12-04: the step speed, the enemy shots, the weapon in hand

Jess (2026-12-04): "In fate, no gun sprite is drawn, enemies move too quick and the shots on the
enemies have no effect. Enemy shots on player cause no damage." Three things found against the
demo's code, all in `build-tools/src`:
- `gTicksPerStep` was a fixed 3 (the 120 Hz ticks of a 40 Hz step); the demo's `ticks_per_step`
  (0x7a994) is its game loop's `loop_updates`, the count of the input records consumed in the
  frame so far: 1 for the first, usually the only one (`src/fate/game_loop.c`). Actors, projectiles,
  the floating sprites and the pushed things all scale by it, so they ran three times too fast.
  `fate.c` now counts the records of the frame like the demo.
- `update_projectiles` had the owner test the other way round: the demo's "owner 1" branch is the
  player's own shot (it flies through his sprite; a hit within 0x100 of him hurts him), while an
  actor's shot that hits the player's sprite goes the ordinary way, `apply_projectile_hit` ->
  `adjust_status_value`. The port skipped those hits, so enemy fire did nothing.
- The weapon frame table holds screen positions (320x200: the pistol at rest is at 142,144), not
  offsets from the middle of the screen; `draw_hud` added the middle and drew every weapon below the
  screen. Fists at rest are tile 0 and are not drawn, as in the demo (`render_save_slot_preview.asm`,
  which is the real `render_gameplay_frame`, skips tile 0): a gun shows once one is picked up.
The player's own shots at actors go through `apply_projectile_hit` (health, the reaction, the death
sequence) and were not changed; if they still do nothing after the speed fix, that is the next thing
to look at with the host build. Built and installed on the SS1 (jffate a3f7735a), not yet played.

## 2026-12-07: the inventory panel, the menus, save and load, the intro

Ported from Fate-RE (sources in `build-tools/src`; built for the host and the ARM, not yet run on the SS1):
- `finv.c`: the inventory panel (`inventory_panel.asm`): tile 0x82d at the top of the screen, the six-by-six
  grid of parts seen one row at a time through the panel's window, the scroll arrows, the cell under the cursor
  lit (0x17c; 0x186 where the held part goes with its part), the parts at half size, the cursor (0x174). Picking
  up, putting down, putting two parts of a group together (`item_groups`: the bit masks 1, 2, 4 of the single
  parts; the whole of group 0, tile 0x29f, is the third gun with fifty shots and its message), taking a part off
  (the demo's D held), a part put back where it came from (sounds 0xb..0xe as the demo's). The demo's mouse
  cursor is a cell cursor on the d-pad; the rows scroll to it. Closing the panel with a part held throws it out
  in front of the player (`mouse_held_sprite.asm`: the demo drags it with the mouse and throws it on release;
  the pad lets go at once).
- `fmenu.c`: the menu system (`run_menu_loop`, `draw_menu_frame/entries/text`, `update_menu_selection`,
  `menu_glyph_tile`) with the demo's art (backgrounds 0x81f/0x820/0x821, the title strips 0x822/0x823/0x82f/
  0x830/0x832, the fonts 0x816+ and 0x7c4/0x7c9+, the slider 0x876/0x877, ON/OFF; the entry chosen is the
  brighter one, shade -1 against 8: the marker tiles 0x824..0x826 are empty in the demo's art). The main menu
  in its two sets (before a game: NEW GAME, OPTIONS, LOAD GAME, HELP, VIEW INTRO, QUIT; in a game: NEW GAME,
  OPTIONS, LOAD GAME, SAVE GAME, HELP, BACK TO GAME, QUIT; the demo has LOAD, SAVE and VIEW INTRO off, and NEW
  GAME off in a game), the yes/no question before leaving a game or quitting (it starts on NO ACTUALLY, so one
  press too many does not quit), the difficulty (EASY, MEDIUM, HARD: damage divided by 4, 2, 1), the options
  (GOREFEST / WUSSY JAMBOREE, which the demo only names; SOUND OPTIONS: the effects' volume and on/off; GENERAL
  OPTIONS: strafe speed and acceleration), the help (INVENTORY: pages 0x835..0x837, KEY DEFAULTS: page 0x834,
  with PG FOREWARD/BACKWARD; ABOUT, off in the demo, shows the RTCM pages that the pause showed until now), the
  loading screen (0x9a1, LOADING), the intro (`dispatch_menu`: the title 0x83c zooming in, then pictures 200..214
  for their seconds, round again until a button; a button skips a picture, Back or Start ends it). Start (Esc)
  in a game brings up the main menu (it paused the game until now); the game's clock stands still meanwhile.
  The settings are kept in `fate.cfg` of the game's folder.
- `fsave.c` and a `*_state` function in each game file: save and load. Ten slots as in the demo (`svgmnms.sav`
  for the names, `sss.g00`..`sss.g09` in the game's folder), each with the demo's 320x200 picture of the view,
  shown in the left panel of 0x83d. The demo saves only the names and pictures; the port appends its state
  ("FATESAV1", the length, a checksum, the board and every file's variables; a save of a build with another
  layout is refused). A slot is named by its board and the minutes on it ("POWER2     3.25"; no keyboard).
  NEW GAME starts from a copy of the state taken before the first board.

The pad (`patch_fatepad.py`, `finv.c`, `fmenu.c`):
- in play as before (R or R2 fire, B use, A jump, L duck, Y next weapon, X smash or punch, the sticks), and:
  Select tapped: the inventory panel (the demo's Enter); Select held 0.4 s: the map (the demo's Tab, needs the
  locator); L2: the map; Start: the main menu.
- the panel open: the d-pad moves the cursor (the left stick still walks); Menu OK (A on most pads) picks up and
  puts down (onto the other part of a pair: put together); X takes a part off; Menu Back (B on most pads) puts a
  held part back, or closes the panel; Select closes it (a held part is thrown). Jump, use and X's punch are off
  while it is open.
- the menus: the d-pad or the left stick, left/right for the sliders and ON/OFF; Menu OK picks; Menu Back or
  Start goes back.
- on the PC: Enter the panel, Space picks, Left Alt (or D held) takes a part off, Backspace back; the menus take
  Enter or Space, Esc or Backspace.

Host tests: `FATE_NOINTRO=1` starts at the main menu (the intro's seconds would shift the scripted frames),
`FATE_NOMENU=1` straight into START (`host_walk.sh` sets it; it runs in `data/` now), `FATE_GIVE_PARTS=643,644,645`
puts parts into the grid, `FATE_DEBUG_KEYS=1` logs the scripted keys. Frames checked on the host (320x200): the
panel with parts, a part held over its pair (0x186), two parts put together, the third gun made (fifty shots, in
hand), the second row scrolled in with both arrows, a part thrown out; the intro's title and first picture; the
main menu before and in a game; the difficulty, the options, the sound and general options, the help menu and
both inventory pages, the quit question; the save menu with the view's picture, a save, the load menu with the
slot's picture and name, the game loaded (the same view) and played on, NEW GAME in a game back at the start.

Not done: the keyboard, mouse and joystick menus (CONTROLLER OPTIONS, off here: not meaningful on the pad), the
graphics options and the ambient sound (off in the demo too), typing a slot's name, the demo's death (it presses
Esc for the player: here "YOU HAVE DIED" stays until Start, then the menu), the game-over and end screens
(`show_intro`), the palette fades, the overhead map overlays. On the MiSTer not yet seen: the menus and the
panel at 240 lines (drawn with stat 8, the panel at the top), Menu OK/Back on Jess's pad, the throw.

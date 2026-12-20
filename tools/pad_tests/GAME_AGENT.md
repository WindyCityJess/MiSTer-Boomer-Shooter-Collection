# game_agent.py: a generic play test for first-person games on the SS1

`game_agent.py` plays a first-person game on the Pinedra core the way a person would, through a virtual gamepad,
and records what the game sends back to the pad. It runs on the SS1 itself (Python 3 without numpy, as the SS1 has).
One JSON profile per game holds everything game-specific; the script has no game knowledge of its own.

This project was developed with the assistance of AI.

## What it does

1. Waits until the SS1 is free (`/tmp/ss1_busy.sh`, exit 1 = free), marks it in use (`/tmp/ss1_inuse.agent`), writes
   the profile's `env_file` lines (the game's own `env.sh`: a level warp, test switches), and remembers the save files.
2. Creates a virtual 8BitDo Pro 2 (D-input, the same buttons as Jess's real pad) that also says it can rumble
   (`FF_RUMBLE`), so the hybrid library uploads and plays rumble effects on it like on a real pad. Every effect
   played is recorded with its strength and length.
3. Loads the profile's menu entry and waits for the core's name.
4. Measures the turn rate from the screen: a short right-stick turn, the view's horizontal shift found by matching
   column brightness of two frames.
5. Plays for `play_s` seconds:
   - **looks:** three frames 150 ms apart while standing still, read straight from the core's frame memory
     (every 8th pixel, about 60 ms a frame). A target is the largest group of cells that changed, outside the
     profile's `ignore_regions` (HUD, weapon, timer), standing on the floor (`min_bottom`), filling its box
     (`min_density`), and not changing in the same place every time (`min_move_cells`, `min_size_change`: a
     scrolling sign or water light is "scenery");
   - **still enemies:** when nothing moves, the view is compared with the last pictures taken from the same spot
     (up to `memory_pictures`, 10; the one that lines up best by column brightness, within a third of the screen,
     when it lines up within `match_err`): something that appeared since, and does not change between the look's
     last two frames (`still_max_moving`), is a target too, an enemy standing still to shoot. The scan sweeps back
     and forth (`sweep_steps` each way) so the same views come round again; a walk that moved clears the pictures.
     Off with `"still_enemies": false`;
   - **aims and fires:** turns onto the target (closed loop: look again, turn again), fires a burst (`burst`
     presses of `fire`); a target that stops moving after the turn is fired at anyway (`fire_on_lost`);
   - **under fire:** when the HUD shows a hit and nothing moves in view, it looks up and down for the attacker
     (`pitch_search`) and otherwise fires a burst straight ahead (`return_fire`; a game's auto-aim may find it);
   - **explores:** walks forward every `walk_every` empty looks; a walk that left the view unchanged is "blocked":
     it presses `use` (a door), and turns away when blocked twice;
   - **dies:** when its own turns and walks change nothing (a death screen), it presses `respawn`.
6. Watches the HUD's health area on its own thread (`health_region`, about 10 times a second, by the digits' color
   `health_color`): a change that holds for two samples is a hit taken.
7. Afterwards: loads the menu again (only while its own core is still loaded), removes the save files the game
   made during the run (`save_globs`: a level-start autosave), restores `env_file`, and writes the report.

## The report

`OUT_DIR/summary.json` (default `/tmp/game_agent/<name>`), `events.jsonl` (every action and rumble with its time),
PNGs: `target_NN.png` (the target boxed), `hit_NN.png` (the screen at a hit), `view_NN.png` (every `view_png_s`).

Each rumble is classed:
- **gunfire:** it starts while the fire button is held or within `fire_window_ms` after a press;
- **damage:** it starts within `hit_window_ms` before to 250 ms after a hit the HUD showed;
- **other:** the level's own rumbles (machinery, quakes, explosions).

`fire_presses_with_rumble`, `hud_hits_with_rumble`, the strengths of each class, and (for a game whose log names
them, `kill_log_pattern` / `hit_log_pattern`) the enemies hit and killed.

## Running it

```sh
scp tools/pad_tests/game_agent.py games/IonFury/pinedra/agent_ionfury.json \
    shared/Hybrid_MiSTer/pinedra/tests/ss1_busy.sh root@192.168.1.111:/tmp/
ssh root@192.168.1.111 'cd /tmp && python3 game_agent.py agent_ionfury.json'
```

It needs `/media/fat/pinedra/pinedra_shot.py` (Pinedra Collection's screenshot tool) on the SS1. The real pad
rumbles too while it runs (the library rumbles every pad).

## A new game

Copy a profile and set: `mgl`, `core_name`, `fire` (a pad button: `rb`, `r2`...), `use`, `respawn`,
`center_view`, `health_region` and `health_color` (from a screenshot), `ignore_regions` (HUD, weapon, anything that
changes by itself), `settle_s` (load to first control), and `save_globs`. Check the first run's `target_NN.png`
and `view_NN.png`, and add whatever moved by itself to `ignore_regions`.

## Ion Fury (Pinedra), 2026-12-19

The profile is `games/IonFury/pinedra/agent_ionfury.json`. Ion Fury's level openings have no enemy in reach, so the
profile uses the Pinedra build's test hook `MISTER_TEST_SPAWN=A_CULTIST,2,1100,12` (two cultists 1,100 units in
front of the player 12 s into E1L2; it logs their hits and deaths, see `games/IonFury/PINEDRA.md`).

Measured over 18 runs on the SS1:
- gunfire rumble: 15 of 15 presses (E1L1), 24 of 24 (E1L5), 9 to 20 of 20 with the spawned enemies (presses
  during death screens fire nothing); strength 255;
- damage rumble: 156 of 164 HUD hits with a damage rumble while drowning in E1L3, 14 of 31 against the cultists;
  strengths 89 to 255;
- enemies: the spawned cultists were boxed as targets and fired at; one run logged a hit on a cultist (health 53
  to 15) from a return-fire burst. With the still-enemy check (cultists spawned at 35 s, after the agent had seen
  the empty corridor): "appeared" (246 cells, not moving), turned onto, shot: the hook logged a hit and a kill,
  the HUD's kill count 1/59;
- found on the way: enemies were drawn as boxes of streaked texture garbage, so they barely changed between frames;
  traced and fixed the same day (a texture made of a tile not yet loaded, `games/IonFury/PINEDRA.md`).

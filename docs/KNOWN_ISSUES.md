# Known issues

- **A.W.O.L.**: a large slowdown with four enemies in a room (the pathfinding in `awol_astar.con`); a
  once-a-second flashing of walls, floors and sprites reported once and never pinned down; crashes inside the
  CON interpreter (the crash handler now names the CON line, keyword and sprite).
- **Electric Highways**: 32 fps at best; the remaining cost is the per-frame 2D overlay script.
- **Ion Fury**: the "You Died" screen draws only half: the engine flips between 640x240 and 320x320 every frame.
- **Witchaven II**: a stutter report is open.
- **Extreme Paintbrawl**: an experiment. The team AI (red hunts the human, blue follows him as a squad) and the
  red-team markers are installed but unverified. `make_pbmister.py` reuses two tile names (harmless so far).
- **Rise of the Triad**: slow in the one report so far (8 fps, 59% of frames shown twice); the pad fixes and
  cheats of 11/25 have not been played yet.
- **OutRun**: hires and widescreen must stay off (the ARM saturates at 640x480); two early crashes are fixed by
  the direct renderer, but no report has been seen from the fixed build yet. The Japanese ROMs load the first
  time Rally Tracks is switched on.
- **Dune II**: a stall at each sound effect is the working hypothesis for the slow animations; the log now times
  `DSP_Play` and missed timer ticks. The two extra OSD switches (Control Enemy Units, No Fog) read status bits
  the ECWolf core does not have yet: they do nothing until someone builds the core with them. Until then
  `opendune.ini` is the way.
- **Corridor 7**: the OSD sensitivity and the response curve need a play test.
- **Corridor 8**: whether the core's synthesizer plays the Freedoom MIDIs is unconfirmed (the log's `c8 music:`
  lines tell).
- **Dark Forces**: the L2 quick detonator build is installed, unverified.
- **Turok**: 6 fps; silent; the title screen's PC-port blur is off; the core's OSD button names are still the
  template's "Action 1..7"; one GBI opcode (0xbe) is skipped. The game's own `memset` (returns nothing) must stay
  out of every port build: it broke the C++ runtime's startup on the MiSTer.
- **Unreal Tournament**: never run with game data yet; 320x240 menus laid out for 640x480, no pad pointer in them.
- **Main_MiSTer on the SS1** uses a whole CPU core even at the menu, with no core loaded, so a hybrid game has
  one CPU to itself. Not caused by any core here; unexplained.
- **OSD labels**: fixed in each core's bitstream. "No Clipping" flies in Rise of the Triad; OutRun's cheats wear
  Need for Speed's names; only the first three Cheats entries exist on the ECWolf core.
- **Launcher lists**: update_all rewrites `games.txt` and `tools/MiSTer_Tools/catalogue.txt`; the added games disappear from the
  chooser screen until the lines are re-added (the sets keep working).
- **Taradino upstream**: main fails `-Werror` at `-O2` (their CI builds without optimization).
- **The OSD cannot be screenshotted** from the MiSTer; it is driven blind with `sendkeys.ps1` and read back from
  the log.

---

Part of the [MiSTer Boomer Shooter Collection](../README.md). This project was developed with the assistance of AI.

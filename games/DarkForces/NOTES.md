Dark Forces on the MiSTer (ItsDanik's TheForceEngine core): WindyCityJess's build

The set is Danik's (/media/fat/games/dnk/TheForceEngine) and so is the core (dnk-TheForceEngine_20261028.rbf);
only the engine program (the file TheForceEngine in the set folder) changes here.

Sources
  The engine: theforceengine/ in this folder, exported unchanged from https://github.com/ItsDanik/TheForceEngine
  (branch mister) at ef956c7bdd2277b4624bd1c003b99318c0b6b904, the submodule of Danik's release
  TheForceEngine_20261028 (TheForceEngine_MiSTer 6e0fd5e2) and of TheForceEngine_MiSTer 74aa7a5. Left out: the
  Windows libraries (*.dll, *.lib, sdl2_win32/), SoundFonts (*.sf2), PDFs and Tests/ (replays); the repository's
  own rules also keep its *.ini, *.ico and Mods/ out of git. None of them is needed for the MiSTer build.
  The build tree: ~/ionfury/third/TFE_MiSTer (WSL), a clone of https://github.com/ItsDanik/TheForceEngine_MiSTer
  (74aa7a5; submodules hybrid 96756c8, of which only toolchain/mister.cmake is used, and theforceengine ef956c7b).
  build-tools/tfe_build.sh clones it when it is missing, checks the engine commit, applies the patches and builds
  natively in WSL with the EDuke32 port's toolchain (~/ionfury/bin) and static SDL2 prefix
  (~/ionfury/EDuke32_MiSTer/build/sdl/mister/prefix, which carries the hybrid library, MH_ReadPaddles included),
  linked with -no-pie -static-libstdc++ -static-libgcc as Danik's build.sh does. The program needs glibc 2.27 at
  most (the MiSTer has 2.31). Same launcher contract as Danik's: danik_hybrid_launch.sh runs
  $GAMEDIR/TheForceEngine in the data folder with TFE_DATA_HOME=$DATADIR/config.
  Patch order (tfe_build.sh): patch_tfe_house.py --strip, patch_tfe_quickdet.py, patch_tfe_house.py (the quick
  detonator's patch checks "already applied" by its own text whole, and the house patch replaces its L2 line).

Changes
  patch_tfe_quickdet.py (2026-11-24): the quick thermal detonator. Press: the detonator comes up armed; hold: it
  charges (the longer, the harder the throw, as the game does for Fire); release: the throw, and the weapon you
  had comes back three quarters of a second later. A tap lobs harder than a tap on Fire (least charge 75 of 116
  instead of 58). It was on L2; since 2026-12-08 it is on d-pad Left.

  patch_tfe_house.py (2026-12-08), all in TFE_MiSTer/misterInput.cpp:
  1. The house layout (Jess approved 2026-12-08; tools/MiSTer_Tools/tools/mappings/Gamepad_Mapping.py, "PROPOSED
     HOUSE LAYOUT" and Recommendations item 6):
       R, R2 Fire          L2 Alt Fire          A Jump          B Use          L Crouch
       Y Next weapon       X Previous weapon (Dark Forces has no item to use)
       L3 Always run on/off                     R3 Center view
       Select Automap (held + d-pad Up: PDA, Down: ice cleats)          Start Menu (on release)
       Menu OK / Menu Back in every menu (unchanged, Danik's)
     Dark Forces' own, on the d-pad as before: Up head lamp, Down night vision, Right gas mask, Left the quick
     thermal detonator (was Previous weapon, now on X).
     Was (Danik's): A Use, B Jump, Y Crouch, X Next weapon, L Alt Fire, L2 the quick detonator (ours).
     How: the engine sees the core's J1 slots, "Fire, Alt Fire, Use, Jump, Crouch, Next Weapon, Automap, Menu" on
     "jn" R, L, A, B, Y, X, Select, Start (core/TheForceEngine.sv), and binds each slot to the house action of its
     default button. Two consequences:
     - The OSD's "Define TheForceEngine buttons" page names: changed 2026-12-08 in the gamma clone of the core,
       C:\Users\Jess\Home\Claude\cores\TheForceEngine_MiSTer\core\TheForceEngine.sv (the J1 line alone; the core
       is built by the gamma build queue, not yet on the SS1):
         was "J1,Fire,Alt Fire,Use,Jump,Crouch,Next Weapon,Automap,Menu,Menu OK,Menu Back;"
         now "J1,Fire,Crouch,Jump,Use,Next Weapon,Prev Weapon,Automap,Menu,Menu OK,Menu Back;"
       "jn,R,L,A,B,Y,X,Select,Start;" unchanged. J1 entry i is SDL joystick button i (the hybrid library; the
       port reads it as buttons[i], mister_port.h), and jn gives entry i its default button in J1 order, so slots
       0..5 are R, L, A, B, Y, X and each name is the action the port binds to that slot. Entries 8 / 9 (Menu OK
       / Menu Back) are the menus' confirm / back (MISTER_JOY_CORE_OK / CORE_BACK) and keep their names. Until
       that core is installed, the installed one shows Danik's names (A "Use" jumps).
     - A player who redefined the buttons on that page gets the house actions on the slots, not on the buttons.
     Nothing on the SD card overrides the layout: the pad's binds are made again at every start (Danik's
     inputStartup() removes every controller bind of config/tfe_input_remapping.bin and adds the port's), and the
     file is not written back (TFE writes it only when it is missing).
  2. The stick drift. In play the port handed TFE the raw sticks (the core's -128..127 times 256), and the only
     dead zone was TFE's own, 0.1 of the throw per axis (ctrlDeadzone in config/tfe_input_remapping.bin; 0.1 by
     default, but whatever the file says). Pitch is a rate (player.cpp: each frame the look-up/down axis adds to
     the pitch), so a stick that rests a little off center (13 of 128 is enough) creeps the view, and a left stick
     the same way creeps the walk. The axes are not inverted (Invert Look is the OSD's, CFLAG_INVERT_RIGHT_VERT)
     and the library adds no dead zone of its own; its STICK_REST (24 of 128) is only for holding the sticks back
     after the OSD closes. Fix: a round dead zone of 0.2 of the throw on each stick (26 of 128, a little beyond
     STICK_REST), the rest rescaled so the edge is still full speed; as the port's own menu cursor (0.2) and Turok
     (20%) have it. TFE's own dead zone is set to 0 in memory at start, so the two do not add up (the file is not
     written, so the previous program still finds its own value). If the drift is still there, the stick rests
     beyond 26 of 128: shared/Hybrid_MiSTer tools/triggers.c on the SS1 prints the sticks at rest.
  3. Quick save and quick load on the pad, the house layout (docs/USAGE.md): Start + L3 saves, Start + R3 loads;
     L4 alone saves, R4 alone loads (the back buttons of an 8BitDo pad in D-input mode, MH_ReadPaddles(), on the
     press; read every frame, acted on in play only). Through TFE's own quick save (IAS_QUICK_SAVE /
     IAS_QUICK_LOAD, which the OSD's Quick Save / Quick Load triggers set too): "Game Saved. [quicksave.tfe]" on
     the screen, two alternating slots (config/Saves/Dark Forces/quicksave.tfe and quicksave2.tfe: a save
     overwrites the older one, a load takes the newer one), "No Quicksave Found" when there is none. A load has no
     message of its own: the mission restarts at the save.
     Only in play: not in the escape menu, the PDA, the agent and mission menus or a cutscene (the pad code's own
     UI state, TFE_DarkForces::mister_uiState(); TFE itself also saves only in a mission).
     While Start is held it does not reach the game: let go without L3 / R3 it opens the menu (a press of one
     frame), after a combo not at all. L3 / R3 pressed with Start held do not toggle always run or center the
     view. In the menus Start works as before (Escape over a mission, Enter elsewhere).

Builds
  2026-11-24  theforceengine.quickdet  e0ab86862c745dbd5cc01028fa47fe72  installed on the SS1 (= games/dnk/TheForceEngine/TheForceEngine here)
  2026-12-08  theforceengine.house     b050a6a7f8abff5a301ee14d9cfde8fc  quickdet + patch_tfe_house.py; not yet installed
  In ~/ionfury/third/TFE_MiSTer/build/mister/, symbols in the .sym next to each.
  The house build is linked against today's prefix (hybrid library with MH_ReadPaddles, host version 18 as the
  core), not the 2026-11-24 one, so it is not byte-identical to a rebuild of the quickdet program.

Install (by hand; the old program kept as .prev)
  scp theforceengine.house root@SS1:/media/fat/games/dnk/TheForceEngine/TheForceEngine.new
  cd /media/fat/games/dnk/TheForceEngine && mv TheForceEngine TheForceEngine.prev && mv TheForceEngine.new TheForceEngine
  Back: mv TheForceEngine.prev TheForceEngine. No settings file changes.

To test on the SS1
  - Stick drift: let both sticks go in a mission; the view and the walk stay still. Small pushes still move.
  - Buttons: A jumps, B opens doors, L crouches, Y / X next / previous weapon, L2 alt fire, R / R2 fire, d-pad
    Left throws a detonator (hold to charge), Select + d-pad Up the PDA.
  - Start + L3: "Game Saved." and the menu does not open; Start + R3 loads it. Start alone opens the menu when
    let go. L4 / R4 the same on the 8BitDo pad. In the escape menu, the PDA and a cutscene they do nothing.

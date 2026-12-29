Add Carmageddon and its Splat Pack (Dethrace)

This adds Carmageddon (Stainless Games, 1997) and the Splat Pack as one package, `ports/carmageddon/`, laid out like Power Stone 2: the folder holds the pin of the port's release, the start scripts, `port.toml` and the install rules' test. The program is Dethrace, the dethrace-labs reimplementation of the game, running the game's 3dfx mode with BRender's OpenGL driver on fixed-function OpenGL 1.x (built on ItsDanik's MiSTer port of Dethrace). It is released in my repository, where its source is; the release holds the program and the licences, no game data.

It follows the rules in CONTRIBUTING.md:

- The program goes to `pinedra/carmageddon/`, everything else to the data folder (`pnd_data`): `DATA/` and `MUSIC/` of Carmageddon, `SPLATPAK/` for the Splat Pack. The game keeps its options and saved games in its `DATA` folder and Dethrace its settings in `config/` there, so Move takes them along.
- `run.sh` reads `settings.sh`, passes vertical sync on and never sets `PND_SPLASH`. The processor clock is the player's setting.
- The game's 3dfx mode has one size, 640 x 480, so the page shows only that (`sizes`, `fixed-sizes`).
- The stock core, driver and libraries. Nothing of its own is brought along, and no file outside Pinedra's folders is written.
- The install tells the Max Pack's two `DATA` folders apart by `GENERAL.TXT`'s size (3,976 bytes for Carmageddon, 4,288 for the Splat Pack) and by a file only one of them has, and takes each folder whole in its own layout.

**Tried on a MiSTer** (Pinedra Collection 20261228c, core 1.7.0, the stock 125 MHz core, loaded as `p_Carmageddon` and `p_Carmageddon Splat Pack` and started by the daemon):

- Carmageddon: the main menu, a new game, the first race drawn with its HUD, pratcam and map.
- The Splat Pack: the same, into its first race.
- The controller, in MiSTer's own button order with no input map of the core's: A takes and B goes back in the menus, Start opens the pause menu in a race.
- The program's download: `pinedra_engine.py pinned carmageddon` with this folder's `source.txt` fetched, checked and unpacked the package on the MiSTer.
- Leaving by a core change: the program ends with status 0. Its log then shows "Caught SIGTERM" and the head of a stack trace from Dethrace's own handler before it leaves.
- The game opens `/dev/MrAudio` through the driver's SDL.

**Could not try:**

- Driving with a pad in hand: the race was reached with a scripted pad, so steering, the triggers and the frame rate on the stock core were not judged. On my own entry of the same program a race holds 60 pictures a second with the processor at 1000 MHz.
- Sound by ear, the start animation on and off, and Quit chosen in the OSD by hand (the tests changed the core by command).
- An install of the game files through Pinedra Collection itself, as the title is not in a build yet. The rules pass their host test (`ports/carmageddon/install_test.sh`) on made-up files. The folder names in it (`CARMA`, `CARSPLAT`, each with `DATA` and `MUSIC`) are read from the listing of GOG's setup file `setup_carmageddon_max_pack_1.0_gog_(77629).exe`; the data I ran is an older copy of the same folders.
- GOG's setup file as it is (`source` is `gog-installed`), Steam's copy, and Move (the same `pnd_data` path that I tried by hand for Blood in #258).
- Saving a game and loading it again.

**What a tester needs:** the Carmageddon Max Pack (GOG): the installed game's folder `CARMA` (its `DATA/GENERAL.TXT` has 3,976 bytes) and, for the Splat Pack, `CARSPLAT` (its `DATA/GENERAL.TXT` has 4,288 bytes).

The package: `carmageddon-pinedra-collection-0.1.0.tar.gz`, SHA-256 `17492fd0e822e83ab089a16ea470d66710b3010b1c27de02ef4a474a8ec2abed`, from https://github.com/WindyCityJess/MiSTer-Boomer-Shooter-Collection/releases/tag/carmageddon-pinedra-0.1.0

Checks run here on the current main: `tools/titles.py`, `bash ports/carmageddon/install_test.sh`, `bash ports/config/tests/titles.sh`, `bash ports/config/tests/run.sh`, and `ports/carmageddon/build.sh` against the release.

If the layout should be different, tell me and I change it.

Developed with the assistance of AI.

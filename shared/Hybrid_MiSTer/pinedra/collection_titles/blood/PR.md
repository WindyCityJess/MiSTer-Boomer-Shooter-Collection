Add Blood and its add-on Cryptic Passage (NBlood)

This adds Blood (Monolith, 1997) and Cryptic Passage as one package, `ports/blood/`, laid out like Power Stone 2: the folder holds the pin of the port's release, the start scripts, `port.toml` and the install rules' test. The program is NBlood with Polymost drawing through fixed-function OpenGL 1.x, built on ItsDanik's MiSTer fork of NBlood. It is released in my repository, with its source beside it; the release holds the program, NBlood's own `nblood.pk3` and the licences, no game data.

It follows the rules in CONTRIBUTING.md:

- The program goes to `pinedra/blood/`, everything else to the data folder (`pnd_data`). What the game writes is in `pinedra/` there (`pinedra-cp/` for Cryptic Passage), so Move takes it along.
- `run.sh` reads `settings.sh` for the size, vertical sync and the frame counter. It starts at 640 x 480 and never sets `PND_SPLASH`.
- The stock core, driver and libraries. Nothing of its own is brought along, and no file outside Pinedra's folders is written.
- Quit to Pinedra Collection: the game handles the driver's SIGTERM itself and leaves through its normal shutdown, so its settings file is written (exit status 0).
- The install takes `BLOOD.RFF` only at version 1.21's size. The art files are taken only from the folder that holds it, because Duke Nukem 3D and Shadow Warrior use the same names.

**Tried on a MiSTer** (Pinedra Collection 20261228c, core 1.7.0, the stock 125 MHz core, loaded as `p_Blood` and `p_Blood Cryptic Passage` and started by the daemon):

- Blood: menus, a new game, the first level (E1M1) drawn at 640 x 480.
- Cryptic Passage: its own episode list and its first level.
- The controller: a pad's Start and A through the menus into a level.
- The program's download: `pinedra_engine.py pinned blood` with this folder's `source.txt` fetched, checked and unpacked the 0.1.2 package on the MiSTer.
- Leaving by a core change: the game ends with status 0 and writes `nblood.cfg`.
- Move, done by hand as `settings.sh` reads it (the Move button needs the title in a build): the data folder copied to a USB drive's `games/pinedra/blood`, the card's folder taken away, `data.blood=` recorded in `settings/paths.cfg`. The game started from the drive, reached a level and wrote its settings there; nothing was made on the card. With the recorded drive absent, `run.sh` ended at once with status 1 and made no folder anywhere.
- Played by hand for a while: two faults found that way are fixed in 0.1.2 (the pad's Start did not always open the menu; a crash when a level restarted after dying).

**Could not try:**

- Sound was not checked on purpose. The game opens `/dev/MrAudio` through the driver's SDL and its log shows the sound system starting; it was played by hand without a complaint about sound, but I have no note that says it was listened for.
- An install of the game files through Pinedra Collection itself, as the title is not in a build yet. The rules pass their host test (`ports/blood/install_test.sh`) on made-up files with the real names and sizes.
- The start animation on and off, and Quit chosen in the OSD by hand (the tests changed the core by command).
- A restart of the MiSTer with the game on the drive, and the Move button itself.
- GOG's setup file as it is: `source` is `gog-installed`, the installed game's folder. The CD's music is only played from `blood02.ogg` to `blood09.ogg` if the player puts them there; I don't know the names of GOG's disc image files and did not guess a `rip-cd-music` step.

**What a tester needs:** One Unit Whole Blood, version 1.21 (GOG's, or the CD's): `BLOOD.RFF` (9,570,681 bytes), `SOUNDS.RFF` (28,552,775 bytes), `GUI.RFF`, `SURFACE.DAT`, `BLOOD.INI`, `TILES000.ART` to `TILES017.ART`; for Cryptic Passage `CRYPTIC.INI`, `CP*.MAP`, `CPART07.AR_` (1,170,729 bytes) and `CPART15.AR_` (3,335,444 bytes) from the same folder.

The package: `blood-pinedra-collection-0.1.2.tar.gz`, SHA-256 `52b5b04ba198fd3e90dac04d003232dedd95ecf206e2006aa55b10fb5f87ebb4`, from https://github.com/WindyCityJess/MiSTer-Boomer-Shooter-Collection/releases/tag/blood-pinedra-0.1.2

Checks run here: `tools/titles.py`, `bash ports/blood/install_test.sh`, `bash ports/config/tests/titles.sh`, `bash ports/config/tests/run.sh`, and `ports/blood/build.sh` against the release.

If the layout should be different, for example a build from source here in place of the pin, tell me and I change it.

Developed with the assistance of AI.

# Pinedra ports: quality-of-life checklist and status

The checklist is `QOL.txt` in the repository's root (WindyCityJess's standard list for every game core). This file
tracks it for the ports on the Pinedra GPU core. "yes" = in the build and seen working on the SS1; "built" = in the
build, not seen yet; "game" = the game's own menu has it; "-" = does not apply; blank = to do.
Started 2026-12-13; update it with every change.

## Ports on the Pinedra core

All have a menu entry `_Other/<name> (Pinedra).mgl` on the SS1 (2026-12-14: 57 entries).

| Port | Engine | Where | State on the SS1 |
|---|---|---|---|
| Turok | turok-port (Fast3D on GL 1.4) | games/Turok | in a level, 50 ms a frame |
| Unreal Tournament | SurrealEngine, GL1 device | games/UnrealTournament | deathmatch, 52-60 ms |
| Carmageddon | Dethrace, BRender glrend GL1 | games/Carmageddon | a race at 16.7 ms (60 fps) |
| Ion Fury | EDuke32, POLYMOST_GL1 | games/IonFury | level 2 at 84 ms |
| Age of Evil, AWOL, Borg Nukem, DukePlus, Electric Highways, Liquidator, NAM, Extreme Paintbrawl, Plunder and Pillage, WWII GI, Platoon Leader, Zombie Crisis | the same, Duke game | shared/EDuke32/pinedra | all start; most 60 fps, NAM 24 ms, WWII GI 31-41 ms |
| Blood, Cryptic Passage, Redneck Rampage, Rides Again, PowerSlave | NBlood tree, POLYMOST_GL1 | games/Blood/pinedra | in levels: Blood 60 fps, Redneck 19 ms, PowerSlave 60 fps |
| Half-Life, Opposing Force, Blue Shift | Xash3D FWGS, ref_gl | games/HalfLife/pinedra | Half-Life maps at 14-26 ms; the others reach their menus |
| Wolfenstein 3D, Spear of Destiny + 2 mission packs | ECWolf: the hybrid build on the hybrid SDL shim since 2026-12-14 (pad layout, crosshair, rumble, L4 / R4, FM music, OSD) | games/Wolf3D/pinedra | Wolfenstein's menu and Spear of Destiny's first level at 60 fps with the pad |
| Rise of the Triad | rottexpr: the hybrid build on the hybrid SDL shim since 2026-12-14 (the pad as on the hybrid core, rumble, L4 / R4, crosshair, FM music, OSD); `build.sh` is the plain engine | games/RiseoftheTriad/pinedra | credits and main menu with the pad, 28.6 ms a frame (35 fps); not seen in a level |
| Descent, Descent II | DXX-Rebirth, OpenGL 1.x | games/Descent/pinedra | menus and briefings; Descent II without its movies (they ended the program); SDL pad only |
| Dark Forces | The Force Engine (its 8-bit picture on the GPU), the hybrid MiSTer code on the bridge | games/DarkForces/pinedra | first mission at 60 fps; L4 quick save seen ("GAME SAVED [QUICKSAVE.TFE]"); the briefing's OK was given by a keyboard Enter in the test |
| Freedoom Phase 1 and 2, SIGIL, SIGIL II, No Rest for the Living | Crispy Doom (since 2026-12-16; before, Pinedra Collection's own PrBoom+) with the hybrid set's files | games/Doom/pinedra | all five start and play their demos at 60 fps (SIGIL II 30 ms in one); a new game by hand not tried |
| Corridor 7: Alien Invasion | EC7Wolf: the hybrid build on the hybrid SDL shim since 2026-12-14 (pad layout, crosshair, rumble, L4 / R4, OSD) | games/Corridor7AlienInvasion/pinedra | level 1 with the pad: 23-27 ms a frame after the name-lookup fix (64-158 ms before: `patch_ec7filtercache.py`, which the hybrid build takes too at its next build) |
| Strife | Crispy Strife: the hybrid build on the hybrid SDL shim since 2026-12-14 (pad layout, rumble, L4 / R4, OSD) | games/Doom/pinedra | a new game with the pad, the first level at 60 fps |
| OutRun | CannonBall upstream (SDL2 picture on the GPU), the pad as keys through Pinedra's SDL; a hybrid build on the shim is an option (`CANNONBALL_PND_HYBRID=1`: 60 fps, but its Start did nothing on the SS1) | games/OutRun/pinedra | a race at 60 fps: Start, accelerate and brake with the pad; the stick steers as a wheel (not seen) |
| TekWar, Witchaven, Shadow Warrior + Wanton Destruction, Twin Dragon | since 2026-12-14 the hybrid builds' trees on JonoF's Build (as the tier-2 row below: pad layout, rumble, L4 / R4, crosshair, help pages, OSD); NBlood's etekwar, ewitchaven, voidsw stay installed (games/dnk/NBlood_PND, `run.sh TW / WH / SW / WT / TD`) | shared/jf-mister-tools/pinedra | TekWar and Witchaven in their first level at 60 fps with the pad (rumble asked for); Shadow Warrior's menus, Wanton Destruction and Twin Dragon in a level (their own GRP files) at 60 fps |
| Dune II | OpenDUNE upstream (SDL2 picture on the GPU), the pad as mouse and keys through Pinedra's SDL; since 2026-12-14 the hybrid build on the shim (`OPENDUNE_PND_HYBRID=1`, the installed one: the pad as on the hybrid core, the OSD's cheats) | games/Dune2/pinedra | intro skipped, a house picked and its mentat's briefing with the pad; text readable; not seen in a battle; effects only, no music |
| Witchaven II, Corridor 8, Rock'n Shaolin, Skilander, Fate | the hybrid builds' own trees on JonoF's Build (8-bit picture through SDL's renderer on the GPU, the pad, rumble, FM music and OSD code through the bridge) | shared/jf-mister-tools/pinedra | Witchaven II and Shaolin in a level at 60 fps with the pad (rumble asked for); Corridor 8 its menus (a picture every 45-67 ms there: the menu loop's own pace, not a slow renderer: profiled 2026-12-14, after the pad's ioctl() reads, a third of its CPU time, were cached in the library); Skilander its menu; Fate its story screens at 60 fps |
| Terminator: SkyNET, Future Shock | xnengine as it is; its frames through the runtime's SDL2 (pinedra/mister_pinedra_present.h), pad, sound and music through the bridge | games/Terminator/pinedra | both in a level with the pad at 54-59 fps |
| Moto Racer, The Need for Speed SE | ItsDanik's hybrid ports as they are, on the hybrid SDL shim (pinedra/mister_pinedra_sdl.h) and the bridge | games/MotoRacer/pinedra, games/NeedForSpeed/pinedra | Moto Racer: its name screen with the pad, 22 ms a frame; Need for Speed: its intro films at 60 fps; neither seen in a race |
| Screamer, Screamer 2 | ItsDanik's OpenScreamer as it is, on the hybrid SDL shim and the library presenter together (an SDL window, frames with MH_Present) | games/Screamer/pinedra | both show their attract races and credits (17 and 20 ms a frame), text readable; a race driven with the pad in both (2026-12-14, after the shim took the game's own controller mapping) |
| Smash T.V. | smashport's static recompilation of the arcade program; the hybrid port's program through the presenter in the arcade's own pixels; recorded sound from the player's Xbox 360 version | games/SmashTV/pinedra | 2026-12-18: widescreen play at 13 to 15 ms a frame of 18.3 (1000 MHz); every QOL.txt item in [games/SmashTV/docs/QOL.md](../../../games/SmashTV/docs/QOL.md) |
| Smash T.V. (Xbox 360 release) | the player's Xbox Live Arcade package itself: its PowerPC program translated to C (games/SmashTV/build-tools/x360) on a host runtime, the game picture through the presenter, the package's recordings for sound | games/SmashTV/x360core | 2026-12-19: its own entry "Smash TV X360 (Pinedra)"; 40 to 55 frames a second in play (1000 MHz); the QOL.txt items that fit a twin-stick shooter in [games/SmashTV/docs/QOL.md](../../../games/SmashTV/docs/QOL.md) |

Not ported yet: Doom's Master Levels, SiN, Alien Resurrection, Alien Trilogy (their own sessions' work), Diablo (no
hybrid set here). (Capcom vs SNK 2 is on Pinedra already: gibletto's port.)

A game of a core with several games is named with `MISTER_HYBRID_GAME=<id>` (the id of the set's games.txt): the
Pinedra core's name is the menu entry's, and `MISTER_HYBRID_CORE` has to stay unset there.

Three ways a hybrid game gets to Pinedra with its MiSTer code (pad layout, rumble, L4 / R4, OSD) kept:
- a game on the hybrid core's SDL2: its sources as they are, `-include mister_pinedra_sdl.h`
  (`pinedra/hybrid_sdl_kit.sh`: Moto Racer, Need for Speed);
- a game that draws with the library alone: `-include mister_pinedra_present.h` (Terminator);
- JonoF's Build (tier 2): `shared/jf-mister-tools/pinedra/patch_pinedra_jfbuild.py`.
The first ports of 2026-12-13/14 (Descent, OutRun, Dune II) are plain engines without that code: candidates for a rebuild on the shim.

## Text on the screen (screenshot sweep of every entry, 2026-12-14, 640x480)

Readable: Turok, Unreal Tournament, Ion Fury, Borg Nukem, DukePlus, Electric Highways, Liquidator, NAM, WWII GI,
Platoon Leader, Zombie Crisis, Blood, Cryptic Passage, PowerSlave, Shadow Warrior, Wolfenstein 3D (large), Rise of
the Triad, Descent (small but clear), Carmageddon (thin, legible).

To look at:
- Witchaven: a black strip at the right of the 3D view when standing against a wall (two screenshots).
- AWOL: the comic captions ran off the right edge (the 2D clamp was in the software path only): fixed 2026-12-14 (`patch_gl_2dclamp.py`). The main menu's entries stay dim blue on dark grey (the game's art; a brighter shade for unselected entries changed nothing); a black block at the menu's right edge.
- Age of Evil, Plunder and Pillage, Redneck Rampage: menu text of low contrast (the games' own art).
- Extreme Paintbrawl: fixed 2026-12-14 (its scripts see a 320-wide screen, `MISTER_PND_CONSCREEN320=1`): the shop's
  text is whole; its last hint line still ends at the right edge.
- Half-Life: fixed 2026-12-14: the menu's hint column is 14 pixels (`patch_pinedra.py`), and the menu's entries are chosen with the pad (A Enter, B Escape; the engine dropped both outside the game).
- Cryptic Passage: the loading screen says "LOADED -1%".

Fixed on the way: a core name over 31 characters; black skies (no far plane now: a band across WWII GI's sky came
from moving single vertices); Rise of the Triad letterboxed (stretched to 4:3 now); the Wolfenstein entries all
started Spear of Destiny (`--data` wants the extension in the files' case).

## Pad, display and ports, 2026-12-14 (afternoon)

- **The pad's buttons were in Pinedra's order, not the game's.** On the stock Pinedra core the pad word comes as A, B,
  X, Y, L, R, Select, Start; a hybrid game expects its own core's order (`MISTER_HYBRID_JN`). The bridge now reorders
  the eight (`hps/mister_pinedra.c`), and Main's mapping file is looked up under the menu entry's name
  (`/tmp/CORENAME`), not the hybrid set's: before, one press could be both Menu OK and Back (OutRun opened its menu
  on A). Every library port was rebuilt; `MISTER_HYBRID_PND_OWNCORE=1` is for a core built with the game's string.
- **The SDL shim's joysticks answer as instance 0 and 1** (the runtime's own "MiSTer gamepad" took id 0, and Dune II
  dropped every button), events of other joysticks are not queued, and a controller mapping the game adds for the
  shim's joysticks works (Screamer). OutRun, Dune II and both Screamers are driven with the pad now; OutRun's and
  Dune II's installed builds are the hybrid ones.
- **Full screen.** A cores.d program has the Pinedra core's own Video page (Aspect ratio: Original, Full screen),
  saved per menu entry; the library ports hide that page with the Cheats mask and had no aspect setting at all.
  `pinedra/pnd_fullscreen.py` sets Full screen in every entry's saved state (58 entries on the SS1), and the bridge
  holds Pinedra Collection's display settings (Settings, Display: `settings/all.cfg`) for a game that hides the
  page, as the daemon does for Collection's own games (`MISTER_HYBRID_PND_FILL=0|1` goes over it).
- **HQ2x** is the hybrid framework's scandoubler effect; the Pinedra core has no scandoubler, so there is nothing to
  switch on there. Every hybrid entry on the SS1 has Full Screen and HQ2x saved (checked 2026-12-14; Dark Forces,
  Moto Racer and Need for Speed had no HQ2x and got it).
- **Doom II Master Levels**: Crispy Doom (the hybrid build on the shim, `games/Doom/pinedra`, key `master`), which
  makes the episode of the 20 WADs itself; Attack (MAP01M) played with the pad. Its top status lines are whole (an earlier note of a cut came from the label my contact sheets draw over a shot's top edge).
- **Descent and Descent II with the hybrid core's game code**: ItsDanik's DXXRebirth_MiSTer on the shim
  (`games/Descent/pinedra/build_hybrid.sh`, `run_hybrid.sh`: the installed build; the upstream OpenGL build stays as
  `*.plain`). Its launcher opened the library on the hybrid core, so the shim opens it now when the window is made.
  With the pad: pilot, New Game, mission, difficulty and the briefing (text readable, 16.7 to 20 ms a frame); no
  level flown yet by the script. The picture is the software renderer's 320 x 200, scaled.
- **Evening runs (after the SS1's reboot)**: Descent flown in level 1 (shields dropping under fire, 16.7 ms a frame),
  Fate walked through a level (rumble and the cheats' status logged), Shadow Warrior in its first level, Rise of the
  Triad started with the pad alone (the earlier stop at its difficulty menu was the test's press count: the credits
  eat presses, and the virtual pad loses some early ones) and played in E1A1. Skilander: its menu takes the fire
  button (R), not A, as on the hybrid core; its menu lettering was about 5 pixels tall at 320 x 200 and is larger now
  (`games/Skilander/build-tools/patch_menu_text.py` on the set's menu.lua, old file kept). Moto Racer: a page starts with no selection; a direction picks one and A presses it, and so the pad went from the name page into a race (200+ km/h, 16.7 ms a frame; the earlier stops were the test's timing). Ion Fury, Unreal Tournament and Turok set no
  `MISTER_HYBRID_JN`, so the bridge's reorder changes nothing for them.
- **Late evening**: Alien Trilogy joined (`games/AlienTrilogy/pinedra`: the hybrid port's program through the
  presenter, which now takes the frame's size from the library's video mode and also shows the library's own frame
  buffer, `MH_PresentBuffer`): title, logo, main menu and difficulty menu with the pad, the menus at 640 x 480.
  Alien Resurrection too (`games/AlienResurrection/pinedra`: the hybrid port's own build script, its compiler a
  wrapper that adds the presenter): the loading screen and the first room, 43 ms a frame, rumble through the bridge.
  SiN as well (`games/SiN/pinedra`: the private build script through wrappers; only the program differs, the game
  library is the hybrid's): logon and skill menus, the intro level, 26.6 ms a frame. Alien Trilogy played into level
  1.1.1 (moved, fired) at 13 to 15 fps: 28 % of the game thread in the game's `Scene::draw`, 22 % in libc's
  memset (buffers cleared every frame), 9 % in the host's AlphaBlend and blit; not yet sped up.
  **2026-12-15**: Alien Trilogy in level 1.1.1 from 77 to 43 ms a frame (13 to 23 fps): enemy movement copied the
  whole level grid at every call (found with a build that wraps memcpy and counts bytes by caller; now read in
  place), and after the presenter's present the game still waited for the core's next frame (`MH_WaitFrame`, a
  field in every frame; the presenter's header now makes it nothing; `PND_VSYNC=0` also drops the present's own
  wait). The hybrid build shows 28 ms of work a frame, this one 36. Alien Resurrection: 44 ms, its GPU thread's
  triangle loop 72 % of that thread, the two threads nearly one after the other. Fate got a death sequence (fire
  starts the board again) and blocking sprites and walls for the player and the actors. The stick sensitivity
  fields of the Descent, Dark Forces, Moto Racer, Need for Speed, Screamer, CrispyDoom and ECWolf cores are in the
  run scripts. Moto Racer raced with the pad (a direction first, then A). Need for Speed: Game Mode, the name page
  and Control Central with the pad; Race not reached (the d-pad does not leave the Player car there). Corridor 8
  from the renamed tree: its pages open with A up to Choose a Character, which does not take A. Give all from the
  Cheats page works in Doom II Master Levels. A test trap: a run that ends early leaves the test's menu timer,
  which ends the next run (the runner now waits for it).
  Fate: flying shots hit sprites again (the 1996 clip type 1 is a mask in JonoF's engine; `fseq.c`, `fweapon.c`).
  EDuke32 and Ion Fury: the per-frame walk over all sprite slots for model clocks only with a model loaded
  (`patch_mdtims_loop.py`: 6.5 % of the game thread in NAM). Half-Life rebuilt on the hybrid tree's new layout.
  CRT: a per-entry settings file with `analog_scan=15` and `crt_240p=1` reached the core as 15 kHz, progressive
  (hold word 0x00FE0094) with `PND_240P=1` for the driver; no CRT was looked at.
- Played on the rebuilt programs with the scripted pad: Wolfenstein 3D and Corridor 7 in a level (Corridor 7 at
  17.8 ms a frame), Screamer and Screamer 2 in a race, OutRun driven and steered, Dune II to the house choice;
  to their menus only: Corridor 8, Skilander, Fate, Shadow Warrior, Need for Speed, Moto Racer, Rise of the Triad
  (its difficulty list moves but was not confirmed by the script: a hand test).

## Speed (profiled on the SS1 with PND_PROF and profsym.py)

| Game | Before | After | What |
|---|---|---|---|
| Corridor 7, level 1 | 64-158 ms a frame | 23-27 ms | `IWad::CheckGameFilter("Corridor7")` made a name lookup per texel (52 % of the game thread): `patch_ec7filtercache.py` |
| Unreal Tournament | clipper 19 % of the frame | 12 % | spans clipped at the screen's size (`SURREAL_CLIPRES`) |
| Corridor 8 menus | ioctl() 36 % of the CPU time | gone | the library keeps the pad's Linux reads for 2 ms (`hps/mister_triggers.c`); the frame pace is the menu's own |
| Ion Fury, level 2 | 84 ms | 84-87 ms | no gain from PGO, link-time optimization, a render thread; the CON scripts' tics and about 1,800 draws a frame remain |
| Turok | 50 ms | 50 ms | no gain from -O3 |
| Alien Trilogy, level 1.1.1 | 77 ms | 38-40 ms (25-26 fps) | 2026-12-15: the enemy grid as a view of the game memory (it was copied, 31 % of the thread), no second wait for a field after the present, the frame's vertex copy only when the level's vertices change and the sorted polygons' buffer kept (`patch_linux.py` edits 18-20); the standing frame is pixel-identical |
| Alien Trilogy, two render threads | 43.1 ms | 42.1 ms | not kept: Main_MiSTer keeps the board's second core busy (0 % idle), so a second game thread only helps by taking its time. A game has one core |
| Alien Resurrection | 25-42 ms | the same | not a limit: the game's own 30 fps, emulation at 99-100 % |
| GPU clock 125 MHz | Ion Fury title 78 frames/s, Half-Life menu 87 | 123, 97 | 2026-12-15: every entry loads `config/bsc/Pinedra Collection 125.rbf` (the released 125 MHz core with the collection's OSD text, written with Mistral as below; no compile). No gain where the CPU is the limit (Turok, Unreal Tournament) |

## 2026-12-15: CRT, cheats, confirm button

**240 lines (a 15 kHz CRT, the launcher's "640 x 240" row, `crt_240p=1`).** With the setting on the driver draws
240 lines and a frame grab shows exactly that picture (every pair of lines equal), so the menus were read from grabs:
Half-Life and its two add-ons (their hint column now in the bold menu face), Ion Fury, Descent, Descent II, SiN,
Carmageddon, Turok, Unreal Tournament, Moto Racer, Screamer, Need for Speed and Alien Trilogy are readable. Alien
Trilogy needed the presenter to take both lines of a pair (`mister_pinedra_present.c`: linear scaling when the frame
has more than 240 lines); Turok, Unreal Tournament and Carmageddon needed their run scripts to read the entry's
settings file at all. What a tube makes of the signal is not in a frame grab: that needs a look at a real CRT.

**Cheats walked through the OSD:** Give all in NAM, Shadow Warrior, Wolfenstein 3D, Doom II Master Levels, Rise of
the Triad, Corridor 7, Descent and Dark Forces (its "Use Cheat" held at LAMAXOUT); God mode, Give all, Next level
and Infinite ammo in Terminator: SkyNET.

**The confirm button.** Dark Forces on Pinedra read the runtime's SDL gamepad (Pinedra's button order, no Menu OK):
A fired and confirmed nothing, Start (Enter) did. It reads the library's bridge now, and Menu OK is Enter until the
cursor is moved. Known and open in the hybrid trees: Screamer's name, track and car pages, Moto Racer's title,
Unreal Tournament's "Press Esc to begin", Corridor 8's character page.

## 2026-12-15 evening: confirm button pass over every entry

A pass over all 61 entries on the SS1 (`pinedra/tests/pnd_confirm_pass.sh`): a screenshot of the first screen, the
pad's A twice, a screenshot, Start, a screenshot. With a virtual pad Main_MiSTer takes the first press of a new pad
for itself (it gives the pad its player number), so the second A is the one that counts.

- A confirms on the first screen or menu of every entry but the ones noted below (Turok, Unreal Tournament, Ion Fury, the
  EDuke32 sets, the NBlood games, PowerSlave, Wolfenstein 3D and the Spear of Destiny sets, Rise of the Triad, both
  Descents, Dark Forces, the Doom sets, Corridor 7 and 8, Strife, OutRun, Dune II, both Terminators, Moto Racer, Need
  for Speed, Witchaven 1 and 2, Rock'n Shaolin, Skilander, Fate, TekWar, the Shadow Warrior sets, both Screamers,
  Alien Trilogy, Alien Resurrection).
- Half-Life, Opposing Force, Blue Shift: the main menu opened with its cursor on the banner, so A (Enter) did nothing
  until the d-pad had moved, and Start (Escape) opened the Quit dialog. A menu window now opens with the focus on its
  first item that does something (`games/HalfLife/pinedra/patch_pinedra.py`, mainui `BaseWindow.cpp`): "New game" is
  lit when the menu comes up and A starts a game (seen on the SS1).
- Carmageddon: its buttons were put in the Dethrace core's order twice, by the library's bridge (`MISTER_HYBRID_JN`)
  and by the program's own table, so A reached the menus as Change View and confirmed nothing with a pad whose keys
  the library does not read from Linux. The run script now turns the program's table off (`DETHRACE_PND_PADMAP=0`)
  and the program is rebuilt on the current library: A on "New Game" opens Select Driver (seen on the SS1). The race
  buttons follow from the same order (B Accelerate, Y Brake, A Handbrake, X View, L Repair, R Map, Select Recover,
  Start Pause). A race driven the same evening: A through the menus to the start grid, B held: the car drives, checkpoint
  2 of 8, 59.5 frames a second.
- SiN: A confirms (logon, main menu, game menu), seen with the presses after its slow start.
- Electric Highways: as the game is made. Its menu is a pointer menu: the stick moves the pointer and Use (B) clicks
  what is under it; A does nothing there.

Earlier the same day Dark Forces (its pad now comes through the library's bridge; Menu OK is Enter on a screen
without buttons), Moto Racer (Start pressed the highlighted button while nothing was highlighted for A) and Screamer
(one A press was Menu OK and Menu Back) were fixed.

The bridge keeps a pressed pad button in the game's input word until the game has read it twice and 40 ms have
passed, at most one second (`mister_pinedra.c`, `MISTER_HYBRID_PND_TAPHOLD=0` turns it off): a game that reads the
pad once a frame at a low frame rate no longer misses a short tap.

Rules for a test on the SS1 that came out of this pass:

- The SS1 puts every process that is not the game back to `SCHED_IDLE` while a game runs (`ss1_trim`), and a shell
  started over ssh is `SCHED_IDLE` from the start. A virtual pad then sleeps seconds too long and sends a press and
  its release in the same instant, which Main_MiSTer never passes on, and a screenshot takes 10 to 25 s. A test
  script puts itself and its tools back to the normal policy every second for as long as it runs. The first two
  passes of the day showed "A does nothing" in the EDuke32 sets for this reason alone.
- A person at the SS1 comes first: nothing is loaded while another `/tmp/ss1_inuse.*` file exists (WindyCityJess's is
  `/tmp/ss1_inuse.jess`) or the real pad sent events in the last 20 s (`pinedra/tests/padwatch.py` counts the events
  of every input device, real and virtual apart), and when the real pad moves during an entry the pass ends there
  and leaves the game running.

Speed: no further work is planned on Alien Resurrection (its native 30 frames a second at full emulation speed) or
Alien Trilogy (38 to 40 ms a frame; what is left is the single-thread rasterizer, and the second CPU is
Main_MiSTer's). The hybrid Alien Trilogy has the same change since this evening. The 125 MHz core stays the one
every entry loads.

## 2026-12-15 night: Game Speed and Difficulty on the Pinedra core

QOL.txt "Fast-forward / turbo", "slower game speed" and "Mid-game difficulty switching": the hybrid cores got a Game
Speed line (100, 150, 200, 50, 75 %) and, for the EDuke32 games, Blood and Redneck Rampage, a Difficulty line (As
chosen, 1 to 5) on their Cheats pages the same day. The collection's Pinedra core file has both lines now
(`pinedra/corepatch/bsc_string.txt`: O[40:38] and O[43:41] on the Cheats page; 853 of 1023 bytes of the text block;
the file differs from the released 125 MHz core in that block alone), and each launch script sends them to the
game's own bits (`MISTER_HYBRID_BITMAP`):

| Ports | Game Speed | Difficulty | Seen on the SS1 (OSD walked with a virtual keyboard, the bridge's "game status" log) |
|---|---|---|---|
| EDuke32 sets, Ion Fury | 44:42 | 47:45 | NAM: bit 42 set by the first line, bit 45 by the second; the game answered "Difficulty: BOOT" |
| Blood, Cryptic Passage, Redneck Rampage (both) | 49:47 | 52:50 | Blood: bits 47 and 50 |
| PowerSlave | 49:47 | - | the OSD walk changed no bit in one run (the walk or the program: open) |
| Wolfenstein 3D, the Spear of Destiny sets, Corridor 7 | 43:41 | - | Wolfenstein 3D: bit 41 |
| Strife, Doom II Master Levels (the Crispy Doom programs) | 45:43 | - | the OSD walk changed no bit in two runs (open) |

The other entries ignore the two lines (the Freedoom, SIGIL and No Rest entries run Pinedra Collection's own Doom
program). The speed change itself (the game's clock) is the hybrid build's code and was not timed on Pinedra.

The NBlood entries had no Cheats map at all until now (the launch script only took one from `NBLOOD_PND_BITMAP`,
which nothing set; the note above that the page was mapped for "the NBlood games" was wrong). Now: God mode 35, No
clipping 36, Give all = trigger 56, Next level = trigger 59 (not PowerSlave, whose 59 is Show Full Map), Infinite
ammo 39 (Blood). Next level's trigger reached Blood in a run on the SS1; the others were not walked through.

## 2026-12-16: WindyCityJess's priority items

WindyCityJess named the QOL.txt items that matter most: toggle / hold and auto-run (L3), rumble for hits and recoil, L. / R.
stick sensitivity 25 to 300 % in the OSD, quick save and load (L4 / R4), Full Screen and HQ2x by default, widescreen
and a FOV slider, motion comfort toggles, brightness / gamma / filters, auto-open doors and auto-use keys, auto-pickup,
skippable cutscenes and logos, pause anywhere, the OSD cheat menu, and settings kept per game. The work is split by
engine: this document's side has Terminator, Alien Resurrection, Alien Trilogy, SiN, Unreal Tournament, Carmageddon
and everything that exists only on Pinedra; the hybrid QOL work (`tools/qol/QOL_Status.xlsx`) has the other families and
the cores' OSD lines.

Done that night, by game (hybrid and Pinedra builds unless said):

| Game | What | Seen on the SS1 |
|---|---|---|
| Terminator SkyNET / Future Shock | Cheats page (God Mode 33, Unlimited Ammo 36, Give All, Next Level); gates open when walked up to (not the ways out of a map); the OSD's stick sensitivity lines; a damage direction marker; Game Speed (55:53) and Difficulty (60:58); quick save on L4 and quick load on R4 (the soldier, the place, the mission's progress with every visited map's kept state; on foot only, robots alive at the save start at their posts); an Options page with difficulty, FIELD OF VIEW (60 to 100) and the mission a new game starts at (those reached), kept in `xnskynet.cfg` / `xnfshock.cfg`; a jump pressed just before landing or just after an edge still counts | Pinedra: the mission, the marker under fire, both OSD lines ("xn: difficulty 0 (OSD)"), "QUICK SAVED" and the load back at the saved place, the Options page with its three rows and the field of view kept; hybrid: starts and reaches mission 1 |
| Alien Resurrection | Cheats page God Mode = no damage from enemy attacks; Difficulty field (60:58) = the damage enemies do, 50 to 200 % | Pinedra: "enemy damage 0 % (OSD: God Mode 1, Difficulty 0)"; hybrid: in play |
| Alien Trilogy | the OSD's stick sensitivity lines; Cheats page = the game's own cheats (indestructible, no clipping, unlimited ammunition, all weapons), a line already on applies at the level's start; L3 toggles sprint | Pinedra: the sprint toggle in the pad log; hybrid: in the level with God Mode, "at: OSD cheats: god 1" |
| SiN | stick sensitivity lines; Cheats page sends "god", "noclip", "wuss"; L3 toggles run; the View Bob line stills the bob and run tilt | Pinedra: "mister: OSD cheat god 1", "mister: view bob off (OSD)" |
| Unreal Tournament | stick sensitivity lines; the Cheats page on the hybrid core too (the jfSW core's) | hybrid: "mister: cheat God"; Pinedra: starts and reaches a level |
| Carmageddon (Pinedra) | buttons in the game's order once; A confirms; a race driven | yes |

Terminator has no view bob or screen shake, so "motion comfort" has nothing to switch there. Alien Trilogy's own
menu already has Field of view and Aspect ratio. Not done in these six: widescreen (all), auto-open doors in the two
Alien games, Unreal Tournament's settings kept between runs (untested), a field-of-view entry in SiN's menu.

The collection's Pinedra core text has a View Bob line (O[44]) besides Game Speed and Difficulty; the Build-engine
entries' launch script sends the three to the jfSW core's bits 55:53, 60:58 and 61, which Shadow Warrior, Corridor 8,
Rock'n Shaolin and Fate read (the hybrid QOL work's patches, rebuilt for Pinedra from its trees).

Corridor 8 on Pinedra stays on the build of 2026-12-15 17:56: the build with the Freedoom-style menu and the recorded
demo crashes there when the demo starts (a demo snapshot recorded by the hybrid program; the engine's file search
then walks a stale pointer: `findfrompath` from `kopen4load`). It does not crash on the hybrid core.

**Is the SS1 taken?** WindyCityJess keeps a file whose text says it: "Yes" = WindyCityJess is using the SS1, "No" = not; it may always
be there. `pinedra/tests/ss1_busy.sh [own marker]` (on the SS1: `/media/fat/games/dnk/ss1_busy.sh`) answers for every
test: WindyCityJess's file says Yes, another session's `/tmp/ss1_inuse.*` marker, a core other than the menu, an updater, or
the real pad active = taken.

## Checklist by port

| Item (QOL.txt) | Turok | UT | Carmageddon | Ion Fury |
|---|---|---|---|---|
| Button remapping | game (pad binds menu) | game (ini / menu) | game | game |
| Twin-stick layout, strafing | yes | yes | - | yes |
| View centering | yes (R3) | yes (R3) | - | yes (R3) |
| Free look + auto aim / aim assist | game auto aim | yes (pad aim assist) | - | built (cl_autoaim 1) |
| Inversion, sensitivity, deadzones | game (partly) | game (partly) | - | game |
| Toggle / hold, auto-run | walk toggle | | - | game |
| Rumble + intensity + off | yes (OSD Rumble line) | yes | yes | yes |
| Weapon next / previous / last | next, previous | yes (L4 / R4) | - | game |
| Quick save / quick load | yes (L4 / R4) | - (no saves) | - | yes (L4 / R4) |
| Autosaves / checkpoints | game | - | game | game |
| Launcher thumbnail, color logo | title logo (2026-12-18) | logo | menu | title |
| Widescreen / FOV | | | | game |
| Uncapped frame rate | yes | yes | 60 cap | yes |
| HUD / crosshair options | | game | game | game |
| Motion-comfort toggles | | game | | game |
| Gamma / filters | | | | game |
| Automap | game | - | game map | game |
| Skippable intros | | | | env (NOINTRO) |
| Pause anywhere | game | game | game | game |
| Mid-game difficulty | | | | |
| OSD cheat menu | yes (Cheats page of the collection's core file) | yes | yes | yes |
| Audio sliders | game | game | game | game |
| Per-game settings kept | yes | yes | yes | yes |

### By family (2026-12-14)

The ports fall into families that share their QoL code. "hybrid" = what the hybrid core's build of the game has,
carried over because the port runs that build's sources (shim, presenter or tier-2 script); "not checked" = not
looked at on Pinedra yet.

| Item (QOL.txt) | Hybrid-code ports (Wolf3D sets, Corridor 7, Strife, Master Levels, ROTT, the eight jfbuild games, Terminator, Dark Forces, OutRun, Dune II, Screamer, Moto Racer, Need for Speed, Descent) | EDuke32 sets (AWOL, NAM, WWII GI, DukePlus...) | NBlood sets (Blood, PowerSlave, Redneck, TekWar, Witchaven) | Half-Life sets | Doom sets on Pinedra's PrBoom (Freedoom, SIGIL, No Rest) |
|---|---|---|---|---|---|
| Twin-stick layout, strafing | hybrid (house layout, in the game's own button order since the bridge reorders) | yes | yes | yes | Pinedra Collection's |
| View centering | hybrid (R3 where the game looks up and down) | yes (R3) | not checked | yes (R3) | - |
| Rumble + intensity + off | hybrid (through the bridge; strength = OSD line) | yes | not checked | yes | no |
| Quick save / quick load | hybrid (L4 / R4 where the hybrid build has it) | yes (L4 / R4) | TekWar (pndsave); the others not checked | yes (L4 / R4) | game keys |
| Menus with the pad | yes (Menu OK / Back) | yes | yes | yes since 2026-12-14 | Pinedra Collection's |
| Full screen by default | yes (saved state + Collection's setting held) | yes (saved state) | yes (saved state) | yes (saved state) | yes (saved state; OSD Video page) |
| HQ2x | not on the Pinedra core (no scandoubler) | - | - | - | - |
| OSD cheat menu | Cheats page in the core since 2026-12-14; each game's entries not walked through | Give all verified in NAM | not tried | not tried | no |
| Launcher thumbnail, color logo | yes since 2026-12-18: a title screen or menu each, in the forked launcher ([pinedra/collection_launcher](../pinedra/collection_launcher/)) | yes | yes | yes | yes |
| Skippable intros | game | env (NOINTRO) | game | game | game |
| Button remapping, inversion, sensitivity, audio sliders, HUD options, automap, autosaves, difficulty | the game's own menus, not checked item by item | game | game | game | game |

Not in any family's code: target lock-on, input buffering, save states and rewind, level select beyond the games'
own, point-of-no-return warnings, fast-forward. These are engine features nobody has written for these ports.

**The OSD cheat menu** is on the SS1 since 2026-12-14: the Cheats page was written into the released core file's
OSD text with Mistral, without a new compile (`pinedra/corepatch/README.md`; our own compiles never met timing).
Through the OSD with a keyboard, Give all in NAM gave every weapon and God mode flips its trigger bit; the other
entries and the other ports' maps are still to be walked through. Pinedra Collection's own games load the 125 MHz
core file, which is not patched.

**Rumble strength and stick sensitivity** are OSD lines of the collection's own copy of the core file
(`pinedra/config/bsc/Pinedra Collection.rbf`: the released core with the text of `pinedra/corepatch/bsc_string.txt`,
Cheats, Rumble O[29:27], L. / R. Stick Sensitivity O[34:32] / O[37:35], 25 to 300 %; every entry's shortcut loads it
since 2026-12-14). The four CRT lines are not in that text: Pinedra's daemon applies Pinedra Collection's position
and flicker filter at every load, and the visible area comes through the launch scripts (`settings.sh`). The same
values can be set per entry in the forked Pinedra Config's page (a line there goes over the OSD's), which also has
Resolution, Vertical sync, Analog video and 240p. Seen on the SS1 through the OSD with a keyboard: the Rumble line
and the L. Stick line change the option word the game reads; Give all gave every weapon in NAM and in Shadow Warrior.
The Cheats page is mapped for the EDuke32 sets, Ion Fury, the NBlood games, Half-Life, the jfSW-core ports (the
Build-engine games, Rise of the Triad, the Terminator games) and the CrispyDoom-core ports (Strife, Master Levels);
not yet for Wolfenstein 3D, Corridor 7, Dark Forces, Descent and the racers.

## 2026-12-16, later: the six games item by item

Pinedra builds unless said otherwise; "seen" means on the SS1 (a log line of the game's, or a screenshot).

| Item | Terminator | SiN | Unreal Tournament | Carmageddon | Alien Trilogy | Alien Resurrection |
|---|---|---|---|---|---|---|
| OSD cheat menu | seen | seen (God, No clipping, Give all) | seen (hybrid: God) | has the Dethrace lines | seen (God) | seen (God = no enemy damage) |
| Stick sensitivity | mapped | mapped | seen (all eight values) | n/a (steering) | mapped | n/a |
| Run / sprint toggle (L3) | n/a (no run key) | seen | n/a | n/a | seen | n/a |
| Field of view | Options row, seen | OSD line, seen | OSD line, seen | no | its own menu | no |
| Widescreen (16:9 screen, Full Screen) | Options row, seen | OSD "16:9 Wide", seen | OSD "16:9 Wide", seen, same view compared | OSD "16:9 Wide"; drawn right with `MISTER_WIDE_TEST`, the OSD walk not seen | no (its Aspect ratio is a letterbox) | no |
| Auto-open doors | PC tests | n/a (doors open on touch) | n/a | n/a | seen (level 1.1.1) | no (the game code is recompiled PS1 code) |
| Quick save / load, L4 / R4 | seen | the game's own, on L4 / R4 | n/a (matches) | n/a (races) | no | no |
| Rewind | Options row, seen | no | n/a | n/a | no | no |
| Level select | Options row, seen | no | the game's own map list | the game's own race list | no | no |
| Exit warning | PC test and picture | no | n/a | n/a | no | no |
| Aim assist | Options row; PC test | no | pad aim assist (12/13) | n/a | no | no |
| Jump leniency | PC logic | no | no | n/a | no | n/a |
| Game Speed / Difficulty lines | seen | no | no | no | no | Difficulty = enemy damage, seen |
| Motion comfort | nothing to switch | View Bob line, seen | no | no | its own menu (sway, head bob) | no |
| Settings kept between runs | seen | the game's config | seen (FOV across a restart) | the game's own | its own settings.cfg | no |

Measured on the SS1 that day (each game's own log; `MISTER_FPSLOG=1` in SiN and Unreal Tournament prints the frame
rate every 10 seconds, and in Unreal Tournament the level and its most numerous actors):

| Game | Where | Result |
|---|---|---|
| Terminator SkyNET | mission 1 | 60 fps, draw 0.8 ms |
| SiN | first level, walking | 37 to 47 fps |
| Unreal Tournament | DM-Deck16][, four bots | 16 to 21 fps (hybrid core: 8 to 9) |
| Unreal Tournament | CityIntro | 0.9 fps before the timer fix, 6 to 32 after |
| Carmageddon | first race | 57 to 59 fps |
| Alien Trilogy | level 1.1.1 | 20 to 31 fps (software renderer) |
| Alien Resurrection | intro | 29.6 of its 30 fps |

The Unreal Tournament bottleneck: `UActor::Tick` fired the Timer event once for every period that had passed in a
frame, where Unreal fires it once a tick. CityIntro's smoke generators then made a puff for each period, and a slow
frame fed itself: 2300 to 5700 `UT_SpriteSmokePuff` alive and a second a frame. Found with Pinedra's own sampling
profiler (`PND_PROF=<file>`: 12-byte records of thread, pc and lr, resolved with addr2line on the unstripped
program) and the actor count in the `MISTER_FPSLOG` line.

The collection's core text gained `Field of View` (`O[47:45]`: Game's, 80, 90, 100, 110, 120, 70, 16:9 Wide). The run
scripts of SiN, Unreal Tournament and Carmageddon map it to status bits 62, 63 and 52 and set `MISTER_FOV_LINE=1`;
every other game ignores the line. An OSD choice is kept only with the OSD's Save settings.

Not done, and why: Alien Resurrection's doors and picture (its game logic is recompiled PlayStation code with no
source-level hook); Alien Trilogy's widescreen (20 to 30 fps already, and its speed work was stopped at the owner's
word); the hybrid cores' Field of View line (the cores' OSD text; bits 62, 63 and 52 are reserved for it); a look
on a real CRT / PVM, which only the owner can take.

This project was developed with the assistance of AI.

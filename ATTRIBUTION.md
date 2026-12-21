# Sources and attribution

Where every piece of code and data in these ports came from, for the GitHub notes.
Kept current as sources are added (started 2026-11-16).

## Engines and frameworks

| What | Origin | License / terms |
|---|---|---|
| Hybrid core framework (FPGA host, ARM library `mister_hybrid`, SDL2 MiSTer drivers, launcher `danik_hybrid_ports.sh`) | https://github.com/ItsDanik/Hybrid_MiSTer | GPL-3.0 (hps/ GPL-2.0-or-later) |
| EDuke32 MiSTer port (the `shared/EDuke32` core; the base of Ion Fury, NAM, WWII GI, Zombie Crisis, DukePlus, AWOL) | https://github.com/ItsDanik/EDuke32_MiSTer and its eduke32 fork https://github.com/ItsDanik/eduke32 | GPL-2.0 (EDuke32), Build license |
| EDuke32 upstream | https://voidpoint.io/terminx/eduke32 | GPL-2.0, Build license |
| Pinedra GPU driver (`libGL.so.1`, driver 0.5.82; the local patch in `shared/Hybrid_MiSTer/pinedra/driver-patches`, built from it) | https://pinedra.ai (pinedra-gpu sources, release 20261218) | LGPL-3.0 |
| jfSW MiSTer port (the `jfSW` core; its jfbuild/jfaudiolib "mister" branches are the engine under TekWar, Witchaven, Witchaven II, Corridor 8) | https://github.com/ItsDanik/jfSW_MiSTer | GPL-2.0, Build license |
| JonoF's Build engine, audio library and ports | https://github.com/jonof/jfbuild, https://github.com/jonof/jfaudiolib, https://github.com/jonof/jftekwar, https://github.com/jonof/jfwhaven, https://www.jonof.id.au/capstone/ | Build license (BUILDLIC.TXT), JonoF's terms |
| Build engine (Ken Silverman) | http://www.advsys.net/ken/buildsrc | BUILDLIC.TXT |
| libsmacker (the Smacker video player in JonoF's ports) | https://libsmacker.sourceforge.net/ | LGPL-2.1 |
| Main_MiSTer (read for the controller mapping format) | https://github.com/MiSTer-devel/Main_MiSTer | GPL-2.0 |
| SDL game controller database (the 8BitDo Pro 2 entry) | https://github.com/mdqinc/SDL_GameControllerDB | zlib |
| ItsDanik's released cores and sets (mirrored unchanged in the game folders: `_Other/dnk/*.rbf`, `_Other/*.mgl`, `games/dnk/<Engine>/`; the launcher in `shared/DanikDistribution/`; refreshed by `shared/DanikDistribution/update.py`, commit in its `manifest.txt`; ScummVM left out) | https://github.com/ItsDanik/dnk_Distribution_MiSTer (05d7030, 2026-12-06); sources in https://github.com/ItsDanik/Hybrid_MiSTer | GPL (GPL-3.0 launcher and cores; each engine's own license in its set's LICENSE files) |
| GeneralUser GS SoundFont (`shared/DanikDistribution/games/dnk/SoundFonts/`), from Danik's distribution | S. Christian Collins, https://www.schristiancollins.com/generaluser.php | its own license, `GeneralUser-GS-LICENSE.txt` next to it |

## Game sources

| Game | Origin of the source | Notes |
|---|---|---|
| Witchaven II | Capstone's WHAVEN2 source archive, re-published by Les Bird: https://lesbird.github.io/capstone/index.html (also https://github.com/willtate/whaven2 and RTCM https://rtcm.site/knowledge-base/downloads-rtcm/src-witchaven2-source) | released to hobbyists by a former Capstone programmer; Build license applies to the engine parts |
| Witchaven (JonoF's jfwhaven) | https://github.com/jonof/jfwhaven, from the Capstone source at https://rtcm.site/knowledge-base/downloads-rtcm/src-witchaven-source | |
| TekWar (JonoF's jftekwar) | https://github.com/jonof/jftekwar, from the Capstone source at https://rtcm.site/knowledge-base/downloads-rtcm/src-tekwar-source/ | |
| Corridor 8: Galactic Wars | Capstone's source (CORR8 SRC in this folder), RTCM https://rtcm.site/knowledge-base/downloads-rtcm/src-corridor8-source | unfinished 1996 game; assets from the prototype package in the same folder |
| EGwhaven (bug-fixed Witchaven I+II, ETTiNGRiNDER; consulted, not used yet) | https://rtcm.site/knowledge-base/downloads-rtcm/src-egwhaven-source, thread https://forums.duke4.net/topic/7794-egwhaven-thread-witchaven-ii-source-modification/ | author welcomes ports |
| AWOL's EDuke32 changes (r9597 + the game's additions) | https://www.moddb.com/games/awol/downloads/awol-source-code | source.zip GPL-2.0 (EDuke32) |
| DukePlus (the mod, as data) | https://github.com/jrc-16/DukePlus (DukePlus240.zip) by Deeperthought | mod data, not code |
| Witchaven II level fixes (LEVEL5, LEVEL13) | FGSFDS, https://rtcm.site/knowledge-base/downloads-rtcm/witchaven-patches/ (wh2-levelfixes-FGSFDS.zip) | map data |
| Skilander (engine "maxbuild" = JFBuild + Lua 5.3, no public source; game logic in the shipped .lua files) | https://files.scene.org/ (Hackers + Hiihtoliitto, 2024), https://demozoo.org/productions/342396/ | x86-64 binaries; decompiled with Ghidra for a binding-layer study |
| EC7Wolf 1.0-beta322 (Corridor 7: Alien Invasion on ECWolf; the `ECWolf_CORR7` set, built for the MiSTer with `games\Corridor7AlienInvasion\build-tools\`; the source with the MiSTer changes in this repository as `games\Corridor7AlienInvasion\ec7wolf`, moved in from the fork WindyCityJess/EC7Wolf branch `mister-pads` on 2026-11-30 with its history; the fork stays for the open pull request jeddhor/EC7Wolf#36) | https://github.com/jeddhor/EC7Wolf (beta304, commit ceeafa6f, 2026-11-17; tag v1.0-beta322 merged in 2026-12-08) | GPL-2.0-or-later (ECWolf, Wolf4SDL, id Software); ships no game data; the Corridor 7 CD files are WindyCityJess's own copy |
| ECWolf MiSTer port (the `ECWolf` core and its hybrid SDL2 drivers EC7Wolf runs on; its video hunks carried into EC7Wolf by patch_ec7mister.py) | https://github.com/ItsDanik/ECWolf_MiSTer, https://github.com/ItsDanik/ecwolf (branch mister) | GPL-2.0-or-later |
| NBlood MiSTer port (Danik's `NBloodD` core: Blood, Redneck Rampage, PowerSlave; rebuilt here with Blood's other Cheats lines, `games/Blood/build-tools/nblood_core_cheats.patch`, and its NBlood fork patched by `games/Blood/build-tools/patch_nblood_mister.py`) | https://github.com/ItsDanik/NBlood_MiSTer, https://github.com/ItsDanik/NBlood (branch mister); upstream https://github.com/NBlood/NBlood | GPL-2.0-or-later (NBlood GPL-2.0), Build license |
| Freedoom 0.13.0 (its DS* sound lumps replace the 67 id Software ds*.wav placeholders in the Corridor 8 set, 2026-11-17) | https://github.com/freedoom/freedoom/releases/tag/v0.13.0 | BSD 3-clause (COPYING.txt; keep the notice with the set) |
| Freedoom 0.13.0: Phase 1 and Phase 2 (`games/Freedoom`: freedoom1.wad and freedoom2.wad with their manual, credits and COPYING.txt, played in the CrispyDoom set with the Doom house pad layout, 2026-12-08) | https://github.com/freedoom/freedoom/releases/tag/v0.13.0 | BSD 3-clause (COPYING.txt, kept with the WADs); freely distributable |
| Rise of the Triad: rottexpr (the `jfSW_ROTT` set "Rise of the Triad (rottexpr)", built with `RiseoftheTriaduild-tools`) | https://github.com/LTCHIPS/rottexpr | GPL-2.0; game data is WindyCityJess's GOG copy |
| Fate (DogBone Software, the October 18, 1996 demo; the `jfSW_FATE` set, built with `games/Fate/build-tools`; the game code in `games/Fate/build-tools/src` is a C translation of Fate-RE's disassembly of FATE.EXE, `games/Fate/src`) | Fate-RE (in this repository under `games/Fate/src`: a byte-identical reconstruction of the demo's executable, with `BUILDLIC.TXT` and `GPL-2.0.TXT`) | the port under GPL-2.0, the engine under the BUILD license; the demo's data is WindyCityJess's copy, not in this repository |
| Rock'n Shaolin: Legend of the Seven Paladins 3D (planned port, `games/RocknRollShaolin/docs/PORT_PLAN.md`; the game code would be a C translation of BuildGDX's Java reimplementation, package `LSP`) | https://github.com/atsb/NuBuildGDX (archived January 2025; the LSP package is m210's, from BuildGDX) | GPL-3.0; game data is WindyCityJess's copy of the English release, not in this repository |
| Rock'n Shaolin English translation 1.1 (2019-09-25, translation and graphics by fgsfds, additional translation by tenyuhuang; WindyCityJess's game folder is this release's data) | https://github.com/fgsfds/Legend-of-the-Seven-Paladins-3D | no licence file (DBCOPYING is DOSBox's GPL); game data, not code |
| Rise of the Triad: Taradino (the `jfSW_ROTTTARA` set "Rise of the Triad (Taradino)", 2026-11-25; a fork of rottexpr by Fabian Greffrath, CMake, SDL2_mixer, libADLMIDI; the source with the MiSTer changes in this repository as `games\RiseoftheTriad\taradino`, moved in from the fork WindyCityJess/taradino branch `mister-build` on 2026-11-30 with its history) | https://github.com/fabiangreffrath/taradino (fcc17b1); fork https://github.com/WindyCityJess/taradino (deleted 2026-11-30); upstream PRs by the other session: #140 joystick buttons by instance id, #141 type punning | GPL-2.0 |

## Game descriptions (dnkLauncher Details, package/info.txt)

| Description | Source | Notes |
|---|---|---|
| TekWar (`games/TekWar`, jfSW_MiSTer `package/info.txt`, 2026-12-04) | RTCM Knowledge Base, "TekWar" by Corvin and Hank: https://rtcmsite.neocities.org/knowledge-base/build-games/tekwar | facts only, rewritten in our own words |
| Duke Nukem 3D (`DN3D`, EDuke32 `package/info.txt`, 2026-12-04) | RTCM Knowledge Base, "Duke Nukem 3D" by Corvin: https://rtcmsite.neocities.org/knowledge-base/build-games/duke-nukem3d | facts only, rewritten in our own words |
| In-game Help pages, TekWar (Options > HELP / F1, `games/TekWar/games/dnk/jfSW_TEKWAR/help/`, 21 pages, 2026-12-04) | Text: facts of RTCM's TekWar page (above) in our own words. Pictures: RTCM's screenshots, sprites and logo from that page (https://rtcmsite.neocities.org/images/game-tekwar/...), kept in `tools/MiSTer_Tools/tools/rtcm_help/images/tekwar/` | every page carries RTCM's credit; the first page thanks Corvin and Hank by name. Made by `tools/MiSTer_Tools/tools/rtcm_help/make_help_pages.py` (font: Cozette, MIT, `shared/Hybrid_MiSTer/assets/cozette.bdf`) |
| In-game Help pages, Duke Nukem 3D (main menu Help / F1, after the game's own two pages; `shared/EDuke32/package/games/EDuke32/help/`, 20 pages, 2026-12-04) | Text: facts of RTCM's Duke Nukem 3D page (above) in our own words. Pictures: RTCM's screenshots (including the LameDuke beta), sprites and logo from that page (https://rtcmsite.neocities.org/images/game-duke3d/...), kept in `tools/MiSTer_Tools/tools/rtcm_help/images/duke-nukem3d/` | same; the first page thanks Corvin by name. The box-cover scans on both pages were not used |
| Witchaven (`WHAVEN` in jfSW_MiSTer `package/info.txt`; in-game Help after the game's ten screens, `games/Witchaven/games/dnk/jfSW_WHAVEN/help/`, 20 pages, 2026-12-04) | RTCM Knowledge Base, "Witchaven" by Corvin, Hank and ETTiNGRiNDER: https://rtcmsite.neocities.org/knowledge-base/build-games/witchaven; pictures from https://rtcmsite.neocities.org/images/game-witchaven/... in `tools/MiSTer_Tools/tools/rtcm_help/images/witchaven/` | facts in our own words; RTCM credited on every page, the three authors by name on the first. Game side: `games/Witchaven/build-tools/patch_whhelp.py` |
| Redneck Rampage Rides Again (NBloodD rednukem, Help after the game's pages; `games/Blood/games/dnk/NBloodD/help/RRRA/`, 19 pages, 2026-12-04) | RTCM Knowledge Base, "Redneck Rampage Rides Again" by Corvin and Hank: https://rtcmsite.neocities.org/knowledge-base/build-games/redneck-rampage-ra; pictures in `tools/MiSTer_Tools/tools/rtcm_help/images/redneck-rampage-ra/` | facts in our own words, RTCM credited on every page. Game side: `games/Blood/build-tools/patch_nbloodhelp.py` |
| Blood and Cryptic Passage (NBloodD nblood-bin, HELP after the game's four; `.../NBloodD/help/BLOOD/`, 22 pages) | RTCM, "Blood" by Corvin: https://rtcmsite.neocities.org/knowledge-base/build-games/blood; pictures in `images/blood/` | same |
| PowerSlave (NBloodD pcexhumed, a new HELP menu item; `.../NBloodD/help/EX/`, 19 pages) | RTCM, "PowerSlave" by Corvin, Hank and -=CHE@TER=-: https://rtcmsite.neocities.org/knowledge-base/build-games/powerslave; pictures in `images/powerslave/` | same |
| NAM (`games/NAM/games/dnk/EDuke32_NAM/help/`, 18 pages) | RTCM, "NAM" by Corvin: https://rtcmsite.neocities.org/knowledge-base/build-games/nam; pictures in `images/nam/` | same; game side `shared/EDuke32/build-tools/patch_rtcmhelp.py` |
| WWII GI and Platoon Leader (`games/WWIIGI/games/dnk/EDuke32_WW2GI/help/`, `.../EDuke32_PLATOONL/help/`, 18 pages) | RTCM, "WWII GI" by Corvin: https://rtcmsite.neocities.org/knowledge-base/build-games/wwii-gi; pictures in `images/wwii-gi/` | same |
| Extreme Paintbrawl (`games/ExtremePaintbrawl/games/dnk/EDuke32_PAINTBRAWL/help/`, 12 pages; Help back in its menu, PAINT.CON LOGO_FLAGS) | RTCM, "Extreme Paintbrawl" by Corvin and Hank: https://rtcmsite.neocities.org/knowledge-base/build-games/paintbrawl; pictures in `images/paintbrawl/` | same |
| Fate (`games/Fate/games/dnk/jfSW_FATE/help/`, 18 pages; while paused, left / right) | RTCM, "Fate" by Corvin and Hank: https://rtcmsite.neocities.org/knowledge-base/build-games/fate; pictures in `images/fate/` | same; game side `games/Fate/build-tools/src/fate.c` |
| Shadow Warrior (jfSW, the Cool Stuff / F1 screens before the port credits; `games/ShadowWarrior/jfSW_MiSTer/package/games/jfSW/help/`, 25 pages, 2026-12-04) | RTCM, "Shadow Warrior" by Corvin: https://rtcmsite.neocities.org/knowledge-base/build-games/shadow-warrior; pictures in `tools/MiSTer_Tools/tools/rtcm_help/images/shadow-warrior/` | facts in our own words, RTCM credited on every page; game side `games/ShadowWarrior/build-tools/patch_swhelp.py` |
| Witchaven II (`WHAVEN2`, same files; `games/Witchaven2/games/dnk/jfSW_WHAVEN2/help/`, 19 pages, 2026-12-04) | RTCM Knowledge Base, "Witchaven II" by Corvin, Hank and ETTiNGRiNDER: https://rtcmsite.neocities.org/knowledge-base/build-games/witchaven2; pictures in `tools/MiSTer_Tools/tools/rtcm_help/images/witchaven2/` | same; box covers not used |

## Everything written for these ports

The patches and scripts in each game's `build-tools\` folder (patch_*.py, port_*.py, q_*.sh,
sosemu.c, c8port.c, padsim.c, padprobe.c and the rest) were written in this project (WindyCityJess
Anderson with Claude, 2026-11) and can be released under GPL-2.0-or-later alongside the engines
they modify; the Build license terms (BUILDLIC.TXT) apply to everything derived from Ken
Silverman's engine and must ship with any release.

## Electric Highways (set EDuke32_EHIGHWAYS, 2026-11-19)
- Electric Highways by Zykov Eddy (lead developer, http://eddyprojects.blogspot.ru/) and Xitilon (music), 2015, a free
  EDuke32 game (released on Steam and itch.io free of charge). The copy in `games\ElectricHighways\` is WindyCityJess's own; its
  License folder holds buildlic.txt and GNU.TXT (GPL-2.0 for the EDuke32 part). The set carries the game data as the
  game ships it (free) plus our mister/ ART pack of its PNG textures (build-tools/pack_art.py) and the engine entry
  (build-tools/patch_ehighways.py).

## Borg Nukem (set EDuke32_BORGNUKEM, 2026-11-19)
- Borg Nukem by Kef_Nukem and 4of10 (Cool Software), 2002, a free Duke Nukem 3D total conversion.
  Home page as given in its readme: http://borgn.totalconversions.com (the download was
  http://www.fileplanet.com/dl/dl.asp?/planetduke/kef/borgnukem.exe, 20 MB); the Low Quality Patch
  (GAMELOW.con, 2002-05-26) by the same authors. The copy in `games\BorgNukem\BN\` is WindyCityJess's own. The game
  data is not redistributed with the add-on; the set carries only the engine, grpinfo, launcher and logo.

## Extreme Paintbrawl (set EDuke32_PAINTBRAWL, 2026-11-19, experiment)
- Extreme Paintbrawl by Creative Carnage LLC (CON scripts by Carlos Cuello), published by Head Games
  Publishing, 1998 (commercial; WindyCityJess's own copy in `games\ExtremePaintbrawl\`). Nothing of the game is
  redistributed with the add-on.

## Plunder & Pillage (set EDuke32_PLUNDER, 2026-11-19)
- Plunder & Pillage demo v1.0 and update v1.01b by Jesse Petrilla / Petrilla Enterprises, 2001 (free
  demo; site given in its readme: http://pe.filetap.com). WindyCityJess's copy in `games\PlunderandPillage\`. Nothing
  of the game is redistributed with the add-on.

## Age of Evil (set EDuke32_AGEOFEVIL, 2026-11-19)
- Age of Evil, a Duke Nukem 3D Atomic total conversion (authors not named in its Evil.txt; the CON
  headers are 3D Realms' 1.4 scripts). WindyCityJess's copy in `games\AgeofEvil\`. The add-on ships only the packer,
  engine entry, launcher and logo.

## Liquidator (set EDuke32_LIQUIDATOR, 2026-11-19)
- Liquidator (A.B.T. / Partizan Software, published by Akella, 1998); the modern-port pack v1.5
  (2025-10-02) by fgsfds and Dzierzan, https://github.com/fgsfds/Liquidator-3D. WindyCityJess's copy in
  `games\Liquidator\`. The pack is not redistributed with the add-on.

## Skilander (set jfSW_SKILANDER, 2026-11-19)
- Skilander by Hackers (with Hiihtoliitto), 2024, released on scene.org (the copy in `games\Skilander\`
  is WindyCityJess's; `legal\hackerslic.txt`: all game code and map data copyright Hackers 2024). The
  Windows host maxbuild.exe (JFBuild-based, no public source) was decompiled with Ghidra 12.1.4 to
  write a replacement host; the binary itself is not used or redistributed.
- Lua 5.3.6, https://www.lua.org/ftp/lua-5.3.6.tar.gz (MIT), built into the host.
- JonoF's jfbuild (ItsDanik's MiSTer branch, as under the Witchaven/TekWar ports) and the KDM
  sound engine of its kenbuild (Ken Silverman, BUILDLIC; C port by Jonathon Fowler).
- Extreme Paintbrawl set (2026-11-19): `build-tools/duke_quotes.con`, `duke_defines.con`, `duke_gamestartup.con` are
  lines extracted from Duke Nukem 3D Atomic's USER.CON (3D Realms, duke3d.grp); the fonts in TILES015.ART are rendered
  with Pillow's default font; the menu screen and logo come from the game's own back24.bmp.

- Crispy Doom for the MiSTer (2026-11-19): https://github.com/ItsDanik/CrispyDoom_MiSTer (the core, build
  scripts) with its submodules https://github.com/ItsDanik/crispy-doom (branch mister) and
  https://github.com/ItsDanik/Hybrid_MiSTer; cloned to ~/ionfury/third/CrispyDoom_MiSTer for the d-pad rebuild.

- Duke Nukem 3D Nude Patch 0.91 (2026-11-20): by fgsfds (https://twitter.com/fgsfds228), released 2020-05-03,
  with art credited to Pigeon (Duke Nukem XXX) and Dan Reames (Duke Nudes X); unpacked in DukeNukem3D/nude and
  repacked as DukeNukem3D/games/dnk/EDuke32/autoload/dukexxx.zip (the DEF-referenced tiles only). Loaded by the
  base EDuke32 set's autoload folder; not part of any pull request.

- Ghidra LX/LE loader (2026-11-20): oshogbo/ghidra-lx-loader 1.7, https://github.com/oshogbo/ghidra-lx-loader
  (Apache 2.0; release asset ghidra_12.0.4_PUBLIC_20260420.zip), installed by hand as
  ghidra_12.1.4_PUBLIC\Ghidra\Extensions\LX (lib\LX.jar from the release's src.jar, extension.properties version
  set to 12.1.4). Used to read Extreme Paintbrawl's DOS/4GW engine/game.exe; nothing from it is redistributed.
- Extreme Paintbrawl season (2026-11-20): the rules (tag $75/100 points, flag $1000/600, $250 a match, the four
  Sheridan markers at $100/$400/$500/$600, paint $1 a ball, GAME.DAT/RETURN.DAT layouts, the flag markers tiles
  3744/3747) were read from the game's own engine/game.exe (Creative Carnage, 1998) with Ghidra and the LX loader,
  and from PaintBrawl.exe's strings and form resources; rebuilt as CON in build-tools/make_pbseason.py. No code
  or data from either executable is redistributed.

## Forks on GitHub (github.com/WindyCityJess, 2026-11-23)

Every upstream tree the MiSTer work touches is forked under WindyCityJess's account; each fork's GitHub page
carries the "forked from" link, and its description and homepage name the upstream. Branch
`mister-pads` is the pull-request branch (the change set on top of the commit the cores were built
from); branch `mister-build`, where it exists, is the exact WSL build tree (`~/ionfury`), including
the superprojects' submodule pointers; their `.gitmodules` name the forks, with each upstream URL as a
comment above its entry (WindyCityJess approved the fetch from the forks, 2026-11-24). The d-pad changes (d-pad
strafes, right stick turns) are WindyCityJess's preference, not fixes: they stay on `mister-build` and are in no
pull request.

| Fork | Upstream | Branches | Pull request |
|---|---|---|---|
| https://github.com/WindyCityJess/eduke32 | https://github.com/ItsDanik/eduke32 (branch mister; from https://voidpoint.io/terminx/eduke32) | mister-pads, ww2gi-knife, mister-build | https://github.com/ItsDanik/eduke32/pull/1 (Round 1 change set), https://github.com/ItsDanik/eduke32/pull/2 (WWII GI knife) |
| https://github.com/WindyCityJess/Hybrid_MiSTer | https://github.com/ItsDanik/Hybrid_MiSTer | mister-pads (on 96756c8), mister-build (on Danik's main) | https://github.com/ItsDanik/Hybrid_MiSTer/pull/1 |
| https://github.com/WindyCityJess/EDuke32_MiSTer | https://github.com/ItsDanik/EDuke32_MiSTer | mister-pads (game list), mister-build | https://github.com/ItsDanik/EDuke32_MiSTer/pull/1 |
| https://github.com/WindyCityJess/ecwolf (deleted 2026-12-16; the tree in this repository as `games\Wolf3D\ecwolf`, without history) | https://github.com/ItsDanik/ecwolf (branch mister; from https://bitbucket.org/ecwolf/ecwolf) | mister-build | none (the d-pad strafes: preference, not shared) |
| https://github.com/WindyCityJess/ecwolf_MiSTer (deleted 2026-12-16; the tree in this repository as `games\Wolf3D\ecwolf_MiSTer`, without history or the release zips) | https://github.com/ItsDanik/ecwolf_MiSTer | mister-pads (game list), mister-build | https://github.com/ItsDanik/ecwolf_MiSTer/pull/1 |
| https://github.com/WindyCityJess/EC7Wolf | https://github.com/jeddhor/EC7Wolf | mister-pads | https://github.com/jeddhor/EC7Wolf/pull/36 |
| https://github.com/WindyCityJess/crispy-doom (deleted 2026-11-30) | https://github.com/ItsDanik/crispy-doom (branch mister; from https://github.com/fabiangreffrath/crispy-doom) | mister-build | none (the d-pad strafes, right stick turns: preference, not shared) |
| https://github.com/WindyCityJess/CrispyDoom_MiSTer (deleted 2026-11-30) | https://github.com/ItsDanik/CrispyDoom_MiSTer | mister-build | none |
| https://github.com/WindyCityJess/jfSW_MiSTer | https://github.com/ItsDanik/jfSW_MiSTer | mister-pads | https://github.com/ItsDanik/jfSW_MiSTer/pull/1 |
| https://github.com/WindyCityJess/jfbuild | https://github.com/ItsDanik/jfbuild | mister-pads | https://github.com/ItsDanik/jfbuild/pull/1 |
| https://github.com/WindyCityJess/jfwhaven (the source also in this repository as `Witchavenjfwhaven`, moved in 2026-11-30 with its history) | https://github.com/jonof/jfwhaven | mister-pads | https://github.com/jonof/jfwhaven/pull/2 |
| https://github.com/WindyCityJess/Hybrid_MiSTer (also in this repository as `shared\Hybrid_MiSTer\`, moved in 2026-11-30 with its history; `games\Turok\hybrid`, `games\UnrealTournament\hybrid` and `shared\EDuke32\hybrid` link to it) | https://github.com/ItsDanik/Hybrid_MiSTer | mister-pads | https://github.com/ItsDanik/Hybrid_MiSTer/pull/1 |
| https://github.com/WindyCityJess/jfSW_MiSTer (the tree also in this repository as `games\ShadowWarrior\jfSW_MiSTer`, merged in 2026-11-30 without history or the release zips) | https://github.com/ItsDanik/jfSW_MiSTer | mister-pads | https://github.com/ItsDanik/jfSW_MiSTer/pull/1 |
| https://github.com/WindyCityJess/CrispyDoom_MiSTer (deleted 2026-11-30) and https://github.com/WindyCityJess/crispy-doom (deleted 2026-11-30) (the trees also in this repository as `games\Doom\` and `games\Doom\crispydoom` (the folder was CrispyDoom until 2026-11-30), merged in 2026-11-30 without history or the release zips) | https://github.com/ItsDanik/CrispyDoom_MiSTer, https://github.com/ItsDanik/crispy-doom | mister-build | none |
| https://github.com/WindyCityJess/EDuke32_MiSTer and https://github.com/WindyCityJess/eduke32 (the trees also in this repository as `shared\EDuke32\` and `shared\EDuke32\eduke32`, merged in 2026-11-30 without history or the release zips) | https://github.com/ItsDanik/EDuke32_MiSTer, https://github.com/ItsDanik/eduke32 | mister-pads | EDuke32_MiSTer#1, eduke32#1, eduke32#2 |
| https://github.com/WindyCityJess/jftekwar (the source also in this repository as `games\TekWar\jftekwar`, moved in 2026-11-30 with its history) | https://github.com/jonof/jftekwar | mister-pads | https://github.com/jonof/jftekwar/pull/7 |
| https://github.com/WindyCityJess/jfwhaven2 (deleted 2026-12-16), https://github.com/WindyCityJess/jfcorr8 (deleted 2026-11-30) (own repositories; jfwhaven2 in this repository as `games\Witchaven2\jfwhaven2`, moved in 2026-12-16 with its history; jfcorr8 also in this repository as `games\Corridor8GalacticWars\jfcorr8`, moved in 2026-11-30 with its history) | https://github.com/jonof/jfwhaven layout, ItsDanik/jfSW_MiSTer | main | none (new trees) |

## Source ports built as hybrid-core programs (2026-11-24/25)

| Game | Port / source | URL | License | Set on the SS1 |
|---|---|---|---|---|
| Rise of the Triad: Dark War | rottexpr (LTCHIPS), with jfaudiolib's MiSTer MIDI driver from JonoF's jfsw tree; the source with the MiSTer changes in this repository as `games\RiseoftheTriad\rottexpr` (moved in from the fork WindyCityJess/rottexpr branch `mister-build` on 2026-11-30 with its history) | https://github.com/LTCHIPS/rottexpr | GPL-2.0 | jfSW_ROTT (jfSW core) |
| OutRun | CannonBall (djyt); the source with the MiSTer changes in this repository as `games\OutRun\cannonball` (moved in from the fork WindyCityJess/cannonball branch `mister-build` on 2026-11-30 with its history); the older upstream snapshot in Outrun\source; cannonball-dx (Endprodukt) and cannonball-se (J1mbo) looked at, not used (OpenGL ES only) | https://github.com/djyt/cannonball, https://github.com/Endprodukt/cannonball-dx, https://github.com/J1mbo/cannonball-se | djyt's non-commercial license (docs/license.txt) | ReNFS_OUTRUN (ReNFS core) |
| Dune II | OpenDUNE master (ebea79a, 2026-09-30); the source with the MiSTer changes in this repository as `games\Dune2\opendune` (moved in from the fork WindyCityJess/OpenDUNE branch `mister-build` on 2026-11-30 with its history) | https://github.com/OpenDUNE/OpenDUNE | GPL-2.0 | ECWolf_DUNE2 (ECWolf core) |
| Turok: Dinosaur Hunter | turok-port (colbyshores; the PC/3DS port of the Nintendo 64 engine source, Fast3D to OpenGL/SDL; the player supplies the ROM), as a hybrid core of its own scaffolded from Hybrid_MiSTer's template (`games/Turok`, 2026-11-29; runs on its own Quartus-built core on the SS1 since 2026-11-30, see Turok/docs/STATUS.md) | https://github.com/colbyshores/turok-port (da8f3ae); the engine with the MiSTer backend in this repository as `games/Turok/turok` (moved in from the fork https://github.com/WindyCityJess/turok-port (deleted 2026-11-30), branch `mister`, 2026-11-30, with its history; the fork is not updated any more); https://github.com/ItsDanik/Hybrid_MiSTer (17d254d, submodule `games/Turok/hybrid`); core from https://github.com/MiSTer-devel/Template_MiSTer | turok-port: MIT (the license file was added upstream after da8f3ae; checked 2026-12-08); launcher GPL-3.0; FPGA core GPL-2.0 | none yet (its own `games/Turok` core, not the ECWolf/jfSW ones) |
| Unreal Tournament | Surreal Engine (Magnus Norddahl, Lupert Everett and contributors; a reimplementation of Unreal Engine 1; the player supplies the game, v436), forked with a software render device and a GPU-free `MISTER_HYBRID` build, as a hybrid core of its own scaffolded from Hybrid_MiSTer's template (`games/UnrealTournament`, 2026-11-29; builds for ARM and passes its render test, not yet run with game data or on a MiSTer, see UnrealTournament/docs/BACKLOG.md). Written mainly with AI assistance: per upstream's NO-AI Code Rule it stays in the fork, no pull request | https://github.com/dpjudas/SurrealEngine (03b4682); the engine with the MiSTer changes in this repository as `games/UnrealTournament/surrealengine` (moved in from the fork https://github.com/WindyCityJess/SurrealEngine_MiSTer (deleted 2026-11-30), branch `mister` c0ddd2b, 2026-11-30, with its history; the fork is not updated any more; its branch `main` was this folder's content); https://github.com/ItsDanik/Hybrid_MiSTer (17d254d, submodule `games/UnrealTournament/hybrid`); core from https://github.com/MiSTer-devel/Template_MiSTer | Surreal Engine: zlib-style (UnrealTournament/surrealengine/LICENSE.md, with its third-party parts); framework GPL-3.0 (hps/ GPL-2.0-or-later); core GPL-2.0; scripts and notes GPL-3.0 | the fork's `mister` branch: software render device, `MISTER_HYBRID` build, SDL audio, gamepad, ARMv7 NEON fix (its own `SurrealEngine` core) |
| Boost headers (CannonBall's property_tree/crc/algorithm) | Boost 1.86.0 | https://archives.boost.io/release/1.86.0/source/ | BSL-1.0 | (build only, ~/ionfury/third/dl/boost) |
| Terminator (SkyNET / Future Shock): the file formats and game logic the engine (`games/Terminator/engine`, own C) follows | https://github.com/nautilusbits/skynet-sdl (C#; docs/formats, docs/game-logic, data/tables) | MIT | jfSW_SKYNET, jfSW_FSHOCK (2026-12-06) |
| Terminator (SkyNET / Future Shock) port reference | https://github.com/nautilusbits/skynet-godot | GPL-3.0 | the formats and the rules of the XnGine games, for Terminator/ (2026-12-04) |
| Dark Forces | The Force Engine (luciusDXL and contributors) as ItsDanik's MiSTer port has it: the engine source in this repository as `games/DarkForces/theforceengine`, exported unchanged from commit ef956c7bdd2277b4624bd1c003b99318c0b6b904 (branch `mister`, "MiSTer: controller rumble"; the submodule of the release TheForceEngine_20261028 and of TheForceEngine_MiSTer 74aa7a5), without the Windows libraries, SoundFonts, PDFs and test replays (2026-12-08). WindyCityJess's changes are patch scripts in `games/DarkForces/build-tools` (quick detonator, house layout, stick dead zone, pad quick save), applied by `tfe_build.sh` | https://github.com/ItsDanik/TheForceEngine (branch `mister`, from https://github.com/TheForceEngine/TheForceEngine); https://github.com/ItsDanik/TheForceEngine_MiSTer (74aa7a5, its build scripts, toolchain and core; not copied here) | GPL-2.0 (theforceengine/LICENSE) | TheForceEngine (Danik's core, unchanged; only the program is replaced) |

## Cores rebuilt with the Gamma line (2026-12-08)

The OSD's *Gamma* line (status bits 112:110; `shared/Hybrid_MiSTer/rtl/hybrid_gamma.sv`, its README "Video modes")
in ItsDanik's released cores, whose sources are not in this repository. Each is a local clone in
`C:/Users/Jess/Home/Claude/cores/<Name>_MiSTer` (not a GitHub fork), on a branch `gamma` made at the commit
of the release that is installed (the rbf in that commit's release zip has the same MD5 as the one from
https://github.com/ItsDanik/dnk_Distribution_MiSTer 05d7030), with its own `hybrid/` submodule at that commit.
The only change: `core/<Name>.sv` (the line after *Scandoubler Fx*, the module before `video_mixer`),
`core/files.qip`, and `core/rtl/hybrid_gamma.sv` / `.hex` copied in (`shared/Hybrid_MiSTer/tools/add_gamma.py --local`).
The programs on the ARM stay Danik's, unchanged. License as the cores: GPL-3.0 (framework), GPL-2.0 (MiSTer `sys/`).

| Core | Origin | Commit (the release) | hybrid/ |
|---|---|---|---|
| ChocolateQuake | https://github.com/ItsDanik/ChocolateQuake_MiSTer | 5c7fcabb09289683c907efb5a00a7cf211acc539 (ChocolateQuake_20261028) | 1498830 |
| DXXRebirth | https://github.com/ItsDanik/DXXRebirth_MiSTer | 18a806ab856d40f7cadec0256f48604edcb58c88 (DXXRebirth_20261028) | 1498830 |
| Dethrace | https://github.com/ItsDanik/Dethrace_MiSTer | 98f5eb04571ead88949af94db44910be6a095278 (Dethrace_20261028) | 1498830 |
| MIDIPlayer | https://github.com/ItsDanik/MIDIPlayer_MiSTer | aa48964502ea2846f5dafe8927cb01de783ebe96 (MIDIPlayer_20261028) | a95dbb2 |
| OpenMotoRacer | https://github.com/ItsDanik/OpenMotoRacer_MiSTer | 5285f32944b7468b2ca2193c1b32a4831721e939 (OpenMotoRacer_20261104) | ce6934d |
| OpenScreamer | https://github.com/ItsDanik/openscreamer_MiSTer | eaafdabcc7a9f12bfa53c4bca4f739fa9c08f53c (OpenScreamer_20261028) | 1498830 |
| ReNFS | https://github.com/ItsDanik/ReNFS_MiSTer | 579619b251d07c1d621fd51790814b92794faf99 (ReNFS_20261028) | a95dbb2 |
| TheForceEngine | https://github.com/ItsDanik/TheForceEngine_MiSTer | 6e0fd5e2bc815c335637000e61d3633eadbb9d99 (TheForceEngine_20261028) | 1498830 |
| Xash3D | https://github.com/ItsDanik/Xash3D_MiSTer | e55f1713854a4a7685846eb3d249648141d5ff6f (Xash3D_20261028) | 1498830 |
| YQuake2 | https://github.com/ItsDanik/YQuake2_MiSTer | 21a53036db68606341262e91b16cd538539e911b (YQuake2_20261028) | 1498830 |
| NBloodD (the clone of 2026-12-02 with Blood's Cheats lines, see above) | https://github.com/ItsDanik/NBlood_MiSTer | 05efbfea738585153d72d29b5731934cdf4fd5a6 plus `games/Blood/build-tools/nblood_core_cheats.patch` | 96756c8 |
| ECWolf (the clone with Dune II's Cheats lines) | https://github.com/ItsDanik/ecwolf_MiSTer | 50bcc8d97d147046c1fb0c2e0c968cf47c12fca9 (WindyCityJess's commit on Danik's tree) | 96756c8 |

## Start logos set in free fonts (2026-12-08)
The purple-screen logos of Turok, Rise of the Triad (both sets), Terminator: SkyNET and Future Shock, Dune II, OutRun,
Fate, Rock'n Shaolin and DukePlus are our own typesetting, not the games' art: `tools/logos/make_typeset_logos.py`
(WindyCityJess, written with AI assistance) sets each title in one of the fonts below and adds the color, outline,
bevel and shadow; the PNGs are in each game's `package/logos/`. The fonts come from Google Fonts
(https://github.com/google/fonts, `ofl/<name>/`), unmodified, under the SIL Open Font License 1.1, and are kept in
`tools/logos/fonts/` with each font's `OFL.txt`.

| Font | Used for | Copyright (from its OFL.txt) |
|---|---|---|
| Cinzel Decorative Black | TUROK | Natanael Gama, 2012 (Reserved Font Name "Cinzel") |
| Cinzel (variable, weight 800-900) | DINOSAUR HUNTER; DUNE II, THE BUILDING OF A DYNASTY | The Cinzel Project Authors, 2020 |
| Russo One | RISE OF THE | Jovanny Lemonad, 2011-2012 (Reserved Font Name "Russo") |
| Black Ops One | TRIAD | The Black-Ops Project Authors, 2022 |
| Orbitron (variable, weight 800-900) | TERMINATOR, SKYNET, FUTURE SHOCK | The Orbitron Project Authors, 2018 (Reserved Font Name "Orbitron") |
| Racing Sans One | OUT RUN | Pablo Impallari, Rodrigo Fuenzalida, 2012 (Reserved Font Name "Racing Sans") |
| Metal Mania | FATE | Open Window, 2012 (Reserved Font Name "Metal Mania") |
| Bangers | ROCK'N SHAOLIN, LEGEND OF THE SEVEN PALADINS | The Bangers Project Authors, 2010 |
| Bungee | DUKE PLUS | The Bungee Project Authors, 2023 |

| Dethrace (Carmageddon, `games/Carmageddon/dethrace/`: a copy, changed for speed) | https://github.com/ItsDanik/Dethrace_MiSTer 93b7bd4ff1e40e2f8674c63f6fd6c7fd1f72eaf3, with its submodules https://github.com/ItsDanik/dethrace 9ce433e4eb7bf8cd21152efe26db5cd6756aa27b (branch mister, a fork of https://github.com/dethrace-labs/dethrace), https://github.com/ItsDanik/BRender-v1.3.2 df0c9a14d4a147e24b2cde4f00e7dabab1712c15, https://github.com/ItsDanik/Hybrid_MiSTer 96756c8864f8b670f0e66c476a855111b4f482d0 (2026-12-08) | GPL-3.0 (dethrace), MIT (BRender), GPL-3.0 / GPL-2.0 (framework); releases/ and build/ left out |

## Xash3D (Half-Life) engine, forked for the menus' speed (2026-12-08)
`games/HalfLife/xash3d/` is a copy of Danik's core tree with the engine's own sources, and the engine changed in
`ref/soft` (the software renderer's 2D drawing; `games/HalfLife/README.md`). Everything else is his, unchanged.
Not copied: the engine's `3rdparty/`, `android/` and `Documentation/`, and the `hybrid/` and `hlsdk/` submodules
(their commits below and in `xash3d/SUBMODULES.txt`). Licenses as upstream: GPL-3.0 (Xash3D FWGS and the core tree),
the Half-Life SDK license for hlsdk.

| Part | Origin | Commit |
|---|---|---|
| Core tree (Xash3D_MiSTer) | https://github.com/ItsDanik/Xash3D_MiSTer | 936c92680729192d7597832d602b5562f24331a8 (main; the release Xash3D_20261028 is e55f171, docs only since) |
| Engine (xash3d-fwgs, branch mister) | https://github.com/ItsDanik/xash3d-fwgs (a fork of https://github.com/FWGS/xash3d-fwgs) | 459b6407f3aa7abaf223092d0883ba7a2cd43c9c, plus `games/HalfLife/xash3d/xash3d-menu-caches.patch` |
| Games' libraries (hlsdk-portable) | https://github.com/ItsDanik/hlsdk-portable | 6c168fc79d95c8ffb934fa37aaafbbd424e03c1a (unchanged, not rebuilt: the SS1 keeps Danik's) |
| Framework (Hybrid_MiSTer) | https://github.com/ItsDanik/Hybrid_MiSTer | 96756c8864f8b670f0e66c476a855111b4f482d0 (the static SDL2 and its hybrid library of the build) |

## Gunman Chronicles (Pinedra, 2026-12-18)

The game's own libraries (`gunman.dll`, `client.dll`) are Windows x86 with no released source: the Pinedra build runs
an open reconstruction of them instead, built for ARM by `games/GunmanChronicles/pinedra/build_gamelibs.sh` (the
built libraries are in `games/GunmanChronicles/games/dnk/Xash3D/rewolf/`; the sources are not copied here, only the
patch script `pinedra/patch_arm.py`).

| What | Origin | License / terms |
|---|---|---|
| Gunman Chronicles SDK (the game logic, reconstructed) | https://github.com/hammermaps/halflife-updated-gunman, branch `gunman`, 68430b31f61e48f778026c230e2c8a7b56fcf8bf (2026-12-18), based on https://github.com/twhl-community/halflife-updated | Half-Life SDK license (Valve) |
| FreeVGUI (VGUI1, linked into the client) | https://github.com/FWGS/freevgui, the copy in the engine tree's `3rdparty/freevgui` (ItsDanik/xash3d-fwgs, as above) | BSD-3-Clause |
| Engine | the Half-Life Pinedra build (`games/HalfLife/pinedra`, Xash3D FWGS) | GPL-3.0 |
| Gunman Chronicles (game data, CD music, demo levels, multiplayer maps) | Rewolf Software / Sierra, 2000; the player's own copy | not included |

## Smash T.V. (set jfSW_SMASHTV, 2026-12-18)

Nothing of the game or of the port it is built from is in this repository: only our build scripts, launcher, menu
entry and `games/SmashTV/build-tools/fastdiv.c`.

| What | Origin | License / terms |
|---|---|---|
| Smash T.V. Enhanced (the recompilation the program is built from, on the player's PC, from the player's ROM set) | https://github.com/meathax/smashport (v1.0.31), by Meathax | no license; its README grants no right to redistribute the game or the built player: not copied here |
| Smash T.V. (arcade, rev 8.00) | Williams Electronics Games, Inc.; the player's own MAME `smashtv.zip` | not included |
| Cheat definitions (Infinite Lives, Infinite Ammo, Invincibility) | MAME cheat collection (Pugsy), `smashtv.xml`; the older `cheat.dat` as in https://github.com/libretro/mame2003-plus-libretro/blob/master/metadata/cheat.dat | facts (addresses and values), re-implemented |
| The player process's structure (`ROBO.EQU`, `SHOTS.ASM`), read for the cheats | https://github.com/historicalsource/smashtv | read only, nothing copied |
| Wave slot addresses, read for the Next Level cheat | https://github.com/atomic14/smashtv | read only |

## Pinedra launcher pictures (2026-12-18)

The 640 x 480 pictures in `shared/Hybrid_MiSTer/pinedra/collection_launcher/pictures/`. The source of every picture
replaced on 2026-12-18 is in `SOURCES.tsv` in that folder; the others are captures of the ports on the MiSTer.

| What | Source | Terms |
|---|---|---|
| Title screens and logos of DOS games (Descent, SIGIL, Wolfenstein 3D, Spear of Destiny, Blood, Cryptic Passage's logo, Dark Forces, Liquidator, The Need for Speed SE, SkyNET, Redneck Rampage Rides Again, WWII GI, PowerSlave, the Master Levels logo) | https://github.com/libretro-thumbnails/DOS and https://github.com/libretro-thumbnails/DOOM (`Named_Titles`, `Named_Logos`) | the games' own art, the rights are their publishers'; scaled to 640 x 480 |
| Logos and key art (Half-Life, Opposing Force, Blue Shift, Descent II, Screamer, Screamer 2, SiN, Shadow Warrior, Redneck Rampage, Unreal Tournament's backdrop) | the games' Steam store pages (`cdn.cloudflare.steamstatic.com/steam/apps/<id>/logo.png`, `library_hero.jpg`; the ids are in `SOURCES.tsv`) | the publishers' art; logo set over the art, cut to 4:3 |
| Backdrops of Twin Dragon and Wanton Destruction | Shadow Warrior Wiki (static.wikia.nocookie.net/shadowwarrior), blurred under the repository's logos | the publishers' art |

## Alien Syndrome (Pinedra): HUD layout (2026-12-20)

The places of the HUD's pieces (frames, life bar, timer, prisoner gauge, boss gauge) were measured on published
screenshots of the PlayStation 2 game; the pieces themselves come from the user's own disc at build time. No
screenshot is in this repository.

| What | Source |
|---|---|
| PlayStation 2 screenshots (`alien-ps2-1.png`, `alien-ps2-2.png`) | Hardcore Gaming 101, "Alien Syndrome": https://www.hardcoregaming101.net/alien-syndrome/ |
| One more gameplay screenshot | LaunchBox Games Database: https://gamesdb.launchbox-app.com/games/details/75628-sega-ages-2500-series-vol-14-alien-syndrome |

More pictures of the PlayStation 2 game looked at on 2026-12-20 for the map overlay, the "GO TO THE EXIT"
message, the boss gauge's colors, the result screen and player 2's panel (none is in this repository):

| What | Source |
|---|---|
| 20 screenshots | PSX Data Center: https://psxdatacenter.com/psx2/games2/SLPM-62500.html |
| 19 screenshots | Kimimi the Game-Eating She-Monster: https://kimimithegameeatingshemonster.com/2023/02/10/sega-ages-2500-series-vol-14-alien-syndrome/ |
| 4 screenshots | Mega Visions: https://www.megavisions.net/review-alien-syndrome-sega-ages-ps2/ |
| 1 boss screenshot | ScrollBoss: https://www.scrollboss.illmosis.net/review_segaclassicscol-ps2.php |
| Title and stage intro | Retro Replay: https://retro-replay.com/db/playstation-2/sega-ages-2500-vol-14-alien-syndrome |
| Stills of a two-player game | YouTube, "Sega Classics Collection: Alien Syndrome 2 player 60fps": https://www.youtube.com/watch?v=OZRbTZsHHTo |

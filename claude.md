# Desktop\EDUKE32 - Build-engine games on the SS1 (MiSTer)

Staging for the games Jess runs on the SS1 (Super Station One MiSTer, root@192.168.1.111) through
ItsDanik's hybrid cores: the game runs on the ARM CPU, the FPGA core shows the picture. Each game
is an add-on set of an official core, laid out exactly as on the SD card:

    <Game>\games\dnk\<Core>_<ID>\        the set folder (program, launcher, logos, README; the game
                                        data is NOT staged unless noted)
    <Game>\_Other\dnk-<Title>.mgl        the menu entry (loads the core with the set name)
    <Game>\<Core>_<ID>_<date>.zip        the release zip (port files only)
    <Game>\build-tools\                  the scripts that made it

Mirror on the SS1: /media/fat/games/dnk/<Core>_<ID>/, /media/fat/_Other/, logos in
games/dnk/<Core>_<ID>/logos/<ID>.mhl, OSD settings in /media/fat/config/<Core>_<ID>.CFG.

## The games (2026-11-16)

| Folder        | Core / set              | Program     | State |
|---------------|-------------------------|-------------|-------|
| Ion Fury      | EDuke32 / EDuke32_FURY  | fury        | shipped; render thread, rumble (real pad verified 11-17), defaults; full-width picture confirmed; memory 11-17: map-state snapshots LZ4-packed (patch_mapstate.py), RSS 236 -> 201 MB at level start and ~1 MB instead of 39 MB per visited level |
| Nam           | EDuke32 / EDuke32_NAM   | eduke32     | playing; real pad rumble verified 11-17 ("rumble 255/255 to the pads: a pad with rumble", MISTER_HYBRID_RUMBLELOG=1) |
| WWIIGI        | EDuke32 / EDuke32_WW2GI (+ PLATOONL entry) | eduke32 | playing |
| ZombieCrisis  | EDuke32 / EDuke32_ZOMBIECRISIS | eduke32 | playing (grpinfo needs `dependency 0`) |
| DukePlus      | EDuke32 / EDuke32_DUKEPLUS | eduke32  | playing; DukePlus240.zip is the mod's own archive, keep it |
| AWOL          | EDuke32 / EDuke32_AWOL  | eduke32     | playing; tutorial crash fixed (CON operand skip under the Fury flag); 11-18: OpenGL-only art (dummytile + model/hightile = black boxes in the software renderer) replaced by rendered sprites, build-tools/render_models.py -> mister/ + -mh mister/awol_mister.def in the launcher; subtitle/gametext zoom raised in awol_customize.con; 11-17 late: black boxes + stall on the first shot = awol.grp is a zip with a DEFLATED tiles.art (331 MB raw) read on demand, every seek re-inflated it; a deflated ART entry is now preloaded (patch_artdeflate.py; DukePlus has the same layout); intro skipped (MISTER_HYBRID_NOINTRO) |
| TEKWAR        | jfSW / jfSW_TEKWAR      | jftekwar    | playing; pad buttons, rumble (real 8BitDo pad: "a pad with rumble" in the 11-17 evening log); 11-17 late: engine text (printext256, the messages and dialogues) drawn two pixels a column in the 640-wide modes (patch_text.py: it was squeezed to half width, unreadable); intro videos skipped (MISTER_HYBRID_NOINTRO), the Smacker main menu stays; the mission menu (a 640x480 SMKMM.SMK frame, pillarboxed into 200/240 lines) gets its words redrawn in the engine font keyed to the frame shown (patch_teksmk.py: names, both emblems' keys, MATRIX, the stats/quit/no-symbol/help boxes); the general-play map chooser SMKGM.SMK is not covered |
| Witchaven     | jfSW / jfSW_WHAVEN      | jfwhaven    | playing; pad buttons, rumble (real pad verified 11-17 evening); 11-17 late: loader logo remade from the game's title screen (tile 500: knight + lettering, faded edges; the old jagged cut-out kept as logos/WHAVEN.orig.*), Jess may supply a better asset; intro skipped; wide-mode text fix |
| Witchaven2    | jfSW / jfSW_WHAVEN2     | jfwhaven2   | playing (real pad + rumble verified 11-17 evening); ported from the Capstone source; raw game data + FGSFDS map fixes in the folder root, CD in Witchaven2CD; DOS rand() range fixed 11-17 (jump-scare face fired every frame); 11-17 late: Options > Gameplay page hung the box (thedifficulty() never pumped events before its timed block: patch_wh2menu.py adds handleevents()); the startup black screen was smk/intro.smk playing (2769 frames, nothing drawn?) - skipped now (MISTER_HYBRID_NOINTRO), the endings still go through the same player and need a look |
| Corridor8GalacticWars | jfSW / jfSW_CORR8 | jfcorr8   | playing (11-17): pad, rumble (real pad verified), OSD cheats; packaged jfSW_CORR8_20261117.zip (re-package after 11-17 late: status bar redrawn so AMMO / HEALTH / ALIENS sit under the three numbers the game prints at x 23/73/123, y 180; replace_doom.py; title tile 3829 subtitle now "1996 PROTOTYPE" without "MiSTer PORT" (Jess), build-tools/make_title.py from CORR8_title_source.misterport.png); crashes in the options menus / campaign start (exit 139, Jess 11-17 late) FIXED 11-18: PLR_useCheck() -> EFF_operatableSector(-1) read sectorPtr[-1] whenever the use key (pad A = menu OK) fired with nothing near (patch_c8use.py); found by patch_c8crash.py (in-process SIGSEGV backtrace to the log + -funwind-tables, since the MiSTer writes no core files; the -O0 gdb build only misbehaved); keystrings[] lookup guarded too (patch_c8menu.py); Joystick Options page with INVERT LOOK added 11-18 (patch_c8joy.py, [MISTER] in corr7.ini); DOOM placeholder art remains, see ARTWORK_IDEAS.md; source in "CORR8 SRC", assets in Assets/ |
| Corridor7AlienInvasion | ECWolf / ECWolf_CORR7 | ec7wolf   | running (11-17): EC7Wolf (Corridor 7 on ECWolf) cross-built against the hybrid SDL2 libs + Danik's video hunks (build-tools/patch_ec7mister.py); keyboard plays; pad bindings in ec7wolf.cfg (jn order), rumble added and verified with the real pad 11-17 (patch_ec7mister.py, MH_Rumble from the core's SDL2, hook in A_C7GunAttack); 11-17 late: the game's MiSTer module (patch_ec7module.py, src/mister/ after ItsDanik's ecwolf): OSD Resolution read at start and followed while running (it did nothing before: the game kept the cfg's 640x200), the logo + "Loading" on the loader screen through MH_PickGame (none showed), the core's Menu OK/Back in the menus, launcher exit codes; CD data from CORR7CD\ |
| Skilander     | jfSW_SKILANDER          | jfskilander | PORTED 2026-11-19: new host from the maxbuild decompile (build-tools\src), Lua 5.3 + KDM sound on jfbuild; runs on the SS1 |

All four jfSW games honor the core's OSD **Cheats** page (God Mode, No Clipping, Give All, Next Level)
through `build-tools\patch_cheats.py` (engine reader `mistercheatbits()` + a per-game `mistercheats()`);
verified from the dialog on 2026-11-17 (the EDuke32 games had it from Danik). The OSD cannot be
screenshotted: drive it with sendkeys.ps1 (F12, then from a fresh load Up x4 + Enter = Cheats page;
Up x3 = Reset, which restarts the game) and read `mister: osd` / `mister: cheats` lines in the log.

One shared EDuke32 binary (build/duke/eduke32.release in WSL) serves NAM, WWII GI, Zombie Crisis,
DukePlus and AWOL; `fury` is the Ion Fury build of the same tree. All three jfSW games are
JonoF's ports on his jfbuild/jfaudiolib "mister" branches, each in its own WSL tree.

## Where the work lives

- WSL: `~/ionfury/EDuke32_MiSTer` (eduke32 + hybrid submodules, patched; the patch is
  `Ion Fury\games\dnk\dnk-IonFury\ionfury-mister.patch`), `~/ionfury/tier2/{jftekwar,jfwhaven,jfwhaven2,jfcorr8}`.
  Never `git checkout` files in the eduke32 submodule: the MiSTer work is uncommitted; restore from the
  patch instead.
- Build scripts: `Ion Fury\games\dnk\dnk-IonFury\build-tools\` (wsl_duke.sh, wsl_pgo.sh, patch_*.py,
  gametest.ps1, gdbquit.ps1, make_logo.py, arttile.py), `TEKWAR\build-tools`, `Witchaven\build-tools`,
  `Witchaven2\build-tools` (q_wh2full.sh = the whole Witchaven II port from fresh DOS sources).
- gametest.ps1 -Set NAM|WW2GI|PLATOONL|ZOMBIECRISIS|DUKEPLUS|AWOL|TEKWAR|WHAVEN|WHAVEN2|CORR8|FURY|CORR7 [-Binary ..]
  deploys, loads the menu entry, starts a game, screenshots into the scratchpad diag folder. It refuses
  to load over a core that is not one of ours (Jess may be playing something else on the SS1).
- `Corridor8GalacticWars\build-tools\` (q_c8full.sh = the whole Corridor 8 port from the DOS sources,
  c8\ port modules). `pull-request\` holds the per-upstream patches and PR_NOTES.md (prepared 11-17,
  nothing pushed; 03-05 regenerated against upstream HEAD clones by regen_jf_patches.sh and dry-run clean,
  01/02/08 reverse-apply clean).
- Queue (2026-11-17): EC7Wolf (https://github.com/jeddhor/EC7Wolf, Corridor 7 on ECWolf; the SS1 already
  has Danik's ECWolf core set) as the next port candidate.

Real-pad check (2026-11-17 evening, 8BitDo Pro 2 attached): every game logs
`mister: menu buttons of 2dc8:6006` (the hybrid library holds the pad's hidraw for rumble) and a
keyboard-fired shot logs `a pad with rumble` in TekWar, Witchaven, Witchaven II, Corridor 8 and NAM
(EDuke32 logs it only with `MISTER_HYBRID_RUMBLELOG=1`, which gametest.ps1 now sets). Raw evdev
sniffing of the pad is impossible: Main_MiSTer grabs the device. Button and stick feel can only be
reported by Jess (he played TekWar and AWOL with it that evening).

Memory on the 491 MB box (Ion Fury, 2026-11-17): measure with /tmp/memmap.sh <pid> (scratchpad
memmap.sh / memsurvey.sh) and the allocation shim bigalloc.so (LD_PRELOAD, backtraces symbolized
against build/fury-pgo/fury.use-debug with allocsum.py). Found: tile cache 224 MB (ashock.def), live
per-actor CON vars 30 MB, map-state snapshot 39 MB per level (now packed). furylevel.sh starts the game
at a given volume/level with the launcher's environment (touch /tmp/fury_nolaunch first). A test run
saves the cvars it ran with into settings.cfg: restore r_precache 1 afterwards (it happened once).

## Rules that stuck

- Check /tmp/CORENAME before any load_core: the SS1 is often in use.
- Defaults only through the OSD config files (`/media/fat/config/<set>.CFG`) and settings.cfg, never
  pinned in code; the OSD resolution options must keep working.
- Use full game names in prose (Time Crisis style rule): TekWar, Witchaven, Witchaven II.
- Keep the stable build installed when not testing; never run memory-heavy tools on the SS1 while a game runs
  (gdb on AWOL coincided with a reboot once).
- Logos: 440x200 PNG -> make_logo.py -> logos/<ID>.mhl; must fit the screen (Witchaven's was once too large).
- Rumble: EDuke32 games through the engine's SDL path; jfSW games through tier2/patch_rumble.py
  (engine service) + per-game hooks (weapon fire, damage). The 8BitDo Pro 2 in D-input mode gets
  rumble through a HID output report written by the hybrid library (no kernel FF driver).

## The pad (8BitDo Pro 2, D-input, USB 2dc8:6006)

Main_MiSTer had no mapping for its USB revision (bcdDevice 2.00), so the sticks delivered nothing.
`/media/fat/linux/gamecontrollerdb/gamecontrollerdb_user.txt` now carries the entry
(GUID 03000000c82d00000660000000020000); re-plug the pad after installing. Measured with the tools in
`Desktop\8-BitDo Pro 2` (padsim = a virtual twin pad on uinput, padprobe = what the core delivers):
buttons A B X Y L R Select Start -> core buttons 2 1 5 4 3 0 6 7 (jn order R,B,A,L,Y,X,Select,Start),
d-pad as arrows, both sticks full range after the entry.

## Launcher: every new game goes into its lists

/media/fat/Scripts/danik_hybrid_ports.sh (version 10 = upstream) runs games/dnk/<set>/danik_hybrid_launch.sh
for whatever /tmp/CORENAME names, so a new set folder starts without any registration. Its chooser
screen (Scripts menu) lists games from two files, which the script itself never changes:

- `/media/fat/Scripts/.danik_hybrid_ports/catalogue.txt`  lines `engine|ID|Title`
- `/media/fat/games/dnk/<engine>/games.txt`                 lines `ID|Title` (EDuke32, jfSW)

When a new game is added (a new `games/dnk/<engine>_<ID>` set with its `_Other/dnk-<Title>.mgl`), append
it to BOTH files on the SS1, as done on 2026-11-16 for Ion Fury, NAM, WWII GI (+ Platoon Leader),
Zombie Crisis, DukePlus, AWOL, TekWar, Witchaven and Witchaven II. update_all rewrites both files when
the official ports update, so re-add the lines after one (the originals are kept as `*.orig` next to
them). Ticking an add-on in the chooser does nothing to its files: the database does not know them.

Startup videos (2026-11-17 late, Jess: "bypass all game startup videos"): MISTER_HYBRID_NOINTRO=1 in
the set's eduke32_env.sh (fury_env.sh for Ion Fury), which every launcher now sources (the jfSW
launchers did not before; gen_jf_launcher.py emits the line). EDuke32 games: as -nologo
(patch_nointro.py eduke32, game.cpp after G_CheckCommandLine). TekWar: tvopen/tekndie/tekintro/
intro; Witchaven: intro.smk; Witchaven II: smk/intro.smk (patch_nointro.py <game>). Set in every
env file except WWII GI / Platoon Leader (Jess wants their intros; both run from EDuke32_WW2GI's
env) and Corridor 7 / Corridor 8 (nothing to skip: no CD animations shipped, Smacker stub).

Deflated GRP (2026-11-17 late): the MiSTer EDuke32 reads ART tiles inside a GRP on demand
(MISTER_HYBRID_ARTPRELOAD=0, right for Ion Fury's stored zip). AWOL's and DukePlus' GRPs are zips
with a deflated tiles.art, and kplib's kzseek() inflates from the start of the entry at every
seek, while vfs.cpp re-opens the entry whenever another file of the zip was read: the first shot
stalled for seconds and interrupted tile reads drew black. cache1d_file_deflated() (vfs.cpp) +
misterArtDeflated() (tiles.cpp) preload a deflated ART whatever the env says
(patch_artdeflate.py); the log says "mister: <name> is a deflated zip entry: preloaded into memory".

Wide-mode text (2026-11-17 late): jfbuild's printext256() draws a font column two pixels wide
when xdim == 640 and ydim <= 240 (patch_text.py, in q_padkeys.sh), so the 8x8 / 4x6 engine fonts
keep their 320x200 shape on the 4:3 screen. Applied to all four jfSW games.

AWOL findings (2026-11-18 ~02:00): the classic-hightile path (engine.cpp tileLoadHigh, cvar r_hightile)
draws OpenGL pictures over 8-bit tiles in the software renderer: AWOL's pictures are editor
previews and full-size comic panels, so r_hightile 0 in the set's autoexec.cfg (survives the
settings.cfg rewrite on exit). Then the rendered model stand-ins and the 1/4-size comic panels
(render_models.py; CMX_ZOOM_DEFAULT x4) draw. patch_cachelog.py (MISTER_HYBRID_CACHELOG=1): the
tile cache is not thrashing in AWOL; the once-a-second flashing of walls/floors/sprites is still
unexplained (render thread off as a test: MISTER_HYBRID_RENDERTHREAD=0 in AWOL's env).

AWOL 2D layout (2026-11-18 02:00): MISTER_HYBRID_2DASPECT=0 (patch_2daspect.py, engine a39cf0d1d1b7 on
all five EDuke32 sets; the switch is set in AWOL's env only) ignores the game's draw_yxaspect so AWOL's
200-line HUD sits at the bottom at full size. Cache log over 70 min: no eviction (17 MB of tiles in a
294 MB cache), so the once-a-second flashing is not the cache. Untested by Jess at that point: the 2D
switch, the dialogue box scaling, cars/panels with r_hightile 0, flashing with the render thread off.

AWOL 2026-11-18 11:00 (Jess: "restarted from the menu, text still not fitting"): the launcher read the
set's env file once at its top, and a Reset (exit 44) or a reload of the core from the menu (exit 43)
loops inside the same launcher process, so an env edit only reached the game after another core was
loaded in between. patch_launcher_env.py (AWOL build-tools) moves the sourcing into the restart loop
in every launcher (11 sets incl. Ion Fury's fury_env.sh; gen_jf_launcher.py copies still emit the old
line, run the patch after generating). The game's own Quit Game ends the launcher; a fresh start from
the menu then reads the env. Cutscene captions: the speech bubbles/boxes are 8-bit ART tiles up to 6700
px wide drawn with CMX_ZOOM_DEFAULT like the panels, so the x4 zoom made them 4x too big: render_models.py
now pre-shrinks the 100 caption tiles the scripts name (set CMX_PANEL n) to 1/4 as well. Its ART
reader was 8 bytes off: AWOL's tiles000.art starts with EDuke32's "BUILDART" magic (fixed; the "has
art" test had dropped 9 tiles that have art and missed 12 that do not). The "shadow going the wrong
way" under cars is a soft black decal tile (8429) the mappers stretched along each car's heading, which
a single-view sprite can never match: the vehicles are now 8-view rotating sprites (render_models.py
writes mister/awol_views.con, included from awol_mods.con, which the game loads last: useractor +
action viewtype 8 per vehicle, tiles 13000+, repeats shifted right by 2 on the first tic, mdflags 1 =
SPREXT_NOTMD so the engine does not pin view 0 for a tile that has a model). Engine facts used:
getofs_viewtype<8>: view 0 = the sprite's front toward the camera, 2 = its left side, 4 = back; a
Polymost model of scale s is 0.64 s texels per model unit at any repeat (md3draw: 1024 world units per
model unit, xrepeat/64, m->scale 0.01); a classic sprite is tilesiz * repeat / 4 world units.

AWOL 2026-11-18 12:00 (Jess after the fresh start: text readable; hands at the bottom but the HUD
gone; cars turn as he walks around them; still floating; some captions off-screen): the 2DASPECT=0
switch flattened everything to 200 lines, which AWOL's HUD and cutscenes do not want (they are laid
out for the 240-line space of draw_yxaspect 54613, the weapon event alone for 200). patch_2daspect.py
v2: the game's aspect is honored again and player.cpp sets mister2DForcePlain around
EVENT_DISPLAYWEAPON when AWOL, so only the hands draw plain; the env line is gone from AWOL's env.
render_models.py mirrored every image (camera on +y looking at -y: +x is its left), so the eight
views ran backwards and the car seemed to turn with the player: images are flipped now. The
floating look is billboard geometry (a face sprite stands on the center of the car's stretched
shadow decal): mister/awol_views.con now moves the drawn sprite to the near edge of the footprint
in EVENT_ANIMATESPRITES (per-vehicle VEH_HX/VEH_HY from the model extents, offset a*hx*(a.v) +
b*hy*(b.v)). Cutscene pages are laid out for the 16:9 window (426x240): data/awol_cutscenes.con, a
loose copy of the GRP's with scaleXYTo16 scaling 3/4 and centering (+40, +30), letterboxes them on
4:3 (patch_cutscene_letterbox.py; CMX_ZOOM_DEFAULT 24576 in awol_customize.con). A loose data/ file
overrides the GRP entry.
12:30 (Jess: captions unreadable at 3/4): letterbox v2 keeps the 98 caption tiles (white-background ART tiles,
classified from their PNGs into a gamearray CMX_ISTEXT set in EVENT_INIT) at full size (zoom * 4/3) and
clamps them onto the 320x240 space; only the artwork panels are 3/4.
15:40 (Jess: "captions unreadable", "OSD resolution does nothing, is it hard coded?"): the engine's 2D
trace (MISTER_HYBRID_2DLOG=40 + 2DLOGTILE=12023 in the SS1 env, temporary) showed the caption at zoom
24576 (no 4/3): Gv_ResetVars at new game zeroes every gamearray, so the EVENT_INIT fill was gone by
the intro comic. v3 fills CMX_ISTEXT from panelDraw (state cmxInitIsText) behind CMX_ISTEXT_READY,
which the same reset clears. Resolution is not hard-coded: the log shows the four OSD modes applied
live (mister_port.cpp UpdateResolution); 640x200 and 320x200 look alike in the 2D layer.
15:50 (Jess: "cars looking better, rear end still off the ground"): billboard geometry again, the
6-degree view pitch put the far wheels higher in the picture; VIEW_PITCH 0 (level views) in
render_models.py, the 136 view tiles re-rendered.
16:00 (Jess: "large slowdown with 4 enemies in a room"; "takes a long time to start"): a CON profiler in
the engine (patch_conprofile.py, Ion Fury build-tools; MISTER_HYBRID_CONPROFILE=1 in the set env):
every 2 s "mister con: 2 s: actors N ms: LABEL(tile) ms/calls ...; events ...; update avg, frame" in
the log; on the SS1's AWOL env now (temporary) with the new engine 1973ffef95b5 (AWOL only so far).
Suspects: the CON A* (awol_astar.con, O(nodes^2) per search, cansee per node in actor_astar_getbest),
run by every enemy for its patrol/chase paths. Start time 35 s = 15 s inflating the GRP's deflated
tiles000.art (347 MB) + 14 s of tilefromtexture palette matching for the 447 PNGs + the rest:
build-tools/pack_art.py packs the PNGs into 60 ART files (mister/art, artfile lines in the DEF, read
straight into the cache) and the launcher unpacks tiles000.art once into the game folder (loose file
before the GRP entry, read on demand, into .unpack then renamed). Both on the SS1; the first unzip
was started by hand (nice 19) while AWOL ran.
16:15 (after the Reset: start now 8.6 s to the first frame, DEF 2.7 s; the trace shows the caption at z 22755 =
32768 * 0.694, so v3 works, yet Jess: "captions unreadable"; the 640x200 screenshot has five-line
lettering): the game's own caption proportion (42% of the width here, 50% on a 4:3 PC) is too small
for 200 lines. Letterbox v4: captions at twice the letterboxed zoom (49152: 62% of the width at 200
lines, 75% at 240), the clamp uses tilesiz * pct / 160. Deployed; Jess to Reset again.
Queued: Jess "Menu Text in Corridor 7 is very hard to read" (the ECWolf_CORR7 set, Corridor7AlienInvasion).
The per-set zips in the staging folders predate tonight's work and need re-packaging.

- 2026-11-18 20:15 (Jess: "Update PRs with comment Playtest fixes"): one commit "Playtest fixes" pushed to each
  changed fork branch (eduke32 fc1c45213, jfbuild 94144c6, jfwhaven e359040, jftekwar c88772e, EC7Wolf b43d4409)
  with a PR comment of the same name; jfwhaven2 / jfcorr8 main updated. Patches 01-05/08 regenerated
  (regen_jf_patches.sh now diffs jfbuild src/engine.c too). Details in pull-request/PR_NOTES.md.
- 2026-11-18 21:00 (Jess: "map out consistent gamepad buttons between all the cores ... spreadsheet ...
  recommendations ... available options"): Gamepad_Mapping.xlsx (+ Gamepad_Mapping.py, regenerates it): every game
  of Danik's 16 published cores plus our 12 sets, from the cores' CONF_STR J1/jn lines, Danik's README controls
  tables and the game-side tables (eduke32 config.cpp misterButtons, jfsw joystickdefaults_mister, ecwolf wl_play.cpp,
  patch_tekpad/patch_whpad, c8port.c, ec7wolf.cfg). Findings: our jfSW games have A/B swapped vs the OSD labels and
  every other Build game (A use, B jump: should be A jump, B use); Corridor 8 Y/X and Corridor 7 A/L are off their
  labels too; jfSW and ECWolf cores use no R2/L3/R3. The SS1 was unreachable (both addresses) so the live
  button-by-button test Jess asked for is still to do; the EDuke32 sets' L2/R3 (Quick Kick) effect per game is unverified.
- 2026-11-18 22:50 - 2026-11-19 00:20 (SS1 back online; Jess: "start each core, press each controller button and have the
  game tell you what triggered"; "look at the text in AWOL"; "remove the game cover indicator"; "AWOL still drawing
  captions offscreen"): engine patches (Ion Fury\games\dnk\dnk-IonFury\build-tools\): patch_padlog.py
  (MISTER_HYBRID_PADLOG=1 logs every joystick button/trigger edge and every gamefunc edge by name), patch_2dlog_range.py
  (MISTER_HYBRID_2DLOGTILE=first-last, trace lines carry the tile size), patch_2dclamp.py (MISTER_HYBRID_2DCLAMP=first-last:
  a 2D draw of those tiles is moved onto the screen and shrunk to fit). Engine feefa578b29d on the five EDuke32 sets
  (SS1 + staging); the Ion Fury binary is the pad-log build 7cb473f384f6 (no comic, the 2D patches are moot there).
  Live pad test (scratchpad keys\uinput_pad2.py + padstep.sh, a virtual pad through Main_MiSTer): A.W.O.L. and Ion Fury
  confirm the engine table; Ion Fury L2/R3 = Quick Swap Baton/Vehicle Turbo, X = Activate Pocket Item, L3 nothing;
  A.W.O.L. X/L2/L3/R3 land on functions it has no name for (nothing happens). Results in Gamepad_Mapping.xlsx.
  AWOL captions: v7 = the CON doubles the caption zoom, the ENGINE keeps them on screen (the CON could not know the
  engine's x scale, ourxyaspect, and the swipe states recompute positions every frame); verified in screenshots.
  AWOL cover strip (HUD_COVER_HORIZONTAL at the foot of the view, drawn every frame) now only while in cover:
  build-tools/patch_cover_strip.py -> data/awol_player.con. AWOL set now ships eduke32_env.sh (MAXTICS=auto, NOINTRO=1,
  RENDERTHREAD=0, 2DCLAMP=12000-12199); the SS1's temporary env lines (2DLOG, CONPROFILE, PADLOG, CACHELOG) and the
  autoexec r_showfps are gone. Note: two SIGSEGVs at the comic start happened while 2DLOG/CONPROFILE/PADLOG were all on
  (not reproduced with them off; cause unknown, keep the instrumentation off outside tests). Queue: Corridor 7 menu text;
  NAM/WWII GI/Platoon Leader/Zombie Crisis/DukePlus pad-log runs; the A/B swap of the jfSW games (recommendation 1).
- 2026-11-19 00:30 (Jess "continue"): Corridor 7 menu text fixed (Corridor7AlienInvasion\build-tools\patch_ec7text.py:
  TrueType sizes against 600 lines on <=240-line screens + glyph columns doubled on 640x200/240; verified in a
  screenshot, ec7wolf d6e9997b on the SS1 + staging). Start did not open the Corridor 7 menu in play (the game routes
  only SDL's controller Start to bt_esc; the hybrid pad is a plain joystick): button 7 now routed the same way, not yet
  effective in the test, EC7_PADLOG=1 logging added to find out. NAM pad-log run done (Duke names everywhere).
- 2026-11-19 01:55: Corridor 7 Start verified (ec7wolf 02a737d2 on the SS1 + staging): the press is kept in id_in.cpp
  (IN_MiSTerMenuPressed) and consumed by the menu check in CheckKeys (the command sample is rebuilt every tic, the check
  runs once a frame, so three earlier placements lost the pulse). Launcher test export removed. Patches 03/04/05/08
  regenerated (jfSW A/B swap, EC7Wolf text + Start); not pushed. jfSW A/B swap binaries on the SS1 and in staging,
  not play-tested (deterministic bit order). Queue: WWII GI / Platoon Leader / Zombie Crisis / DukePlus pad-log runs
  (optional), per-game pad tables in the EDuke32 engine (Ion Fury L3, AWOL X/L2/L3/R3), re-package the per-set zips.
- 2026-11-19 02:40 (Jess: "make R2 aim down the sights, L3 apply bandage"; "popup help box unreadable and character
  picture should be aligned to the left of that box"): engine cb5379b7ee18 (patch_awolpad.py, AWOL-gated R2 = function
  12, L3 = 35) on all five EDuke32 sets (SS1 + staging), verified by the pad log; AWOL data/awol_choreo.con from
  build-tools/patch_dialogue.py (portrait at x 26, text at x 76 at 1.4x, line steps 17/10) deployed, needs a Reset to
  show, not yet seen on screen; autoexec r_showfps 0. PADLOG off again.
- 2026-11-19 03:00 (Jess: "all OSD changes should be saved and preserved for next load"): SS1\dnk_osd_autosave.py
  (on the SS1 as Scripts/dnk_osd_autosave.py, started from linux/user-startup.sh and running now): polls the hybrid
  core's status word (shared memory 0x30000040 words 8..10) every 3 s while a games/dnk core is loaded and rewrites
  config/<CORENAME>.CFG (Main_MiSTer's 16-byte status file, LE; bit 0 and the trigger bits 16/56..59 kept from the
  file, byte 15 = 02 as Main writes it) when the state has differed for two polls. Verified: EDuke32_FURY.CFG took the
  HQ2x + 640x240 change. Cheats-page bits persist too (as Main's own Save settings does). SS1-only, not a PR item.
  Open: Ion Fury "only half the You Died screen": the engine flips between 640x240 and 320x320 every frame since
  578 s of that session (fury.log), cause not found yet; possibly tied to the Scandoubler Fx change (HQ2x).
- 2026-11-19 03:15 (Jess: "Ion Fury only half the You Died screen displays"): the rolled view (death fall) is rendered
  into TILE_TILT (320x320) and drawn over the screen with RS_AUTO; the hybrid 2D path scaled it like HUD art (half
  width; the log's 640x240 <-> 320x320 flips are the render target, not a mode change). patch_tilt.py (Ion Fury
  build-tools): mister2DClassic around that draw -> classic xdim/320 by ydim/200. Fury PGO + duke engines rebuilding.
- 2026-11-19 03:35: tilt fix built: fury 10caa5fc3fd5 (EDuke32_FURY, SS1 + staging), eduke32 512a66947409 on the five sets (SS1 + staging); takes effect at the next Reset; Jess to confirm the death screen. Patch 01 regenerated.
- 2026-11-19 04:00 (Jess: clean up files never used for MiSTer): 1037 MB moved into Desktop\EDUKE32\_trash (README.txt inside lists what and why; paths mirrored): PC/DOS executables, DLLs, extracted Ion Fury installers (zips kept), a zipped GRP duplicate, .prev/.orig staging binaries, Witchaven II CD extras, Witchaven2 top-level duplicates of the set data. Corridor 8's .doom.bak originals moved to build-tools/orig. Left for Jess to decide: Ion Fury\mods, AWOL\src, the two Ion Fury installer zips, DukePlus240.zip, the stale per-set zips (to be regenerated).
- 2026-11-19 11:00 (Jess: "cd ...Electric Highways" -> folder renamed ElectricHighways; later "ExtremePaintbrawl" and
  "RocknRollShaolin" queued): Electric Highways (2015 EDuke32 OpenGL game) as set EDuke32_EHIGHWAYS: Data folder as the
  set, ehighways.grpinfo (data.grp CRC 0xAD3328BD), 234 PNG textures packed to mister/art (pack_art.py), launcher
  from Zombie Crisis's with -v1 -l1 -s2 -mh mister/ehighways_mister.def, engine entry + getuserdef[].esc_key +
  Esc-to-game (patch_ehighways.py, in build), logo from the title tile 3592. games.txt/catalogue/MGL on the SS1 done.
  The game's own sprite menu uses the right stick as a mouse and Space (A) to click. Extreme Paintbrawl: a DOS Build
  game (PAINTB.GRP, paint.con, DOS game.exe); Rock'n'Roll Shaolin: DOS Build game (75.EXE, L?ART000.DAT): both need a
  source-port path first, not yet looked at.
- 2026-11-19 11:40: Electric Highways: CONs compile after esc_key + quitgame (engine) + myx/myy/myz (set DEFS.CON,
  build-tools/patch_con.py); the game then dies with SIGFPE right after autoexec.cfg, before the first frame, with or
  without -v1 -l1; a valid silent Sounds/blank.voc (the original is a header-only VOC) did not change it. Added
  patch_backtrace.py (Ion Fury build-tools): the crash handler prints return addresses; wsl_duke.sh debug keeps
  symbols for addr2line. Queue: BorgNukem (Duke3D TC: BORG3D.GRP + GAME.CON + hightile textures, PC EDuke32 bundle),
  ExtremePaintbrawl (DOS Build, PAINTB.GRP + paint.con: EDuke32 compatibility doubtful per Destructoid), Rock'n'Roll
  Shaolin = Legend of the Seven Paladins 3D (1994 Accend, early Build map v4, no source port exists: not portable).
- 2026-11-19 12:10: Electric Highways SIGFPE found: dukeConsoleGetColumnWidth divides by the small font's 'A' tile
  width (STARTALPHANUM + 32), which this game's ART lacks; guarded (patch_osdfont.py, 8x8 cell fallback). Tools that
  found it: patch_sigpc.py (crash handler prints pc/lr/sp and the stack's code addresses; the libgcc division helper
  raises SIGFPE from libc so pc/lr alone said nothing), patch_backtrace.py (loguru handler backtrace, useless on ARM
  across the signal frame but kept), wsl_duke.sh debug (unstripped, -g) + armv7-neon-linux-gnueabihf-addr2line -f -C.
  Note: the crash handler hunk was spliced into the tree by hand (scratchpad keys/splice_handler.py) after the
  patch script's own hunk misfired; patch_sigpc.py to be rewritten from the tree's final text (keys/handler_final.c).
- 2026-11-19 13:05: Electric Highways runs to its own language menu on the SS1. Three more fixes after the
  SIGFPE: pack_art.py alpha rule (an all-zero PNG = invisible tile, 3592 was a black box), launcher
  -v2 -l11 -s2 (the game's episode-2 slot 11 holds its 19-entry music table; starttrack 15 under -v1
  failed and VM_RETURN aborted the menu actor every tic), README.txt written. patch_sigpc.py rewritten
  from the tree's final handler text (keys/gen_sigpc.py; verified: live tree unchanged, stripped copy
  reproduced byte-identical, idempotent). Virtual pad cannot feed analog sticks through Main_MiSTer
  (analog1 word stays 0 with 1d6b:0105 and with 045e:028e ids): the menu cursor's vertical movement
  (horz from the right stick) is for Jess to test; digital turn moved it horizontally.
- 2026-11-19 13:40: Borg Nukem set built and running on the SS1 (EDuke32_BORGNUKEM: standalone BORG3D.GRP, Games[]
  entry via BorgNukem\build-tools\patch_borgnukem.py, grpinfo dependency 0, Zombie-Crisis-style launcher, logo from
  the menu title screenshot). Engine 565f5a236219 (release, all patches incl. osdfont + borgnukem) on the Borg Nukem
  and Electric Highways sets; the other EDuke32 sets still run the earlier stable build. Stray folder fixed: files
  written today to "Ion Fury\" (a path that no longer exists after the rename to IonFury\) moved into
  IonFury\games\dnk\dnk-IonFury\build-tools (patch_sigpc.py, patch_backtrace.py, patch_osdfont.py, crash_handler.c).
- 2026-11-19 14:05: Extreme Paintbrawl tried as an EDuke32 set (EDuke32_PAINTBRAWL, patch_paintbrawl.py Games[]
  entry, grpinfo PAINT.CON): compiles and runs URBAN.MAP, but the DOS exe's own menu/HUD/scoring are missing
  (GRP has no big font/digits/menu tiles) -> blank menu, empty HUD; README says so. Not worth more unless Jess
  wants the exe reverse-engineered. Engine on the three new sets now 565f5a (Borg) -> rebuilt with the Paintbrawl
  entry (eduke32.pb); other sets unchanged. RocknRollShaolin = Legend of the Seven Paladins: only BuildGDX's
  LSPGDX (Java) runs it; no C port exists -> reported as not portable now.
- 2026-11-19 15:10: three more sets built, tested to first level on the SS1, READMEs + logos + notes done:
  Plunder & Pillage (standalone GRP + update files), Age of Evil (packed to one GRP by pack_grp.py), Liquidator
  (fgsfds pack over duke3d.grp, DukePlus-style launcher; def MENU.MID -> mid/GRABBAG.MID). Engine eduke32.pp
  (release, Games[] entries up to AGEOFEVIL) on the six new sets; the older sets keep their stable build.
  Fate\ is the byte-identical reconstruction of the 1996 demo (344 asm + 44 C game files, engine 126 asm):
  a MiSTer port means rewriting the asm game code in C on a Build base - a project of its own, reported.
- 2026-11-19 15:40 (Jess: "Liquidator HUD is messed up"): the engine's modern mini-HUD (althud, r_size 4) draws COLA
  and SHIELD icons; Liquidator's tiles 51/54 are big first-aid art -> hung off the screen. Set autoexec.cfg: r_size 8 +
  hud_althud 0 (the game's own 570-wide status bar, which the engine fits to the screen). Verified in play.
- 2026-11-19 14:45: Skilander ported and running on the SS1 (set jfSW_SKILANDER): new host from the maxbuild decompile
  (Skilander\build-tools\src: skilander.c, luabind.c, mister_port.c; CMakeLists.txt; patch_kdmvol.py, patch_skipad.py;
  q_skilander.sh builds in ~/ionfury/tier2/jfskilander = copy of jfwhaven's jfbuild + third/lua-5.3.6). Fixes on the way:
  arm toolchain PATH in the build script, numpalookups (not numshades), faketimerhandler + nextvoxid stubs, windowed
  mode on the MiSTer (fullscreen fails: relaxed SDL mode). Test pad limit: an unmapped pad's BTN_EAST is Menu Back
  (Esc) in the engine, so the virtual pad's "a" quits to the menu; Space via uinput_kbd.py (key 57) tested the jump.
  Logo from the menu title; README, PR notes (09 tarball), ATTRIBUTION, 07 lines done.
- 2026-11-19 15:30 (Jess: default all core options): SS1\apply_defaults_v2.py (on the SS1 as Scripts/apply_defaults_v2.py)
  merges into every set's /media/fat/config/<setname>.CFG (64 sets from _Other/*.mgl): Scandoubler HQ2x (bits 2..4=1),
  Aspect Full Screen (bits 121..122=1), Resolution 640x240 (per-core bits from each core/<Core>.sv CONF_STR, nearest
  320x240 for YQuake2/Xash3D/DXX/Dethrace), stick sensitivity 50% (EDuke32/jfSW/NBloodD L+R O[28:26]/O[31:29]=6,
  ECWolf stick O[31:28]=6, CrispyDoom turn/look O[39:37]/O[42:40]=6, TFE look O[27:25]=5); other bits kept so OSD
  changes (saved by dnk_osd_autosave.py) survive. EDuke32 sets' settings.cfg: r_usenewaspect 0 (Stretched), fov 120,
  r_upscalefactor 2, in_joystickaimweight 8, in_joystickviewcentering 8, in_joystickaimassist 1. Applied to all but the
  running Dethrace_CARMA (re-run with --skip <running> when Jess is out). Core CONF_STRs cached in ~/ionfury/chk/coresv.
- 2026-11-19 15:35: Skilander "crashes on OSD resolution change" = glibc "corrupted size vs. prev_size" at the mode
  switch: the KDM mixer writes whole 120 Hz ticks into SDL's callback buffer, and the MiSTer SDL audio driver's buffer
  is not a multiple of a tick -> heap overflow, detected at the next big free. Fix in patch_kdmvol.py: the SDL backend
  mixes tick by tick into its own buffer (kdmticbytes()). Rebuilt + installed on the SS1 (d66f774b6a35), NOT yet
  verified live (SS1 in use by Jess); verify = play ~1 min, change Resolution in the OSD, quit cleanly.
- 2026-11-19 16:10 (Jess: controller setup menu in every core's game menu): jfSW ports get the shared
  misterpad module (Witchaven\build-tools\misterpad\: misterpad.c/.h, patch_misterpad.py on jfbuild sdlayer2.c
  + engine.c drawrooms hook, patch_padnames.py per game) - Select+Start opens it; all five ports rebuilt with it
  and installed on the SS1 (TekWar, Witchaven, WH2, Corr8, Skilander; .prev kept), NOT yet live-tested (SS1 in
  use by Jess). ECWolf: Wolf3D\build-tools\patch_ecpadmenu.py + build_ecwolf.sh (replaces danik's ECWolf
  binary in games/dnk/ECWolf when installed). Test plan: Witchaven: Select+Start -> menu shots; remap A/B;
  sensitivity; Advanced. Virtual pad: "a" = BTN_EAST = Menu Back for an unmapped pad -> use "b"/"x" or keys.
- 2026-11-19 16:40: controller menu verified: Jess confirms Select+Start opens it in Witchaven on his pad (the virtual
  pad's Select/Start do not reach it as a combo; fine). ECWolf rebuilt from ECWolf_MiSTer (Wolf3D\build-tools: patch_ecpadmenu.py,
  build_ecwolf.sh), installed over danik's binary in games/dnk/ECWolf (originals kept as *.danik): Options > Control Setup >
  Game Controller Setup + Advanced render (screenshots wolf_n2/n3); slider end labels overflowed -> sliders narrowed
  (110/100), rebuild in progress. Witchaven "Press / for settings" wrapped at 640 wide (8 px/char assumed, font drawn 2x):
  patch_whprompt.py right-aligns it, installed, verified (wolf_n4). SS1 reboot ~15:01 unexplained (uptime), game ran fine after.
- 2026-11-19 (cheats): "Liquidator blocks the use of cheats" = the engine's Damn I'm Good refusal (Liquidator's top
  skill SUPERMAN). patch_anyskill.py: G_CheatsRefused() honors MISTER_HYBRID_CHEATS_ANYSKILL=1 from eduke32_env.sh;
  set in EDuke32_LIQUIDATOR; rebuilt eduke32 installed there (.prev kept). Other sets unchanged (switch off).
- 2026-11-19 (Skilander): "crashes without errors" = menu.lua quits on Esc in the main menu (Menu Back): patched so Esc
  moves the cursor to QUIT (verified: cursor on QUIT, game alive). Loader logo remade from tile 301 (make_skilogo.py).
- 2026-11-19 (Paintbrawl): "not rendering correctly" -> ExtremePaintbrawluild-tools\make_pbmister.py writes loose files into
  the set (PAINT.CON with dynamicremap + MiSTer block, DEFS.CON retargeted, TILES015.ART 3840..4349 fonts/menu/HUD/gun/splats,
  autoexec.cfg hud_numbertile, logo from back24.bmp). Found on the way: map start = editor camera in the sky (fatal fall) ->
  EVENT_ENTERLEVEL spawn on the first 532 sprite; APLAYER actor "move PFASTVELS" pushed the player -> emptied; no gamestartup
  -> 0 ammo; friendly BLUESHOT hitscan killed the player -> PROJ_EXTRA 0, player fires tile 4193. Plays: menus, first person,
  marker, HUD, bots. Game rules (teams, shops, scoring) still the exe's; not ported.
- 2026-11-19 (cheats, all sets): MISTER_HYBRID_CHEATS_ANYSKILL=1 added to every EDuke32 set's eduke32_env.sh (SS1 + staged
  copies) and the rebuilt eduke32 (patch_anyskill, md5 5b22a9df) installed in all 11 add-on sets (.prev kept, older .prev
  -> .prev2) and in the base EDuke32 set (Danik's EDuke32 -> EDuke32.prev; its stock launcher got the eduke32_env.sh
  sourcing line, launcher .prev kept). Fury never refuses cheats (no change); PLATOONL runs WW2GI's binary/env.
- 2026-11-19 (misterpad): "A on Button Assignment doesn't trigger any action": menuinput() took OK only from the library's
  SDL button 28 or the core's "A" (bit 2); on Jess's unmapped pad Menu OK arrives as the core's own Menu OK (bit 8, which the
  game menus honor). Now OK = 28|8|A, Back = 29|9|B. misterpad.c recopied into the five tier2 trees, all rebuilt/installed.
- 2026-11-19 (misterpad, closed): Jess: "Abandon the button remapping window. Most of it is in the MiSTer OSD and it's not
  worth trying to rebuild from scratch." The popup stays as installed (Select+Start; OK = core A, the library's OK/Back
  bits ignored while a core button is down) but gets no more work; button mapping is the OSD's job.
- 2026-11-19 (misterpad removed): Jess: "Remove all popup menus, it's a good idea, save code for later but remove it from
  the builds." unpatch_misterpad.py/unpatch_padnames.py (Witchaven/build-tools/misterpad) reverse the hunks; the q scripts
  call them; misterpad.c dropped from every CMakeLists; five ports rebuilt and installed (previous builds .prev/.prev2).
  Witchaven II segfaulted (exit 139, 20:46, the 20:44 build with the popup): no handler -> mister_crash.c
  (Witchaven/build-tools) added to the five jfbuild ports (pc/lr/sp + backtrace to the log). WH2 stutter report open.
- 2026-11-19 (WH2): crash reporter paid off: SIGSEGV in strlwr at 0x2203ec (.rodata) = fancyfont()/fancyfontscreen()
  (whmenu.c) lower-casing a string literal in place -> patch_wh2fancy.py (copy, 256 bytes). Death screen hang: playerdead()
  (whplr.c) waits for keys in loops without handleevents() -> patch_wh2dead.py. Both in q_wh2full.sh; installed 21:25.
  Symbol copies of installed jfbuild builds: ~/ionfury/tier2/debug/<name>-<date>-<time> (addr2line -e ... -f -C -i).
- 2026-11-19 (pad defaults, Jess): left stick + d-pad = move/strafe, right stick = turn/look. Sticks were already so in every
  family; the d-pad turned (EDuke32/NBlood/Doom/Quake/Wolf/SW/Build ports) or picked weapons (Xash3D). Config edits on the SS1
  (backups *.dpadprev): EDuke32*/eduke32.cfg + fury.cfg ControllerButton13/14 -> Strafe_Left/Right; nblood.cfg + sw.cfg
  JoystickButton13/14; CrispyDoom/default.cfg key_left/right <-> key_strafeleft/right (Doom only; Heretic/Hexen d-pad = inventory);
  Quake/Quake2/Xash3D config.cfg LEFTARROW/RIGHTARROW -> +moveleft/+moveright, Xash3D DPAD_* -> movement. Engine defaults:
  IonFury build-tools/patch_dpadstrafe.py (config.cpp), Witchaven build-tools/patch_dpadstrafe.py (sdlayer2: the game's strafe
  modifier key held with d-pad left/right) + per-game init. Open: ECWolf (keyboard swap pending the d-pad path), TFE
  (tfe_input_remapping.bin, needs its format or the in-game remap), Descent left as is (ship, not a character).
- 2026-11-19 (pad defaults, done): EDuke32 rebuilt with patch_dpadstrafe + patch_ww2knife (WWII GI knife hides the gun) and
  installed in all 12 Duke sets; four Build ports rebuilt with the d-pad strafe modifier (q scripts had MSYS-mangled
  /mnt/c paths once: "C:/Program Files/Git/mnt/c" -> fixed); ECWolf rebuilt with patch_ecdpad (ECWolf + pk3, .prev kept);
  TFE config/tfe_input_remapping.bin rewritten (d-pad buttons 11-14 -> actions 28-31; .dpadprev kept; copy in SS1/).
  Left alone: Heretic/Hexen/Strife (d-pad = inventory), PowerSlave (no cfg lines), Descent (ship).

- 2026-11-19 (Doom d-pad): the mister branch feeds the d-pad as joystick axes (turn/forward) or, in Heretic/Hexen/Strife,
  as buttons (inventory/fly/jump: mister_dpad_actions); the earlier default.cfg key swap did nothing and was reverted.
  Doom/build-tools/patch_doomdpad.py (i_joystick.c: d-pad -> strafe axis; heretic/hexen drop INVENTORY|FLY). Built in
  ~/ionfury/third/CrispyDoom_MiSTer with EDuke32's hybrid toolchain/prefix; installed over Danik's binaries (.prev).
  PowerSlave already had JoystickButton13/14 = Strafe. WH2 Help lock: help() never polled + goaltime uninit ->
  patch_wh2help.py (also the whinp.c cheat-name Esc spin), installed 22:09. PR: 10-mister-ini-racers.ini added.
- 2026-11-19 (rollback): Jess: "roll back d-pad changes to Heretic, Hexen and Strife" -> Danik originals restored (my builds kept as *.dpad), heretic/hexen source edits reverted, patch_doomdpad.py trimmed to Doom only.
- 2026-11-19 (issue): Carmageddon/Screamer resolution filed as ItsDanik/Hybrid_MiSTer issue #2 from Jess's gh account (JBA474); display model left out on his call.
- 2026-11-19 (PRs): Jess: "update PRs with code fixes with a comment Game play fixes after testing Round 1" -> round1.sh: 6 PRs + 2 repos updated (see PR_NOTES "Round 1 update"); Hybrid/ecwolf_MiSTer/EC7Wolf PRs unchanged; ECWolf engine + Crispy Doom changes have no PR yet.
- 2026-11-19 (ECWolf menu removed): Jess: "remove the in game controller setup" -> patch_ecpadmenu.py dropped from build_ecwolf.sh (script kept), tree reverted + patch_ecdpad re-applied, ECWolf + pk3 rebuilt and installed 23:02 (.prev kept). ECWolf = Danik a89f308c + d-pad strafe only.
- 2026-11-20 (nude autoload): Jess: inventory DukeNukem3D (= fgsfds Nude Patch 0.91 only), "finish the edits to the xxx/todo" (todo PNGs are pixel-identical exports of the originals: nothing to finish, left out), "autoload the nude mod by default" -> games/dnk/EDuke32/autoload/dukexxx.zip (129 DEF-referenced tiles, lowercase names) + README; SS1 base set: autoload/dukexxx.zip installed, eduke32.cfg NoAutoLoad 1 -> 0 (eduke32.cfg.autoloadprev kept). Scratchpad nude/tiles.py extracts ART tiles + ifcrc CRC32 (validated vs the pack's values).
- 2026-11-20 (nude autoload, cont.): autoload/ on the SS1 already held gdxskyboxes.zip + wtuncensor.zip (01:00 today, BuildGDX packs; skyboxes need GL, uncensor = World Tour CRCs) and all three zips ship duke3d.def/dukegdx.def -> loose duke3d.def in the set (include dukexxx.def) is the entry point (staged games/dnk/EDuke32/duke3d.def). Mistake: a second scp of my README.txt clobbered Danik's set README.txt; restored byte-identical from pr/EDuke32_MiSTer/package/games/EDuke32/README.txt (md5 ae50610b). My notes live as README-autoload.txt on the SS1. Launch test: log shows 'Using group file autoload/dukexxx.zip', 'Loading duke3d.def', 'Duke Nukem 3D Nude Patch v0.9', 0 errors; back at MENU.
- 2026-11-20 (Paintbrawl game): Jess: "Fix Paintbrawl" -> build-tools/make_pbgame.py (run by make_pbmister.py at the end; idempotent): the exe's verbs rebuilt in CON: fall = follow the map's LOCATORS tour (tile 6, lotag 1..N in runs, lotag 0 = ambush spots; blue walks up, red down, reverse at run ends, skip when stuck 24 tics), pstomp = nearest ambush spot then PB_PLAYERHITDECK; the player's paintball (own tile) now counts as BLUESHOT for the bots' ifwasweapon (htpicnum rewrite before ifhitweapon) + quote TAGGED ONE; PB_OUT per bot on retreat; APLAYER counts teams every 15 tics, red 0 -> quote + endofgame 150 (bonus screen off); EVENT_DISPLAYREST RED n / BLUE n at y 24 (y 4 is off the 640x200 crop); REDSHOT 34 dmg (3 hits), BLUESHOT 1; sounds 2/42 defined; move -PB_ warnings fixed. Gotchas: quotes must be defined before use (compile error 'invalid quote'); VM_Move ignores a move with no flags and takes hvel only via geth (bots steered but stood still until 'geth' was added); my first map parse had the sprite struct a byte short (fake lotags); zombie actors woken at ENTERLEVEL (changespritestat 2->1). Verified on the SS1 with a DISPLAYREST readout: CON 0 errors, both teams walking the tour, HUD count 8/7. Not verified (no aim on the virtual pad): tagging, the round end. Installed PAINT.CON (PAINT.CON.prev kept).
- 2026-11-20 (LE loader): Jess: "Install third party LE loader" -> oshogbo/ghidra-lx-loader 1.7 (built for 12.0.4) repacked into ghidra_12.1.4_PUBLIC\Ghidra\Extensions\LX (jar + extension.properties version 12.1.4 + empty Module.manifest); headless test import of ExtremePaintbrawl/engine/game.exe: 'Using Loader: Linear eXecutable Module Format', x86:LE:32:default:gcc, import succeeded. ghidra-mcp target.txt -> engine/game.exe (PaintBrawl.exe shell was read via strings/DFM first: 10-team season, funds $1500, paint $10/box, air $15/canister, 8 markers, GAME.DAT 16x71-byte records, RETURN.DAT result).
- 2026-11-20 (Paintbrawl season): Jess: "work on the paintbrawl shops and tournament" -> game.exe read in Ghidra (LX loader): FUN_0002c9e0 paint hits (tag enemy +$75/+100pts, own tagged +100 enemy pts, 8 tagged ends), FUN_00017120 flags (3744 blue objective/3747 red: human within 150, bot 350 -> capture $1000/600pts), FUN_000272f0 RETURN.DAT (+$250 always; 12 bytes money/points/enemy pts + paint/20 + mask), FUN_000273c0 GAME.DAT (mode int, 2x8 records of name[51]+5 ints: gender, co2, paint, accuracy, gun 1..8 -> only gender(sprite) and gun used), FUN_0003c3d0 buy gun (ids 0..3 $400/$500/$100/$600, max 8), paint/CO2 amount steps of 10 at $10, hoppers 12/40/75/100 (FUN_00046bc0), air never spent. build-tools/make_pbseason.py (after make_pbgame.py; hooked in make_pbmister.py): Paint Keep overlay (EVENT_PROCESSINPUT: d-pad/Jump/Crouch cursor, Fire buys, Use plays; bots frozen), season vars via savegamevar (PB_SAVED sentinel: readgamevar gives 0 for a missing key), tags/flags/match end in APLAYER, human tagged -> takes a teammate's place (PB_TAKEN -> killit). Gotchas: EVENT_DISPLAYREST runs on the render thread -> own scratch vars PB_D1..4; digitalnumber x is half of gametext x on the MiSTer; the virtual pad's hat/X/Y don't reach EDuke32 as d-pad/Open/Jump (bits 5/23/30 seen) so cursor/Use are unverified, Fire path verified. Installed PAINT.CON 7f485d8b; README rewritten.
- 2026-11-20 (Paintbrawl season, cont.): overlay numbers moved to qsprintf+gametext (digitalnumber and gametext don't share a scale on the MiSTer); max_ammo 999 (the althud flashes the ammo under max/10, which hid the paint count at 9999). Final PAINT.CON installed; Keep + HUD verified by screenshot (MATCH 1 OF 5 FUNDS $1490 / MARKER 1 PAINT 110; RED 8 FUNDS $1490 BLUE 7).
- 2026-11-22 (Paintbrawl splats): Jess: "the paintball splats look like little player sprites" (screenshot: 5 mini players on a wall). Cause: EDuke32 inserts EVERY hitscan's impact sprite as SHOTSPARK1 (player.cpp Proj_InsertShotspark, xrepeat 10 player / 24 bots, owner = shooter, yvel = projectile tile) and PAINTB.GRP's DEFS.CON leaves SHOTSPARK1 at Duke's 2595, an 83x200 player picture in the GRP's art; with no actor code G_MoveWeapons never deletes it. Fix in make_pbmister.py: tile 4189 (the ball) + DEFS 'SHOTSPARK1': 4189 + 'actor SHOTSPARK1 0 ifcount 3 killit' (count increments in VM_Move). Side finding: A_DamageObject records htpicnum = SHOTSPARK1 for all hitscan hits (sector.cpp), so the script's 'ifwasweapon BLUESHOT/REDSHOT' and my old pb_hitfix (htpicnum == 4193) NEVER matched: no tag ever registered. pb_hitfix now takes the team from htowner's picnum (APLAYER/FRIENDLY* -> BLUESHOT, OPPOSING* -> REDSHOT) and APLAYER calls it before 'ifwasweapon REDSHOT' (make_pbseason.py). Installed TILES015.ART 84184ad8 / DEFS.CON 192f602e / PAINT.CON b845d2ec by scp-to-.new + mv while the game ran (.prev copies kept); compile and tagging unverified until Jess relaunches. Also: the SS1's TILES015.ART had been stale since 11/19 (tile 4193 missing) -> copy ART+DEFS after every rebuild.
- 2026-11-22 (Paintbrawl knockdown): Jess: "after paintbrawler gets shot and knocked down, what key gets them back up" -> he was seeing Duke's death (REDSHOT 34 x3 > 100 health; no tag ever registered, see above); Fire or Use restarts the level when dead (EDuke32 P_ProcessInput). pb_tagged now sets sprite extra 100 + last_extra 100 on the switch to a teammate, and on the lose branch; hits after PB_OVER restore 100 too, so paint never kills the human. PAINT.CON de6fc795 installed (game running, relaunch needed).
- 2026-11-22 (Paintbrawl dead restart): Jess: "fire or x does not get player back up" -> in EDuke32 the dead-player restart is CON, not engine: Duke's GAME.CON APLAYER does 'ifdead { ... ifhitspace resetplayer }' (quote 13); Paintbrawl's APLAYER (my replacement) had no ifdead block, so a dead player lay there for good. Added at the top of APLAYER: ifdead { quote 228; Fire (input bits & 4) or ifhitspace -> resetplayerflags 9 (1 no menu + 8 no quick-load prompt) break }. PAINT.CON 5e34904a installed (game running, relaunch needed). Any custom APLAYER needs this block.
- 2026-11-22 (Paintbrawl space sky): Jess: "every time I cross a line on the floor I automatically die" -> paintbrawl.log: 'G_MovePlayers: player killed by space sector!'. The arenas' parallax sky is tile 80 = Duke's MOONSKY1 (Urban 227 sectors, Forest 83, Desert 72; Urban also 4 floors), and actors.h G_CheckForSpaceCeiling/Floor kills the player in any sector with a parallaxed MOONSKY1/BIGORBIT1 at pal 0. Fix: make_pbmister.py moves MOONSKY1/BIGORBIT1 to blank tiles 4186/4187 in DEFS.CON and writes duke3d.def with multipsky 80/84 (Duke's four-panel layouts from common.cpp G_InitMultiPsky, GRP has tiles 80-91 128x256) so the sky looks the same. Installed TILES015.ART 301905d4, DEFS.CON 271f1908, duke3d.def c181e5c6 (PAINT.CON 5e34904a unchanged); game running, relaunch needed; check the log for the def load.
- 2026-11-22 (Paintbrawl flag): Jess: "I'm at the red flag and nothing happens" -> tile 3744 IS the red flag (3747 blue; rendered from TILES014). In Urban and Desert the flag sprites are blocking (cstat 1, clipdist 32 -> radius 128) and the player's clipmove radius is 164, so the exe's 150 box around the marker can never be entered (diagonal best case 206). Human box raised to 350 (the bots' value) in make_pbseason.py; PAINT.CON 27c2bd47 installed (game running). Space/Castle/Forest flags are non-blocking (cstat 0). Ghidra project is locked by another session (decompile refused).
- 2026-11-22 (Paintbrawl red team): Jess: "Not seeing any red enemies" -> OPPOSINGTEAM 570 / FRIENDLYGUY 572 (and the 6 other pairs) are the SAME camo character per 256-tile set (95 frames, negative action startframes); the only team mark is a blue armband/belt, and every bot in the maps has pal 0. PAINTB.GRP LOOKUP.DAT has 25 lookups: pal 2 turns just the blue band dark red (camo 0% changed), 3/9 identity, 10-23 camo variants (the shell's uniforms), 1/4/6/8/13/14/24 tints. The exe gave the red team pal 2. make_pbgame.py EVENT_ENTERLEVEL now sets pal 2 on the OPPOSING* bots; PAINT.CON 77b395ad installed. Jess reboots the SS1 before each launch, so every install today was loaded on his next try (CORENAME stays EDuke32_PAINTBRAWL).
- 2026-11-22 (Paintbrawl hits/pal, cont.): Jess: "All players still colored blue. No hits registered" -> (1) 'ifhitweapon state pb_hitfix' inserted before the game's own 'ifhitweapon' TOOK the hit (A_IncurDamage sets htextra -1), so the game's block never ran: now 'state pb_hitfix' runs unconditionally before each ifhitweapon, guarded by htextra > -1 (14 call sites incl. APLAYER). (2) pal 2 set in EVENT_ENTERLEVEL did not show (cause not found; sector floorpals are all 0); the OPPOSING* actors now run 'spritepal 2' every tic. PAINT.CON be5e8131 installed. Lesson: never chain two ifhitweapon tests; the first consumes the hit.
- 2026-11-22 (Paintbrawl hits, cont.): Jess: "Hitting Red targets with paintballs has no effect" (reds now visible) -> the maps place every bot with cstat 1 or 0: no hitscan bit, so the player's hitscan never hit a bot (A_Spawn sets 257 only for SFLAG_BADGUY tiles; the exe did it in code). make_pbgame.py 6c: 'cstat 257' in all 14 bot headers. PAINT.CON installed. AWOL crash (same day): SIGSEGV pc 0 lr 0x72088 inside VM_Execute (0x6248c, the CON interpreter) right after the 'MP5' log line in TUTORIAL, once in three MP5 pickups; the SS1 binary af11ae40 (11/19 21:44 release) has no matching unstripped copy (build/duke/eduke32.debug is 11/19 11:19, strips to d42a710d); names via that build are approximate. Not fixed.
- 2026-11-22 (Paintbrawl menu, cfg, AWOL): Jess: "menu help and credits don't do anything" -> gamevar LOGO_FLAGS 100663551 (255 | LOGO_NOHELP 0x02000000 | LOGO_NOCREDITS 0x04000000; menus.cpp MenuEntry_HideOnCondition) in make_pbmister.py's block; PAINT.CON 09e1f027 installed (only 12 bot actors exist: 7 OPPOSING + FRIENDLYGUY/TEAM3/4/5/7; a wrong count once left the BASE PAINT.CON installed for a minute: make_pbmister writes PAINT.CON before the layers run, so a layer failure leaves a layerless file). "crosshair size not saved": EDuke32 writes eduke32.cfg/settings.cfg only on quit or game save; Jess powers the SS1 off before each launch. AWOL: a fresh debug build (STRIP=, -g) strips to 13f4088b, not the SS1's af11ae40, so no exact symbols; addr2line on it still says VM_Execute / Gv_GetArrayOrStruct for the crash frames.
- 2026-11-22 (Paintbrawl next arena + bots vs bots): Jess: "Is the game supposed to reset after you capture the flag?" -> endofgame sets ud.eog=1 and game.cpp ends the game to the menu; pb_matchend now follows it with 'ifvarn PB_MATCH 0 setuserdef .eog 0' (P_EndLevel -> level_number+1 -> the next arena's Keep; the fifth match still ends the season at the menu). "Red players don't seem to be shooting at blue" -> an actor's 'shoot' hitscan is aimed at the human only (A_PreFireHitscan), so bots never hit bots; new state pb_botfire in make_pbgame.py (called from all 12 bot headers): every 30 tics the nearest enemy still in, within 4096 and cansee, gets a virtual hit (htextra 1, htpicnum REDSHOT/BLUESHOT by the shooter's team, htowner) with ifrnd 96; the shooter faces it and plays sound 396 (PB_SHOOT, USER.CON). PAINT.CON 2008 lines installed; both untested.
- 2026-11-22 (Paintbrawl bots vs bots, cont.): Jess: "Bots not engaging eachother" on the first pb_botfire build -> the only suspect found by reading: the sighting range 4096 (a room's width). Now 24576 with the chance 96/256 within 8192, 40/256 beyond (randvar + ifvarvarl; ifrnd takes a constant). The current run's log compiles with 0 errors. PAINT.CON ffa99109 installed. If still nothing: the move flags (seekplayer/faceplayer) overwrite the shooter's ang each tic (cosmetic), and the only visible effect of a tag is the target's retreat + the HUD counts.
- 2026-11-22 (Paintbrawl blue fire): Jess: "Blue bots should not fire at human, only target red bots" -> make_pbgame.py 6d: the 10 'shoot BLUESHOT' in the five FRIENDLY actors -> nullop (an actor's shoot aims at the human only); blues tag reds via pb_botfire. PAINT.CON installed.
- 2026-11-22 (Paintbrawl splash + bots asleep): Jess: "a splash before the game starts and the colors are inverted" -> the title sequence (screens.cpp G_DisplayLogo) draws DUKENUKEM (my lettering tile 4142) under TITLEPAL, after DREALMS under DREALMSPAL; both come from LOOKUP.DAT's last 5 raw palettes (on-disk 3rd/4th, G_LoadLookups swaps them) and Paintbrawl's are other palettes (the lettering came out purple/green). BETASCREEN 2493 / DREALMS 2492 are empty tiles in the GRP; the loader logo (logos/PAINTBRAWL.mhl, make_logo.py) decodes fine. Fix: duke3d.def 'basepalette 3 { copy 0 }' + 'basepalette 4 { copy 0 }' (defs.cpp T_BASEPALETTE: raw/copy/undef). "red enemies do not attack blue players or human" -> the real cause of every bots-not-engaging report: EDuke32 puts a map actor to sleep (STAT_ZOMBIEACTOR 2) 1536 tics after its ifcansee/ifcanseetarget saw the player (CON_IFCANSEE sets timetosleep = SLEEPTIME; A_Execute counts it down; non-BADGUY actors have no exemption) and wakes it only in G_MoveZombieActors (player within 30000 + cansee, after a playerDist>>8 delay). Asleep: no code, not a pb_botfire target (spritesofstatus 1), and NOT COUNTED by APLAYER's team count -> Urban ended 'YOU WON' after one tag (log). No CON access to timetosleep. Fix: state pb_wakebots (spritesofstatus 2 -> changespritestat 1 for bots) at the top of APLAYER every tic, before the count (G_MovePlayers runs before G_MoveActors; a bot with timetosleep 1 sleeps again at the end of its tic and is woken the next, so it runs every tic). Also reds' 'ifrnd 8 shoot REDSHOT' -> ifrnd 48 (6e). Log also shows 'Invalid sound #14/#33/#200/#208/#213/#215/#226/#244/#0': the GRP's USER.CON lacks those (map ambients / Duke numbers), not fixed. Installed PAINT.CON 188e3dca + duke3d.def d64d40f1 while Jess played Desert (relaunch needed).
- 2026-11-23 (Paintbrawl undefined sounds): Jess: "Guess at the GRP script map call sounds" -> none are map or script calls (no MUSICANDSFX sprites in the five maps, the script only plays 396): all are the engine's fixed Duke numbers (soundsdyn.h): 0 KICK_HIT (menus.cpp accept + Proj_HandleKnee), 14 PIPEBOMB_EXPLODE (title lettering slams, screens.cpp/player.cpp fist_incs), 244 FLY_BY and 213 NITEVISION_ONOFF (title/menu reveal), 226 JIBBED_ACTOR5 (skill 3 picked), 200 DUKE_LAND_HURT, 33/208/215 DUKE_CRACK/CRACK2/CRACK_FIRST (player.cpp knuckle_incs: idle with KNEE_WEAPON every ~26 s; Jess had 'MIGHTY FOOT ENGAGED'). The GRP's USER.CON defines only 396..401 from 15 VOCs. make_pbmister.py's block now defines the nine by number (RELOAD/SPLAT/AIR/DOOR1/M-GRUNT.VOC; definesound takes a bare number). Built PAINT.CON f4d9919d locally; the SS1 was off (ssh timed out) so NOT installed yet -> install on the next contact (the SS1 copy is still 188e3dca from 11/22 with the wake/palette fixes).
- 2026-11-23 (Paintbrawl bots' paintballs): Jess: "Red still not attacking blue" after the wake fix. The 12:20 log: Urban 'YOU WON' at 80 s after 2 human tags, Desert the same -> the blues' virtual hits (sure hits on sight, 24576 range) tagged the reds in seconds, and a tag was INVISIBLE: no ball, no splash, blues vanished within 8 tics (ifrnd 32 killit), reds in ~256 (ifrnd 1), OPPOSINGTEAM6 at once (ifcount 1 killit). Now: PB_BOTBALL 4190 (ball tile), defineprojectile WORKSLIKE 2 (RPG: a moving sprite) VEL 1200 EXTRA 1 HITRADIUS 0 SPAWNS 4191 (PB_BOTSPLASH: 'ifcount 3 killit else sizeat 12 12') ISOUND 400 (PROJ_DECAL is ignored for moving projectiles: actors.cpp has no decal code). pb_botfire: 'eshoot PB_BOTBALL' (A_ShootCustom's RPG branch aims an actor's shot at the human: shootAng/zvel from the player's opos) then re-aims RETURN: ang = angle to target +-24, zvel = (target z-8192 - ball z) * 1200 / (ldist+1) (Proj_MoveCustom moves x,y by vel along ang and z by zvel per tic; half speed until clear of the owner's clipdist). A_DamageObject on the hit gives htpicnum PB_BOTBALL + htowner = shooter; pb_hitfix now maps PB_BOTBALL like SHOTSPARK1 (team by owner). APLAYER: 'ifwasweapon BLUESHOT' -> extra 100 (a teammate's ball in passing). 6f: all 12 retreat exits -> 'ifcount 180 ifrnd 32 killit' (6 s hands-up walk-off, frames 532-547 shared by both teams). pb_blueout/pb_redout 'addlogvar' lines = log evidence of tags (CONLOGVAR). The 'eshoot' from an actor needs a sprite owner... it worked for Duke's enemies. Installed TILES015.ART aa7853e4, DEFS.CON f4c79dfb, PAINT.CON 79fcb8a4 (SS1 at MENU). Mishap: 'python ... | tail' hid the layer failure (sub count 7 vs 6) and the base-only PAINT.CON sat on the SS1 ~2 min -> build to a log file, test $?, gate the install on the season marker.
- 2026-11-23 (check-in of the MiSTer cores): Jess: "Check in all mister cores" -> all pending work in WSL ~/ionfury committed locally as Jess Anderson <<the account email>> (no git identity was configured; set per commit via GIT_AUTHOR_*), nothing pushed (every remote is upstream: ItsDanik/*, jeddhor/EC7Wolf; no fork remotes exist). Commits: eduke32 2d3e2da24 on 'mister' (40 files: render thread, pathcache, io lock, AWOL options, LZ4 saves, libatomic), hybrid 1947c20 on 'main' (8BitDo hidraw rumble; carried onto Danik's main 17d254d, 8 commits past the 96756c8 the ports pin), ecwolf 02b0ceb8 on 'mister' (d-pad strafes; the file had been rewritten to LF, restored to CRLF so the diff is 3 lines), crispydoom 81a2621 on 'mister' (d-pad strafes / right stick turns), EC7Wolf 5c130be1 on 'main' (the whole MISTER_HYBRID port, src/mister/), superprojects EDuke32_MiSTer 1702d75, ECWolf_MiSTer b423efe, CrispyDoom_MiSTer bc370b9. jfSW_MiSTer, jfwhaven, jftekwar were clean. The Desktop\EDUKE32 staging folders are not git repos.

## 2026-11-23: forks pushed (WindyCityJess)
- ~/ionfury clones now have remote `fork` = github.com/WindyCityJess/<name>. `mister-pads` = PR branch (eduke32 a6d7d04ba,
  EC7Wolf a8f12098 grafted on the PR tips; ecwolf 02b0ceb8 and crispy-doom 81a2621 new), `mister-build` = the local
  branches as they are (superproject gitlinks, hybrid on Danik's main). Default branches of the forks mirror upstream.
- Pushing from WSL: no gh there; pipe `gh auth token` (Windows) into the wsl call and use a GIT_ASKPASS script in $HOME for
  that run (/tmp did not survive between wsl calls); delete it on exit.
- Fork descriptions/homepages point at the upstreams; table in ATTRIBUTION.md; record in pull-request/PR_NOTES.md.
- Not done (needs Jess): PRs for ItsDanik/ecwolf and ItsDanik/crispy-doom from the new mister-pads branches.
- 2026-11-24: Jess: d-pad changes are preference, not fixes, never in a PR. eduke32 mister-pads e51072806 undoes the
  config.cpp d-pad hunk (knife fix kept); ecwolf/crispy-doom have only mister-build now. Round 1's d-pad hunks in
  jfbuild #1 / jfwhaven #2 / jftekwar #7 still there, Jess to decide. .gitmodules on the three superprojects'
  mister-build name the forks (approved), upstream URL as a comment.
- 2026-11-24: Round 1 d-pad lines reverted on jfbuild #1 / jfwhaven #2 / jftekwar #7 / jfwhaven2 / jfcorr8 (one commit
  each, PR comments). Patches 03/04/05 and the build trees still have patch_dpadstrafe*.py applied: unpatch the PR
  clones (scratchpad pb\unpatch_dpad.py) after any patch re-apply, or the d-pad strafe returns to the PRs.
- 2026-11-24 later: A/B swap reverted in jfwhaven #2, jftekwar #7, jfwhaven2, jfcorr8 (src + their build-tools);
  knife fix split to ItsDanik/eduke32 PR #2 (branch ww2gi-knife), #1 back to the Round 1 tree; patches 01/03/04/05/08
  now come from the PR clones (pull-request/regen_patches_from_prs.sh); daily PR watcher task \Jess\MiSTer PR Watch
  9:05 AM (Home\Claude\mister-pr-watch). Jess approves new PRs (fixes/features only).

## 2026-11-24: Paintbrawl teams (red hunts the human, blue is his squad)
- Log of Jess's run (17:30): reds tagged 7 blues in 24 s and blues 5 reds + the human 2 on Urban, YOU WON at 130 s:
  the bots' paintball build works. Then Jess: "red team should attack the human aggressively; blue team should act
  as a team, approach the red base and follow the human as a leader."
- make_pbgame.py: pb_human/pb_humanspot (APLAYER: the human's x/y and the lotag mod 100 of the locator nearest
  him; every locator series runs red base -> blue base, mapinfo.py in the scratchpad showed it on all five maps;
  tile 3744 = the red base = the blue team's target, 3747 = the blue base). pb_advance picks the tour direction:
  red toward the human's place, blue toward the red base but back when > 2 points ahead of him. pb_steerfall =
  the squad (slots behind the human from the red base's side, PB_SLOT 0..6 set at ENTERLEVEL, PB_HOLD 1 stand /
  2 seekplayer when the slot is walled off); the FLAGFOLLOW "ifcansee { ifrnd 6 action AMBUSHING/ATACK }" removed
  (sub 1b, must match "move X seekplayer": sub 4 turns it into geth only later). Red: attack on sight (PB_COOL
  gate), ifcount 20 ifrnd 80 shoot, PB_OTHERFASTVELS 84, pb_redchase (90 tics unseen / 40 stuck -> tour).
  Note: the original ATTACK's "ifcount 32/48" exits were dead (resetcount every 26 tics), reds never left ATTACK.
- Installed on the SS1 at 17:50 (MENU): PAINT.CON md5 5f428f40. Not yet verified in play (CON compile too).
- 17:50 build failed to compile on the SS1: "PAINT.CON:312: parameter 'PB_OTHERCRUZING' is undefined" (6 warnings,
  1 error; Jess reported it). pb_redchase named the action from the states block A, which is emitted after the
  PLAYER actions but before the OPPOSINGTEAM ones. Moved into block B next to pb_otherfall (scratchpad
  pb\move_redchase.py). Rebuilt (exit 0, 2 season markers, a scan finds no action/move/ai named before its
  definition), PAINT.CON md5 c4094b0b installed at the MENU. LESSON: any state that names a PB_OTHER* action or
  move belongs in block B; a PB_PLAYER* one may sit in A. Check the engine log for "Found N warning(s), 0 error(s)".
- 21:07 run (c4094b0b, red team build): played Urban/.../through two matches, then "Too many 'anim' walls (512 max)"
  on loading FOREST.MAP: 1072 walls of tile 305 = W_TECHWALL4 in DEFS.CON (Duke numbering); G_SetupSpecialWalls
  quits past MAXANIMWALLS. make_pbmister.py now moves every animated-wall name (W_FORCEFIELD, BIGFORCE,
  FANSHADOW/FANSPRITE, W_TECHWALL*, SCREENBREAK*, W_SCREENBREAK, FEMPIC*, ATM/ATMBROKE: 47 names) to blank tiles.
  Also fixed: BOTBALL/BOTSPLASH were 4190/4191 = COLA/SHIELD (the HUD heart was a ball) -> 4198/4199.
- Jess: close-up on the red that tagged him; 2 guards a team at their flags; random paint pickups every 2 min.
  make_pbgame.py: pb_zoomstart/pb_zoomtick (camera 1024 in front of the bot, PB_ZX/ZY/ZZ/ZS/ZA, fallback = the
  human's eye; season EVENT_DISPLAYROOMS sets camerax.. while PB_ZOOM > 0, DISPLAYWEAPON/CROSSHAIR return 1),
  pb_guard (PB_ROLE 1, within 1536 of PB_RBX/RBY or PB_BBX/BBY (tile 3747), PB_GT sidestep; red: pb_otherfall
  branch + sub 1d so the idle kick skips guards; blue: pb_steerfall branch), roles picked at ENTERLEVEL (two
  nearest their flag per team), pb_spawnwave (4 PB_PAINTBOX 4186 on random locators, max 8; season APLAYER
  PB_WAVE 3600 tics), actor PB_PAINTBOX (+25 ammo_amount 1, quote 194, sound 399). Patch scripts: scratchpad
  pb\patch_features.py, patch_animwall.py (idempotent). Build 3723abd6/b8bb4ae4/88ba4141 installed 21:3x while
  Jess played TekWar. Camera smoothing note: ud.camerasprite needs actor[].tempang (no CON access) -> the
  camera gamevars route was used instead. Unverified in play.
- Features build failed on the SS1: "PAINT.CON:641: parameter 'PB_T5' is undefined" = `randvar PB_T4 PB_T5` in
  pb_spawnwave (randvar takes a constant; randvarvar takes a gamevar). Fixed, rebuilt, PAINT.CON e82b6c4c installed
  (the core was at the error prompt). LESSON: before an install grep the generated CON for
  `(randvar|setvar|addvar|...) PB_X PB_Y` with a gamevar second operand; the name-order scan does not catch it.
- TekWar: Conceal Weapon (keys[27], locbits bit 7) on L3 (Jess). The hybrid SDL joystick driver reports L3/R3 as
  buttons 30/31 (EDuke32's MISTER_JOY_L3/R3); jfbuild's misterjoyupdate() only mapped buttons 0..7 to joyb bits 2..9.
  TekWar/build-tools/patch_tekconceal.py: sdlayer2.c button 30 -> joyb bit 10 (MISTERJOY_ACTION1 + 8, free), tekgame.c
  misterjoyactions[9] with action 27. Built in ~/ionfury/tier2/jftekwar (fc938b9a), installed + staged. Jess's build
  only (layout). Not in q_padkeys.sh/q_tekwar.sh yet: run patch_tekconceal.py after them when rebuilding.
- Jess: "Remove the Game Setup Menu Item for Parental Lock from all games." menus.cpp MEL_GAMESETUP: &ME_ADULTMODE
  under #ifndef MISTER_HYBRID (AWOL's own list never had it). Rebuilt wsl_duke.sh release -> eduke32.release 205dca33
  (12 sets: EDuke32 + 11 EDuke32_*; PLATOONL shares WW2GI) and wsl_pgo.sh use release -> fury a96241fb (EDuke32_FURY).
  Installed on the SS1 (atomic mv; Age of Evil was running: it keeps the old binary until relaunched) and staged
  (the staging eduke32 copies had been stale: 512a6694/15d1903b vs the SS1's af11ae40). Committed on eduke32 mister,
  pushed to the fork's mister-build (preference: not for the PR). Deploy script: scratchpad pb\deploy_engines.sh.
- AWOL crash (Jess: "too many enemies in room", 21:2x, binary af11ae40): log "MP5" then
  "mister crash: SIGSEGV pc 0x00000000 lr 0x00072088": lr = the return of a nested VM_Execute(0) call (the
  conditional-block recursion) -> the callee jumped to pc 0: a wild dispatch (a word that is not an opcode) after
  a script pointer went wrong; stack also shows Gv_GetArrayOrStruct. Same family as the earlier "VM_Execute crash
  after MP5 pickup". .text layout is identical across eduke32.debug (11/22), .release and .sym (readelf .text size
  431c94), so addr2line on any of them matched. Crash handler now prints "mister crash: con line N keyword K (id)
  event E sprite S picnum P statnum ST sect X" (patch_crashvm.py; g_tw/vm/g_currentEvent). Engine fa030627 on all
  12 sets + staging; unstripped twin ~/ionfury/EDuke32_MiSTer/build/duke/eduke32.sym.fa030627 (wsl_duke_sym.sh
  sym = release flags + STRIP=). NEXT: Jess reproduces (many enemies, MP5 pickup) -> read the con line -> find the
  CON in awol.grp (data/ loose files are only choreo/cutscenes/player) -> the opcode whose operands the MiSTer
  engine mishandles.

## 2026-11-24 evening: Corridor 8 crash, sounds and music; TekWar L3; perf goal
- /goal set by Jess: find/implement performance fixes on the MiSTer, monitor frame rates, video quality first. Found: the
  hybrid lib logs pacing when MISTER_HYBRID_PACE=1 is in a set's env ("mister: 300 frames to the core: same/next/later;
  at most N ms into a field"): the frame-rate monitor, no code needed. hps sources are compiled INTO libSDL2.a
  (sdl2/integrate.py copies hps/*.c into the SDL tree), so a lib change = SDL rebuild (hybrid/sdl2/build.sh) + relink.
  Open perf items: AWOL "4 enemies slowdown" (CON A*), AWOL RENDERTHREAD=0 (crash test, crash is CON-side anyway), WH2
  stutter. Not started.
- Corridor 8 crash (21:47): SIGSEGV addr 0x1c = sectorPtr[-1]->floorshade in ENG_insertsprite <- WEP_hitscanExplode
  (hitscan sect -1: an enemy shot ended outside the map). patch_c8hitscan.py (in q_c8full.sh chain) -> early return.
  Build fb4be9e7 installed; symbol copies ~/ionfury/tier2/debug/jfcorr8-<date>-<time>.
- Corridor 8 audio (Jess): spreadsheet Corridor8GalacticWars\Corridor8_audio_assets.xlsx (Sounds 67 rows, Music 12,
  Notes) by build-tools/c8_audio.py from freedoom-0.13.0.zip (scratchpad dl/freedoom; BSD-3). Sounds: every ds*.wav
  replaced by Freedoom's same-named remake (wavs/ + top-level copies; DOOM originals in orig/wavs_doom (staging) and
  logs/dnk/jfSW_CORR8/wavs.doom.bak (SS1)). Music: music/title.mid (D_DM2TTL), level01..10.mid (freedoom2 MAP01..10
  lumps, already standard MIDI), inter.mid (unused yet) + CREDITS/COPYING. patch_c8music.py: c8port.c c8_music_*
  (jfaudiolib MUSIC_Init AutoDetect = misterfm, kopen4load music/<name>.mid, looped; volume (v<<4)-1), hooks in
  GAM_initGame (title, and after GAM_gameLoop), GAM_loadLevel (levelNN), corr7men.c Music Volume slider re-enabled.
  Build 9c550e08 installed + staged. Unverified in play (does misterfm play these MIDIs? check the log "c8 music:" lines).
- TekWar L3 = Conceal Weapon (see above). Dark Forces L2 quick-grenade: Jess asked 22:00; TFE is Danik's core (not built
  here) -> investigating config vs source change.
- Perf goal, measurement found: the diagnostic reports in /media/fat/games/dnk/diagnostics/*.zip (OSD "Save Diagnostic
  Report", record always on, last 60 s) carry pacing.csv (frames, shown twice, never shown, game_cpu, cpu0/1 per second).
  perf_report.py (IonFury build-tools) summarizes them into Desktop\EDUKE32\PERF.md (9 baseline rows: Witchaven/TekWar
  59.6 fps 0% doubled; Ion Fury 11/15 52.6 fps 18% doubled (pre render thread/PGO); Electric Highways 11/20 8.9 fps,
  game thread 93% = CPU-bound in the game). system.txt: MiSTer_ConsoleM (Main) sits at ~92% of CPU1 always; eduke32 nice -10.
  Changes: AWOL RENDERTHREAD=1 again (env .rt0 kept), PACE=1 on AWOL/WH2, CONPROFILE=1 + PACE=1 on EHIGHWAYS. Verify
  by Jess's reports; nothing measured after a change yet.
- LTO candidate: build/duke-lto/eduke32.lto = wsl_duke.sh flags with LTO=1 in its own obj dir (442d08b3, 4.26 MB vs 5.20 MB),
  staged as IonFury build-tools/eduke32.lto, NOT installed (stable builds stay installed when not testing). A/B with
  diagnostic reports (PERF.md "Candidates"). PERF.md + perf_report.py + perf_pull.ps1 (task \Jess\MiSTer Perf Pull 9:10 AM)
  are the frame-rate monitoring. Perf goal memory: project_mister_perf.md.
- Jess approved (22:1x): TFE build, AWOL render thread on, running games on the SS1 for measurement, working past
  midnight (the midnight rule was one session). Memories updated (feedback_ss1_no_game_launch, feedback_nothing_after_midnight).
- Dark Forces (The Force Engine): tree ~/ionfury/third/TFE_MiSTer (ItsDanik/TheForceEngine_MiSTer 74aa7a5, submodules hybrid
  96756c8, theforceengine ef956c7b) built natively (no Docker) with ~/ionfury/bin + the EDuke32 SDL prefix:
  DarkForces/build-tools/tfe_build.sh. Base build OK (theforceengine.base). patch_tfe_quickdet.py: IADF_QUICK_DET appended
  to the action enum (saved bindings keep numbers), misterInput.cpp c_binds L2 axis -> IADF_QUICK_DET (Alt Fire stays L1),
  player.cpp handlePlayerActions state machine (press: newWeapon = TD, Fire held through the switch; hold = charge;
  release = throw; 0.75 s later newWeapon = previous), weaponFireFunc.cpp s_quickDetMinCharge FIXED(75) (Fire's tap 58,
  full 116; "lob a little harder"). Installed e0ab8686 (6.3 MB stripped; Danik's a64ffb1f kept as TheForceEngine.prev)
  while Jess was in Dark Forces: takes effect at his next launch. Unverified. Symbols: build/mister/theforceengine.quickdet.sym.
- perftest.ps1 (IonFury build-tools): measured runs (MISTER_HYBRID_ARGS passed by the launcher after a one-time sed of
  danik_hybrid_launch.sh; r_showfps 1 in autoexec for the run; screenshots via "screenshot > /dev/MiSTer_cmd"; pacing/CON
  profile lines; env/autoexec/binary restored). Needs the SS1 at MENU: Jess was in Dark Forces, runs pending.
- 22:35 Jess: "Ion Fury found 4 warnings in CON files on startup" -> actually 4 warnings + 64 ERRORS with tonight's fury
  a96241fb (and every engine since 11/19 21:42 carried the bug): patch_ehighways.py inserted the "esc_key" row into
  UserdefsLabels[] after screen_size while USERDEFS_ESC_KEY is the enum's last value. CON_SETUSERDEF/GETUSERDEF (Fury's
  `setu .return 1 0`) take the id from the hash and index UserdefsLabels[id] for flags -> every row after the insertion
  shifted: `.return` lost LABEL_HASPARM2 -> "expected a keyword but found '0'" cascade. Liquidator's missing gun (Jess
  22:38) is most likely the same shift. Fix: the row moved to the table's end (after kick_mode); patch_ehighways.py anchor
  changed; IonFury build-tools/patch_userdef_order.py checks/reorders (run last). Ion Fury restored to fury.prev 7cb473f3
  (11/19 01:48) at 22:37; the bad build kept as fury.bad-20261124. Rebuilding duke release/sym + fury PGO (engine_build2.log).
  LESSON: after engine patches run patch_userdef_order.py, and verify a FURY launch's "Found N warning(s), 0 error(s)".
- 22:45-23:05 measured runs (perftest.ps1, SS1 free): fixed engines installed (duke c856de43 = sym 5c93060c, fury fcbe2cf6);
  Ion Fury compiles clean; Liquidator compiles (10 warnings), 59.5 fps, starts UNARMED by design (REVOLVER pickup
  gives the pistol; the 11/18 engine 404b6258 shows the same) -> ask Jess what "gun missing" means (after pickup?).
  AWOL at the level start: 60 fps with the render thread off or on (no load there). Electric Highways: CON profiler
  found SKYBOX_SPRITE (3589) at 1.5 s of every 2 s = the two whole-map loops (2503 sectors + 16375 walls per tic per
  sprite); patch_ehperf.py runs them once per level (EH_SKYFIXED, reset at EVENT_ENTERLEVEL): 7.7 -> 32.1 fps measured,
  game tic 110 -> 19 ms. Remaining: EVENT_DISPLAYREST ~7.5 ms a frame (SCREEN.CON overlays), update 19 ms.
  All rows in PERF.md "Measured runs".
- 23:0x Jess: "Build this game into a functional MiSTer core: Desktop\EDUKE32\Mars": a 1997 DOS game ("MARS", Engine
  Technology Co., Taiwan; DOS4GW, Miles Sound drivers, SciTech Display Doctor on the CD; MARS(E).bin/cue + extracted
  CD/). No source -> not a hybrid port; the MiSTer way is the ao486 core (present: _Computer/ao486_20260603.rbf) with a
  DOS hard-disk image + the CD image, launched by an MGL. Investigating.
- Mars (ao486): BIN/CUE -> ISO (python, MODE1/2352 -> 2048); Mars\build-tools\fat16img.py (FAT16 writer, FAT12 read),
  build_mars_vhd.py (template = the SS1's games/AO486/media/maddog/maddog.vhd: MS-DOS 6.22 + VIDE-CDD/MSCDEX/MiSTer
  tools; CD contents -> C:\MARS; AUTOEXEC boots into MARS.EXE). mars.vhd 160 MiB + MARS(E).iso uploaded to
  games/AO486/media/mars/, _DOS Games/Mars.mgl (index 2 vhd, index 4 iso). MS-DOS from Jess's own image: personal
  use only (no nasm here for a FreeDOS boot sector). Untested at this point.
- 2026-11-24/25 three source ports as hybrid-core programs (no new rbf: each runs on an installed Danik core as a new set;
  set folder + launcher (sed of the Corridor 8 / ROTT launcher), games.txt line in the core folder, _Other/dnk-<Name>.mgl):
  * Rise of the Triad: rottexpr -> jfSW_ROTT (jfSW core, MIDI synth). RiseoftheTriad\build-tools: rott_build.sh, patch_rottmister.py
    (pad->DOS scancodes into KeyboardQueue; right stick = mouse look; SDL_RENDERER_SOFTWARE; Z_AvailHeap 96 MB (was 900 MB:
    exit at start); Apogee logo skipped (Jess); autorun/mouselook on; 320x200; FX 44100), mister_music.c (rottexpr music.h over
    jfaudiolib music.c.o renamed JFA_* with objcopy; driver clocked from audiolib/dsl.c's mixer callback; MUSIC_Init must
    SDL_InitSubSystem(AUDIO) first or the hybrid lib isn't attached -> "no FM chip"). Menu verified; gameplay/pad by Jess.
    Screenshots mid-draw show half frames (capture artifact). ~18 fps at the title (its own 16 ms delay); game fps unmeasured.
  * OutRun: CannonBall (djyt snapshot in OutrunCannonBall\source) -> ReNFS_OUTRUN (ReNFS core: Accelerate/Brake/Gear Up/Down/
    Camera buttons, wheel). build-tools: cannonball_build.sh (cmake -DTARGET=mister.cmake, Boost headers, -include cstdint,
    -static-libstdc++ (MiSTer libstdc++ lacks GLIBCXX_3.4.29)), patch_cannonball_mister.py (software renderer; joystick only,
    triggers 0..32767; SDL_Init without HAPTIC/GAMECONTROLLER (hybrid SDL has neither); SDL_AudioInit(NULL) not "alsa").
    config.xml: window 320x224 scale 1 (core 320x240), 60 fps, no hires/widescreen, 44100, gear mode 2 (R high/L low), pad
    acc 0 brake 1 gear1 2 gear2 3 view 4 coin 6 start 7 menu 29; axes wheel 0 accel 5 brake 4. Runs 60 fps at ~30% CPU.
    cannonball-dx / cannonball-se: GLES2-only, C++23, no software renderer -> not usable; SE engine fixes worth cherry-picking later.
  * Dune II: OpenDUNE master -> ECWolf_DUNE2 (ECWolf core, 320x200). build-tools: opendune_build.sh (configure
    --host=armv7-neon-linux-gnueabihf needs ~/ionfury/bin/armv7-neon-linux-gnueabihf-* symlinks; all audio libs off ->
    dsp_sdl, midi_none: NO MUSIC), patch_opendune_mister.py (video_sdl2.c: pad as mouse: left stick pointer, R/A left click,
    B right click, d-pad/right stick arrows, Start/Back Esc, OK Enter). opendune.ini: datadir=data savedir=saves scalefactor=1
    renderer_software_fallback=1. Intro verified; menus/pad by Jess. OPTIONS.CFG missing message is normal (first run).
- 2026-11-25 C: drive at 0.1 GB free (WSL swap creation failed); cleanup survey recommendations given to Jess (nothing deleted).
- 2026-11-25 cleanup (Jess: "Do Sure - Probably"): removed OutrunCannonBall res/roms/Music/cannonball.exe/SDL2.dll/root
  config.xml (the set copy under games/dnk/ReNFS_OUTRUN is the only one now), Mars disc working files (.scram/.state/
  .subcode/.skeleton; .bin/.cue/.iso/.hash/.toc kept), PlunderandPillage/instfiles/Pirate.grp, 11 stale per-set zips
  (11/16-17), BorgNukem + Electric Highways PC exes/caches, ExtremePaintbrawl/VirtualStore, 573 Liquidator root files
  identical to the set (faq/, grid.jpg, duke3d.def kept). ~800 MB. Left for Jess: IonFury installer zips + mods,
  Mars .bin vs .iso, MalaPetaka PC exe, RiseoftheTriad root DARKWAR.WAD, Skilander root art, Witchaven2 raw/CD.

## 2026-11-25 00:40-01:05: OutRun (CannonBall, ReNFS_OUTRUN) crashes + "performance horrible"
- Two SIGSEGV exits (139) in Jess's first runs, each after the pacing log collapsed (300-frame windows: 280 on time ->
  299 late). The game's exit rewrote config.xml with window scale 2 (640x448 -> the core's 640x480 mode); the software
  SDL_Renderer scaled+converted each frame, plus simulated vsync over CannonBall's own SDL_Delay/audio-gap pacing.
- Fix: build-tools/rendersurface_mister.cpp (320x240 window, lookup straight into the RGB565 window surface, 0RGB->565
  per pixel since convert_palette() is not virtual), main.cpp vsync mode unconditional, eduke32_env.sh (now in the
  staging set too: PACE, SDL_MISTER_VSYNC=1, SDL_MISTER_DIRECT=1), mister_crash.c linked (cmake list(APPEND SRCS)).
  Hybrid driver facts: SDL_MISTER_VSYNC is read at SDL_Init (env OK), DIRECT needs the window = the mode's size
  (320x240) and pitch = w*bpp; the window size picks the mode (MISTER_PickMode: smallest it fits).
- Installed 01:05 (SS1 at MENU) md5 e634e0e6, cannonball.prev kept. Untested in play; the crash's location unknown
  until the reporter sees one. The staging eduke32_env.sh had not existed (the SS1's was made on the SS1 at 00:11).
- 01:10-01:30 OutRun: hires measured headless 45-50 fps (CPU saturated) vs 60 at 320x224 (~45%): hires out. MISTAKE:
  the headless test ran while Jess had just launched OutRun (CORENAME was ReNFS_OUTRUN at the start of the command and
  I did not abort): two instances, his picture pulled to 640x480i for 35 s. Rule from now: a test program on the SS1
  only after reading /tmp/CORENAME == MENU in the same command, and aborting otherwise (memory feedback_ss1_test_runs).
  Jess's run of the new build: 300/300 on time every window. cannonball.test (fps log + adaptive window, md5 4f9b4416)
  waits on the SS1 to replace cannonball at the next MENU. SE/DX survey in OutrunCannonBall/README.txt.
- 01:50-02:05 OutRun: SE engine fixes ported (patch script: edit_all helper; ghost cars, OOB road_y, fix_traffic, wheel slip,
  crash mute, 32-bit text, stack digits, otiles overflow, hiscore save on timeout) + audio drift (device 44100, chips 44400:
  740 samples/field). Build md5 ac9b788e installed gated on CORENAME==MENU; staging config.xml rate 44400 + fix_traffic.
  SE clone at ~/ionfury/third/cannonball-se (depth 50) for reference. Not ported: renderer/audio rewrites (hires only).
- 2026-11-25 OutRun "Enhanced mode and 60 fps": SS1 config.xml fps 2 / fix_bugs 1 / levelobjects 1 / preview 1 (hires,
  widescreen 0; .bak kept). Patch script: the menu's ENHANCED quick start no longer turns hires/widescreen on (it was
  the 640x480 slow mode trap). Rebuilt + installed; see OutrunCannonBall/README.txt.
- 2026-11-25 10:05 OutRun no screen: SIGABRT at start = SE ohud.cpp stack digits + surviving delete[] (edit_all skipped the
  empty replacement). Fixed in patch script, rebuilt, reinstalled. Lesson: an idempotent patch helper must not test `new in s`
  with an empty new; replace with a comment line instead of ''.
- 2026-11-25 10:45 Rise of the Triad pad dead (Jess: "Map controller"): rottexpr opened the SDL joystick in IN_Startup, before
  the video; the hybrid SDL attaches its virtual pads in the video init (SDL_mistervideo.c MISTER_InitJoysticks) -> none found,
  no events. Also pad keys never set LastScan (title/menus wait on it). patch_rottmister.py: open at the first event pump, LastScan
  on press, d-pad = arrows (walk/turn), left stick = walk/strafe, "mister: pad open: ..." log line, MISTER_PAD_LOG=1. Lesson for every
  SDL-joystick port on the hybrid SDL: SDL_NumJoysticks() is 0 until SDL_INIT_VIDEO. Staging launcher said jfrott (SS1: rott): fixed.
- 2026-11-25 12:20 Paintbrawl red markers: tile 4210 PB_REDMARK (make_pbmister.py), state pb_redmark + actor PB_REDMARK
  (make_pbgame.py; follower sprite owned by the red, killed with it). Build with `py -3.14` (Pillow), not python.exe (3.12,
  no PIL). Noticed, not fixed: make_pbmister.py puts PAINTBOX on 4186 after blank(MOONSKY1_ 4186) and BOTBALL/BOTSPLASH on
  4198/4199 = BIGFNTCURSOR/SMALLFNTCURSOR: name collisions (harmless so far: the sky names are only checks, the cursors draw
  a ball).
- 2026-11-25 12:05 Rise of the Triad pad, second cause: SDL joystick events carry the instance id, and the hybrid SDL re-attaches
  its virtual pads at every SDL video init (SetTextMode quits video; rott re-inits) -> new ids; `which != 0` dropped every button,
  hat and left-stick event while the polled right stick worked. Now matched by SDL_JoystickInstanceID, reopened on
  SDL_JOYDEVICEADDED, held keys released on REMOVED. Build 54613291 waits as rott.new (swap at MENU).
- 2026-11-25 12:30 Dune II (OpenDUNE) perf/audio: patch_opendune_perf.py (dsp_sdl.c silence = s_spec.silence [the 0x80 fill
  into an S16 device was the click], own linear resampler + 2 ms ramps in place of SDL_ConvertAudio [stalls at each sound,
  hypothesis: verify with the new "DSP_Play: N ms" and "s_timer_count = N (the game loop/timers)" log lines], video_sdl2.c
  direct RGB565 window-surface draw at scale 1). Installed 63d9cbce; eduke32_env.sh MISTER_HYBRID_PACE=1. Cheats: none in
  the game; opendune.ini debug_game/debug_scenario/debug_skip_dialogs/dune2_enhanced. Game speed is Options > Game speed.
  Lesson: SDL_OpenAudio(&want,&want) returns the device format: any 0x80/0 silence assumption must use spec.silence.
- 2026-11-25 12:55 OSD cheats (Jess: "wire all of these into the built in MiSTer FPGA OSD Cheat Menu"; then all hybrid games):
  survey in Cheats_Mapping.py -> Cheats_Mapping.xlsx (OSD pages per core from the .sv CONF_STRs, per-game mapping, the games'
  own codes, Needs Approval). Found: TekWar/Witchaven/Witchaven II/Corridor 8 already wired (mistercheats, 11/19); EDuke32 sets
  inherit Danik's UpdateCheats; Skilander has no cheats; Danik's games are his. Wired today: Dune II (patch_opendune_cheats.py:
  god = no damage to the player's house, T56 = 5000 credits + no-silo floor, T57 = s_debugForceWin; installed 5468669e),
  Rise of the Triad (patch_rottcheats.py: bit 33 god via DoGodMode, T56 OutfitPlayer+DoItemCheat, T57 EndLevel; installed
  1f79edd6), Corridor 7 (patch_ec7cheats.py: ECWolf's MiSTerCheats block ported, mister.cpp readers; installed 027de86a +
  pk3 538c7f3a). OutRun on the ReNFS core: labels are NFS's -> proposed mapping, needs Jess. Gotcha: opendune.c's
  `#include "rev.h"` sits inside #ifdef TOS; the prefix's SDL2/mister_hybrid.h is fine, the TOS block was the miss.
- 2026-11-25 13:10 Rise of the Triad (Taradino): set jfSW_ROTTTARA (taradino d279a7f7, RiseoftheTriad/build-tools/taradino_build.sh
  + patch_taradino_mister.py [reuses patch_rottmister.py's PAD block by regex; Taradino: tabs, Keystate[], SDL_GetRelativeMouseState,
  malloc zone, SDL_mixer FX, music_module_t -> mister_music_tara.c with Mix_HookMusic as the MIDI clock, CMake MISTER_EXTRA_OBJS]).
  rottexpr set renamed "Rise of the Triad (rottexpr)" in games.txt + mgl. Both unverified in play. Peer session claude-49 owns the
  upstream taradino PRs (#140, #141); SS1 sets are ours.
- 2026-11-25 13:20 Corridor 7 aim: patch_ec7aim.py (OSD Mouse/Stick Sensitivity readers ported from Danik's ecwolf + a squared
  response curve on the turn axis). Pending Jess's answers (remind him): OutRun cheat mapping on the ReNFS core (Turbo = infinite
  time, Rally Tracks = Japanese tracks, or leave), ROTT No Clipping (leave dead or map to fly), Dune II ini switches (which to set).
- 2026-11-25 13:45 Jess's three cheat decisions: OutRun option A (CannonBall main.cpp mister_osd_cheats: Turbo bit 35 = outrun.freeze_timer,
  Rally Tracks bit 31 = config.engine.jap + load_japanese_roms once; installed b635165c). ROTT No Clipping = fly powerup (DoMercuryModePowerup
  while FL_FLEET off) in both rottexpr (d5ccf908) and Taradino (01fc2f5c); the label needs a core build (lines in
  Corridor7AlienInvasion/build-tools/ECWolf.sv.cheats). Dune II: bits 36/37 read (debug_game live, g_mh_nofog in map.c/viewport.c; installed
  edff456b) but the ECWolf core has no such entries -> inert until a Quartus core build. Lesson: a block-wrapping edit (`{ extern ...; if (...) {`)
  broke map.c; declare file-scope externs after an include instead.
- 2026-11-25 14:00 "Check everything in to github": Desktop\EDUKE32 is now a git repo -> https://github.com/WindyCityJess/mister-hybrid-ports
  (PRIVATE; .gitignore whitelist: notes, *.py/*.sh/*.ps1/*.md/*.xlsx/*.mgl, build-tools/, MISTER_README.txt, the sets' launchers/switches/
  configs; game data, binaries, archives excluded; core.autocrlf false + .gitattributes `* -text` so the .sh files stay LF). Engine trees on
  `mister-build` branches of the forks: WindyCityJess/rottexpr (new fork), WindyCityJess/taradino (branch next to the other session's PR
  branches), WindyCityJess/OpenDUNE (new fork), WindyCityJess/EC7Wolf (main pushed to mister-build too), WindyCityJess/cannonball (new fork;
  orphan branch = the djyt snapshot + patches, no ROMs). Push script: scratchpad push_trees.sh pattern (token on stdin, GIT_ASKPASS in $HOME).

2026-11-29 18:40 (Jess: "create a folder for Turok in mister-hybrid-ports"): Turok\ held only Turok_MiSTer.bundle (a git bundle,
  one commit, made 18:23 by another session): the scaffold of a Turok hybrid core of its own from hybrid/new_core.sh (core/Turok.sv +
  the Template_MiSTer sys/, build.sh, package.sh, tools/, package/games.txt "TurokDinosaurHunter|Turok - Dinosaur Hunter", STATUS.md:
  colbyshores/turok-port compiles for ARM, no renderer/audio/link yet). Unpacked into Turok\ as plain files (one commit by WindyCityJess;
  the bundle stays on disk, ignored), hybrid/ added as the submodule Turok/hybrid = ItsDanik/Hybrid_MiSTer 17d254d (root .gitmodules;
  Turok/.gitmodules is the scaffold's own, for when the folder becomes the Turok_MiSTer repo). .gitignore: !Turok/**, Turok/*.bundle.
  ATTRIBUTION.md had a stray backtick at the start of 144 of its 146 lines (a PowerShell write, 11/25): stripped; Turok row added.
  GitHub says the repo moved: WindyCityJess/mister-hybrid-ports is now WindyCityJess/MiSTer-Boomer-Shooter-Collection (renamed by Jess;
  the old URL redirects). origin updated. Pushed as 3912a89 (identity WindyCityJess noreply, per ~/.claude/CLAUDE.md).

2026-11-29 19:05 (Jess: "Check into UnrealTournament under my Mister Boomer Shooter Collection"; from a cloud session, not the PC):
  UnrealTournament\ added, as Turok was: the Unreal Tournament hybrid core as plain files = branch main (ff08551) of
  WindyCityJess/SurrealEngine_MiSTer (core/SurrealEngine.sv + the Template_MiSTer sys/, build.sh, package.sh, tools/, package/,
  README, NOTES, BACKLOG), with two submodules in the root .gitmodules: UnrealTournament/hybrid = ItsDanik/Hybrid_MiSTer 17d254d and
  UnrealTournament/surrealengine = WindyCityJess/SurrealEngine_MiSTer branch mister c0ddd2b (dpjudas/SurrealEngine 03b4682 + the
  software render device, the GPU-free MISTER_HYBRID build, SDL audio, the gamepad for an 8BitDo Pro). UnrealTournament/.gitmodules
  is the core's own, as in its repo. The public repo stays as it is and is where the engine is pushed; this folder is its copy here.
  State: builds for x86-64 and ARMv7, SoftwareRenderTest passes on both; never run with game data, on a MiSTer, or through Quartus.
  .gitignore: !UnrealTournament/**, and !**/core/sys/*.vhd after the "never" list: **/*.vhd (disk images) was also dropping the
  framework's two VHDL sources, ascal.vhd and pll_hdmi_adj.vhd, without which a core does not build. Turok/core/sys lacks the same
  two in the repo (47 of 49 files): they are on the PC and will be picked up by the next git add there.
  ATTRIBUTION.md: Unreal Tournament row added.
2026-11-29 19:05 (Jess: "readme.md needs to be rebuilt from scratch"): README.md was a stray Solarus core README; rewritten from a survey
  of the whole repo (games by core with state, root files, how to use, switches, OSD, controller, building, forks/PRs [taradino #140/#141
  merged], performance, known issues, rules, attribution). Defaults.txt had a stray job-hunt line at its end: removed. Jess deleted the
  old README.md and the root README.txt on GitHub (19:06) while this was in progress; a rebase onto the cloud session's UnrealTournament
  commit plus those deletes tangled (stash pop re-conflicted), so main was moved to origin/main and the work re-applied as one commit.
  (Jess: "Create an UnrealTournament folder"): the cloud session had already pushed the SurrealEngine scaffold; the README row describes it.
  Turok/core/sys ascal.vhd + pll_hdmi_adj.vhd added now that !**/core/sys/*.vhd lets them through. Lesson: never `git stash` during a
  rebase in this tree; move the branch and re-apply instead.
2026-11-29 19:50 (Jess: "Continue Turok build"): the renderer. turok-port cloned to ~/ionfury/third/turok-port (da8f3ae); all 90 TUs
  compile with the WSL cross gcc (the scaffold's build_game_arm.sh was CRLF-broken until the LF fix). Written in Turok/mister/:
  gfx_soft.cpp (software GfxRenderingAPI: the GL fragment shader of gfx_opengl.cpp replicated per pixel, attribute layout as the GL
  vertex attributes, viewport/scissor in GL y-up window coords, z clamped), gfx_mister.cpp (gfx_sdl2.cpp minus GL: window surface
  RGB565 + SDL_MISTER_DIRECT/VSYNC hints, joystick API with MISTER_HYBRID_JN button lookup), patch_turok_mister.py (GFX_USE_MISTER in
  turok_gfx.c, audio.c), softtest.cpp; tools/build_mister.sh (no Docker: ~/ionfury/bin gcc 14 + the EDuke32_MiSTer SDL prefix).
  Bug found by softtest: attribute offsets were absolute (incl. x,y,z,w) while Vtx::a starts after them -> NaN colours; fixed
  (offsets relative). First ARM link OK: turok e0c4cc14, glibc<=2.27. Test set jfSW_TUROK (jfSW core, jn R,B,A,L,Y,X,Select,Start;
  the launcher checks for a *.z64 and puts the message up otherwise; TUROK_ROM exported). SS1 was off (both IPs): nothing installed.
  Fork WindyCityJess/turok-port branch mister b74e35a = the engine side; Turok/turok submodule points at it.
  19:55: map_jn was used before its declaration (the first rebuild failed, the first binary had no JN lookup); fixed, turok 1a8ca143
  staged in Turok/games/dnk/jfSW_TUROK (fork mister b116637). tools/install_ss1.sh installs the set at MENU (ROM check in the
  launcher; lists appended). SS1 still off.

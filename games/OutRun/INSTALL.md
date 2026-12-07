OutRun (Sega, 1986) with the CannonBall engine on the MiSTer, 2026-11-25

The port: CannonBall by djyt (https://github.com/djyt/cannonball, the upstream snapshot in source\), built
for the ARM with the hybrid SDL (software renderer) and run on Danik's ReNFS hybrid core (Need for Speed:
its buttons are already Accelerate, Brake, Gear Up, Gear Down, Camera; its OSD has a wheel), as the set
ReNFS_OUTRUN:

  SS1: games/dnk/ReNFS_OUTRUN/     cannonball (the program), config.xml, roms/ (OutRun Revision B, 40 files
                                   with the Japanese program ROMs and the repaired PCM ROM), res/ (the
                                   engine's tables + the custom music: Switch .bin tracks and Saturn/Switch
                                   WAVs, 357 MB), danik_hybrid_launch.sh, mh_message, hiscores.xml (written)
       games/dnk/ReNFS/games.txt   OUTRUN|OutRun
       _Other/dnk-OutRun.mgl
  here: games/dnk/ReNFS_OUTRUN/ (the same), build-tools/, dnk-OutRun.mgl

Controls (ReNFS core button names; the OSD's "Define ReNFS buttons"):
  Accelerate (A)   accelerate (digital)      Brake (B)      brake (digital)
  Gear Up (R)      high gear                 Gear Down (L)  low gear  (gear mode 2: separate buttons)
  Camera (X)       view                      Map (Select)   coin        Pause (Start)  start
  Menu Back        the game's menu           d-pad          menus / steering
  left stick (or a wheel the core knows)     steering (analog)
  R2 / gas pedal   accelerate (analog)       L2 / brake pedal  brake (analog)   (axes 5 and 4)
config.xml: windowed 320x224 at scale 1 (the core shows it in its 320x240 mode), 60 fps, no hires, no
widescreen (the ARM), 44.1 kHz sound, free play, custom music on.

Endprodukt/cannonball-dx (looked at 2026-11-25): a fork of J1mbo/cannonball-se, not of djyt; both are
OpenGL ES 2 only (EGL + GLESv2 required, C++23, OpenMP, tinyxml2, mpg123) with no software renderer, so
neither builds for the MiSTer as it is. DX's own work (Sep-Oct 2026) is wheel/FFB binding matrices, 21:9,
3x/4x engine resolution, xBRZ/HQX scalers, 120 fps, lamp outputs, MAME outrun.zip loading: nothing for a
320x224 software target. SE's engine bug fixes are the ones worth carrying later (ghost cars at
checkpoints, an OTraffic out-of-bounds write, OTiles h_scroll overflow, sound reinit and video-restart
crashes, vsync init), by diffing its src/main/engine against upstream.

build-tools/
  cannonball_build.sh          the WSL build (copies source\ to ~/ionfury/third/cannonball, patches, cmake)
  patch_cannonball_mister.py   software renderer; joystick only (no game-controller defaults); triggers
                               0..32767; writes cmake/mister.cmake (Boost headers in ~/ionfury/third/dl/boost)

2026-11-25 01:00, after WindyCityJess's first runs (two crashes, "performance is horrible, sound is stuttering and video is
like screenshots"): the log's pacing lines went from 280 of 300 frames on time to 299 late before each crash
(exit code 139, a segmentation fault, nothing more in the log). The game had rewritten config.xml with window
scale 2 at exit: a 640x448 window, which put the core in its 640x480 mode, and the software SDL_Renderer scaled
and converted every frame into it (32-bit surface -> streaming texture -> clear -> scaled copy -> RGB565) with
its simulated vsync on top of the game's own SDL_Delay pacing and audio-gap speed adjustment.
  - build-tools/rendersurface_mister.cpp replaces src/main/sdl2/rendersurface.cpp: a 320x240 window whatever
    config.xml says, the palette lookup written straight into the driver's RGB565 window surface (the
    library's own frame buffer with SDL_MISTER_DIRECT=1), SDL_UpdateWindowSurface() hands it over.
  - main.cpp: the frame loop runs in its vsync mode (no SDL_Delay, no speed adjustment); eduke32_env.sh sets
    SDL_MISTER_VSYNC=1 so that hand-over waits for the core's vblank: one frame a field, 59.64 a second
    (the hybrid README's rule), SDL_MISTER_DIRECT=1 and MISTER_HYBRID_PACE=1 (the pacing lines).
  - shared/jf-mister-tools/mister_crash.c (the jfbuild ports' reporter) is linked in: the next crash prints the signal,
    pc/lr/sp and a backtrace to the log; addr2line -e ~/ionfury/third/cannonball/build/cannonball -f -C -i.
  - config.xml on the SS1: scale back to 1 (the code ignores it now).
  Installed as games/dnk/ReNFS_OUTRUN/cannonball (md5 e634e0e6), the first build kept as cannonball.prev.

2026-11-25 01:30, measured (headless runs of the new build on the SS1, CANNONBALL_FPSLOG=1, fps printed a second):
  320x224: 60 fps at ~45% of a CPU (with another instance running at the same time, so less in truth);
  hires 640x448: 45-50 fps with the CPU saturated. Hires is out on the Cortex-A9 as the engine stands.
  WindyCityJess's run of the new build at the same time: every 300-frame window 300 on time, the frame handed over
  3.4-5.4 ms into the field (the stretch of "frame (two fields)" windows is the test instance pulling the
  core into 640x480i; a test must never run while a game is on). What the picture can still gain is the
  MiSTer's own scaler settings (MiSTer.ini section for the core: vscale_mode, a CRT filter), not the game's.
  cannonball-dx (Endprodukt) and cannonball-se (J1mbo), looked at again: DX adds wheels/FFB/21:9/scalers for
  PCs, nothing for a 320x224 software target. SE has the software-engine speedups that would make hires
  possible (hwtiles: on-screen tilemap window only, overwrite mask and tile clip, NEON tile-row kernel for
  hires; hwsprites jump table "30% faster than MAME's"; "Tier 1: cut per-frame memory work") and small engine
  fixes (32-bit numeric display on the radio screen, traffic brake-check on a stale car-ahead speed,
  consistent wheel slip under fix_bugs, skid on every corner, hi-res sprite geometry). Its video-restart fix
  ("black screen after GL context restart; virtual ~RenderBase()") is the area of WindyCityJess's crashes (he changed
  video settings in the game). Porting the speedups is a day's work with measurement; not done.
  build-tools: the build with the fps log and the adaptive window (hires -> 640x480) is cannonball.test on
  the SS1 (md5 4f9b4416), to replace cannonball when the core is not running.

2026-11-25 02:00 (WindyCityJess: "do it"): CannonBall-SE's engine fixes carried into patch_cannonball_mister.py, on the
djyt text ("JJP" = SE's author): ghost cars near checkpoints (oentry.hpp hidden counter, otraffic.cpp: a
sprite on the removed side of a split is hidden 4 frames and not collision-checked), the road_y[] out-of-bounds
read in the traffic incline, the stale "car ahead" speed (engine.fix_traffic, 1 in config.xml), wheel slip from
the cornering strength and skids on every corner (fix_bugs, oferrari.cpp), the engine mute while the car flips
(ocrash.cpp), 32-bit text (ohud.cpp casts) and the HUD digit routines on the stack, the tilemap scroll int32
overflow (otiles.cpp), the high score saved when the entry timer runs out (ohiscore score_position(),
outrun.cpp GS_BEST2). Audio drift: the device opens at 44100 (the core's rate) while config.xml's <rate> is
44400, the chips' rate: 740 samples a 59.64 Hz field instead of 735 (the buffer no longer runs dry every
twenty seconds; the surplus is absorbed by the overflow wait; pitch 0.7% down). Not carried: the renderer and
audio rewrites, hi-res sprites, CRT/NTSC filters, shaders, MP3, force feedback, cabinet outputs.
Installed on the SS1 (menu up): cannonball md5 ac9b788e, config.xml rate/fix_traffic; cannonball.prev = the
first (SDL_Renderer) build. A 15 s headless start check ran right after.

2026-11-25 (WindyCityJess: "Switch it to Enhanced mode and 60 fps"): the SS1's config.xml set to the enhanced values (fps 2 =
60 fps smooth, fix_bugs 1, levelobjects 1, preview 1; new_attract and fix_samples were already 1; hires and
widescreen stay 0; the previous file is config.xml.bak). The menu's ENHANCED quick start (menu.cpp start_game,
settings 1) also switched hires and widescreen on, which is the core's 640x480 mode at 45-50 fps on this ARM, so
picking ENHANCED there is the likely way the saved settings fell into the slow mode; the MiSTer patch now keeps
both off in that block and applies the rest of the enhanced set. ORIGINAL in the same menu still sets fps 1 and
fix_bugs 0 (that is what original means); the VIDEO menu's HIRES toggle is untouched.

2026-11-25 10:05 (WindyCityJess: "Got no screen after trying to start game"): the 09:42 build died before the menu with
"double free or corruption (out)" + SIGABRT (the crash reporter's first catch). Cause: the SE hunk that put the HUD
digit arrays on the stack (ohud.cpp) was meant to drop the two "delete[] digits;" lines too, but edit_all()'s
idempotence check ("if new in s: continue") treated the empty replacement as already applied, so both deletes
survived and the first score draw freed a stack address. The check now ignores an empty replacement and the
delete lines become a comment. The same hunk was in the 02:00 build (md5 ac9b788e), which was never run: the
last working run (01:14) was the first direct-render build. Rebuilt and reinstalled.

2026-11-25 13:45: the ReNFS core's OSD Cheats page for OutRun (WindyCityJess: option A): Turbo = the race timer frozen (infinite
time; not in Time Trial, which freezes anyway), Rally Tracks = the Japanese tracks from the next game (the Japanese
ROMs load the first time it is switched on; a missing set logs "Rally Tracks: the Japanese track ROMs were not found").
The other seven entries (Need for Speed's) do nothing. Installed cannonball b635165c.

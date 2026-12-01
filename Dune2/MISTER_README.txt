Dune II: The Building of a Dynasty (Westwood, 1992; v1.07 EU data) on the MiSTer, 2026-11-25

The port: OpenDUNE (https://github.com/OpenDUNE/OpenDUNE, GPL-2.0, master ebea79a of 2026-09-30, 137
commits past the 0.9 release of 2018: the SDL software-renderer option, Atari/OS2/macOS work), built for
the ARM with the hybrid SDL and run on Danik's ECWolf hybrid core (320x200, the game's own mode), as the
set ECWolf_DUNE2:

  SS1: games/dnk/ECWolf_DUNE2/     opendune (the program), opendune.ini, data/ (the 13 PAKs, DUNE2.EXE,
                                   DUNE.CFG), saves/, danik_hybrid_launch.sh, mh_message
       games/dnk/ECWolf/games.txt  DUNE2|Dune II
       _Other/dnk-Dune II.mgl
  here: games/dnk/ECWolf_DUNE2/ (the same), build-tools/, dnk-Dune II.mgl

Controls: a USB mouse and keyboard work as on the PC. The pad (the ECWolf core's button names):
  left stick            moves the pointer          d-pad, right stick   scroll the map (arrow keys)
  Fire (R), Run (A)     left mouse button          Open (B)             right mouse button
  Menu (Start), Menu Back  Esc                     Menu OK              Enter
No music: OpenDUNE's music needs munt (MT-32 emulation) or FluidSynth, neither buildable for the MiSTer
as it is; sound effects and voices play through SDL. A core-synthesizer path (the hybrid's MIDI, as
Rise of the Triad uses) would be custom work in src/audio.

build-tools/
  opendune_build.sh          the WSL build (clone, configure for armv7-neon-linux-gnueabihf with every audio
                             library off, make, copy into the set folder)
  patch_opendune_mister.py   the pad-as-mouse code in src/video/video_sdl2.c (OpenDUNE has no joystick code)

2026-11-25 (WindyCityJess: "look for performance improvements, the animations seem slow, audio has a click at the start of
each audio event"): build-tools/patch_opendune_perf.py (run by opendune_build.sh after the pad patch):
  the click      dsp_sdl.c asked SDL for 8-bit stereo but SDL_OpenAudio(&spec, &spec) handed back the hybrid
                 device's 16-bit 44100, and the callback's 0x80 "silence" fill was -32640 as a 16-bit sample: a
                 DC step at the end of every sound and through the pause after it. The fill is the device's
                 silence now, and every VOC gets a 2 ms ramp in and out.
  the stalls     the log's "s_timer_count = N" lines (the loop missed N ticks of 8.3 ms; 59 in one session, up to
                 21 = 175 ms) are frames the game skipped: motion stutters. Likely cause: SDL_ConvertAudio's
                 windowed-sinc resampler converting each VOC to 44100 inside the game loop as the sound starts,
                 tens of ms on this ARM. Replaced by linear interpolation (8-bit VOCs deserve no more); a
                 "mister: DSP_Play: N ms" line logs any conversion over 4 ms. The warning now says where a slow
                 iteration spent its time ("the game loop N ms, the timers N ms": the timers are Video_Tick).
  the drawing    at scale 1 the frame goes from the game's 8-bit screen straight into the RGB565 window surface
                 (dirty rectangle only); before: a 32-bit texture fill plus the software renderer's 32->16 blit
                 of the whole frame every present. eduke32_env.sh: MISTER_HYBRID_PACE=1 (pacing lines in the log).
                 Not SDL_MISTER_DIRECT: the game repaints dirty rectangles, which needs a persistent surface.
  game speed     OpenDUNE runs the game clock at the DOS pace (60 Hz timers, time-based: slow frames never slow
                 the clock). "Slow animations" at Normal is the original's pace; Options > Game speed (saved to
                 saves/OPTIONS.CFG) has Fast and Fastest, which scale unit speed, build times and more.
  cheats         Dune II has no cheat codes; OpenDUNE's opendune.ini switches: debug_game=1 (select and command
                 the enemy's units, hints off), debug_scenario=1 (no fog, the game frozen: a map viewer),
                 debug_skip_dialogs=1, dune2_enhanced=0 (the original's bugs back, among them the ones players
                 used as cheats: the Deviator keeping units, the AI not retaliating), startport_unit_cap=1.
Installed opendune md5 63d9cbce (opendune.prev kept). Unverified in play.

2026-11-25 12:50: the ECWolf core's OSD Cheats page (build-tools/patch_opendune_cheats.py): God Mode = the player's
units and structures take no damage; Give Weapons/Ammo/Keys = 5000 credits (the no-silo floor raised so the cap
keeps them); Next Level = the mission is won. The ini switches stay in opendune.ini. Installed opendune 5468669e.

2026-11-25 13:45: two more OSD switches prepared in the game (status bits 36 = Control Enemy Units [debug_game at run
time], 37 = No Fog [g_mh_nofog in map.c / gui/viewport.c]; installed opendune edff456b). The ECWolf core has no such
entries, so they are inert until a core build adds the two CONF_STR lines in Corridor7AlienInvasion/build-tools/
ECWolf.sv.cheats. Meanwhile opendune.ini stays the way to set them.

"""CannonBall (djyt, the OutRun engine; the upstream snapshot in Outrun\\source) on the MiSTer's
ReNFS hybrid core.

- sdl2/rendersurface.cpp: the SDL renderer is the software one (the hybrid SDL has no accelerated renderer).
- sdl2/input.cpp: the pad is always an SDL joystick (never a game controller, whose default bindings would
  override config.xml), and the triggers scale from 0..32767 (the hybrid library's triggers and a wheel's
  pedals on axes 4 and 5), not from -32768.
- main.cpp: SDL_Init without the haptic and game-controller subsystems (the hybrid SDL has neither).
- sdl2/audio.cpp: SDL's default audio driver (the hybrid's), not a forced ALSA.
- cmake/mister.cmake (written here): Boost headers, the hybrid SDL prefix, no OpenGL.
usage: patch_cannonball_mister.py <cannonball tree>   (idempotent)"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel); s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
    for old, new in pairs:
        if new in s: continue
        assert s.count(old) == 1, (rel, old[:60], s.count(old))
        s = s.replace(old, new); n += 1
    if n: open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched' if n else 'already')

# sdl2/rendersurface.cpp -> build-tools/rendersurface_mister.cpp (2026-11-25): the frame straight into the driver's
# RGB565 window surface at 320x240, no SDL_Renderer/texture/scaled copy, vsync from the core (SDL_MISTER_VSYNC=1
# and SDL_MISTER_DIRECT=1 in the set's eduke32_env.sh); the first build's software SDL_Renderer at the config's
# window scale 2 (640x448, the core's 640x480 mode) fell behind 60 fps within minutes
import shutil
_here = os.path.dirname(os.path.abspath(__file__))
_rs = os.path.join(root, 'src', 'main', 'sdl2', 'rendersurface.cpp')
_src = open(os.path.join(_here, 'rendersurface_mister.cpp'), 'rb').read()
if not os.path.exists(_rs) or open(_rs, 'rb').read() != _src:
    open(_rs, 'wb').write(_src); print('src/main/sdl2/rendersurface.cpp replaced (MiSTer)')
else:
    print('src/main/sdl2/rendersurface.cpp already')
edit('src/main/sdl2/input.cpp', [
    ('    if (controller != NULL)\n        return value / 0x80;\n    else\n        return (value + 0x8000) / 0x100;',
     "    // MiSTer: the hybrid library gives the triggers (and a wheel's pedals) as 0..32767 on joystick axes 4 and 5\n    (void)controller;\n    return value < 0 ? 0 : value / 0x80;"),
    ('        if (SDL_IsGameController(pad_id))\n',
     '        if (0 && SDL_IsGameController(pad_id))   /* MiSTer: config.xml binds the joystick; a controller mapping would override it */\n')])
edit('src/main/main.cpp', [
    ('SDL_Init(SDL_INIT_TIMER | SDL_INIT_VIDEO | SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER | SDL_INIT_HAPTIC)',
     'SDL_Init(SDL_INIT_TIMER | SDL_INIT_VIDEO | SDL_INIT_JOYSTICK)   /* MiSTer: the hybrid SDL has no haptic or game-controller subsystem */'),
    # the frame loop is paced by the core's vblank (SDL_MISTER_VSYNC=1: SDL_UpdateWindowSurface waits for it), not by
    # SDL_Delay and the audio-gap speed adjustment; config.xml's vsync 1 keeps it
    ('bool vsync = config.video.vsync == 1 && video.supports_vsync();',
     'bool vsync = config.video.vsync == 1;   /* MiSTer: the driver waits for the core\'s vblank in SDL_UpdateWindowSurface() */'),
    # CANNONBALL_FPSLOG=1: the frames of every second to the log (the measurement of the render modes, 2026-11-25)
    ('        if (config.video.fps_count)\n        {\n            frame++;',
     '        if (config.video.fps_count || getenv("CANNONBALL_FPSLOG"))   /* MiSTer: or logged */\n        {\n            frame++;'),
    ('                fps_counter = frame;\n                frame       = 0;',
     '                fps_counter = frame;\n                if (getenv("CANNONBALL_FPSLOG")) fprintf(stderr, "cannonball: %d fps\\n", frame);   /* MiSTer */\n                frame       = 0;')])
edit('src/main/sdl2/audio.cpp', [
    ('	        if (SDL_AudioInit("alsa") != 0) \n',
     '	        if (SDL_AudioInit(NULL) != 0)   /* MiSTer: the hybrid SDL\'s own audio driver, not ALSA */\n')])
# ---- engine fixes carried from CannonBall-SE (J1mbo, github.com/J1mbo/cannonball-se, 2026-11-25; "JJP" in the
# comments is its author). Each hunk is the SE change on the djyt text; the renderer and audio rewrites are not here.
def edit_all(rel, pairs):   # every occurrence (the HUD's two digit routines)
    p = os.path.join(root, rel); s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
    for old, new in pairs:
        if new and new in s: continue   # an empty replacement is always 'in s'
        assert s.count(old) >= 1, (rel, old[:60])
        s = s.replace(old, new); n += 1
    if n: open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched' if n else 'already')

# ghost cars near checkpoints: a traffic sprite on the side of a road split that is being removed was still
# collision-checked (and drawn) for a few frames; it is hidden for 4 frames (60 fps) / 2 and skipped meanwhile
edit('src/main/engine/oentry.hpp', [
    ('    int16_t pass_props;\n',
     '    int16_t pass_props;\n\n    // ghost cars fix (CannonBall-SE): a traffic sprite is hidden while this counts down\n    int hidden;\n'),
    ('        pass_props = 0;\n', '        pass_props = 0;\n        hidden = 0;\n')])
edit('src/main/engine/otraffic.cpp', [
    # the stale "car ahead" speed: a recycled slot kept the last occupant's traffic_near_speed, so a car with
    # nothing ahead could brake to 0x70; it starts at the car's own cruise speed (engine.fix_traffic, SE)
    ('            sprite->traffic_orig_speed = 0xD4;\n            sprite->function_holder = TRAFFIC_ENTRY;',
     '            sprite->traffic_orig_speed = 0xD4;\n            if (config.engine.fix_traffic)   // SE: the stage 1 pre-placed cars never pass spawn_car()\n                sprite->traffic_near_speed = sprite->traffic_orig_speed;\n            sprite->function_holder = TRAFFIC_ENTRY;'),
    ('    sprite->traffic_speed = traffic_speed_avg;\n\n    // Randomize Type of traffic to spawn',
     '    sprite->traffic_speed = traffic_speed_avg;\n    if (config.engine.fix_traffic)   // SE: stale near-speed fix, see move_spawned_sprite()\n        sprite->traffic_near_speed = sprite->traffic_orig_speed;\n\n    // Randomize Type of traffic to spawn'),
    ('    sprite->type = TYPE[spawn_index] << 3;\n    sprite->function_holder = TRAFFIC_TICK;\n}',
     '    sprite->type = TYPE[spawn_index] << 3;\n    sprite->function_holder = TRAFFIC_TICK;\n    sprite->hidden = 0;   // SE ghost car fix\n}'),
    ('        // Check for collision with player\'s car\n        check_collision(sprite);',
     '        // Check for collision with player\'s car (not a hidden one: SE ghost car fix)\n        if (sprite->hidden == 0)\n            check_collision(sprite);'),
    ('    if (oinitengine.road_remove_split)\n    {\n        if (((oinitengine.route_selected ^ sprite->control) & OSprites::TRAFFIC_RHS) == 0) \n            return;\n    }\n',
     '    if (oinitengine.road_remove_split)\n    {\n        if (((oinitengine.route_selected ^ sprite->control) & OSprites::TRAFFIC_RHS) == 0)\n        {\n            sprite->hidden = (config.fps == 60) ? 4 : 2;   // SE ghost car fix: a sprite that may come back wrong\n            return;\n        }\n    }\n    else if (sprite->hidden > 0)\n        sprite->hidden -= 1;   // SE: masked until it has counted down\n'),
    # an out-of-bounds read of road_y[] when road_p0 is at the start of the array (SE)
    ('    int16_t y = oroad.road_y[oroad.road_p0 - (0x10 / 2)] - oroad.road_y[oroad.road_p0];',
     '    int16_t y = 0;   // SE: road_y[road_p0 - 8] read out of bounds when road_p0 was at the start\n    if (oroad.road_p0 > (0x10 / 2))\n        y = oroad.road_y[oroad.road_p0 - (0x10 / 2)] - oroad.road_y[oroad.road_p0];')])
# wheel slip from the cornering strength (fix_bugs): the original detection compared the car\'s x movement with the
# road type, which is wrong on level transitions and misses one exit corner; the skid is now consistent (SE)
edit('src/main/engine/oferrari.cpp', [
    ('    int16_t road_curve = oinitengine.road_curve;\n    if (road_curve)\n    {\n        road_curve -= 0x40;\n',
     '    int16_t road_curve = oinitengine.road_curve;\n    cornering = 0;\n    if (road_curve)\n    {\n        road_curve -= 0x40;\n        int16_t steering_unadjusted = steering < 0 ? -steering : steering;   // SE wheel slip\n'),
    ('                steering = result / 0x24C0;\n            }\n        }\n    }\n\n    steering >>= 3;',
     '                steering = result / 0x24C0;\n            }\n        }\n        if (config.engine.fix_bugs)\n        {\n            // SE: the tyre slip from the steering the curve took away (the original code is in\n            // do_sound_score_slip(), kept for fix_bugs off)\n            int16_t steering_adjusted = steering < 0 ? -steering : steering;\n            if (steering_unadjusted >= 0x70 && (steering_unadjusted - steering_adjusted) > 0x2)\n                cornering = -1;\n        }\n    }\n\n    steering >>= 3;'),
    ('    // Curved Road\n    if (oinitengine.road_type != OInitEngine::ROAD_STRAIGHT)\n    {\n        int16_t steering = oinputs.steering_adjust;',
     '    // Curved Road (the original slip detection; with fix_bugs the cornering strength decides, in set_ferrari_x(): SE)\n    if (!config.engine.fix_bugs)\n    {\n    if (oinitengine.road_type != OInitEngine::ROAD_STRAIGHT)\n    {\n        int16_t steering = oinputs.steering_adjust;'),
    ('    else\n        cornering = 0;\n\n    // update_score:',
     '    else\n        cornering = 0;\n    }\n\n    // update_score:')])
# the engine is quiet while the car flips in a crash (fix_bugs; SE)
edit('src/main/engine/ocrash.cpp', [
    ('#include "engine/ocrash.hpp"\n', '#include "engine/ocrash.hpp"\n#include "frontend/config.hpp"\n'),
    ('        case 2:\n            do_car_flip();', '        case 2:\n            if (config.engine.fix_bugs)\n                oferrari.rev_pitch1 = 0;   // SE: the engine is mute while the car flips\n            do_car_flip();')])
# text on 32-bit targets: a char above 127 went negative and drew the wrong tile (custom track names); two heap
# allocations a digit draw became stack arrays (SE)
edit_all('src/main/engine/ohud.cpp', [
    ('        char c = *text++;', '        uint16_t c = static_cast<uint16_t>(static_cast<unsigned char>(*text++));   // SE: 32-bit targets'),
    ('    uint8_t* digits = new uint8_t[8];', '    uint8_t digits[8];   // SE: no heap allocation a draw'),
    ('    delete[] digits;\n', '    // (SE: digits is on the stack; 2026-11-25 the surviving delete[] here was a SIGABRT at the first score draw)\n')])
# the tilemap scroll target overflowed int32 (SE)
edit('src/main/engine/otiles.cpp', [
    ('        int32_t tilemap_h_target = (oroad.tilemap_h_target << 5) & 0xFFFF;\n        tilemap_h_target <<= 16;\n        int32_t tilemap_x = tilemap_h_target - (tilemap_h_scr << 5);',
     '        // SE: unsigned, the shift overflowed int32\n        uint32_t t = ((uint32_t)oroad.tilemap_h_target << 5) & 0xFFFFu;\n        t <<= 16;\n        int32_t tilemap_x = (int32_t)(t - ((uint32_t)tilemap_h_scr << 5));')])
# a new high score is saved when the entry timer runs out too, not only on a finished entry (SE)
edit('src/main/engine/ohiscore.hpp', [
    ('    void display_scores();\n', '    void display_scores();\n    int score_position();   // the new score\'s slot, -1 if none (SE: saved on time-out as well)\n')])
_hs = os.path.join(root, 'src', 'main', 'engine', 'ohiscore.cpp')
_s = open(_hs, encoding='utf-8', errors='surrogateescape', newline='').read()
if 'OHiScore::score_position' not in _s:
    open(_hs, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(_s.rstrip('\n') + '\n\nint OHiScore::score_position()   // SE\n{\n    return score_pos;\n}\n')
    print('src/main/engine/ohiscore.cpp patched')
edit('src/main/engine/outrun.cpp', [
    ('            if (decrement_timers())\n            {\n                //ROM:0000B700',
     '            if (decrement_timers())\n            {\n                if (ohiscore.score_position() > -1)   // SE: the score is kept when the entry times out on "ED"\n                    config.save_scores(outrun.cannonball_mode == Outrun::MODE_ORIGINAL);\n                //ROM:0000B700')])
# engine.fix_traffic in config.xml (1 here; SE\'s default is the original behaviour)
edit('src/main/frontend/config.hpp', [
    ('    bool fix_bugs;\n    bool fix_bugs_backup;\n', '    bool fix_bugs;\n    bool fix_bugs_backup;\n    bool fix_traffic;   // SE: a spawned car starts with its own cruise speed as the "car ahead" speed\n')])
edit('src/main/frontend/config.cpp', [
    ('    engine.fix_timer       = pt_config.get("engine.fix_timer",    0) != 0;\n',
     '    engine.fix_timer       = pt_config.get("engine.fix_timer",    0) != 0;\n    engine.fix_traffic     = pt_config.get("engine.fix_traffic",  1) != 0;   // SE\n'),
    ('    pt_config.put("engine.fix_timer",       (int) engine.fix_timer);\n',
     '    pt_config.put("engine.fix_timer",       (int) engine.fix_timer);\n    pt_config.put("engine.fix_traffic",     (int) engine.fix_traffic);\n')])
# the menu's ENHANCED quick start switched hires and widescreen on with the other enhanced settings: hires is the
# core's 640x480 mode and 45-50 fps on this ARM (measured 2026-11-25), widescreen 398 columns cropped to the 4:3
# screen; both stay off here, the rest of the enhanced set (60 fps, fixed bugs, enhanced objects, new attract,
# music preview) is applied as upstream
edit('src/main/frontend/menu.cpp', [
    ('        config.set_fps(config.video.fps = 2);\n        config.video.widescreen     = 1;\n        config.video.hires          = 1;\n',
     '        config.set_fps(config.video.fps = 2);\n        config.video.widescreen     = 0;   // MiSTer: the 4:3 screen crops a widescreen frame\n        config.video.hires          = 0;   // MiSTer: hires is the core\'s 640x480 mode, 45-50 fps on this ARM\n')])
# the audio drift: the core takes a frame every 59.64 Hz field and plays 44100 samples a second; the engine made
# rate/60 samples a frame, 735, so the buffer drained 265 a second and ran dry every twenty seconds. The device
# stays at 44.1k (MH_AUDIO_RATE); config.xml\'s rate, 44400, is the sound chips\' rate: 740 samples a field, a
# hair more than the field takes, which the buffer\'s overflow wait absorbs without a glitch (pitch 0.7% down,
# as the arcade board\'s 60.05 Hz against this refresh)
edit('src/main/sdl2/audio.cpp', [
    ('        desired.freq     = config.sound.rate;',
     '        desired.freq     = 44100;   /* MiSTer: the core\'s rate; config.sound.rate is the chips\' (44400: 740 samples a 59.64 Hz field) */')])

# the crash reporter of the jfbuild ports (shared\jf-mister-tools\mister_crash.c): a SIGSEGV/BUS/ILL/
# FPE/ABRT prints pc/lr/sp, the address and the raw backtrace to the log before the exit code 128+signal; the
# addresses are the binary's (-no-pie): addr2line -e build/cannonball -f -C -i 0x...
shutil.copyfile(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', 'shared', 'jf-mister-tools', 'mister_crash.c'),
                os.path.join(root, 'src', 'main', 'mister_crash.c'))
edit('cmake/CMakeLists.txt', [
    ('add_executable(cannonball ${SRCS})',
     'list(APPEND SRCS "${main_cpp_base}/mister_crash.c")   # MiSTer: the crash reporter\nadd_executable(cannonball ${SRCS})')])
home = os.path.expanduser('~')
cm = os.path.join(root, 'cmake', 'mister.cmake')
open(cm, 'w', newline='\n').write(
    '# CannonBall on the MiSTer hybrid core (ARM, the hybrid SDL2: software rendering, no OpenGL)\n'
    'set(boost_dir %s/ionfury/third/dl/boost)\n'
    'set(sdl2_dir %s/ionfury/EDuke32_MiSTer/build/sdl/mister/prefix/lib/cmake/SDL2)\n'
    'set(platform_link_libs %s/ionfury/EDuke32_MiSTer/build/sdl/mister/prefix/lib/libSDL2.a pthread dl m rt)\n'
    '# the MiSTer\'s libstdc++ is older than the toolchain\'s: the C++ runtime goes in statically\n'
    'set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -static-libstdc++ -static-libgcc")\n' % (home, home, home))
print('cmake/mister.cmake written')

# the ReNFS core's OSD Cheats page (its labels are Need for Speed's; Jess picked the pairing, 2026-11-25): Turbo (bit 35)
# = the race timer frozen (infinite time), Rally Tracks (bit 31) = the Japanese tracks, at the next game start (the
# Japanese ROMs are loaded the first time it is switched on); the other seven entries do nothing for OutRun
edit('src/main/main.cpp', [
    ('#include <SDL.h>\n', '#include <SDL.h>\n#include <mister_hybrid.h>   /* MiSTer: the OSD cheats */\n'),
    ('static void tick()\n{\n    frame++;\n',
     '// MiSTer (patch_cannonball_mister.py): the ReNFS core\'s OSD Cheats page. Turbo (bit 35) = the timer frozen; Rally\n'
     '// Tracks (bit 31) = the Japanese tracks at the next game start. The labels are Need for Speed\'s (the core\'s).\n'
     'static bool mister_jap_loaded = false;\n'
     'static void mister_osd_cheats()\n{\n'
     '    const uint64_t s = MH_OSDStatus();\n'
     '    const bool turbo = ((s >> 35) & 1) != 0;\n'
     '    const int jap = (int)((s >> 31) & 1);\n'
     '    if (outrun.cannonball_mode != Outrun::MODE_TTRIAL)\n'
     '        outrun.freeze_timer = config.engine.freeze_timer || turbo;\n'
     '    if (jap != config.engine.jap)\n    {\n'
     '        if (jap && !mister_jap_loaded)\n        {\n'
     '            if (roms.load_japanese_roms()) mister_jap_loaded = true;\n'
     '            else { std::cerr << "mister: Rally Tracks: the Japanese track ROMs were not found" << std::endl; return; }\n'
     '        }\n'
     '        config.engine.jap = jap;\n'
     '        std::cerr << "mister: Japanese tracks " << (jap ? "on" : "off") << " (from the next game)" << std::endl;\n'
     '    }\n}\n\n'
     'static void tick()\n{\n    frame++;\n    mister_osd_cheats();\n'),
])

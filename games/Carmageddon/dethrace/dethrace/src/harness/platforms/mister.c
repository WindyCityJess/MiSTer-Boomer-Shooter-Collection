// MiSTer FPGA platform (HPS side of the Dethrace hybrid core).
//
// Frames and palettes go to the Dethrace FPGA core through shared memory
// (mister_fpga.c), input comes back the same way (mister_input.c). Without the
// core the driver runs headless, which together with the scripted input,
// frame statistics, screenshots and SIGPROF sampling profiler below is used
// for benchmarking.
//
// Environment variables:
//   DETHRACE_MISTER_HEADLESS  do not use the FPGA core even if it is loaded
//   DETHRACE_MISTER_SCRIPT    input/control script (see load_script)
//   DETHRACE_MISTER_OUT       directory for screenshots/profile/stats (default ".")
//   DETHRACE_MISTER_SHOTS     take a screenshot every N ms (0 = off)
//   DETHRACE_MISTER_QUIT_TO_MENU  load the MiSTer menu core when the player quits
//   DETHRACE_MISTER_FIXED_STEP  benchmark: game time advances by this many ms per
//                             frame instead of following the clock, and the random
//                             seed is fixed, so every run renders the same frames.
//                             Sound is off unless DETHRACE_MISTER_FIXED_SOUND is set
//   DETHRACE_MISTER_RAST      draw the triangles with the core's FPGA rasteriser (in
//                             development; also works headless, the core must be loaded)
//   DETHRACE_MISTER_240       races in 320x240 whatever the OSD option says (also
//                             headless, for screenshots)
//   DETHRACE_MISTER_RENDER_THREAD  1: draw the Optimized renderer's triangles
//                             on both CPUs (a second thread, on CPU1 when the
//                             process may use it). Unset or 0: CPU0 only, the
//                             default: on the SS1 the second CPU made races
//                             slower (2026-12-08, games/Carmageddon/NOTES.md)
//   DETHRACE_MISTER_FRAMECRC  write a checksum of every frame presented to
//                             framecrc.txt, to compare the picture of two
//                             renderers over a whole fixed step run
//
// The Pinedra build (DETHRACE_MISTER_PINEDRA, games/Carmageddon/PINEDRA.md):
// with --opengl (the 3dfx mode, 640x480) the game draws through BRender's
// glrend (its fixed-function path, BRENDER_GL1) into an SDL2 OpenGL window,
// Pinedra's on the MiSTer; the hybrid library runs on its Pinedra bridge
// (input, sound, OSD). Without --opengl it is the hybrid build as before.
//   DETHRACE_PND_VSYNC        0: swap without waiting for the screen (default 1)

#define _GNU_SOURCE
#include "harness.h"
#include "harness/config.h"
#include "harness/hooks.h"
#include "harness/trace.h"
#include "mister_audio.h"
#include "mister_fpga.h"
#include "mister_input.h"
#include "mister_rast.h"

#include <mister_hybrid.h>

#ifdef DETHRACE_MISTER_PINEDRA
#include <SDL.h>
#include <GL/gl.h>
#include <mister_pinedra.h>
#endif

#include <dirent.h>
#include <pthread.h>
#include <errno.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <ucontext.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>

// Host profiling: the script's prof_on / prof_off also switch callgrind's
// collection (run under valgrind --tool=callgrind --collect-atstart=no)
#if defined(__x86_64__) && defined(__has_include)
#if __has_include(<valgrind/callgrind.h>)
#include <valgrind/callgrind.h>
#define MISTER_CALLGRIND 1
#endif
#endif

// Callbacks back into original game code
extern void QuitGame(void);
extern int gGraf_spec_index;
extern int gSound_override;
extern int gCut_scene_override;
// 320x240 (DETHRACE/pc-all/allsys.c): the view of a race drawn 240 rows tall
extern br_pixelmap* gTall_back_screen;
extern int gTall_wanted;
// the rows the instruments go down at 240 lines (pd/sys.h): at the top the
// HUD margin, at the bottom 45 minus it (TALL_SCREEN_HEIGHT - 200 +
// TALL_BOTTOM_GAP there)
extern int gTall_top_shift;
extern int gTall_bottom_shift;
#define TALL_BOTTOM_SHIFT_AT_0 45
// the Cheats page of the OSD (DETHRACE/common/controls.c)
extern void Dethrace_Cheats(int pInvulnerable, int pTriggers);
// the strongest impact on the car since the last frame (DETHRACE/common/crush.c)
extern float gImpact_energy;
// analog steering, gas and brake (DETHRACE/common/controls.c)
extern int gAnalog_steering;
extern int gAnalog_acc;
extern int gAnalog_dec;
extern int PDIsTallFrame(void);
#if defined(DETHRACE_MISTER_PINEDRA) && defined(BRENDER_GL1)
// the game's flush before the pratcam left for later (DETHRACE/pd/sys.h, glrend's gl1rend.c)
extern int (*gPD_overlay_hook)(int pOp, int pX, int pY, int pWidth, int pHeight);
extern int GL1_OverlayHook(int op, int x, int y, int w, int h);
// the 3dfx mode with the 320x200 graphics (DETHRACE_GL1_HUD_LOWRES)
extern int gPD_lowres_2d;
#endif

// BRender pentprim (drivers/pentprim/verify.h): 1 = original rasteriser loops
extern int gPentprim_reference;
#ifdef PENTPRIM_STATS
void PentprimStats_Frame(void);
#endif
// 1 = perspective texture mapping by subdivision, not bit-identical
extern int gPentprim_fast;
// The Optimized renderer's pixel loops on CPU1 (drivers/pentprim/fpgarast.h):
// the software model of the FPGA rasteriser in a worker thread, the same
// pictures as the Optimized renderer
extern int FpgaRast_StartThread(void);
extern void FpgaRast_StopThread(void);
extern int FpgaRast_ThreadRunning(void);
extern void (*gFpgaRast_thread_setup)(void);
extern void FpgaRast_SimMark(int start);

static void (*gKeyHandler_func)(void);

// 32 bytes, 1 bit per key. Matches dos executable behavior
static br_uint_32 key_state[8];
// keys held by the input script
static br_uint_32 script_keys[8];

static int screen_width = 320;
static int screen_height = 200;
static int mouse_x, mouse_y;
static int mouse_buttons;
static br_int_32 last_mouse_acc_x, last_mouse_acc_y;
static int mouse_initialized;

// set when the game shuts down normally (not on a signal or core switch)


static br_uint_64 present_us;
static int present_count;

static br_uint_8 palette_rgb[256][3];
static br_pixelmap* last_screen_src;

static struct timespec start_time;
static struct timespec start_time_coarse;

static const char* out_dir = ".";
static br_uint_32 shot_interval_ms;
static br_uint_32 next_shot_time;
static int shot_requested;
static int shot_count;

// DETHRACE_MISTER_FIXED_STEP: game time per frame and the virtual clock
static br_uint_32 fixed_step_us;
static br_uint_64 fixed_time_us;
static br_uint_32 fixed_reads;

static br_uint_32 mister_get_ticks(void) {
    struct timespec now;
    if (fixed_step_us != 0) {
        // The clock stands still within a frame, so the frames do not depend on
        // how often it is read (sound on or off). It only creeps forward once a
        // loop is clearly waiting for it.
        if (++fixed_reads > 2000) {
            fixed_time_us += 20;
        }
        return fixed_time_us / 1000;
    }
    // The game asks for the time very often. The Cortex-A9 has no user readable
    // timer, so CLOCK_MONOTONIC is a syscall; the coarse clock (1ms with HZ=1000)
    // is answered from the vDSO.
    clock_gettime(CLOCK_MONOTONIC_COARSE, &now);
    return (now.tv_sec - start_time_coarse.tv_sec) * 1000 + (now.tv_nsec - start_time_coarse.tv_nsec) / 1000000;
}

static br_uint_64 mister_get_micros(void) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (br_uint_64)(now.tv_sec - start_time.tv_sec) * 1000000 + (now.tv_nsec - start_time.tv_nsec) / 1000;
}

// Sleep until an absolute time, resuming after signals (the profiler's
// 1kHz SIGPROF would otherwise cut every sleep short)
static void sleep_us(br_uint_64 microseconds) {
    struct timespec deadline;
    clock_gettime(CLOCK_MONOTONIC, &deadline);
    deadline.tv_sec += microseconds / 1000000;
    deadline.tv_nsec += (microseconds % 1000000) * 1000;
    if (deadline.tv_nsec >= 1000000000) {
        deadline.tv_sec++;
        deadline.tv_nsec -= 1000000000;
    }
    while (clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &deadline, NULL) == EINTR) {
    }
}

static void mister_sleep(br_uint_32 milliseconds) {
    if (fixed_step_us != 0) {
        fixed_time_us += (br_uint_64)milliseconds * 1000;
        return;
    }
    sleep_us((br_uint_64)milliseconds * 1000);
}

//
// Sampling profiler. Records (pc, lr) pairs on SIGPROF; symbolized offline.
//

#define PROF_MAX_SAMPLES (1 << 20)

static br_uint_32 (*prof_samples)[2];
static volatile int prof_count;
static int prof_running;

static void prof_handler(int sig, siginfo_t* info, void* ctx) {
    ucontext_t* uc = ctx;
    int i = prof_count;
    if (i < PROF_MAX_SAMPLES) {
#if defined(__arm__)
        prof_samples[i][0] = uc->uc_mcontext.arm_pc;
        prof_samples[i][1] = uc->uc_mcontext.arm_lr;
#elif defined(__x86_64__)
        // host builds (renderer verification): no link register
        prof_samples[i][0] = (br_uint_32)uc->uc_mcontext.gregs[REG_RIP];
        prof_samples[i][1] = 0;
#endif
        prof_count = i + 1;
    }
}

// A CLOCK_MONOTONIC hrtimer gives real 1kHz sampling (ITIMER_PROF only has jiffy
// resolution). Being wall-clock based, time spent sleeping shows up as samples in libc.
static timer_t prof_timer;

static void prof_set_timer(int usec) {
    struct itimerspec ts;
    ts.it_interval.tv_sec = 0;
    ts.it_interval.tv_nsec = usec * 1000;
    ts.it_value = ts.it_interval;
    timer_settime(prof_timer, 0, &ts, NULL);
}

static void prof_start(void) {
    struct sigaction sa;
    struct sigevent sev;
    if (prof_samples == NULL) {
        prof_samples = malloc(sizeof(*prof_samples) * PROF_MAX_SAMPLES);
        memset(&sa, 0, sizeof(sa));
        sa.sa_sigaction = prof_handler;
        sa.sa_flags = SA_SIGINFO | SA_RESTART;
        sigaction(SIGPROF, &sa, NULL);
        memset(&sev, 0, sizeof(sev));
        // sample the game thread only, not e.g. the audio thread sleeping
        sev.sigev_notify = SIGEV_THREAD_ID;
        sev.sigev_signo = SIGPROF;
        sev._sigev_un._tid = syscall(SYS_gettid);
        timer_create(CLOCK_MONOTONIC, &sev, &prof_timer);
    }
    prof_running = 1;
    prof_set_timer(1000);
    printf("mister: profiler started\n");
}

static void prof_stop(void) {
    if (prof_running) {
        prof_set_timer(0);
        prof_running = 0;
        printf("mister: profiler stopped (%d samples)\n", prof_count);
    }
}

static void prof_dump(void) {
    char path[MAX_PATH];
    FILE* f;
    prof_stop();
    if (prof_count == 0) {
        return;
    }
    snprintf(path, sizeof(path), "%s/profile.bin", out_dir);
    f = fopen(path, "wb");
    if (f != NULL) {
        fwrite(prof_samples, sizeof(*prof_samples), prof_count, f);
        fclose(f);

        printf("mister: wrote %d profile samples to %s\n", prof_count, path);
        // shared library load addresses for symbolizing
        snprintf(path, sizeof(path), "cp /proc/%d/maps %s/maps.txt", getpid(), out_dir);
        if (system(path) != 0) {
            fprintf(stderr, "mister: could not save memory map\n");
        }
    }
}

//
// Frame statistics
//

#define STATS_MAX_FRAMES 100000

static br_uint_32* frame_times_us;
static int frame_count;
static br_uint_64 last_swap_us;
static br_uint_64 interval_start_us;
static int interval_frames;
static br_uint_32 interval_max_us;
static int stats_enabled;

static void stats_reset(void) {
    if (frame_times_us == NULL) {
        frame_times_us = malloc(sizeof(*frame_times_us) * STATS_MAX_FRAMES);
    }
    frame_count = 0;
    stats_enabled = 1;
    last_swap_us = 0;
    printf("mister: stats reset\n");
}

static int compare_u32(const void* a, const void* b) {
    br_uint_32 x = *(const br_uint_32*)a;
    br_uint_32 y = *(const br_uint_32*)b;
    return (x > y) - (x < y);
}

static void stats_dump(void) {
    char path[MAX_PATH];
    br_uint_64 total = 0;
    br_uint_32* sorted;
    FILE* f;
    int i;

    if (!stats_enabled || frame_count == 0) {
        return;
    }
    snprintf(path, sizeof(path), "%s/frametimes.txt", out_dir);
    f = fopen(path, "w");
    if (f != NULL) {
        for (i = 0; i < frame_count; i++) {
            fprintf(f, "%u\n", frame_times_us[i]);
        }
        fclose(f);
    }
    sorted = malloc(sizeof(*sorted) * frame_count);
    memcpy(sorted, frame_times_us, sizeof(*sorted) * frame_count);
    qsort(sorted, frame_count, sizeof(*sorted), compare_u32);
    for (i = 0; i < frame_count; i++) {
        total += sorted[i];
    }
    printf("mister: SUMMARY frames=%d avg=%.2fms (%.1f fps) median=%.2fms p95=%.2fms p99=%.2fms max=%.2fms\n",
        frame_count,
        total / 1000.0 / frame_count,
        1000000.0 * frame_count / total,
        sorted[frame_count / 2] / 1000.0,
        sorted[frame_count * 95 / 100] / 1000.0,
        sorted[frame_count * 99 / 100] / 1000.0,
        sorted[frame_count - 1] / 1000.0);
    free(sorted);
}

static void stats_frame(void) {
    br_uint_64 now = mister_get_micros();
    br_uint_32 dt;

#ifdef PENTPRIM_STATS
    PentprimStats_Frame();
#endif

    if (last_swap_us != 0) {
        dt = (br_uint_32)(now - last_swap_us);
        if (stats_enabled && frame_count < STATS_MAX_FRAMES) {
            frame_times_us[frame_count++] = dt;
        }
        if (dt > interval_max_us) {
            interval_max_us = dt;
        }
        interval_frames++;
    }
    last_swap_us = now;

    if (interval_start_us == 0) {
        interval_start_us = now;
    } else if (now - interval_start_us >= 2000000) {
        printf("mister: t=%.1fs %d frames %.1f fps (worst %.1fms, present %.2fms)\n",
            now / 1000000.0,
            interval_frames,
            interval_frames * 1000000.0 / (now - interval_start_us),
            interval_max_us / 1000.0,
            present_count ? present_us / 1000.0 / present_count : 0.0);
        present_us = 0;
        present_count = 0;
        fflush(stdout);
        interval_start_us = now;
        interval_frames = 0;
        interval_max_us = 0;
    }
}

//
// Screenshots (binary PPM)
//

// DETHRACE_MISTER_FRAMECRC: one line per frame presented
static FILE* framecrc_file;

static void write_framecrc(br_pixelmap* src) {
    br_uint_32 crc = 0xffffffffu;
    br_uint_8* row;
    int x, y, k;

    for (y = 0; y < src->height; y++) {
        row = (br_uint_8*)src->pixels + y * src->row_bytes;
        for (x = 0; x < src->width; x++) {
            crc ^= row[x];
            for (k = 0; k < 8; k++) {
                crc = (crc >> 1) ^ (0xedb88320u & -(crc & 1));
            }
        }
    }
    fprintf(framecrc_file, "%08x\n", ~crc);
}

#ifdef DETHRACE_MISTER_PINEDRA
// The OpenGL window (the 3dfx mode): its pixels for the checksum and the
// screenshots, top row first (glReadPixels: slow, for tests only)
static int pnd_gl;
static SDL_Window* pnd_window;
static SDL_GLContext pnd_context;
static int pnd_width, pnd_height;

static br_uint_8* pnd_read_frame(void) {
    static br_uint_8* rgb;
    static br_uint_8* row;
    int y;

    if (rgb == NULL) {
        rgb = malloc((size_t)pnd_width * pnd_height * 3);
        row = malloc((size_t)pnd_width * 3);
    }
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, pnd_width, pnd_height, GL_RGB, GL_UNSIGNED_BYTE, rgb);
    for (y = 0; y < pnd_height / 2; y++) {
        br_uint_8* a = rgb + (size_t)y * pnd_width * 3;
        br_uint_8* b = rgb + (size_t)(pnd_height - 1 - y) * pnd_width * 3;
        memcpy(row, a, (size_t)pnd_width * 3);
        memcpy(a, b, (size_t)pnd_width * 3);
        memcpy(b, row, (size_t)pnd_width * 3);
    }
    return rgb;
}

static void pnd_write_framecrc(void) {
    br_uint_32 crc = 0xffffffffu;
    br_uint_8* p = pnd_read_frame();
    size_t i, n = (size_t)pnd_width * pnd_height * 3;
    int k;

    for (i = 0; i < n; i++) {
        crc ^= p[i];
        for (k = 0; k < 8; k++) {
            crc = (crc >> 1) ^ (0xedb88320u & -(crc & 1));
        }
    }
    fprintf(framecrc_file, "%08x\n", ~crc);
}

static void pnd_write_screenshot(void) {
    char path[MAX_PATH];
    FILE* f;
    br_uint_8* p = pnd_read_frame();

    snprintf(path, sizeof(path), "%s/shot_%04d.ppm", out_dir, shot_count++);
    f = fopen(path, "wb");
    if (f == NULL) {
        return;
    }
    fprintf(f, "P6\n%d %d\n255\n", pnd_width, pnd_height);
    fwrite(p, 3, (size_t)pnd_width * pnd_height, f);
    fclose(f);
    printf("mister: screenshot %s (t=%u)\n", path, mister_get_ticks());
}
#endif

static void write_screenshot(br_pixelmap* src) {
    char path[MAX_PATH];
    br_uint_8* row;
    FILE* f;
    int x, y;

    snprintf(path, sizeof(path), "%s/shot_%04d.ppm", out_dir, shot_count++);
    f = fopen(path, "wb");
    if (f == NULL) {
        return;
    }
    fprintf(f, "P6\n%d %d\n255\n", src->width, src->height);
    for (y = 0; y < src->height; y++) {
        row = (br_uint_8*)src->pixels + y * src->row_bytes;
        for (x = 0; x < src->width; x++) {
            fwrite(palette_rgb[row[x]], 3, 1, f);
        }
    }
    fclose(f);
    printf("mister: screenshot %s (t=%u)\n", path, mister_get_ticks());
}

//
// Input/control script.
//
// One command per line, times in ms since startup, '#' starts a comment:
//   <time> key <scancode> <hold_ms>   press and release a key (scancode hex or decimal)
//   <time> down <scancode>            press and hold
//   <time> up <scancode>              release
//   <time> shot                       screenshot of next frame
//   <time> stats                      reset frame statistics
//   <time> prof_on | prof_off         control the sampling profiler
//   <time> quit                       dump results and exit
//

typedef enum {
    eCmd_down,
    eCmd_up,
    eCmd_shot,
    eCmd_stats,
    eCmd_prof_on,
    eCmd_prof_off,
    eCmd_quit,
} tScript_cmd;

typedef struct {
    br_uint_32 time;
    tScript_cmd cmd;
    int arg;
} tScript_event;

#define SCRIPT_MAX_EVENTS 4096

static tScript_event script[SCRIPT_MAX_EVENTS];
static int script_count;
static int script_pos;

static void add_event(br_uint_32 time, tScript_cmd cmd, int arg) {
    int i;
    if (script_count == SCRIPT_MAX_EVENTS) {
        return;
    }
    // keep sorted by time (insertion after equal times preserves file order)
    for (i = script_count; i > 0 && script[i - 1].time > time; i--) {
        script[i] = script[i - 1];
    }
    script[i].time = time;
    script[i].cmd = cmd;
    script[i].arg = arg;
    script_count++;
}

static void load_script(const char* path) {
    char line[256];
    char cmd[32];
    unsigned int time, arg1, arg2;
    int n;
    FILE* f;

    f = fopen(path, "r");
    if (f == NULL) {
        LOG_PANIC2("mister: cannot open script %s", path);
    }
    while (fgets(line, sizeof(line), f) != NULL) {
        if (line[0] == '#' || line[0] == '\n') {
            continue;
        }
        n = sscanf(line, "%u %31s %i %i", &time, cmd, &arg1, &arg2);
        if (n < 2) {
            continue;
        }
        if (strcmp(cmd, "key") == 0 && n == 4) {
            add_event(time, eCmd_down, arg1);
            add_event(time + arg2, eCmd_up, arg1);
        } else if (strcmp(cmd, "down") == 0 && n >= 3) {
            add_event(time, eCmd_down, arg1);
        } else if (strcmp(cmd, "up") == 0 && n >= 3) {
            add_event(time, eCmd_up, arg1);
        } else if (strcmp(cmd, "shot") == 0) {
            add_event(time, eCmd_shot, 0);
        } else if (strcmp(cmd, "stats") == 0) {
            add_event(time, eCmd_stats, 0);
        } else if (strcmp(cmd, "prof_on") == 0) {
            add_event(time, eCmd_prof_on, 0);
        } else if (strcmp(cmd, "prof_off") == 0) {
            add_event(time, eCmd_prof_off, 0);
        } else if (strcmp(cmd, "quit") == 0) {
            add_event(time, eCmd_quit, 0);
        } else {
            LOG_WARN2("mister: bad script line: %s", line);
        }
    }
    fclose(f);
    printf("mister: loaded %d script events from %s\n", script_count, path);
}

static void update_input(void);

// OSD volume entries are 100%, 90%, .. 0%. Squared for a roughly even loudness
// step: 50% is -12dB.
static float osd_volume(int index) {
    float v = index > 10 ? 0.0f : (10 - index) / 10.0f;
    return v * v;
}

// OSD "Lock to 30 FPS"
static int lock_30fps;

// OSD "Cutscenes". Only a change of the option touches the game's switch, so
// -nocutscenes on the command line holds while the option is "On".
static void apply_cutscene_option(br_uint_64 osd) {
    static int cutscenes_off;

    if (MISTER_OSD_NO_CUTSCENES(osd) != cutscenes_off) {
        cutscenes_off = MISTER_OSD_NO_CUTSCENES(osd);
        gCut_scene_override = cutscenes_off;
        printf("mister: cutscenes %s\n", cutscenes_off ? "off" : "on");
    }
}

// The render thread: wanted by the options, started and stopped between
// frames (mister_swap)
static int render_thread_wanted;

static int render_thread_allowed(void) {
    const char* env = getenv("DETHRACE_MISTER_RENDER_THREAD");

    // opt-in: measured slower on the MiSTer than drawing on CPU0 alone
    return env != NULL && env[0] == '1';
}

// first thing in the render thread: CPU1, where only the audio, the frame
// copy and Main_MiSTer run
static void render_thread_setup(void) {
#ifdef __arm__
    if (gMiSTer_cpu1_allowed) {
        cpu_set_t cpus;
        CPU_ZERO(&cpus);
        CPU_SET(1, &cpus);
        sched_setaffinity(0, sizeof(cpus), &cpus);
    }
#endif
    // Main_MiSTer shares CPU1 and passes the controllers to the core: the
    // render thread does not get the game's nice -20 over it, but the same
    // share (DETHRACE_MISTER_RENDER_NICE=<n> sets another)
    {
        const char* env = getenv("DETHRACE_MISTER_RENDER_NICE");
        setpriority(PRIO_PROCESS, (id_t)syscall(SYS_gettid), env != NULL ? atoi(env) : 0);
    }
    pthread_setname_np(pthread_self(), "dethrace-draw");
}

static void apply_render_thread(void) {
    static int env_renderer = -1;

    // a renderer from the environment (benchmarks, PENTPRIM_FPGA=3 among
    // them) is left alone
    if (env_renderer < 0) {
        env_renderer = getenv("PENTPRIM_REFERENCE") != NULL || getenv("PENTPRIM_VERIFY") != NULL
            || getenv("PENTPRIM_TIMING") != NULL || getenv("PENTPRIM_FAST") != NULL
            || getenv("PENTPRIM_FPGA") != NULL || getenv("PENTPRIM_NULL") != NULL
            || getenv("DETHRACE_MISTER_RAST") != NULL;
        // headless (benchmarks) there are no OSD options: the Optimized renderer
        if (!env_renderer && !MiSTer_FPGA_IsOpen()) {
            render_thread_wanted = render_thread_allowed();
        }
    }
    if (env_renderer) {
        return;
    }
    if (render_thread_wanted == FpgaRast_ThreadRunning()) {
        return;
    }
    if (render_thread_wanted) {
        gFpgaRast_thread_setup = render_thread_setup;
        if (FpgaRast_StartThread()) {
            printf("mister: drawing on %s\n", gMiSTer_cpu1_allowed ? "CPU1" : "a second thread");
        } else {
            render_thread_wanted = 0;
        }
    } else {
        FpgaRast_StopThread();
        printf("mister: drawing on CPU0\n");
    }
}

// Applies the OSD options whenever they change
static void apply_osd_options(br_uint_64 osd) {
    static const char* const renderer_names[] = { "optimized", "fast", "original", "optimized" };
    static int applied;
    static br_uint_64 last;
    static int renderer_from_env;
    static int renderer = -1;

    if (applied && osd == last) {
        return;
    }
    if (!applied) {
        // benchmark/verification environment variables take precedence
        renderer_from_env = getenv("PENTPRIM_REFERENCE") != NULL || getenv("PENTPRIM_VERIFY") != NULL
            || getenv("PENTPRIM_TIMING") != NULL || getenv("PENTPRIM_FAST") != NULL
            || getenv("PENTPRIM_FPGA") != NULL || getenv("PENTPRIM_NULL") != NULL
            || getenv("DETHRACE_MISTER_RAST") != NULL;
    }
    MiSTer_Audio_SetVolumes(osd_volume(MISTER_OSD_SOUND_VOLUME(osd)), osd_volume(MISTER_OSD_MUSIC_VOLUME(osd)));
    if (!renderer_from_env && MISTER_OSD_RENDERER(osd) != renderer) {
        renderer = MISTER_OSD_RENDERER(osd);
        gPentprim_reference = renderer == 2;
        gPentprim_fast = renderer == 1;
        printf("mister: %s renderer\n", renderer_names[renderer]);
    }
    if (!renderer_from_env) {
        render_thread_wanted = (renderer == 0 || renderer == 3) && render_thread_allowed();
    }
    apply_cutscene_option(osd);
    if (getenv("DETHRACE_MISTER_240") == NULL && (MISTER_OSD_RES_240(osd) && MiSTer_FPGA_Has240()) != gTall_wanted) {
        gTall_wanted = !gTall_wanted;
        printf("mister: races in %s\n", gTall_wanted ? "320x240" : "320x200");
    }
    if (MISTER_OSD_LOCK_30FPS(osd) != lock_30fps) {
        lock_30fps = MISTER_OSD_LOCK_30FPS(osd);
        printf("mister: %s\n", lock_30fps ? "locked to 30 fps" : "frame rate not locked");
    }
    applied = 1;
    last = osd;
}

static void set_key(int scancode, int down) {
    if (down) {
        script_keys[scancode >> 5] |= (1u << (scancode & 0x1F));
    } else {
        script_keys[scancode >> 5] &= ~(1u << (scancode & 0x1F));
    }
    update_input();
}

// Combine script and MiSTer keyboard/joystick state; notify the game on change
// 240 lines: the HUD margins of the core's OSD (HUD (Top), HUD (Bottom); 0
// by default) as the rows the instruments go down (pd/sys.h). Read every
// frame. The two lines are greyed out while races are not in 320x240.
static void apply_hud_margins(br_uint_64 osd) {
    int top, bottom;

    MH_SetMenuMask(MISTER_OSD_RES_240(osd) && MiSTer_FPGA_Has240() ? 0 : 1);
    MH_HudMargins(&top, &bottom);
    gTall_top_shift = top;
    gTall_bottom_shift = TALL_BOTTOM_SHIFT_AT_0 - bottom;
}

// Analog control from the gamepad, for the car (DETHRACE/common/controls.c):
// steering from the left stick (the core's analog axis of joystick 1 or 2,
// whichever is further out: a racing wheel is a player of its own), gas
// from the right trigger and brake from the left one (MH_ReadTriggers(): the
// core gets no trigger axes, the library reads them from Linux). Released or
// inside the dead zones they leave the car to the buttons and keys.
#define STICK_DEAD_ZONE 16    // of 128
#define TRIGGER_DEAD_ZONE 8   // of 255

static void apply_analog(const tMiSTer_input* input) {
    int x = abs(input->analog_x[1]) > abs(input->analog_x[0]) ? input->analog_x[1] : input->analog_x[0];
    int left, right;

    if (x > STICK_DEAD_ZONE || x < -STICK_DEAD_ZONE) {
        int v = (abs(x) - STICK_DEAD_ZONE) * 65535 / (128 - STICK_DEAD_ZONE);
        v = v > 65535 ? 65535 : v;
        gAnalog_steering = x < 0 ? -v : v;
    } else {
        gAnalog_steering = 0;
    }
    gAnalog_acc = -1;
    gAnalog_dec = -1;
    if (MH_ReadTriggers(&left, &right)) {
        if (right > TRIGGER_DEAD_ZONE) {
            gAnalog_acc = (right - TRIGGER_DEAD_ZONE) * 65535 / (255 - TRIGGER_DEAD_ZONE);
        }
        if (left > TRIGGER_DEAD_ZONE) {
            gAnalog_dec = (left - TRIGGER_DEAD_ZONE) * 65535 / (255 - TRIGGER_DEAD_ZONE);
        }
    }
}

// Rumble on the gamepad (MH_Rumble(), every controller that can) when the car
// is hit: the game's impact energy, which also shakes the screen, on a square
// root (a scrape about 0.005 a light buzz, a crash 0.4 and more full), fading
// over about a third of a second. OSD option Rumble (status bit 30, 1 = Off).
#define RUMBLE_FULL_ENERGY 0.4f
#define RUMBLE_FADE_MS 120.f

static void apply_rumble(br_uint_64 osd) {
    static float level;
    static int on;
    static struct timespec last;
    struct timespec now;
    float hit, dt;

    clock_gettime(CLOCK_MONOTONIC, &now);
    dt = (now.tv_sec - last.tv_sec) * 1000.f + (now.tv_nsec - last.tv_nsec) / 1e6f;
    last = now;
    hit = gImpact_energy > 0.f ? 255.f * sqrtf(gImpact_energy / RUMBLE_FULL_ENERGY) : 0.f;
    gImpact_energy = 0.f;
    if (MISTER_OSD_NO_RUMBLE(osd)) {
        hit = 0.f;
        level = 0.f;
    }
    level = level * expf(-dt / RUMBLE_FADE_MS);
    if (hit > level) {
        level = hit > 255.f ? 255.f : hit;
    }
    if (level >= 8.f) {
        MH_Rumble((int)level, level * 1.5f > 255.f ? 255 : (int)(level * 1.5f));
        on = 1;
    } else if (on) {
        MH_Rumble(0, 0);
        on = 0;
    }
}

#ifdef DETHRACE_MISTER_PINEDRA
// Pinedra's core names its buttons A, B, X, Y, L, R, Select, Start (bits 4..11)
// where the Dethrace core has Accelerate, Brake, Handbrake, Change View, Repair,
// Recover, Map, Pause: each to the Dethrace button that the Dethrace core's
// "jn" puts on the same pad button (B Accelerate, Y Brake, A Handbrake, X View,
// L Repair, R Map, Select Recover, Start Pause). DETHRACE_PND_PADMAP=0: as it comes
static br_uint_32 pnd_pad(br_uint_32 j) {
    static const signed char to[8] = { 6, 4, 7, 5, 8, 10, 9, 11 };
    static int on = -1;
    br_uint_32 out = j & 0xf;
    int i;

    if (on < 0) {
        const char* env = getenv("DETHRACE_PND_PADMAP");
        on = MH_PndActive() && (env == NULL || atoi(env) != 0);
    }
    if (!on) {
        return j;
    }
    for (i = 0; i < 8; i++) {
        if (j & (1u << (4 + i))) {
            out |= 1u << to[i];
        }
    }
    return out;
}
#endif

static void update_input(void) {
    tMiSTer_input input;
    br_uint_32 keys[8];
    int dx, dy;

    memcpy(keys, script_keys, sizeof(keys));
    if (MiSTer_FPGA_IsOpen() && !MiSTer_FPGA_CheckAlive()) {
        printf("mister: Dethrace core unloaded, exiting\n");
        exit(0);
    }
    if (MiSTer_FPGA_IsOpen()) {
        MiSTer_FPGA_ReadInput(&input);
#ifdef DETHRACE_MISTER_PINEDRA
        input.joystick[0] = pnd_pad(input.joystick[0]);
        input.joystick[1] = pnd_pad(input.joystick[1]);
#endif
        MiSTer_Input_Map(&input, keys);
        apply_osd_options(input.osd_status);
        {   /* the collection's Field of View line (carma_wide.py): its value "16:9 Wide" is index 7 of status bits
             * 63:62 and 52, where the run script says the line exists */
            extern void Mister_SetWideAspect(float factor);
            static int fov_line = -1, wide_last = -1;
            int wide;
            if (fov_line < 0) { const char* e = getenv("MISTER_FOV_LINE"); fov_line = e != NULL && e[0] == '1'; }
            wide = fov_line && ((int)(((input.osd_status >> 62) & 3) | (((input.osd_status >> 52) & 1) << 2)) == 7 || getenv("MISTER_WIDE_TEST") != NULL);   /* (MISTER_WIDE_TEST: tests, without the OSD) */
            if (wide != wide_last) {
                wide_last = wide;
                Mister_SetWideAspect(wide ? 4.0f / 3.0f : 1.0f);
                fprintf(stderr, "mister: widescreen %s (OSD)\n", wide ? "on" : "off");
            }
        }
        apply_hud_margins(input.osd_status);
        apply_analog(&input);
        apply_rumble(input.osd_status);
        Dethrace_Cheats(MISTER_OSD_INVULNERABLE(input.osd_status), MH_OSDTriggers());

        if (!mouse_initialized) {
            mouse_initialized = 1;
            last_mouse_acc_x = input.mouse_x;
            last_mouse_acc_y = input.mouse_y;
            mouse_x = screen_width / 2;
            mouse_y = screen_height / 2;
        }
        dx = input.mouse_x - last_mouse_acc_x;
        dy = input.mouse_y - last_mouse_acc_y;
        last_mouse_acc_x = input.mouse_x;
        last_mouse_acc_y = input.mouse_y;
        mouse_x += dx * screen_width / 320;
        mouse_y -= dy * screen_height / 200;
        mouse_x = mouse_x < 0 ? 0 : (mouse_x >= screen_width ? screen_width - 1 : mouse_x);
        mouse_y = mouse_y < 0 ? 0 : (mouse_y >= screen_height ? screen_height - 1 : mouse_y);
        mouse_buttons = input.mouse_buttons;
    }
    if (memcmp(keys, key_state, sizeof(keys)) != 0) {
        memcpy(key_state, keys, sizeof(keys));
        if (gKeyHandler_func != NULL) {
            gKeyHandler_func();
        }
    }
}

static void run_script(void) {
    br_uint_32 now = mister_get_ticks();
    tScript_event* ev;

    while (script_pos < script_count && script[script_pos].time <= now) {
        ev = &script[script_pos++];
        switch (ev->cmd) {
        case eCmd_down:
            set_key(ev->arg & 0xff, 1);
            break;
        case eCmd_up:
            set_key(ev->arg & 0xff, 0);
            break;
        case eCmd_shot:
            shot_requested = 1;
            break;
        case eCmd_stats:
            stats_reset();
            break;
        case eCmd_prof_on:
            FpgaRast_SimMark(1);
            prof_start();
#ifdef MISTER_CALLGRIND
            CALLGRIND_START_INSTRUMENTATION;
#endif
            break;
        case eCmd_prof_off:
            FpgaRast_SimMark(0);
            prof_stop();
#ifdef MISTER_CALLGRIND
            CALLGRIND_STOP_INSTRUMENTATION;
#endif
            break;
        case eCmd_quit:
            printf("mister: quit requested by script\n");
            exit(0);
        }
    }
}

//
// The games of the core (package/games.txt of Dethrace_MiSTer): each a DATA
// folder, Carmageddon's in the game's folder, the Splat Pack's in SPLATPAK/.
// Which game a DATA folder holds is found as Harness_DetectGameMode() does.
//

#define EXIT_TO_MENU 0
#define EXIT_RESTART 42  // danik_hybrid_launch.sh starts the game again
#define EXIT_RELOADED 43 // the same, after the core has settled

// The player came through the list: quitting a game goes back to it
static int picked_from_list;

enum { kGame_none, kGame_carma, kGame_carma_demo, kGame_splat, kGame_splat_demo };

static int file_there(const char* dir, const char* path) {
    char full[512];

    snprintf(full, sizeof(full), "%s/%s", dir, path);
    return access(full, F_OK) != -1;
}

#include "mister_files.h"

static int name_order(const void* a, const void* b) {
    return strcasecmp(*(const char* const*)a, *(const char* const*)b);
}

// The first of `files` (grouped by folder) that is not in `dir`, or NULL;
// *missing how many are not. A file's name may be in any case, as the game
// opens them (OS_fopen), its folders not. Each folder is read once.
static const char* first_missing(const char* dir, const char* const* files, int* missing) {
    char folder[512] = "", path[512];
    char** names = NULL;
    int count = 0, cap = 0, i;
    const char* first = NULL;

    *missing = 0;
    for (; *files != NULL; files++) {
        const char* base = strrchr(*files, '/');
        size_t len = base ? (size_t)(base - *files) : 0;

        base = base ? base + 1 : *files;
        if (strlen(folder) != len || strncmp(folder, *files, len) != 0) {
            DIR* d;
            struct dirent* ent;

            for (i = 0; i < count; i++) {
                free(names[i]);
            }
            count = 0;
            snprintf(folder, sizeof(folder), "%.*s", (int)len, *files);
            snprintf(path, sizeof(path), "%s/%s", dir, folder);
            if ((d = opendir(path)) != NULL) {
                while ((ent = readdir(d)) != NULL) {
                    if (count == cap) {
                        cap = cap ? cap * 2 : 256;
                        names = realloc(names, cap * sizeof(*names));
                    }
                    names[count++] = strdup(ent->d_name);
                }
                closedir(d);
                qsort(names, count, sizeof(*names), name_order);
            }
        }
        if (count == 0 || bsearch(&base, names, count, sizeof(*names), name_order) == NULL) {
            if (first == NULL) {
                first = *files;
            }
            (*missing)++;
        }
    }
    for (i = 0; i < count; i++) {
        free(names[i]);
    }
    free(names);
    return first;
}

static int game_in(const char* dir) {
    if (!file_there(dir, "DATA/GENERAL.TXT")) {
        return kGame_none;
    }
    if (file_there(dir, "DATA/RACES/CASTLE.TXT")) {
        return file_there(dir, "DATA/RACES/CASTLE2.TXT") ? kGame_splat : kGame_splat_demo;
    }
    if (file_there(dir, "DATA/RACES/CITYB3.TXT") && !file_there(dir, "DATA/RACES/CITYA1.TXT")) {
        return kGame_carma_demo;
    }
    return kGame_carma;
}

static const struct {
    int game;
    const char* id;
    const char* name;
    const char* shareware_of;
    const char* missing;
} games_known[] = {
    { kGame_carma, "CARMA", "Carmageddon", NULL,
        "Carmageddon was not found. Copy its DATA folder (from the CD or GOG's Carmageddon "
        "Max Pack) into %s/: DATA/GENERAL.TXT must be there." },
    { kGame_carma_demo, "CARMAD", "Carmageddon Demo", "CARMA", NULL },
    { kGame_splat, "SPLAT", "Carmageddon: Splat Pack", NULL,
        "The Splat Pack was not found. Copy its DATA folder (from its CD or GOG's Carmageddon "
        "Max Pack) to a folder SPLATPAK in %s/." },
    { kGame_splat_demo, "SPLATD", "Splat Pack Demo", "SPLAT", NULL },
};
#define NUM_GAMES_KNOWN (int)(sizeof(games_known) / sizeof(games_known[0]))
#define NO_GAME "No game data found. Copy Carmageddon's DATA folder to %s/ " \
    "(and the Splat Pack's DATA into a folder SPLATPAK there)."

// Carmageddon in `dir`: every file it opens from the start through the first
// race (players copy whole folders; hybrid/CLAUDE.md). NULL when they are all
// there, else the message naming the first missing one, %s for the game's
// folder (MH_PickGame()). The demos and the Splat Pack are only known by the
// files of game_in().
static const char* carma_missing(const char* dir) {
    static char message[MH_MSG_ROWS * (MH_MSG_COLS + 1)];
    char more[32] = " is";
    br_uint_32 t0 = mister_get_ticks();
    int missing;
    const char* first = first_missing(dir, carma_files, &missing);

    printf("mister: Carmageddon's files checked in %u ms, %d missing\n", (unsigned)(mister_get_ticks() - t0), missing);
    if (first == NULL) {
        return NULL;
    }
    if (missing > 1) {
        snprintf(more, sizeof(more), " and %d other files are", missing - 1);
    }
    snprintf(message, sizeof(message),
        "Carmageddon's files are not all there: %s%s missing. Copy its whole DATA folder "
        "(from the CD or GOG's Carmageddon Max Pack) into %%s/.",
        first, more);
    return message;
}

#ifdef DETHRACE_MISTER_PINEDRA
// On Pinedra's core the library's lists are not on the screen: the game is the
// menu entry's, DETHRACE_PND_GAME=CARMA or SPLAT (Carmageddon without it)
static void pnd_select_game(void) {
    const char* want = getenv("DETHRACE_PND_GAME");
    const char* dir = want != NULL && strcasecmp(want, "SPLAT") == 0 ? "SPLATPAK" : ".";

    if (chdir(dir) != 0) {
        fprintf(stderr, "mister: cannot go into %s\n", dir);
        exit(EXIT_TO_MENU);
    }
    printf("mister: %s (%s)\n", dir[0] == '.' ? "Carmageddon" : "Carmageddon: Splat Pack", dir);
}
#endif

void MiSTer_SelectGame(void) {
#ifdef DETHRACE_MISTER_PINEDRA
    if (MH_IsOpen() || getenv("DETHRACE_PND_GAME") != NULL) {
        pnd_select_game();
        return;
    }
#endif
    static const char* const dirs[2] = { ".", "SPLATPAK" };
    // what game_in() found the game by, from the game's folder: the files
    // MH_PickGame() looks for, so that the logo has "Checking Game Data..."
    // and "Game Data OK" under it (host version 17)
    static const char* const found_in[2][2] = { { "DATA/GENERAL.TXT", NULL }, { "SPLATPAK/DATA/GENERAL.TXT", NULL } };
    mh_game games[2 + NUM_GAMES_KNOWN];
    const char* game_dir[2 + NUM_GAMES_KNOWN];
    const char* missing[NUM_GAMES_KNOWN] = { NULL };
    const char* carma = NULL;
    int seen[NUM_GAMES_KNOWN] = { 0 };
    int n = 0, d, g, pick, listed = 0;

    if (!MH_IsOpen()) {
        return;
    }
    // the games that are there, as found; Carmageddon only with all its files
    for (d = 0; d < 2; d++) {
        int found = game_in(dirs[d]);

        for (g = 0; g < NUM_GAMES_KNOWN; g++) {
            if (games_known[g].game == found && !seen[g]) {
                mh_game game = { games_known[g].id, games_known[g].name, found_in[d], games_known[g].shareware_of, NULL };

                seen[g] = 1;
                if (found == kGame_carma && (carma = missing[g] = carma_missing(dirs[d])) != NULL) {
                    seen[g] = 0;
                    continue;
                }
                game_dir[n] = dirs[d];
                games[n++] = game;
            }
        }
    }
    // those of a menu entry that are not, with their message: "Checking Game
    // Data..." under the MiSTer logo, then the message, no game logo
    for (g = 0; g < NUM_GAMES_KNOWN; g++) {
        if (!seen[g] && games_known[g].missing != NULL) {
            mh_game game = { games_known[g].id, games_known[g].name, MH_NOT_THERE, NULL,
                missing[g] != NULL ? missing[g] : games_known[g].missing };

            game_dir[n] = NULL;
            games[n++] = game;
        }
    }
    // no game there at all: Carmageddon's missing files when it is the one
    // that was found
    pick = MH_PickGame(games, n, NULL, carma != NULL ? carma : NO_GAME, &listed);
    if (pick < 0 || game_dir[pick] == NULL) {
        exit(EXIT_TO_MENU);
    }
    picked_from_list = listed;
    if (chdir(game_dir[pick]) != 0) {
        fprintf(stderr, "mister: cannot go into %s\n", game_dir[pick]);
        exit(EXIT_TO_MENU);
    }
    printf("mister: %s (%s)\n", games[pick].name, game_dir[pick]);
}

static int mister_exit_code(void) {
    // the player loaded the core again while the game ran
    if (MH_CoreReloaded()) {
        return EXIT_RELOADED;
    }
    // not if we are quitting because another core was loaded
    if (picked_from_list && MH_IsOpen()) {
        return EXIT_RESTART;
    }
    return EXIT_TO_MENU;
}

static void mister_at_exit(void) {
    int code = mister_exit_code();

    MiSTer_Audio_Stop();
    MiSTer_Rast_Close();
    MiSTer_FPGA_Close();
    prof_dump();
    stats_dump();
    fflush(stdout);
#ifdef DETHRACE_GCOV_DUMP
    // the profile guided build's training run (build_arm_pgo.sh): its counts,
    // which _exit() would lose
    {
        extern void __gcov_dump(void);
        __gcov_dump();
    }
#endif
    // the launch script starts the game again (back to the list) or goes back
    // to the MiSTer menu (danik_hybrid_launch.sh)
    _exit(code);
}

//
// Platform callbacks
//

#ifdef DETHRACE_MISTER_PINEDRA
// An OpenGL window of the game's size: on the MiSTer the Pinedra runtime's
// SDL2 (the window is the framebuffer), on a PC Mesa (SDL_VIDEODRIVER=offscreen)
static float pnd_scale_x = 1.0f, pnd_scale_y = 1.0f;

static void pnd_create_window(const char* title, int width, int height) {
    const char* env;

#ifdef BRENDER_GL1
    if (gPD_lowres_2d) {
        // DETHRACE_GL1_HUD_LOWRES: the game is 320x200, the window 640x480;
        // glrend scales its viewports (mister_get_viewport), the 3D is drawn
        // at the window's size, the 2D overlay scaled up
        pnd_scale_x = 640.0f / (float)width;
        pnd_scale_y = 480.0f / (float)height;
        width = 640;
        height = 480;
    }
#endif
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        LOG_PANIC2("mister: SDL_INIT_VIDEO: %s", SDL_GetError());
    }
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
#ifndef BRENDER_GL1
    // the GL 3.1 glrend (a PC build, for comparisons)
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
#endif
    pnd_window = SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, width, height, SDL_WINDOW_OPENGL);
    if (pnd_window == NULL) {
        LOG_PANIC2("mister: SDL_CreateWindow: %s", SDL_GetError());
    }
    pnd_context = SDL_GL_CreateContext(pnd_window);
    if (pnd_context == NULL) {
        LOG_PANIC2("mister: SDL_GL_CreateContext: %s", SDL_GetError());
    }
    env = getenv("DETHRACE_PND_VSYNC");
    SDL_GL_SetSwapInterval(env != NULL ? atoi(env) : 1);
    SDL_ShowCursor(SDL_DISABLE);
    pnd_gl = 1;
    pnd_width = width;
    pnd_height = height;
#ifdef BRENDER_GL1
    gPD_overlay_hook = GL1_OverlayHook;
#endif
    printf("mister: OpenGL window %dx%d: %s, %s\n", width, height, (const char*)glGetString(GL_VERSION),
        (const char*)glGetString(GL_RENDERER));
}

static void pnd_swap(void) {
    SDL_Event ev;
    br_uint_64 t0 = mister_get_micros();

    if (MiSTer_FPGA_IsOpen()) {
        // the FPS counter, OSD info and messages of the hybrid library
        MH_PndOverlay(pnd_width, pnd_height);
    }
    SDL_GL_SwapWindow(pnd_window);
    present_us += mister_get_micros() - t0;
    present_count++;
    while (SDL_PollEvent(&ev)) {
        // SIGTERM (another core loaded) comes as SDL_QUIT through the runtime's SDL
        if (ev.type == SDL_QUIT) {
            printf("mister: quit\n");
            exit(0);
        }
    }
}
#endif

static void mister_create_window(const char* title, int width, int height, tHarness_window_type window_type) {
#ifdef DETHRACE_MISTER_PINEDRA
    if (window_type == eWindow_type_opengl) {
        screen_width = width;
        screen_height = height;
        pnd_create_window(title, width, height);
        return;
    }
#endif
    printf("mister: framebuffer %dx%d\n", width, height);
    screen_width = width;
    screen_height = height;
    MiSTer_FPGA_SetMode(width, height);
}

static void mister_process_window_messages(void) {
    run_script();
    update_input();
}

// Same frame limiter as the SDL platforms (harness FPSLimit, default 60)
static void limit_fps(void) {
    static br_uint_64 last_frame_us;
    br_uint_64 now = mister_get_micros();
    br_uint_64 frame_us = 1000000 / harness_game_config.fps;

    if (last_frame_us != 0 && now - last_frame_us < frame_us) {
        sleep_us(frame_us - (now - last_frame_us));
    }
    last_frame_us = mister_get_micros();
}

// "Lock to 30 FPS": every frame is shown for two fields of the core's 59.6Hz
// video, which is steadier than a frame rate that floats between 30 and 60.
// A frame that takes longer goes out as soon as it is done.
static void wait_two_fields(void) {
    static br_uint_32 last_field;
    int i;

    // 100ms at most, in case the core stops counting
    for (i = 0; i < 200 && (br_uint_32)(MiSTer_FPGA_FieldCounter() - last_field) < 2; i++) {
        sleep_us(500);
    }
    last_field = MiSTer_FPGA_FieldCounter();
}

static void mister_swap(br_pixelmap* back_buffer) {
    static int fixed_seeded;
    static int shown_height = 200;
    br_uint_32 now;

#ifdef DETHRACE_MISTER_PINEDRA
    if (pnd_gl) {
        // the OpenGL window: everything is drawn, the frame goes out with the swap
        if (framecrc_file != NULL) {
            pnd_write_framecrc();
        }
        if (fixed_step_us != 0) {
            if (!fixed_seeded) {
                fixed_seeded = 1;
                srand(1);
            }
            fixed_time_us += fixed_step_us;
            fixed_reads = 0;
        } else if (harness_game_config.fps != 0) {
            limit_fps();
        }
        now = mister_get_ticks();
        if (shot_interval_ms != 0 && now >= next_shot_time) {
            next_shot_time = now + shot_interval_ms;
            shot_requested = 1;
        }
        if (shot_requested) {
            shot_requested = 0;
            pnd_write_screenshot();
        }
        pnd_swap();
        stats_frame();
        run_script();
        update_input();
        return;
    }
#endif
    // 320x240: a race is shown from the tall back screen, of which the back
    // screen is the 200 rows at the top. Everything else stays 320x200.
    if (gTall_back_screen != NULL && back_buffer->height == 200 && PDIsTallFrame()) {
        back_buffer = gTall_back_screen;
    }
    if (back_buffer->height != shown_height && (back_buffer->height == 200 || back_buffer->height == 240)) {
        shown_height = back_buffer->height;
        MiSTer_FPGA_SetMode(screen_width, shown_height);
    }
    last_screen_src = back_buffer;
    if (framecrc_file != NULL) {
        write_framecrc(back_buffer);
    }
    if (fixed_step_us != 0) {
        if (!fixed_seeded) {
            // after the game seeded from the wall clock
            fixed_seeded = 1;
            srand(1);
        }
        fixed_time_us += fixed_step_us;
        fixed_reads = 0;
    } else if (lock_30fps && MiSTer_FPGA_IsOpen()) {
        wait_two_fields();
    } else if (harness_game_config.fps != 0) {
        limit_fps();
    }
    if (MiSTer_FPGA_IsOpen()) {
        br_uint_64 t0 = mister_get_micros();
        MiSTer_FPGA_Present(back_buffer);
        present_us += mister_get_micros() - t0;
        present_count++;
    }
    stats_frame();
    apply_render_thread();

    now = mister_get_ticks();
    if (shot_interval_ms != 0 && now >= next_shot_time) {
        next_shot_time = now + shot_interval_ms;
        shot_requested = 1;
    }
    if (shot_requested) {
        shot_requested = 0;
        write_screenshot(back_buffer);
    }
    run_script();
    update_input();
}

static void mister_palette_changed(br_colour entries[256]) {
    int i;
    MiSTer_FPGA_SetPalette(entries);
    for (i = 0; i < 256; i++) {
        palette_rgb[i][0] = BR_RED(entries[i]);
        palette_rgb[i][1] = BR_GRN(entries[i]);
        palette_rgb[i][2] = BR_BLU(entries[i]);
    }
}

static void mister_set_key_handler(void (*handler_func)(void)) {
    gKeyHandler_func = handler_func;
}

static void mister_get_keyboard_state(br_uint_32* buffer) {
    memcpy(buffer, key_state, sizeof(key_state));
}

static int mister_get_mouse_buttons(int* pButton1, int* pButton2) {
    *pButton1 = mouse_buttons & 1;
    *pButton2 = (mouse_buttons >> 1) & 1;
    return 0;
}

static int mister_get_mouse_position(int* pX, int* pY) {
    *pX = mouse_x;
    *pY = mouse_y;
    return 0;
}

static int mister_show_cursor(int show) {
    return 0;
}

static int mister_set_window_pos(void* hWnd, int x, int y, int nWidth, int nHeight) {
    printf("mister: resize %dx%d\n", nWidth, nHeight);
    return 0;
}

static void mister_destroy_window(void) {
}

static int mister_show_error_message(char* title, char* message) {
    fprintf(stderr, "%s: %s\n", title, message);
    // on the core's purple screen, until the player leaves the core
    if (MiSTer_FPGA_IsOpen()) {
        MH_UI_Message(title, message, MH_UI_WAIT | MH_UI_ERROR);
    }
    return 0;
}

static void mister_get_viewport(int* x, int* y, float* width_multiplier, float* height_multiplier) {
    *x = 0;
    *y = 0;
#ifdef DETHRACE_MISTER_PINEDRA
    *width_multiplier = pnd_scale_x;
    *height_multiplier = pnd_scale_y;
#else
    *width_multiplier = 1.0f;
    *height_multiplier = 1.0f;
#endif
}

static int mister_platform_init(tHarness_platform* platform) {
    const char* env;

    // what is printed is the log (danik_hybrid_launch.sh): line by line, so
    // that nothing is lost when the game is stopped or waits on a message
    setvbuf(stdout, NULL, _IOLBF, 0);
    clock_gettime(CLOCK_MONOTONIC, &start_time);
    clock_gettime(CLOCK_MONOTONIC_COARSE, &start_time_coarse);

    env = getenv("DETHRACE_MISTER_OUT");
    if (env != NULL) {
        out_dir = env;
    }
    if (getenv("DETHRACE_MISTER_FRAMECRC") != NULL) {
        char path[MAX_PATH];
        snprintf(path, sizeof(path), "%s/framecrc.txt", out_dir);
        framecrc_file = fopen(path, "w");
    }
    env = getenv("DETHRACE_MISTER_SHOTS");
    if (env != NULL) {
        shot_interval_ms = atoi(env);
    }
    env = getenv("DETHRACE_MISTER_SCRIPT");
    if (env != NULL) {
        load_script(env);
    }
    env = getenv("DETHRACE_MISTER_FIXED_STEP");
    if (env != NULL) {
        fixed_step_us = atoi(env) * 1000;
        // the audio backend runs in real time, which makes runs differ a little:
        // DETHRACE_MISTER_FIXED_SOUND=1 keeps it on to measure what sound costs
        if (getenv("DETHRACE_MISTER_FIXED_SOUND") == NULL) {
            gSound_override = 1;
        }
        printf("mister: fixed time step %s ms\n", env);
    }
    // Render on CPU0: Main_MiSTer owns CPU1, and CPU0 has the better DDR3
    // bandwidth. Helper threads (audio) go to CPU1 if the process may use it.
    {
        cpu_set_t cpus;
        if (sched_getaffinity(0, sizeof(cpus), &cpus) == 0 && CPU_ISSET(1, &cpus)) {
            gMiSTer_cpu1_allowed = 1;
        }
        CPU_ZERO(&cpus);
        CPU_SET(0, &cpus);
#ifdef __arm__
        // (not on the PC, where the development builds share the cores with other programs)
        sched_setaffinity(0, sizeof(cpus), &cpus);
#endif
    }
    if (getenv("DETHRACE_MISTER_HEADLESS") == NULL && MiSTer_FPGA_Open()) {
        // before the intro
        tMiSTer_input input;
        MiSTer_FPGA_ReadInput(&input);
        apply_cutscene_option(input.osd_status);
    }
    if (getenv("DETHRACE_MISTER_RAST") != NULL) {
        MiSTer_Rast_Open();
    }
    if (getenv("DETHRACE_MISTER_240") != NULL && (!MiSTer_FPGA_IsOpen() || MiSTer_FPGA_Has240())) {
        gTall_wanted = 1;
    }
    // 320x200, with races in 320x240 as an option (640x480 is too slow for the CPU); override a Hires=1 ini
    gGraf_spec_index = 0;
#ifdef DETHRACE_MISTER_PINEDRA
    // the 3dfx mode (--opengl) is 640x480 (PDAllocateScreenAndBack() wants a graf spec other than 0)
    if (harness_game_config.opengl_3dfx_mode) {
        gGraf_spec_index = 1;
#ifdef BRENDER_GL1
        // DETHRACE_GL1_HUD_LOWRES=1: the 320x200 graphics for the 2D, scaled up
        // by the GPU, the 3D at 640x480 (DETHRACE/pd/sys.h gPD_lowres_2d)
        env = getenv("DETHRACE_GL1_HUD_LOWRES");
        if (env != NULL && atoi(env) != 0) {
            gPD_lowres_2d = 1;
            gGraf_spec_index = 0;
        }
#endif
    }
    platform->GL_GetProcAddress = SDL_GL_GetProcAddress;
#endif
    atexit(mister_at_exit);

    platform->ProcessWindowMessages = mister_process_window_messages;
    platform->Sleep = mister_sleep;
    platform->GetTicks = mister_get_ticks;
    platform->ShowCursor = mister_show_cursor;
    platform->SetWindowPos = mister_set_window_pos;
    platform->DestroyWindow = mister_destroy_window;
    platform->SetKeyHandler = mister_set_key_handler;
    platform->GetKeyboardState = mister_get_keyboard_state;
    platform->GetMousePosition = mister_get_mouse_position;
    platform->GetMouseButtons = mister_get_mouse_buttons;
    platform->ShowErrorMessage = mister_show_error_message;

    platform->CreateWindow_ = mister_create_window;
    platform->Swap = mister_swap;
    platform->PaletteChanged = mister_palette_changed;
    platform->GetViewport = mister_get_viewport;
    return 0;
}

const tPlatform_bootstrap MISTER_bootstrap = {
    "mister",
    "MiSTer FPGA hybrid core",
#ifdef DETHRACE_MISTER_PINEDRA
    ePlatform_cap_software | ePlatform_cap_opengl,
#else
    ePlatform_cap_software,
#endif
    mister_platform_init,
};

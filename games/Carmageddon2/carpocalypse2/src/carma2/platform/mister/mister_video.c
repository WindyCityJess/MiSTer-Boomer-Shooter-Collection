/*
 * The MiSTer platform (mister.h): the SDL2 window with its OpenGL context and
 * BRender's glrend on it. On the MiSTer the window is the Pinedra GPU core's
 * framebuffer (the runtime's SDL2) and glrend is built with its fixed-function
 * path (BRENDER_GL1, drivers/glrend/gl1rend.c); on a PC the same code runs on
 * Mesa with a compatibility context, or, built without BRENDER_GL1, with
 * glrend's shaders on a 3.2 core context. WindyCityJess, 2026-12-29.
 */
#define _GNU_SOURCE
#include "mister.h"

#include "errors.h"
#include "globvars.h"

#include <SDL.h>

#include <brender/brender.h>
#include "drivers/ddi/brender14.h"

#ifndef BR_EXPORT
#define BR_EXPORT C2_HOOK_CDECL
#endif
#include "brglrend.h"
#include "brgl_display.h"

#include "core/fw/devlist.h"
#include "core/fw/devsetup.h"

#include <mister_hybrid.h>
#include <mister_pinedra.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SCREEN_WIDTH 640
#define SCREEN_HEIGHT 480

/* read by glrend: wireframe debug view, texture anisotropy (0 = off), back buffer scale (the shader path's FBOs) */
int g_wireframe_mode = 0;
int gAnisotropy_level = 0;
int gGLRenderScale = 1;

static SDL_Window* window;
static SDL_GLContext context;
static int hardware_active;
static unsigned frame_count;
static int shot_requested;
static int shot_count;
static int fps_limit = 60;
static int stats_on;

/* glReadPixels, declared here so that the file needs no GL header of either glrend build */
#define C2M_GL_RGB 0x1907
#define C2M_GL_UNSIGNED_BYTE 0x1401
#define C2M_GL_PACK_ALIGNMENT 0x0D05
typedef void (*read_pixels_fn)(int x, int y, int width, int height, unsigned format, unsigned type, void* pixels);
typedef void (*pixel_storei_fn)(unsigned pname, int param);

int MiSTer_VideoInit(void) {
    const char* env;

    /* SIGTERM and SIGINT are ours (mister_main.c) */
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "mister: SDL_INIT_VIDEO: %s\n", SDL_GetError());
        return 0;
    }
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
#ifndef BRENDER_GL1
    /* glrend's shaders (a PC build, to compare with) */
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
#endif
    window = SDL_CreateWindow("carpocalypse2", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, SCREEN_WIDTH, SCREEN_HEIGHT,
        SDL_WINDOW_OPENGL);
    if (window == NULL) {
        fprintf(stderr, "mister: SDL_CreateWindow: %s\n", SDL_GetError());
        return 0;
    }
    context = SDL_GL_CreateContext(window);
    if (context == NULL) {
        fprintf(stderr, "mister: SDL_GL_CreateContext: %s\n", SDL_GetError());
        return 0;
    }
    SDL_GL_MakeCurrent(window, context);
    env = getenv("C2_MISTER_VSYNC");
    SDL_GL_SetSwapInterval(env != NULL ? atoi(env) : 1);
    SDL_ShowCursor(SDL_DISABLE);
    env = getenv("C2_MISTER_FPS");
    if (env != NULL) {
        fps_limit = atoi(env);
    }
    stats_on = getenv("C2_MISTER_STATS") != NULL;
    gHWnd = window;
    printf("mister: OpenGL window %dx%d (SDL %s)\n", SCREEN_WIDTH, SCREEN_HEIGHT, SDL_GetCurrentVideoDriver());
    return 1;
}

void MiSTer_VideoShutdown(void) {
    if (window != NULL) {
        /* the context stays: BRender's driver may still free its objects at exit */
        gHWnd = NULL;
    }
}

int MiSTer_UseGL(void) {
    return hardware_active;
}

unsigned MiSTer_FrameCount(void) {
    return frame_count;
}

void MiSTer_PumpEvents(void) {
    SDL_Event ev;

    if (window == NULL) {
        return;
    }
    while (SDL_PollEvent(&ev)) {
        switch (ev.type) {
        case SDL_QUIT:
            /* the window's close; the Pinedra runtime's SDL also sends it when the core is taken away */
            MiSTer_RequestQuit();
            break;
        case SDL_KEYDOWN:
        case SDL_KEYUP:
            if (!MH_IsOpen() && !ev.key.repeat) {
                MiSTer_HostKey(ev.key.keysym.scancode, ev.type == SDL_KEYDOWN);
            }
            break;
        case SDL_MOUSEMOTION:
            if (!MH_IsOpen()) {
                MiSTer_HostMouse(ev.motion.x, ev.motion.y, 0, 0);
            }
            break;
        case SDL_MOUSEBUTTONDOWN:
        case SDL_MOUSEBUTTONUP:
            if (!MH_IsOpen()) {
                Uint32 b = SDL_GetMouseState(NULL, NULL);
                MiSTer_HostMouse(ev.button.x, ev.button.y,
                    ((b & SDL_BUTTON_LMASK) ? 1 : 0) | ((b & SDL_BUTTON_RMASK) ? 2 : 0), 1);
            }
            break;
        default:
            break;
        }
    }
}

void MiSTer_WriteScreenshot(void) {
    shot_requested = 1;
}

static void write_screenshot(void) {
    static unsigned char* rgb;
    read_pixels_fn read_pixels = (read_pixels_fn)SDL_GL_GetProcAddress("glReadPixels");
    pixel_storei_fn pixel_storei = (pixel_storei_fn)SDL_GL_GetProcAddress("glPixelStorei");
    const char* dir = getenv("C2_MISTER_OUT");
    char path[512];
    FILE* f;
    int y;

    if (read_pixels == NULL || pixel_storei == NULL) {
        return;
    }
    if (rgb == NULL) {
        rgb = malloc(SCREEN_WIDTH * SCREEN_HEIGHT * 3);
    }
    pixel_storei(C2M_GL_PACK_ALIGNMENT, 1);
    read_pixels(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, C2M_GL_RGB, C2M_GL_UNSIGNED_BYTE, rgb);
    snprintf(path, sizeof(path), "%s/shot_%04d.ppm", dir != NULL ? dir : ".", shot_count++);
    f = fopen(path, "wb");
    if (f == NULL) {
        return;
    }
    fprintf(f, "P6\n%d %d\n255\n", SCREEN_WIDTH, SCREEN_HEIGHT);
    for (y = SCREEN_HEIGHT - 1; y >= 0; y--) {
        fwrite(rgb + (size_t)y * SCREEN_WIDTH * 3, 3, SCREEN_WIDTH, f);
    }
    fclose(f);
    printf("mister: screenshot %s (t=%u, frame %u)\n", path, (unsigned)MiSTer_Millis(), frame_count);
}

static void frame_stats(void) {
    static uint64_t interval_start, last;
    static unsigned frames, worst;
    uint64_t now = MiSTer_Micros();

    if (last != 0 && now - last > worst) {
        worst = (unsigned)(now - last);
    }
    last = now;
    frames++;
    if (interval_start == 0) {
        interval_start = now;
    } else if (now - interval_start >= 2000000) {
#if defined(__arm__)
        {
            /* mister_main.c: float accesses at unaligned addresses done by the SIGBUS handler, each a signal */
            extern unsigned gMister_unaligned_fixed;
            static unsigned last_fixed;

            printf("mister: t=%.1fs %u frames %.1f fps (worst %.1f ms), %.1f unaligned float accesses a frame\n", now / 1e6,
                frames, frames * 1e6 / (double)(now - interval_start), worst / 1000.0,
                (gMister_unaligned_fixed - last_fixed) / (double)frames);
            last_fixed = gMister_unaligned_fixed;
        }
#else
        printf("mister: t=%.1fs %u frames %.1f fps (worst %.1f ms)\n", now / 1e6, frames,
            frames * 1e6 / (double)(now - interval_start), worst / 1000.0);
#endif
        interval_start = now;
        frames = 0;
        worst = 0;
    }
}

static void limit_fps(void) {
    static uint64_t last_frame;
    uint64_t now = MiSTer_Micros();
    uint64_t frame_us;

    if (fps_limit <= 0) {
        return;
    }
    frame_us = 1000000 / (uint64_t)fps_limit;
    if (last_frame != 0 && now - last_frame < frame_us) {
        MiSTer_SleepUs(frame_us - (now - last_frame));
    }
    last_frame = MiSTer_Micros();
}

/*
 * glrend's callbacks
 */
static void* C2_HOOK_CDECL gl_get_proc_address(const char* name) {
    return (void*)SDL_GL_GetProcAddress(name);
}

static void C2_HOOK_CDECL gl_get_viewport(int* x, int* y, float* width_multiplier, float* height_multiplier) {
    *x = 0;
    *y = 0;
    *width_multiplier = 1.0f;
    *height_multiplier = 1.0f;
    gGLPresentationAspect = (float)SCREEN_WIDTH / (float)SCREEN_HEIGHT;
}

static void C2_HOOK_CDECL gl_swap_buffers(br_pixelmap* pm) {
    (void)pm;
    if (shot_requested) {
        shot_requested = 0;
        write_screenshot();
    }
#ifdef BRENDER_GL1
    if (MH_IsOpen()) {
        /* the hybrid library's FPS counter, OSD texts and messages (fixed-function OpenGL) */
        MH_PndOverlay(SCREEN_WIDTH, SCREEN_HEIGHT);
    }
#endif
    SDL_GL_SwapWindow(window);
    gGLFrameHasWorld = 0;
    gGLFrameHasWide = 0;
    frame_count++;
    limit_fps();
    if (stats_on) {
        frame_stats();
    }
    MiSTer_PumpEvents();
    MiSTer_InputFrame();
}

static br_device_gl_callback_procs gl_callbacks = {
    gl_get_proc_address,
    gl_get_viewport,
    gl_swap_buffers,
};

br_error MiSTer_OpenScreen(br_pixelmap** screen) {
    br_error r;

    BrDevAddStatic(NULL, BrDrv1GLBegin, NULL);
    r = BrDevBeginVar(screen, "glrend",
        BRT_WIDTH_I32, SCREEN_WIDTH,
        BRT_HEIGHT_I32, SCREEN_HEIGHT,
        BRT_PIXEL_BITS_I32, 16,
        BRT_PIXEL_TYPE_U8, BR_PMT_RGB_565,
        BRT_OPENGL_CALLBACKS_P, &gl_callbacks,
        BR_NULL_TOKEN);
    printf("mister: glrend: BrDevBeginVar -> %d\n", (int)r);
    if (r == 0 && *screen != NULL) {
        hardware_active = 1;
    } else {
        *screen = NULL;
        if (r == 0) {
            r = 0x1002; /* BRE_FAIL */
        }
    }
    return r;
}

/* the names platform/sdl3 gives the game */
int carpocalypse2_UseHardwareRenderer(void) {
    return hardware_active;
}

int carpocalypse2_UseGL(void) {
    return hardware_active;
}

int carpocalypse2_UseSDL3GPU(void) {
    return 0;
}

void PDDisplayFlush(br_pixelmap* pm) {
    if (hardware_active && pm != NULL) {
        BrPixelmapFlush(pm);
    }
}

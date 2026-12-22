/*
 * mister_main.c: Alien Resurrection (PS1, USA SLUS-00633) on the MiSTer hybrid core.
 * WindyCityJess, 2026-12-12, developed with the assistance of AI.
 *
 * The front end of DiegoDeDios/AlienReRecomp (MIT) for the Hybrid Core Framework (Danik's Hybrid_MiSTer):
 * it replaces the port's SDL3 front end (src/platform/main.c) and talks to the core through the hybrid library
 * (mister_hybrid.h). The emulated PlayStation (runtime, HLE BIOS, hardware model, the game's recompiled or
 * interpreted code) is the port's, unchanged; the picture comes from its software rasterizer (g_vram).
 *
 *   picture   the PS1 display area of g_vram, converted to RGB565 and scaled to 320x240 / 640x240 (the core's
 *             15 kHz modes; 480-line screens take every second line)
 *   sound     the port's 44.1 kHz SPU + CD audio mix, into the core's audio ring; the ring's sample clock paces
 *             the emulation (PS1 speed), a timer when no sound comes
 *   pad       the house layout of the collection's first-person games (README.md): R / R2 fire, L2 action,
 *             B use, A cross (crouch, menu OK), L crouch, Y next weapon, X next item, L3 run on/off,
 *             R3 center view, Select map, Start pause, L4 quick save, R4 quick load (Start + L3 / R3 too);
 *             left stick walk + strafe, right stick turn + look, d-pad as the game's
 *   rumble    the DualShock motor values the game sends (its Vibration option), on the pad via MH_Rumble
 *
 * Exit codes for the launch script: 0 back to the menu, 43 the core was loaded again.
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <execinfo.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "psx.h"
#include "gpu.h"
#include "savestate.h"
#include "automap.h"
#include "pgxp.h"
#include "widescreen.h"
#include "enemy_damage.h"
#include "discinfo.h"
#include "mister_hybrid.h"
#include "mister_font.h"

/* sio.c (patched in by build-tools/patch_alienres_mister.py): the DualShock motors as the game set them */
void pad_get_motors(int port, uint8_t *small, uint8_t *large);

/* NTSC timing, as main.c */
#define FRAME_CYCLES 566107
#define FRAME_NS (1000000000.0 * 263.0 * 3413.0 / 53693175.0)

/* the core's jfSW-style J1 list "Fire, Open, Jump, Crouch, Next Weapon, Use Item, Map, Menu" on
   R B A L Y X Select Start */
enum { J_R, J_B, J_A, J_L, J_Y, J_X, J_SELECT, J_START };
#define JB(n) MH_JOY_BUTTON(n)

static long g_frame;
static int g_quit_code = -1;
static bool g_audio_this_frame;
static uint64_t g_audio_wait_ns;  /* time MH_AudioWrite waited this frame (it waits only when the ring is full) */
static uint64_t g_next_ns;
static uint16_t g_lut[32768];     /* PS1 BGR555 -> RGB565 */
static uint16_t *g_own_fb;        /* when the library has no buffers of its own */
static int g_mode = -1;

/* on-screen notice (quick save / load) */
static char g_notice[64];
static int g_notice_frames;

/* pad state carried between frames */
static bool g_run_on;             /* L3: run on/off (the port's sprint) */
static bool g_map_open;           /* Select: the port's automap over the game */
static int g_prev_l3, g_prev_r3, g_prev_l4, g_prev_r4, g_prev_select;
static bool g_combo;              /* Start + L3/R3 used for a quick save/load: Start kept from the game */

static uint64_t g_audio_wait_total_ns;   /* time MH_AudioWrite made the emulation wait, in all */
static uint64_t now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

static void notice(const char *text) {
    snprintf(g_notice, sizeof g_notice, "%s", text);
    g_notice_frames = 120;
}

/* ------------------------------------------------------------------ */
/* save states (runtime/savestate.c) and the platform hooks it calls    */

static const char *quicksave_path(void) {
    static char path[1100];
    snprintf(path, sizeof path, "%s/quicksave.state", platform_data_dir());
    return path;
}

static void quick_request(bool load) {
    if (state_request_pending())
        return;
    if (load) {
        struct stat st;
        if (stat(quicksave_path(), &st) != 0) {
            notice("No quick save yet (L4 saves)");
            return;
        }
        state_request_load(quicksave_path());
    } else {
        state_request_save(quicksave_path());
    }
}

void platform_state(StateIO *s) {
    state_section(s, "HOST");
    int64_t f = g_frame;
    STATE(s, f);
    g_frame = (long)f;
}

void platform_state_done(bool save, bool ok, const char *message) {
    char text[64];
    if (ok)
        snprintf(text, sizeof text, "%s", save ? "Quick saved" : "Quick loaded");
    else
        snprintf(text, sizeof text, "%s: %s", save ? "Quick save failed" : "Can't quick load",
                 message ? message : "error");
    LOGI("state", "frame %ld: %s", g_frame, text);
    notice(text);
}

void platform_state_loaded(void) {
    g_next_ns = 0;
    g_map_open = false;
}

const char *platform_data_dir(void) {
    static char dir[1024];
    if (!dir[0]) {
        const char *e = getenv("ALIENRES_SAVE_DIR");
        snprintf(dir, sizeof dir, "%s", e && *e ? e : "saves");
        mkdir(dir, 0755);
    }
    return dir;
}

bool platform_should_quit(void) { return g_quit_code >= 0; }

/* the SPU's mix, 44.1 kHz stereo: into the core's ring. MH_AudioWrite blocks while more than `lead` frames are
   queued, which paces the whole emulation by the core's sample clock */
#define AUDIO_LEAD 2400
void platform_audio_push(const int16_t *stereo, int frames) {
    static uint32_t buf[4096];
    if (!MH_IsOpen())
        return;
    while (frames > 0) {
        int n = frames > 4096 ? 4096 : frames;
        for (int i = 0; i < n; i++)
            buf[i] = ((uint32_t)(uint16_t)stereo[2 * i + 1] << 16) | (uint16_t)stereo[2 * i];
        uint64_t t0 = now_ns();
        MH_AudioWrite(buf, n, AUDIO_LEAD);
        { uint64_t w = now_ns() - t0; g_audio_wait_ns += w; g_audio_wait_total_ns += w; }
        stereo += 2 * n;
        frames -= n;
    }
    g_audio_this_frame = true;
}

/* ------------------------------------------------------------------ */
/* picture                                                             */

static void build_lut(void) {
    for (int p = 0; p < 32768; p++) {
        int r = p & 31, g = (p >> 5) & 31, b = (p >> 10) & 31;
        g_lut[p] = (uint16_t)((r << 11) | (((g << 1) | (g >> 4)) << 5) | b);
    }
}

static inline uint16_t rgb565(int r, int g, int b) {
    return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

static void draw_text(uint16_t *fb, int W, int H, int x, int y, const char *s, uint16_t fg, int sx) {
    for (; *s; s++, x += 8 * sx) {
        int c = (unsigned char)*s;
        if (c < 32 || c > 126)
            c = '?';
        for (int row = 0; row < 8; row++) {
            unsigned bits = mh_font[c - 32][row];
            for (int col = 0; col < 8; col++)
                if (bits & (1u << col))
                    for (int k = 0; k < sx; k++) {
                        int px = x + col * sx + k, py = y + row;
                        if (px >= 0 && px < W && py >= 0 && py < H)
                            fb[py * W + px] = fg;
                    }
        }
    }
}

static void draw_line(uint16_t *fb, int W, int H, int x0, int y0, int x1, int y1, uint16_t c) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (int guard = 0; guard < 4096; guard++) {
        if (x0 >= 0 && x0 < W && y0 >= 0 && y0 < H)
            fb[y0 * W + x0] = c;
        if (x0 == x1 && y0 == y1)
            break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

/* the automap (Select): the walls of the rooms seen, fitted to the screen around the player */
static void draw_map(uint16_t *fb, int W, int H, const AutomapView *v) {
    /* darken the picture under it */
    for (int i = 0; i < W * H; i++)
        fb[i] = (uint16_t)((fb[i] >> 2) & 0x39E7);
    float range = 1.0f;
    for (int i = 0; i < v->nsegs; i++) {
        const AutomapSeg *s = &v->segs[i];
        float m[4] = {s->x0 - v->x, s->z0 - v->z, s->x1 - v->x, s->z1 - v->z};
        for (int k = 0; k < 4; k++)
            if (m[k] > range) range = m[k]; else if (-m[k] > range) range = -m[k];
    }
    float kx = (W / 2 - 8) / range, ky = (H / 2 - 8) / range;
    /* square on the 4:3 screen: a 640-wide mode has pixels half as wide */
    float aspect = (float)W / (float)H * 3.0f / 4.0f;
    float k = ky < kx / aspect ? ky : kx / aspect;
    uint16_t wall = rgb565(80, 220, 120);
    for (int i = 0; i < v->nsegs; i++) {
        const AutomapSeg *s = &v->segs[i];
        draw_line(fb, W, H, W / 2 + (int)((s->x0 - v->x) * k * aspect), H / 2 + (int)((s->z0 - v->z) * k),
                  W / 2 + (int)((s->x1 - v->x) * k * aspect), H / 2 + (int)((s->z1 - v->z) * k), wall);
    }
    uint16_t me = rgb565(255, 255, 255);
    for (int d = -2; d <= 2; d++) {
        draw_line(fb, W, H, W / 2 + d, H / 2 - 2, W / 2 + d, H / 2 + 2, me);
    }
}

/* what a frame's presentation needs, copied at the vblank: it may run later on the GPU thread */
typedef struct PresentArgs {
    DisplayInfo d;
    long frame;
    bool notice_on;
    char notice[64];
} PresentArgs;

static _Atomic uint64_t g_present_ns;   /* time inside MH_Present / MH_PresentBuffer */
static _Atomic long g_presents;

static void present_frame(const PresentArgs *a, const AutomapView *map) {
    DisplayInfo d = a->d;
    /* 320x240 for the game's 368-wide screens (640x240 would keep every column, but the conversion runs on the
       GPU thread, which is what limits the speed: measured 2026-12-12); 640x240 for wider pictures */
    int want = (d.enabled && d.w > 400) ? MH_MODE_640x240 : MH_MODE_320x240;
    if (want != g_mode && MH_ModeAvailable(want)) {
        MH_SetMode(want);
        g_mode = want;
    }
    int W = MH_Width(), H = MH_Height();
    uint16_t *fb = (uint16_t *)MH_FrameBuffer();
    bool own = fb == NULL;
    if (own) {
        if (!g_own_fb)
            g_own_fb = malloc(MH_MAX_WIDTH * MH_MAX_HEIGHT * 2);
        fb = g_own_fb;
    }
    if (!d.enabled || d.w <= 0 || d.h <= 0) {
        memset(fb, 0, (size_t)W * H * 2);
    } else {
        int sw = d.w > 1024 ? 1024 : d.w;
        int sh = d.h > 512 ? 512 : d.h;
        int step = sh > H ? 2 : 1;            /* 480i: every second line */
        int rows = sh / step;
        int top = rows < H ? (H - rows) / 2 : 0;
        static int xmap[MH_MAX_WIDTH];
        for (int x = 0; x < W; x++)
            xmap[x] = x * sw / W;
        if (top)
            memset(fb, 0, (size_t)top * W * 2);
        for (int y = 0; y < H - top && y < rows; y++) {
            int vy = (d.y + y * step) & 511;
            const uint16_t *row = &g_vram[vy * VRAM_W];
            uint16_t *dst = fb + (size_t)(y + top) * W;
            if (d.rgb24) {
                const uint8_t *bytes = (const uint8_t *)row;
                for (int x = 0; x < W; x++) {
                    int bo = d.x * 2 + xmap[x] * 3;
                    dst[x] = rgb565(bytes[bo & 2047], bytes[(bo + 1) & 2047], bytes[(bo + 2) & 2047]);
                }
            } else {
                for (int x = 0; x < W; x++)
                    dst[x] = g_lut[row[(d.x + xmap[x]) & 1023] & 0x7FFF];
            }
        }
        int filled = top + (rows < H - top ? rows : H - top);
        if (filled < H)
            memset(fb + (size_t)filled * W, 0, (size_t)(H - filled) * W * 2);
    }
    if (map)
        draw_map(fb, W, H, map);
    if (a->notice_on) {
        int sx = W > 400 ? 2 : 1;
        draw_text(fb, W, H, 9 * sx, H - 23, a->notice, 0, sx);
        draw_text(fb, W, H, 8 * sx, H - 24, a->notice, rgb565(255, 255, 160), sx);
    }
    /* test hook: ALIENRES_FONTDUMP=1 writes the video memory once to $ALIENRES_SHOT_DIR (default /tmp)/ar_vram_font.bin
       when rows 161..195 of the texture page at (960, 256) hold text (40 to 97 % empty 4-bit texels): the wide font
       and the menu font's punctuation are there only on some screens (the loading screen), a picture on others */
    {
        static int fd = -1;
        if (fd < 0) fd = getenv("ALIENRES_FONTDUMP") != NULL;
        if (fd == 1 && (a->frame % 20) == 0) {
            extern uint16_t *gpu_vram(void);
            const uint16_t *v = gpu_vram();
            int empty = 0, total = 35 * 256;
            for (int y = 161; y < 196; y++)
                for (int x = 0; x < 64; x++) {
                    uint16_t c = v[(256 + y) * 1024 + 960 + x];
                    empty += !(c & 15) + !((c >> 4) & 15) + !((c >> 8) & 15) + !(c >> 12);
                }
            if (empty * 10 >= total * 4 && empty * 100 <= total * 97) {
                char path[512];
                const char *dir = getenv("ALIENRES_SHOT_DIR");
                FILE *o;
                snprintf(path, sizeof path, "%s/ar_vram_font.bin", dir ? dir : "/tmp");
                o = fopen(path, "wb");
                if (o) { fwrite(v, 2, 1024 * 512, o); fclose(o); fprintf(stderr, "mister: font page written to %s at vblank %ld\n", path, a->frame); }
                fd = 2;   /* once */
            }
        }
    }
    /* test hook: ALIENRES_VRAMDUMP=<vblank> writes the video memory (1024 x 512, 16 bits a pixel, raw) at that
       vblank to $ALIENRES_SHOT_DIR (default /tmp)/ar_vram_<vblank>.bin: the fonts and textures the game has loaded */
    {
        static long vd = -2;
        static const char *vnext;   /* ALIENRES_VRAMDUMP=a,b,c: a dump at each */
        if (vd == -2) { const char *e = getenv("ALIENRES_VRAMDUMP"); vd = e ? atol(e) : -1; vnext = e ? strchr(e, ',') : NULL; }
        if (vd >= 0 && a->frame >= vd) {
            extern uint16_t *gpu_vram(void);
            char path[512];
            const char *dir = getenv("ALIENRES_SHOT_DIR");
            FILE *o;
            snprintf(path, sizeof path, "%s/ar_vram_%05ld.bin", dir ? dir : "/tmp", vd);
            o = fopen(path, "wb");
            if (o) { fwrite(gpu_vram(), 2, 1024 * 512, o); fclose(o); fprintf(stderr, "mister: video memory written to %s\n", path); }
            { long done = vd; vd = vnext ? atol(vnext + 1) : -1; vnext = vnext ? strchr(vnext + 1, ',') : NULL; (void)done; }   /* the next of a list */
            {   /* and the main memory (2 MB) beside it: the sprite packets and glyph tables of what is on screen */
                extern uint8_t g_ram[0x200000];
                char rpath[512];
                FILE *r;
                snprintf(rpath, sizeof rpath, "%s/ar_ram_%05ld.bin", dir ? dir : "/tmp", a->frame);
                r = fopen(rpath, "wb");
                if (r) { fwrite(g_ram, 1, sizeof g_ram, r); fclose(r); fprintf(stderr, "mister: main memory written to %s\n", rpath); }
            }
        }
    }
    /* test hook: ALIENRES_SHOT="600,1800" writes the frame shown at those vblanks to
       $ALIENRES_SHOT_DIR (default /tmp)/ar_<frame>.ppm */
    {
        static const char *shots = (const char *)-1;
        if (shots == (const char *)-1)
            shots = getenv("ALIENRES_SHOT");
        /* ALIENRES_SHOTEVERY="from:every": also every `every` vblanks from `from` on */
        static long every_from = -2, every_n;
        if (every_from == -2) {
            const char *e = getenv("ALIENRES_SHOTEVERY");
            every_from = -1;
            if (e && sscanf(e, "%ld:%ld", &every_from, &every_n) != 2)
                every_from = -1;
        }
        bool every_hit = every_from >= 0 && every_n > 0 && a->frame >= every_from &&
                         (a->frame - every_from) % every_n == 0;
        if (shots || every_hit) {
            for (const char *p = shots ? shots : ""; ; ) {
                long f = every_hit ? a->frame : strtol(p, (char **)&p, 10);
                if (f == a->frame) {
                    char path[512];
                    const char *dir = getenv("ALIENRES_SHOT_DIR");
                    snprintf(path, sizeof path, "%s/ar_%05ld.ppm", dir ? dir : "/tmp", a->frame);
                    FILE *o = fopen(path, "wb");
                    if (o) {
                        fprintf(o, "P6 %d %d 255\n", W, H);
                        for (int i = 0; i < W * H; i++) {
                            uint16_t c = fb[i];
                            uint8_t rgb[3] = {(uint8_t)((c >> 11) << 3), (uint8_t)(((c >> 5) & 63) << 2),
                                              (uint8_t)((c & 31) << 3)};
                            fwrite(rgb, 1, 3, o);
                        }
                        fclose(o);
                        LOGI("main", "frame %ld: wrote %s", a->frame, path);
                    }
                }
                if (every_hit)
                    break;
                while (*p == ',' || *p == ' ')
                    p++;
                if (!*p || (f == 0 && (*p < '0' || *p > '9')))
                    break;
            }
        }
    }
    {   /* how long the present itself takes (it runs on the drawing thread): for the frame log */
        uint64_t p0 = now_ns();
        if (own)
            MH_Present(fb, W * 2);
        else
            MH_PresentBuffer();
        g_present_ns += now_ns() - p0;
        g_presents++;
    }
}

void gpu_thread_call(void (*fn)(void *), const void *arg, size_t len);
void gpu_thread_drain(void);
bool gpu_thread_active(void);
void gpu_thread_start(void);
void gpu_thread_vblank(void);
bool gpu_thread_frame_shown(void);
extern _Atomic int gpu_thread_behind;
extern long gpu_thread_skipped;

static void present_cb(void *arg) { present_frame((const PresentArgs *)arg, NULL); }

/* at a vblank: the frame to the core, on the GPU thread behind the frame's drawing; with the map (which reads the
   game's memory) here, once the drawing is done */
static void present(bool map_ok, const AutomapView *map) {
    PresentArgs a;
    gpu_display_info(&a.d);
    a.frame = g_frame;
    a.notice_on = g_notice_frames > 0;
    memcpy(a.notice, g_notice, sizeof a.notice);
    if (g_notice_frames > 0)
        g_notice_frames--;
    if (map_ok || !gpu_thread_active()) {
        gpu_thread_drain();
        present_frame(&a, map_ok ? map : NULL);
    } else if (gpu_thread_frame_shown()) {
        gpu_thread_call(present_cb, &a, sizeof a);
    }   /* else a skipped game frame: the core keeps showing the one before */
    gpu_thread_vblank();
}

/* ------------------------------------------------------------------ */
/* pad                                                                 */

/* test hook: ALIENRES_PRESS="300:start,420:cross:10,600:fwd:120" presses PS1 buttons (start select cross circle
   square triangle up down left right l1 r1 l2 r2 l3 r3) or pushes the left stick forward (fwd) at vblank F for
   LEN vblanks (default 6), without a pad: the way into a level for an unattended test */
static uint16_t scripted_buttons(bool *fwd) {
    static const struct { const char *n; uint16_t b; } names[] = {
        {"start", PAD_START}, {"select", PAD_SELECT}, {"cross", PAD_CROSS}, {"circle", PAD_CIRCLE},
        {"square", PAD_SQUARE}, {"triangle", PAD_TRIANGLE}, {"up", PAD_UP}, {"down", PAD_DOWN},
        {"left", PAD_LEFT}, {"right", PAD_RIGHT}, {"l1", PAD_L1}, {"r1", PAD_R1}, {"l2", PAD_L2},
        {"r2", PAD_R2}, {"l3", PAD_L3}, {"r3", PAD_R3}};
    static const char *spec = (const char *)-1;
    if (spec == (const char *)-1)
        spec = getenv("ALIENRES_PRESS");
    uint16_t b = 0;
    *fwd = false;
    if (!spec)
        return 0;
    const char *p = spec;
    while (*p) {
        char item[48];
        int n = 0;
        while (*p && *p != ',' && n < 47)
            item[n++] = *p++;
        item[n] = 0;
        if (*p == ',')
            p++;
        char name[24] = "";
        long f = 0, len = 6;
        if (sscanf(item, "%ld:%23[a-z0-9]:%ld", &f, name, &len) < 2)
            continue;
        if (g_frame < f || g_frame >= f + len)
            continue;
        if (!strcmp(name, "fwd"))
            *fwd = true;
        for (unsigned i = 0; i < sizeof names / sizeof names[0]; i++)
            if (!strcmp(name, names[i].n))
                b |= names[i].b;
    }
    return b;
}

/* the view's pitch (docs/FINDINGS.md of the port: player state = [gp+0x478] = [0x800A49EC] in the USA program,
   pitch s16 at +0x56, +-600); 0 when it cannot be read */
static int g_center_frames;
static int view_pitch(void) {
    uint32_t st = mem_r32(rg(0x800A49ECu));
    if ((st & 0x1FFFFFFFu) >= 0x200000u || (st & 0x1FFFFFFFu) < 0x10000u)
        return 0;
    return (int16_t)mem_r16(st + 0x56);
}

static uint8_t stick_byte(int v) {
    int b = v + 128;
    return (uint8_t)(b < 0 ? 0 : b > 255 ? 255 : b);
}

static void poll_input(bool in_play) {
    mh_input in;
    MH_ReadInput(&in);
    uint32_t j = in.joystick[0] | in.joystick[1];
    int l2 = 0, r2 = 0, l3 = 0, r3 = 0, l4 = 0, r4 = 0;
    MH_ReadTriggerButtons(&l2, &r2);
    MH_ReadStickButtons(&l3, &r3);
    MH_ReadPaddles(&l4, &r4);

    int lx = in.analog_lx[0], ly = in.analog_ly[0];
    int rx = in.analog_rx[0], ry = in.analog_ry[0];
    if (!rx && !ry) {
        int x, y;
        if (MH_ReadRightStick(&x, &y))
            rx = x, ry = y;
    }

    int raw_lx, raw_ly;   /* as Main_MiSTer saw them (its d-pad directions from the stick) */
    /* the jfSW core's OSD lines L. / R. Stick Sensitivity (status bits 28:26, 31:29: 100 125 150 200 300 25 50 75%),
       as in the collection's other games: the stick's travel scaled, full deflection reached sooner above 100% */
    {
        static const int pct[8] = {100, 125, 150, 200, 300, 25, 50, 75};
        raw_lx = lx, raw_ly = ly;
        int ls = pct[(in.osd_status >> 26) & 7], rs = pct[(in.osd_status >> 29) & 7];
        lx = lx * ls / 100, ly = ly * ls / 100;
        rx = rx * rs / 100, ry = ry * rs / 100;
        { static int ll = 100, lr = 100; if (ls != ll || rs != lr) { fprintf(stderr, "mister: stick sensitivity left %d%%, right %d%% (OSD)\n", ls, rs); ll = ls; lr = rs; } }   /* (2026-12-17: said in the log) */
    }
    /* QOL.txt, the OSD cheat menu and mid-game difficulty (ar_qol.py, 2026-12-15), through the runtime's enemy
       damage scale (enemy_damage.h: the share of an enemy attack's damage the player takes): God Mode (the jfSW
       core's bit 33) takes none of it; a Difficulty field, bits 60:58 (As chosen, 1..5: 50, 75, 100, 150, 200 %;
       the Pinedra collection's Cheats page has the line, the jfSW core none yet). Falls and the game's other
       damage stay as they are. */
    {
        static const int level[8] = {100, 50, 75, 100, 150, 200, 100, 100};
        static int last = -1;
        int want = ((in.osd_status >> 33) & 1) ? 0 : level[(in.osd_status >> 58) & 7];
        if (want != last) {
            g_enemy_damage_pct = want;
            if (last >= 0 || want != 100)   /* (a value kept from the last run is said too, 2026-12-17) */
                LOGI("pad", "enemy damage %d %% (OSD: God Mode %d, Difficulty %d)", want,
                     (int)((in.osd_status >> 33) & 1), (int)((in.osd_status >> 58) & 7));
            last = want;
        }
    }

    uint16_t b = 0;
    /* d-pad; in play without the directions Main_MiSTer adds for the left stick (it walks and strafes, the
       d-pad turns: a stick pushed left must not turn as well) */
    uint32_t dirs = j;
    if (in_play)
        dirs &= ~MH_StickDpad(raw_lx, raw_ly);
    if (dirs & MH_JOY_UP) b |= PAD_UP;
    if (dirs & MH_JOY_DOWN) b |= PAD_DOWN;
    if (dirs & MH_JOY_LEFT) b |= PAD_LEFT;
    if (dirs & MH_JOY_RIGHT) b |= PAD_RIGHT;

    bool start = (j & JB(J_START)) != 0;
    if ((j & JB(J_R)) || r2) b |= PAD_R1;          /* fire */
    if (l2) b |= PAD_R2;                            /* the game's action button */
    if (j & JB(J_B)) b |= PAD_CIRCLE;               /* use / open */
    if (j & (JB(J_A) | JB(J_L))) b |= PAD_CROSS;     /* crouch; menu OK */
    if (j & JB(J_Y)) b |= PAD_L1;                   /* next weapon */
    if (j & JB(J_X)) b |= PAD_TRIANGLE;             /* next item; menu back */

    /* quick save / load: L4 / R4, or Start + L3 / Start + R3 */
    if (l4 && !g_prev_l4) quick_request(false);
    if (r4 && !g_prev_r4) quick_request(true);
    if (start && l3 && !g_prev_l3) { quick_request(false); g_combo = true; }
    else if (start && r3 && !g_prev_r3) { quick_request(true); g_combo = true; }
    else {
        if (l3 && !g_prev_l3 && in_play) {          /* run on/off */
            g_run_on = !g_run_on;
            notice(g_run_on ? "Run on" : "Run off");
        }
        /* the game's center view (its L3) pulls the view toward level only while held (about 6.5 pitch units a
           frame, +-600 at most: measured 2026-12-12); a tap on R3 holds it until the pitch is level (or 2.5 s, or
           the right stick looks up / down) */
        if (r3 && !g_prev_r3 && in_play)
            g_center_frames = 150;
        if (r3 || g_center_frames > 0) b |= PAD_L3;
    }
    if (g_center_frames > 0) {
        g_center_frames--;
        /* level: the game's own pull settles at about -20 (measured), within 24 counts as done */
        int p = view_pitch();
        if (ry > 40 || ry < -40 || (g_center_frames < 148 && p >= -24 && p <= 24) || !in_play)
            g_center_frames = 0;
    }
    if (!start && !l3 && !r3)
        g_combo = false;
    if (start && !g_combo) b |= PAD_START;

    /* Select: the map (in play), else the game's Select */
    bool sel = (j & JB(J_SELECT)) != 0;
    if (sel && !g_prev_select && in_play)
        g_map_open = !g_map_open;
    if (sel && !in_play) b |= PAD_SELECT;

    /* menus: the MiSTer menu's OK and Back buttons as the game's Cross and Triangle */
    if (!in_play) {
        int ok = 0, back = 0;
        MH_MenuButtonsPressed(in.osd_status, j, &ok, &back);
        if (ok) b |= PAD_CROSS;
        if (back) b |= PAD_TRIANGLE;
    }

    g_prev_l3 = l3, g_prev_r3 = r3, g_prev_l4 = l4, g_prev_r4 = r4, g_prev_select = sel;
    bool fwd;
    b |= scripted_buttons(&fwd);
    if (fwd)
        ly = -127;
    {
        static uint16_t last_b;
        static uint32_t last_j;
        static bool last_map;
        /* a line whenever the PS1 buttons, the core's joystick word or the map change */
        bool changed = b != last_b || j != last_j || g_map_open != last_map;
        if (changed && getenv("ALIENRES_PADLOG"))
            LOGI("pad", "frame %ld: buttons %04X (MiSTer joystick %08X, L3 %d R3 %d L4 %d R4 %d, right stick "
                 "%d,%d, pitch %d)%s%s%s", g_frame, b, j, l3, r3, l4, r4, rx, ry, in_play ? view_pitch() : 0,
                 in_play ? " (in play)" : "", g_run_on ? " run" : "", g_map_open ? " map" : "");
        last_b = b, last_j = j, last_map = g_map_open;
    }
    pad_set_buttons(0, b);
    pad_set_analog(0, stick_byte(rx), stick_byte(ry), stick_byte(lx), stick_byte(ly));
    g_sprint = g_run_on && in_play;
}

/* the DualShock motors as the game drives them (needs Vibration on in its options): the small motor is on/off,
   the large one 0..255. Repeated every frame; off outside play's machine (a pause sends 0 itself) */
static void rumble(void) {
    static int last_s = -1, last_w = -1, keep;
    uint8_t small = 0, large = 0;
    pad_get_motors(0, &small, &large);
    int strong = large, weak = small ? 200 : 0;
    if (strong != last_s || weak != last_w)
        LOGI("rumble", "frame %ld: heavy %d light %d", g_frame, strong, weak);
    if (strong != last_s || weak != last_w || ((strong | weak) && ++keep >= 30)) {
        MH_Rumble(strong, weak);
        last_s = strong, last_w = weak, keep = 0;
    }
}

/* ------------------------------------------------------------------ */
/* every vblank                                                        */

void platform_vblank(void) {
    g_frame++;
    state_tick();
    if (MH_IsOpen() && !MH_CheckAlive()) {
        g_quit_code = MH_CoreReloaded() ? 43 : 0;
        MH_Rumble(0, 0);
        MH_Close();
        exit(g_quit_code);
    }
    AutomapView view;
    bool in_play = automap_view(&view);
    if (!in_play)
        g_map_open = false;
    if (MH_IsOpen()) {
        poll_input(in_play);
        rumble();
        present(g_map_open && in_play, &view);
    }
    /* every 5 s: the game's own frame rate (display flips) and how fast the emulation runs against real time */
    {
        static uint64_t last_flips, last_ns;
        static long last_frame;
        if (g_frame - last_frame >= 300) {
            uint64_t t = now_ns();
            if (last_ns) {
                double secs = (double)(t - last_ns) / 1e9;
                static long last_skipped;
                /* and how busy the two threads that do the work were (their CPU time against real time): which
                   of them is the limit when the emulation runs slow (2026-12-16) */
                extern double gpu_thread_cpu_seconds(void);
                static double last_main, last_draw;
                struct timespec ct;
                clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ct);
                double main_s = (double)ct.tv_sec + (double)ct.tv_nsec / 1e9, draw_s = gpu_thread_cpu_seconds();
                LOGI("fps", "frame %ld: game %.1f fps, emulation %.0f%% speed, %ld frames not drawn%s, emulation thread %.0f%% busy, drawing thread %.0f%%", g_frame,
                     (double)(g_gpu_flip_counter - last_flips) / secs,
                     100.0 * (double)(g_frame - last_frame) / (secs * 59.82), gpu_thread_skipped - last_skipped,
                     in_play ? ", in play" : "", 100.0 * (main_s - last_main) / secs, 100.0 * (draw_s - last_draw) / secs);
                last_main = main_s, last_draw = draw_s;
                {   /* where the waiting goes: the presents (on the drawing thread), the emulation's wait for the
                       drawing thread at a vblank, and its wait for the sound ring */
                    extern _Atomic uint64_t gpu_thread_vblank_wait_ns;
                    static uint64_t lp, lv, la; static long lpn;
                    uint64_t pn = g_present_ns, vn = gpu_thread_vblank_wait_ns, an = g_audio_wait_total_ns;
                    long pc = g_presents;
                    LOGI("fps", "  waits: %ld presents taking %.1f ms each; the emulation waited %.0f%% of the time for the drawing thread, %.0f%% for the sound ring",
                         pc - lpn, pc > lpn ? (double)(pn - lp) / 1e6 / (double)(pc - lpn) : 0.0,
                         100.0 * (double)(vn - lv) / 1e9 / secs, 100.0 * (double)(an - la) / 1e9 / secs);
                    lp = pn, lv = vn, la = an, lpn = pc;
                }
                last_skipped = gpu_thread_skipped;
            }
            last_flips = g_gpu_flip_counter, last_ns = t, last_frame = g_frame;
        }
    }
    /* pacing: the audio ring did it when sound came this frame; else a timer at the PS1 rate */
    uint64_t now = now_ns();
    if (!g_next_ns || g_audio_this_frame)
        g_next_ns = now;
    g_next_ns += (uint64_t)FRAME_NS;
    if (!g_audio_this_frame && g_next_ns > now) {
        uint64_t d = g_next_ns - now;
        struct timespec ts = {(time_t)(d / 1000000000ull), (long)(d % 1000000000ull)};
        nanosleep(&ts, NULL);
    } else if (now > g_next_ns + 100000000ull) {
        g_next_ns = now;
    }
    g_audio_this_frame = false;
    /* behind real time? (the sound ring runs dry then: crackle) The time each vblank took beyond a PS1 frame
       adds up; above a frame (ALIENRES_SKIPLAG) the next game frame is not drawn (gpu_thread.c). Bounded so that a long stall
       (disc loading) or a stretch ahead does not count for long. ALIENRES_FRAMESKIP=0 turns it off. */
    {
        static uint64_t last;
        static int64_t lag;
        static int skip_on = -1;
        static int64_t limit;       /* ALIENRES_SKIPLAG: lag in percent of a frame that starts skipping (100) */
        if (skip_on < 0) {
            const char *e = getenv("ALIENRES_FRAMESKIP");
            skip_on = !(e && *e == '0');
            e = getenv("ALIENRES_SKIPLAG");
            limit = (int64_t)(FRAME_NS * (e ? atoi(e) : 100) / 100.0);
        }
        uint64_t t = now_ns();
        if (last) {
            lag += (int64_t)(t - last) - (int64_t)FRAME_NS;
            if (lag < -(int64_t)(3 * FRAME_NS)) lag = -(int64_t)(3 * FRAME_NS);
            if (lag > 200000000) lag = 200000000;
        }
        last = t;
        /* the sound ring was full and made us wait: on time, whatever the clock says */
        if (g_audio_wait_ns > 1000000 && lag > 0)
            lag = 0;
        g_audio_wait_ns = 0;
        atomic_store(&gpu_thread_behind, skip_on && lag > limit);
    }
    long max = getenv("ALIENRES_FRAMES") ? atol(getenv("ALIENRES_FRAMES")) : 0;
    if (max > 0 && g_frame >= max) {
        LOGI("main", "reached frame limit %ld", g_frame);
        if (MH_IsOpen()) { MH_Rumble(0, 0); MH_Close(); }
        exit(0);
    }
}

static void vblank_event(int64_t now, int64_t late) {
    (void)late;
    irq_raise(IRQ_VBLANK);
    gpu_vblank();
    platform_vblank();
    sched_at(EV_VBLANK, now + FRAME_CYCLES);
}

/* ------------------------------------------------------------------ */

static void crash_handler(int sig) {
    void *frames[48];
    int n = backtrace(frames, 48);
    char line[256];
    int len = snprintf(line, sizeof line, "alienres: signal %d, %d frames:\n", sig, n);
    write(2, line, (size_t)len);
    for (int i = 0; i < n; i++) {
        Dl_info info;
        if (dladdr(frames[i], &info) && info.dli_fname)
            len = snprintf(line, sizeof line, "  #%d %p %s+0x%lx\n", i, frames[i], info.dli_fname,
                           (unsigned long)((char *)frames[i] - (char *)info.dli_fbase));
        else
            len = snprintf(line, sizeof line, "  #%d %p\n", i, frames[i]);
        write(2, line, (size_t)len);
    }
    MH_Rumble(0, 0);
    signal(sig, SIG_DFL);
    raise(sig);
}

static void on_exit_close(void) {
    if (MH_IsOpen()) {
        MH_Rumble(0, 0);
        MH_Close();
    }
}

int main(int argc, char **argv) {
    const char *disc = ".";
    const char *exe = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--disc") && i + 1 < argc) disc = argv[++i];
        else if (!strcmp(argv[i], "--skip-intro")) exe = "ALIEN.BIN";
        else if (!strcmp(argv[i], "--interpret")) g_interp_only = true;
        else if (!strcmp(argv[i], "--log") && i + 1 < argc) g_log_level = atoi(argv[++i]);
    }
    {
        static char altstack[65536];
        stack_t ss = {.ss_sp = altstack, .ss_size = sizeof altstack};
        sigaltstack(&ss, NULL);
        struct sigaction sa;
        memset(&sa, 0, sizeof sa);
        sa.sa_handler = crash_handler;
        sa.sa_flags = SA_ONSTACK | SA_RESETHAND;
        sigemptyset(&sa.sa_mask);
        int sigs[] = {SIGFPE, SIGILL, SIGABRT};   /* not SIGSEGV/SIGBUS: the library may use them */
        for (int k = 0; k < 3; k++)
            sigaction(sigs[k], &sa, NULL);
    }
    build_lut();

    static const char *const files[] = {"*.cue", NULL};
    static const mh_game game = {"ALIENRES", "Alien Resurrection", files, NULL,
        "Alien Resurrection was not found. Copy your disc image\n"
        "(Alien Resurrection (USA).cue and its four .bin tracks)\n"
        "to %s."};
    if (!MH_Open()) {
        fprintf(stderr, "alienres: no hybrid core: running headless\n");
    } else {
        atexit(on_exit_close);
        int listed = 0;
        if (MH_PickGame(&game, 1, NULL, game.missing, &listed) < 0) {
            MH_Close();
            return 0;
        }
        MH_SetFormat(MH_FORMAT_RGB565);
        MH_SetMode(MH_MODE_320x240);
        g_mode = MH_MODE_320x240;
        MH_AudioEnable(1);
    }

    char cue[1024] = "", what[160] = "";
    DiscStatus ds = disc_check(disc, cue, sizeof cue, what, sizeof what);
    if (ds != DISC_OK) {
        fprintf(stderr, "alienres: disc: %s\n", what[0] ? what : "not found");
        if (MH_IsOpen()) {
            char msg[256];
            snprintf(msg, sizeof msg, "Alien Resurrection: %s", what[0] ? what : "disc image not found");
            MH_ShowMessage(msg, 0);
        }
        return 1;
    }
    LOGI("main", "disc: %s", what);
    if (g_region == REGION_EUROPE && !g_interp_only) {
        LOGI("main", "European disc: game code runs in the interpreter");
        g_interp_only = true;
    }
    if (!exe)
        exe = region_boot_exe();

    /* the original look: 4:3, integer geometry (both need the PC's GPU renderer), the PS1's own CPU speed */
    ws_configure(4.0f / 3.0f);
    g_pgxp = false;
    cpu_budget_configure(32);
    platform_data_dir();

    static CPU cpu;
    g_cpu = &cpu;
    cpu.next_event = 0;
    sched_init();
    bios_init(&cpu);
    dma_init();
    timers_init();
    gpu_init();
    cdrom_init();
    spu_init();
    mdec_init();
    sio_init();
    /* the faster rasterizer (gpu_fast.c), unless ALIENRES_GPUREF=1 asks for the reference one */
    if (!getenv("ALIENRES_GPUREF")) {
        void gpu_fast_install(void);
        gpu_fast_install();
    }
    gpu_thread_start();   /* drawing on CPU 1 (ALIENRES_GPUTHREAD=0: here) */
    LOGI("main", "rasterizer: %s", g_gpu_backend->name);
    sched_register(EV_VBLANK, vblank_event);
    sched_at(EV_VBLANK, FRAME_CYCLES);
    cpu.next_event = sched_next();

    bios_boot(&cpu, exe);
    LOGI("main", "program exited");
    return 0;
}

/* QOL.txt (WindyCityJess, 2026-12-16): company logos skipped, the story kept. The game plays MOVIE/0.STR (Fox) and
 * MOVIE/1.STR (Argonaut) before its story film 2.STR and takes no button during them, so the MOVIE directory is
 * shown to it with those two files one second long (150 sectors): each sector the drive delivers comes past here.
 * ALIENRES_LOGOS=1 plays them in full; ALIENRES_CDLOG=1 names the directory sectors seen. */
void mister_cd_sector(uint32_t lba, uint8_t *raw) {
    static int skip = -1, log;
    uint8_t *d = raw + 24;   /* a Mode 2 Form 1 sector's 2048 bytes */
    int i = 0, first = 1;
    if (skip < 0) { skip = getenv("ALIENRES_LOGOS") == NULL; log = getenv("ALIENRES_CDLOG") != NULL; }
    if (log) {   /* where the drive starts reading (a sector that does not follow the last one) */
        static uint32_t last = 0xffffffffu; static int lines;
        if (lba != last + 1 && lines < 400) { fprintf(stderr, "mister: cd reads from lba %u\n", (unsigned)lba); lines++; }
        last = lba;
    }
    if (!skip) return;
    /* a directory sector starts with the "." record: length 34, a name of one zero byte */
    if (d[0] < 34 || d[32] != 1 || d[33] != 0) return;   /* (48 bytes on a PlayStation disc: 14 of XA data) */
    while (i + 34 <= 2048 && d[i]) {
        uint8_t *e = d + i;
        int n = e[0], nl = e[32];
        if (i + n > 2048 || n < 34) break;
        if (nl == 7 && (!memcmp(e + 33, "0.STR;1", 7) || !memcmp(e + 33, "1.STR;1", 7))) {
            /* the film's first frame only: an empty but valid film. Its first sector's STR header (0x0160, 0x8001,
               the sector's number in the frame, the frame's sector count) says how many video sectors that is; one
               sector in eight between them is sound */
            extern bool disc_read_sector(uint32_t lba, uint8_t *raw2352);
            uint8_t first_sector[2352];
            uint32_t file_lba = (uint32_t)e[2] | ((uint32_t)e[3] << 8) | ((uint32_t)e[4] << 16) | ((uint32_t)e[5] << 24);
            uint32_t sectors = 150;   /* a second, if the header is not what is expected */
            if (disc_read_sector(file_lba, first_sector) && first_sector[24] == 0x60 && first_sector[25] == 0x01) {
                uint32_t in_frame = (uint32_t)first_sector[30] | ((uint32_t)first_sector[31] << 8);
                if (in_frame >= 1 && in_frame <= 64) sectors = in_frame + in_frame / 7 + 2;
            }
            const uint32_t size = sectors * 2048u;
            uint32_t old = (uint32_t)e[10] | ((uint32_t)e[11] << 8) | ((uint32_t)e[12] << 16) | ((uint32_t)e[13] << 24);
            if (old > size) {
                e[10] = (uint8_t)size; e[11] = (uint8_t)(size >> 8); e[12] = (uint8_t)(size >> 16); e[13] = (uint8_t)(size >> 24);
                e[14] = (uint8_t)(size >> 24); e[15] = (uint8_t)(size >> 16); e[16] = (uint8_t)(size >> 8); e[17] = (uint8_t)size;
                fprintf(stderr, "mister: logo film at lba %u shown as its first frame, %u sectors (directory at lba %u)\n", (unsigned)file_lba, (unsigned)sectors, (unsigned)lba); (void)first;
            }
        }
        i += n;
    }
    if (log) fprintf(stderr, "mister: directory sector at lba %u\n", (unsigned)lba);
}

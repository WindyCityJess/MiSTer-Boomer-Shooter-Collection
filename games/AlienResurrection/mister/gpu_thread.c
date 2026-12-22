/*
 * gpu_thread.c: the PS1 GPU's drawing on the MiSTer's second CPU (WindyCityJess, 2026-12-12, developed with the
 * assistance of AI).
 *
 * The emulated machine runs on CPU 0. Every drawing operation the GPU command processor (src/hw/gpu.c) hands
 * its backend (triangles, rectangles, lines, fills, VRAM writes and copies) goes into a queue with a copy of the
 * GPU state it was given, and a worker thread pinned to CPU 1 runs them in order with the real backend
 * (gpu_fast.c). Presentation goes through the same queue (gpu_thread_call), so a frame is shown after
 * everything drawn before it. Whatever reads VRAM waits until the queue is empty: vram_sync (VRAM to CPU
 * transfers, save states) and vram_reload (a state loaded).
 *
 * One producer (the emulation), one consumer (the worker): a ring of fixed-size commands with atomic indices;
 * payloads (VRAM writes, presentation arguments) in a second ring. ALIENRES_GPUTHREAD=0 switches it off.
 */
#define _GNU_SOURCE
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "gpu.h"
#include "psx.h"

enum { C_TRI, C_RECT, C_LINE, C_FILL, C_VWRITE, C_VCOPY, C_CALL, C_IMAGEQUAD };

typedef struct {
    uint8_t type;
    uint16_t clut, tpage;
    uint32_t flags;
    int a, b, c, d, e, f;      /* rect w h / fill x y w h color / write x y w h / copy sx sy dx dy w h */
    uint32_t data;             /* payload offset in the data ring */
    uint32_t release;          /* with a payload: the ring's absolute head after it (freed when done) */
    bool has_data;
    void (*fn)(void *);
    GpuState s;
    GVtx v[3];
} Cmd;

#define NCMD 8192u                     /* power of two */
#define NDATA (4u << 20)               /* payload ring, bytes */

static Cmd *g_cmds;
static uint8_t *g_data;
static _Atomic uint32_t g_head, g_tail;        /* commands written / done */
static _Atomic uint32_t g_dhead, g_dtail;      /* payload bytes written / released */
static _Atomic int g_sleeping;
static _Atomic int g_quit;
static pthread_mutex_t g_mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_cv = PTHREAD_COND_INITIALIZER;
static pthread_t g_thread;
static bool g_active;
static const GpuBackend *g_inner;
static GpuBackend g_outer;

static void pause_short(void) {
    struct timespec ts = {0, 20000};
    nanosleep(&ts, NULL);
}

/* ---- worker ---- */

static void run(const Cmd *k) {
    switch (k->type) {
    case C_TRI: g_inner->triangle(&k->s, k->v, k->flags, k->clut, k->tpage); break;
    case C_RECT: g_inner->rect(&k->s, k->v, k->a, k->b, k->flags, k->clut); break;
    case C_LINE: g_inner->line(&k->s, &k->v[0], &k->v[1], k->flags); break;
    case C_FILL: g_inner->fill(k->a, k->b, k->c, k->d, (uint16_t)k->e); break;
    case C_VWRITE: g_inner->vram_write(&k->s, k->a, k->b, k->c, k->d, (const uint16_t *)(g_data + k->data)); break;
    case C_VCOPY: g_inner->vram_copy(&k->s, k->a, k->b, k->c, k->d, k->e, k->f); break;
    case C_CALL: k->fn(g_data + k->data); break;
    default: break;
    }
}

/* the CPUs asked for, set again now and then: on the Pinedra core something (the driver places the program's
   threads when its context is made) had put this thread back on CPU 0 beside the emulation, where each of
   the two then waited a third of the time for the other to leave the CPU (2026-12-17) */
static cpu_set_t g_draw_cpus;
static unsigned g_draw_count;

static void *worker(void *arg) {
    (void)arg;
    /* the CPU the drawing runs on: 1 (with the library's helper threads; the emulation has CPU 0), or by
       ALIENRES_DRAWCPU=0 / 1 / any. On the Pinedra core the driver's own threads are on CPU 1 too: in the main
       menu the drawing was runnable but not running for a third of the time there while CPU 0 was two thirds
       idle (2026-12-16) */
    {
        const char *e = getenv("ALIENRES_DRAWCPU");
        cpu_set_t set;
        CPU_ZERO(&set);
        if (e && !strcmp(e, "any")) { CPU_SET(0, &set); CPU_SET(1, &set); }
        else CPU_SET(e && *e == '0' ? 0 : 1, &set);
        pthread_setaffinity_np(pthread_self(), sizeof set, &set);
        g_draw_cpus = set;
    }
    int idle = 0;
    for (;;) {
        uint32_t tail = atomic_load_explicit(&g_tail, memory_order_relaxed);
        if (tail == atomic_load_explicit(&g_head, memory_order_acquire)) {
            if (atomic_load(&g_quit))
                return NULL;
            if (++idle < 200) {
                sched_yield();
                continue;
            }
            /* nothing to draw for a while: sleep until the producer wakes us */
            pthread_mutex_lock(&g_mu);
            atomic_store(&g_sleeping, 1);
            while (atomic_load(&g_tail) == atomic_load(&g_head) && !atomic_load(&g_quit))
                pthread_cond_wait(&g_cv, &g_mu);
            atomic_store(&g_sleeping, 0);
            pthread_mutex_unlock(&g_mu);
            idle = 0;
            continue;
        }
        idle = 0;
        if ((++g_draw_count & 2047) == 0)
            pthread_setaffinity_np(pthread_self(), sizeof g_draw_cpus, &g_draw_cpus);
        const Cmd *k = &g_cmds[tail & (NCMD - 1)];
        run(k);
        if (k->has_data)
            atomic_store_explicit(&g_dtail, k->release, memory_order_release);
        atomic_store_explicit(&g_tail, tail + 1, memory_order_release);
    }
}

/* ---- producer ---- */

static void wake(void) {
    if (atomic_load(&g_sleeping)) {
        pthread_mutex_lock(&g_mu);
        pthread_cond_signal(&g_cv);
        pthread_mutex_unlock(&g_mu);
    }
}

/* a payload of len bytes (rounded to 8) in the data ring; offsets grow without wrapping inside a payload */
static uint32_t data_alloc(uint32_t len, uint8_t **out) {
    len = (len + 7u) & ~7u;
    for (;;) {
        uint32_t head = atomic_load_explicit(&g_dhead, memory_order_relaxed);
        uint32_t tail = atomic_load_explicit(&g_dtail, memory_order_acquire);
        uint32_t off = head % NDATA;
        uint32_t skip = off + len > NDATA ? NDATA - off : 0;   /* do not split a payload at the ring's end */
        if (head + skip + len - tail <= NDATA) {
            atomic_store_explicit(&g_dhead, head + skip + len, memory_order_relaxed);
            *out = g_data + ((head + skip) % NDATA);
            return (head + skip) % NDATA;
        }
        wake();
        pause_short();
    }
}

static Cmd *cmd_begin(void) {
    for (;;) {
        uint32_t head = atomic_load_explicit(&g_head, memory_order_relaxed);
        if (head - atomic_load_explicit(&g_tail, memory_order_acquire) < NCMD)
            return &g_cmds[head & (NCMD - 1)];
        wake();
        pause_short();
    }
}

static void cmd_end(void) {
    atomic_fetch_add_explicit(&g_head, 1, memory_order_release);
    wake();
}

void gpu_thread_drain(void) {
    if (!g_active)
        return;
    wake();
    while (atomic_load_explicit(&g_tail, memory_order_acquire) != atomic_load_explicit(&g_head, memory_order_relaxed)) {
        wake();
        sched_yield();
    }
}

/* run fn(copy of arg) on the worker, after everything queued before */
void gpu_thread_call(void (*fn)(void *), const void *arg, size_t len) {
    if (!g_active) {
        fn((void *)arg);
        return;
    }
    Cmd *k = cmd_begin();
    uint8_t *p;
    k->type = C_CALL;
    k->fn = fn;
    k->has_data = len != 0;
    if (len) {
        k->data = data_alloc((uint32_t)len, &p);
        memcpy(p, arg, len);
        k->release = atomic_load_explicit(&g_dhead, memory_order_relaxed);
    }
    cmd_end();
}

/* ---- frame skipping and latency ----
 * When the emulation falls behind real time (the front end sets gpu_thread_behind), the drawing of the next game
 * frame (triangles, rectangles, lines; fills and VRAM transfers still run) is left out and that frame is not
 * shown, never two game frames in a row. A game frame is what is drawn between two display flips
 * (g_gpu_flip_counter), so the decision is taken at the flip itself, on the first drawing after it. */
extern uint64_t g_gpu_flip_counter;
_Atomic int gpu_thread_behind;       /* set by the front end at every vblank */
static uint64_t g_seen_flip;
static bool g_skip_draw;             /* the game frame being drawn is skipped */
static bool g_shown_skipped;         /* the game frame now on display was skipped (not to be presented) */
long gpu_thread_skipped;             /* game frames skipped, for the log */

static void frame_check(void) {
    if (g_gpu_flip_counter == g_seen_flip)
        return;
    g_seen_flip = g_gpu_flip_counter;
    g_shown_skipped = g_skip_draw;
    g_skip_draw = g_active && !g_shown_skipped && atomic_load_explicit(&gpu_thread_behind, memory_order_relaxed);
    if (g_skip_draw)
        gpu_thread_skipped++;
}

/* at a vblank: whether the frame on display may be presented (false while it is a skipped one) */
bool gpu_thread_frame_shown(void) {
    frame_check();
    return !g_shown_skipped;
}

/* at a vblank: wait until the worker has done everything queued before the previous vblank, so the picture is
   at most about ALIENRES_GPULAG frames (default 2) behind the game (and the pad); without this the queue fills up and the picture lags
   several frames whenever the drawing is the slower side */
_Atomic uint64_t gpu_thread_vblank_wait_ns;   /* time the emulation waited here, for the frame log */
void gpu_thread_vblank(void) {
    static uint32_t marks[8];
    static unsigned n;
    static int depth = -1;          /* vblanks the worker may be behind (ALIENRES_GPULAG, 1..8, 0 = no limit) */
    if (depth < 0) {
        const char *e = getenv("ALIENRES_GPULAG");
        depth = e ? atoi(e) : 2;
        if (depth > 8) depth = 8;
    }
    if (!g_active || depth == 0)
        return;
    if (n >= (unsigned)depth) {
        uint32_t mark = marks[(n - depth) & 7];
        struct timespec w0, w1;
        clock_gettime(CLOCK_MONOTONIC, &w0);
        while ((int32_t)(atomic_load_explicit(&g_tail, memory_order_acquire) - mark) < 0) {
            wake();
            pause_short();
        }
        clock_gettime(CLOCK_MONOTONIC, &w1);
        gpu_thread_vblank_wait_ns += (uint64_t)((int64_t)(w1.tv_sec - w0.tv_sec) * 1000000000 + (w1.tv_nsec - w0.tv_nsec));
    }
    marks[n & 7] = atomic_load_explicit(&g_head, memory_order_relaxed);
    n++;
}

static void q_tri(const GpuState *s, const GVtx v[3], uint32_t flags, uint16_t clut, uint16_t tpage) {
    frame_check();
    if (g_skip_draw)
        return;
    Cmd *k = cmd_begin();
    k->type = C_TRI, k->s = *s, k->flags = flags, k->clut = clut, k->tpage = tpage, k->has_data = false;
    memcpy(k->v, v, sizeof k->v);
    cmd_end();
}

static void q_rect(const GpuState *s, const GVtx *v, int w, int h, uint32_t flags, uint16_t clut) {
    frame_check();
    if (g_skip_draw)
        return;
    Cmd *k = cmd_begin();
    k->type = C_RECT, k->s = *s, k->v[0] = *v, k->a = w, k->b = h, k->flags = flags, k->clut = clut, k->has_data = false;
    cmd_end();
}

static void q_line(const GpuState *s, const GVtx *a, const GVtx *b, uint32_t flags) {
    frame_check();
    if (g_skip_draw)
        return;
    Cmd *k = cmd_begin();
    k->type = C_LINE, k->s = *s, k->v[0] = *a, k->v[1] = *b, k->flags = flags, k->has_data = false;
    cmd_end();
}

static void q_fill(int x, int y, int w, int h, uint16_t color) {
    Cmd *k = cmd_begin();
    k->type = C_FILL, k->a = x, k->b = y, k->c = w, k->d = h, k->e = color, k->has_data = false;
    cmd_end();
}

static void q_vwrite(const GpuState *s, int x, int y, int w, int h, const uint16_t *data) {
    size_t len = (size_t)w * (size_t)h * 2;
    if (len > NDATA / 2) {           /* larger than the ring can hold: draw it here, once the queue is empty */
        gpu_thread_drain();
        g_inner->vram_write(s, x, y, w, h, data);
        return;
    }
    Cmd *k = cmd_begin();
    uint8_t *p;
    k->type = C_VWRITE, k->s = *s, k->a = x, k->b = y, k->c = w, k->d = h;
    k->data = data_alloc((uint32_t)len, &p);
    memcpy(p, data, len);
    k->has_data = true;
    k->release = atomic_load_explicit(&g_dhead, memory_order_relaxed);
    cmd_end();
}

static void q_vcopy(const GpuState *s, int sx, int sy, int dx, int dy, int w, int h) {
    Cmd *k = cmd_begin();
    k->type = C_VCOPY, k->s = *s, k->a = sx, k->b = sy, k->c = dx, k->d = dy, k->e = w, k->f = h, k->has_data = false;
    cmd_end();
}

static void q_sync(int x, int y, int w, int h) {
    gpu_thread_drain();
    if (g_inner->vram_sync)
        g_inner->vram_sync(x, y, w, h);
}

static void q_reload(void) {
    gpu_thread_drain();
    if (g_inner->vram_reload)
        g_inner->vram_reload();
}

static void q_end_frame(void) {
    if (g_inner->end_frame) {
        gpu_thread_drain();
        g_inner->end_frame();
    }
}

static void stop(void) {
    if (!g_active)
        return;
    gpu_thread_drain();
    atomic_store(&g_quit, 1);
    pthread_mutex_lock(&g_mu);
    pthread_cond_signal(&g_cv);
    pthread_mutex_unlock(&g_mu);
    pthread_join(g_thread, NULL);
    g_active = false;
}

bool gpu_thread_active(void) { return g_active; }

/* the drawing thread's CPU time so far, in seconds (0 while it does not run): for the frame log */
double gpu_thread_cpu_seconds(void) {
    clockid_t c;
    struct timespec t;
    if (!g_active || pthread_getcpuclockid(g_thread, &c) != 0 || clock_gettime(c, &t) != 0)
        return 0.0;
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

/* wraps whatever backend is installed (call after gpu_fast_install) */
void gpu_thread_start(void) {
    const char *e = getenv("ALIENRES_GPUTHREAD");
    if (e && *e == '0')
        return;
    g_cmds = calloc(NCMD, sizeof(Cmd));
    g_data = malloc(NDATA);
    if (!g_cmds || !g_data)
        return;
    g_inner = g_gpu_backend;
    g_outer = *g_inner;
    g_outer.name = "software (fast, own thread)";
    g_outer.triangle = q_tri;
    g_outer.rect = q_rect;
    g_outer.line = q_line;
    g_outer.fill = q_fill;
    g_outer.vram_write = q_vwrite;
    g_outer.vram_copy = q_vcopy;
    g_outer.vram_sync = q_sync;
    g_outer.vram_reload = q_reload;
    g_outer.end_frame = g_inner->end_frame ? q_end_frame : NULL;
    g_outer.image_quad = NULL;
    if (pthread_create(&g_thread, NULL, worker, NULL) != 0)
        return;
    g_active = true;
    g_gpu_backend = &g_outer;
    atexit(stop);
}

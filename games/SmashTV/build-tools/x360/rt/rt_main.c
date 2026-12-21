// rt_main.c: the host of the translated Xbox 360 program: the arena with the program image in it, the first
// guest thread, the dispatch of the program's imports to the runtime's functions (by name: imports.inc), and the
// report when something is missing.
//   rt <image.bin> <package folder> [save folder]
//   RT_LOG=1 every system call's first uses; RT_LOG=2 every call. RT_SECONDS=n: end after n seconds.
//   RT_PROF=<file>: a sampling profile (rt_prof_report.py reads it).
// MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
#define _GNU_SOURCE
#include "rt.h"
#include <stdlib.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

uint8_t* ppc_mem;
__thread GuestThread* rt_thread;
pthread_mutex_t rt_gil = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t rt_wake = PTHREAD_COND_INITIALIZER;
const char* rt_game_root = ".";
const char* rt_save_root = ".";
int rt_log;
GuestThread* rt_threads[64];
int rt_thread_count;

typedef struct { int library, ordinal; const char* name; ImportHandler handler; unsigned calls; uint64_t ns; } Import;
static uint64_t rt_spin_ns;
static unsigned rt_spin_count;
#define IMPORT(lib, ord, name) {lib, ord, #name, NULL, 0},
static Import imports[] = {
#include "imports.inc"
    {-1, -1, NULL, NULL, 0}};
static Import* by_ordinal[2][1024];
static uint64_t start_ns;

uint64_t rt_now_ns(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000ull + (uint64_t)t.tv_nsec;
}

void rt_profile_write(void);
static void profile_start(void);

// RT_IMPORTS=<swap>: a study of what the program asks of the system while the game runs (its memory above all):
// the calls are counted from that swap on and all of them are listed at the end, with the memory handed out since.
static unsigned imports_from;           // 0: no study
static unsigned imports_marked_at;
static uint32_t marked_virtual, marked_physical;
static const char* who_name;
static struct { uint32_t lr, first; unsigned calls; } who[64];
static unsigned who_count;
void rt_imports_mark(void) {
    static int asked;
    if (!asked) { asked = 1; const char* e = getenv("RT_IMPORTS"); imports_from = e ? (unsigned)atoi(e) : 0; }
    if (!imports_from || imports_marked_at || rt_frames < imports_from) return;
    imports_marked_at = rt_frames;
    for (Import* i = imports; i->name; i++) { i->calls = 0; i->ns = 0; }
    rt_kernel_memory(&marked_virtual, &marked_physical);
}
static void imports_report(void) {
    if (!imports_marked_at) return;
    uint32_t v, p;
    rt_kernel_memory(&v, &p);
    fprintf(stderr, "rt: system calls from swap %u to swap %u; memory handed out in that time: %u bytes virtual, %u bytes physical\n",
            imports_marked_at, rt_frames, v - marked_virtual, p - marked_physical);
    for (Import* i = imports; i->name; i++)
        if (i->calls) fprintf(stderr, "rt:   %9u %s (%.3f s)\n", i->calls, i->name, (double)i->ns / 1e9);
    for (unsigned k = 0; k < who_count; k++) fprintf(stderr, "rt:   %s: %9u calls from %08x (first argument then %08x)\n", who_name, who[k].calls, who[k].lr, who[k].first);
}
// RT_IMPORTS_WHO=<name>: with RT_IMPORTS, where the calls of that one function come from
static void imports_who(const Import* i, PPC* s) {
    if (!who_name) { who_name = getenv("RT_IMPORTS_WHO"); if (!who_name) who_name = ""; }
    if (!*who_name || strcmp(i->name, who_name)) return;
    for (unsigned k = 0; k < who_count; k++) if (who[k].lr == (uint32_t)s->lr) { ++who[k].calls; return; }
    if (who_count < 64) { who[who_count].lr = (uint32_t)s->lr; who[who_count].first = A(0); who[who_count++].calls = 1; }
}

// RT_PAIRS=<swap> (a study; only in a build with -DRT_PAIRS, where the emulator's main loop calls this for every
// record it runs): from that swap on, how often each of the emulator's routines runs and which routine follows
// which, with the share of the followers that are the next record in memory (only those could be run as one).
#define PAIR_ROUTINES 1024
#define PAIR_SLOTS (1u << 17)
static unsigned pairs_from = ~0u;
static uint32_t pair_routine[PAIR_ROUTINES];
static uint64_t pair_runs[PAIR_ROUTINES], pair_total;
static unsigned pair_routines;
static struct { uint32_t key; uint64_t runs, next; } pair_slot[PAIR_SLOTS];     // key: (first + 1) << 10 | second
void rt_pairs_note(uint32_t routine, uint32_t record) {
    static unsigned before = ~0u;
    static uint32_t record_before;
    if (pairs_from == ~0u) { const char* e = getenv("RT_PAIRS"); pairs_from = e ? (unsigned)atoi(e) : 0; }
    if (!pairs_from || rt_frames < pairs_from || !rt_thread || rt_thread->id != 1) return;
    unsigned n = 0;
    while (n < pair_routines && pair_routine[n] != routine) n++;
    if (n == pair_routines) { if (n == PAIR_ROUTINES) return; pair_routine[pair_routines++] = routine; }
    ++pair_runs[n];
    ++pair_total;
    if (before != ~0u) {
        const uint32_t key = (before + 1) << 10 | n;
        uint32_t slot = (key * 2654435761u) >> 15;
        while (pair_slot[slot].key && pair_slot[slot].key != key) slot = (slot + 1) & (PAIR_SLOTS - 1);
        pair_slot[slot].key = key;
        ++pair_slot[slot].runs;
        if (record == record_before + 12) ++pair_slot[slot].next;
    }
    before = n;
    record_before = record;
}
static void pairs_report(void) {
    if (!pair_total) return;
    fprintf(stderr, "rt: the emulator's records from swap %u to swap %u: %llu run, %u routines\n", pairs_from, rt_frames,
            (unsigned long long)pair_total, pair_routines);
    double sum = 0;
    for (int line = 0; line < 40; line++) {
        unsigned best = 0;
        for (unsigned n = 1; n < pair_routines; n++) if (pair_runs[n] > pair_runs[best]) best = n;
        if (!pair_runs[best]) break;
        sum += 100.0 * (double)pair_runs[best] / (double)pair_total;
        fprintf(stderr, "rt:   routine %08x: %5.2f %% (%5.1f %% so far)\n", pair_routine[best], 100.0 * (double)pair_runs[best] / (double)pair_total, sum);
        pair_runs[best] = 0;
    }
    sum = 0;
    for (int line = 0; line < 40; line++) {
        unsigned best = 0;
        for (unsigned n = 1; n < PAIR_SLOTS; n++) if (pair_slot[n].runs > pair_slot[best].runs) best = n;
        if (!pair_slot[best].runs) break;
        sum += 100.0 * (double)pair_slot[best].runs / (double)pair_total;
        fprintf(stderr, "rt:   pair %08x then %08x: %5.2f %% (%5.1f %% so far), %5.1f %% of them the next record\n",
                pair_routine[(pair_slot[best].key >> 10) - 1], pair_routine[pair_slot[best].key & 1023],
                100.0 * (double)pair_slot[best].runs / (double)pair_total, sum, 100.0 * (double)pair_slot[best].next / (double)pair_slot[best].runs);
        pair_slot[best].runs = 0;
    }
}

void rt_fatal(const char* why) {
    PPC* s = rt_thread ? &rt_thread->state : NULL;
    imports_report();
    pairs_report();
    { void rt_pace_report(void); rt_pace_report(); }
    fprintf(stderr, "rt: stopped: %s (thread %u, lr %08x, r1 %08x, r3 %08x) after %.1f s\n", why, rt_thread ? rt_thread->id : 0,
            s ? (uint32_t)s->lr : 0, s ? (uint32_t)s->r[1] : 0, s ? (uint32_t)s->r[3] : 0, (double)(rt_now_ns() - start_ns) / 1e9);
    unsigned used = 0, missing = 0;
    for (Import* i = imports; i->name; i++) {
        if (!i->calls) continue;
        ++used;
        if (!i->handler) { ++missing; fprintf(stderr, "rt:   not implemented: %s (%u calls)\n", i->name, i->calls); }
    }
    fprintf(stderr, "rt: %u system functions used, %u of them not implemented\n", used, missing);
    // the system functions the program spent the most time in, by the clock (its sleeps and waits show here), and
    // the time threads stood in the GPU hand-over
    fprintf(stderr, "rt:   %.1f s in %u GPU hand-overs (ppc_spin)\n", (double)rt_spin_ns / 1e9, rt_spin_count);
    { extern unsigned rt_skipped; fprintf(stderr, "rt:   %u screen conversions left out of %u frames (frame skip)\n", rt_skipped, rt_frames); }
    {   extern unsigned rt_conv_table_pieces, rt_conv_row_pieces, rt_conv_row_pieces_done;
        fprintf(stderr, "rt:   screen conversion: %u of %u row pieces converted (the others had not changed), %u table pieces made\n",
                rt_conv_row_pieces_done, rt_conv_row_pieces, rt_conv_table_pieces); }
    for (int top = 0; top < 8; top++) {
        Import* best = NULL;
        for (Import* i = imports; i->name; i++) if (i->ns && (!best || i->ns > best->ns)) best = i;
        if (!best) break;
        fprintf(stderr, "rt:   %7.2f s in %u calls of %s\n", (double)best->ns / 1e9, best->calls, best->name);
        best->ns = 0;
    }
    rt_profile_write();
    fflush(stderr);
    {   // a counting build (build_arm_pgo.sh gen) writes its counts now: _exit would lose them
        extern void __gcov_dump(void) __attribute__((weak));
        extern void __gcov_exit(void) __attribute__((weak));      // (what this compiler's static library has)
        if (__gcov_dump) __gcov_dump(); else if (__gcov_exit) __gcov_exit();
    }
    _exit(3);
}

// RT_PROF=<file>: a sampling profile: every millisecond of the process's CPU time the address then running goes into
// a table; at the end the file gets the address of rt_profile_anchor and then one address a line
// (build-tools/prof_report.py reads it with the program's symbols: the guest functions are named f_<address>).
#include <signal.h>
#include <sys/time.h>
#include <ucontext.h>
#define PROFILE_MAX 400000
static uintptr_t* profile;
static volatile unsigned profile_count;
static const char* profile_path;
void rt_profile_anchor(void) {}
static void on_profile(int sig, siginfo_t* info, void* context) {
    (void)sig; (void)info;
    ucontext_t* uc = context;
#if defined(__arm__)
    uintptr_t pc = uc->uc_mcontext.arm_pc;
#elif defined(__x86_64__)
    uintptr_t pc = (uintptr_t)uc->uc_mcontext.gregs[REG_RIP];
#else
    uintptr_t pc = 0;
#endif
    unsigned n = profile_count;
    if (n < PROFILE_MAX) { profile[n] = pc; profile_count = n + 1; }
}
static void profile_start(void) {
    profile_path = getenv("RT_PROF");
    if (!profile_path) return;
    profile = calloc(PROFILE_MAX, sizeof *profile);
    struct sigaction action;
    memset(&action, 0, sizeof action);
    action.sa_sigaction = on_profile;
    action.sa_flags = SA_SIGINFO | SA_RESTART;
    sigaction(SIGPROF, &action, NULL);
    struct itimerval timer = {{0, 1000}, {0, 1000}};
    setitimer(ITIMER_PROF, &timer, NULL);
}
void rt_profile_write(void) {
    if (!profile_path) return;
    FILE* f = fopen(profile_path, "w");
    if (!f) return;
    fprintf(f, "%lx\n", (unsigned long)(uintptr_t)&rt_profile_anchor);
    for (unsigned i = 0; i < profile_count; i++) fprintf(f, "%lx\n", (unsigned long)profile[i]);
    fclose(f);
    fprintf(stderr, "rt: %u profile samples written to %s\n", profile_count, profile_path);
}

// Who wakes whom (each wait gives rt_gil up; on the MiSTer all of this shares one processor, so a wake-up that
// was not needed is a wasted switch): rt_wake = a kernel object changed (events, timers, threads); rt_cs_wake = a
// critical section came free and somebody waits for one; rt_gpu_wake = the GPU stand-in has something to look at;
// rt_spin_wake = the GPU stand-in made progress (a thread waits for it in ppc_spin).
pthread_cond_t rt_cs_wake = PTHREAD_COND_INITIALIZER, rt_gpu_wake = PTHREAD_COND_INITIALIZER, rt_spin_wake = PTHREAD_COND_INITIALIZER;

void rt_yield(void) {
    pthread_mutex_unlock(&rt_gil);
    sched_yield();              // on one processor the thread that waits for the lock runs now and takes it
    if (!getenv("RT_ONE_CPU")) { struct timespec ts = {0, 50000}; nanosleep(&ts, NULL); }   // several processors: give it the time to wake
    pthread_mutex_lock(&rt_gil);
}

// What the ticker asks of the running thread at its next loop end: 1 = a vertical blank is due (the interrupt
// then runs right here, rt_video_tick), 2 = let the other threads run for a moment.
volatile int ppc_preempt_flag;
void rt_video_tick(void);
extern uint64_t rt_next_vblank;
void ppc_preempt(void) {
    int what = ppc_preempt_flag;
    ppc_preempt_flag = 0;
    if (what & 1) rt_video_tick();
    if (what & 2) rt_yield();
}
int rt_video_spin(void);
extern uint32_t rt_main_spin_site;
void ppc_spin(void) {
    struct timespec ts;
    {   // nothing in the command stream: the wait is for the vertical blank, handled in this thread
        uint64_t t0 = rt_now_ns();
        if (rt_video_spin()) { rt_spin_ns += rt_now_ns() - t0; ++rt_spin_count; return; }
    }
    pthread_cond_signal(&rt_gpu_wake);      // the GPU stand-in looks at once
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_nsec += 5000000;                  // (the stand-in tells when it has got on: the time is a safety net)
    if (ts.tv_nsec >= 1000000000) { ts.tv_nsec -= 1000000000; ts.tv_sec++; }
    uint64_t before = rt_now_ns();
    const int first = rt_thread && rt_thread->id == 1;
    if (first) rt_main_spin_site = (uint32_t)(uintptr_t)__builtin_return_address(0) | 1;   // (rt_state.c)
    pthread_cond_timedwait(&rt_spin_wake, &rt_gil, &ts);
    if (first) rt_main_spin_site = 0;
    { extern uint64_t rt_wait_ns[2]; rt_wait_ns[1] += rt_now_ns() - before; }
    rt_spin_ns += rt_now_ns() - before;
    ++rt_spin_count;
}
static void* ticker(void* arg) {
    (void)arg;
    // the others get their turn every RT_TICK_MS (4 ms unless said otherwise); a vertical blank is looked at when due
    const char* e = getenv("RT_TICK_MS");
    const uint64_t turn = (uint64_t)(e && atoi(e) > 0 ? atoi(e) : 4) * 1000000;
    uint64_t next_turn = rt_now_ns() + turn;
    for (;;) {
        uint64_t now = rt_now_ns(), blank = rt_next_vblank, until = next_turn;
        if (blank > now && blank < until) until = blank;
        if (until > now) { struct timespec ts = {0, (long)(until - now)}; nanosleep(&ts, NULL); }
        now = rt_now_ns();
        int what = 0;
        if (blank && now >= blank) what |= 1;
        if (now >= next_turn) { what |= 2; next_turn = now + turn; }
        if (what) ppc_preempt_flag |= what;
        else { struct timespec ts = {0, 200000}; nanosleep(&ts, NULL); }    // (woken a little early)
    }
    return NULL;
}

static PPCFunction lookup(uint32_t address) {
    unsigned lo = 0, hi = ppc_function_count;
    while (lo < hi) {
        unsigned mid = (lo + hi) / 2;
        if (ppc_functions[mid].address < address) lo = mid + 1; else hi = mid;
    }
    return lo < ppc_function_count && ppc_functions[lo].address == address ? ppc_functions[lo].function : NULL;
}

PPCFunction* ppc_direct;
uint32_t ppc_direct_count;
void ppc_call(PPC* s, uint32_t address) {
    // every instruction address of the program's code -> its function, or null: an indirect call is one table read
    // (the emulator inside the program calls a routine through a pointer for every instruction it emulates)
    PPCFunction* direct = ppc_direct;
    if (!direct) {
        direct = calloc((ppc_text_end - ppc_text_start) / 4, sizeof *direct);
        for (unsigned i = 0; i < ppc_function_count; i++) direct[(ppc_functions[i].address - ppc_text_start) / 4] = ppc_functions[i].function;
        ppc_direct = direct;
        ppc_direct_count = (ppc_text_end - ppc_text_start) / 4;
    }
    uint32_t slot = (address - ppc_text_start) >> 2;
    PPCFunction f = slot < (ppc_text_end - ppc_text_start) / 4 ? direct[slot] : NULL;
    if (!f) f = lookup(address);
    if (!f) {
        // a function that only returns shares the return instruction of whatever function stands before it
        if (M32(address) == 0x4E800020u) return;
        char text[96];
        snprintf(text, sizeof text, "indirect call to %08x, which is no known function", address);
        rt_fatal(text);
    }
    f(s);
}

void ppc_bad_target(PPC* s, uint32_t from, uint32_t to) {
    char text[96];
    (void)s;
    snprintf(text, sizeof text, "branch from %08x to %08x, which is no known function", from, to);
    rt_fatal(text);
}

void ppc_trap(PPC* s, uint32_t at) {
    char text[64];
    (void)s;
    snprintf(text, sizeof text, "trap at %08x", at);
    rt_fatal(text);
}

void ppc_unimpl(PPC* s, uint32_t at, uint32_t word, const char* what) {
    char text[128];
    (void)s;
    snprintf(text, sizeof text, "instruction not translated at %08x: %08x (%s)", at, word, what);
    rt_fatal(text);
}

// a study build's report (ppc2c.py --trace-args): which functions get one of the watched values as an argument;
// each function's first calls are shown, then its count every thousand calls
void ppc_trace(uint32_t function, uint32_t r3, uint32_t r4, uint32_t r5, uint32_t r6) {
    static struct { uint32_t function; unsigned calls; } seen[256];
    static unsigned count;
    unsigned i = 0;
    for (; i < count; i++) if (seen[i].function == function) break;
    if (i == count) { if (count == 256) return; seen[count++].function = function; }
    unsigned n = ++seen[i].calls;
    if (n <= 6 || n % 1000 == 0)
        fprintf(stderr, "trace: f_%08x(%08x, %08x, %08x, %08x), call %u, from %08x, swap %u\n", function, r3, r4, r5, r6, n,
                rt_thread ? (uint32_t)rt_thread->state.lr : 0, rt_frames);
}

uint64_t ppc_mfspr(PPC* s, int spr) {
    (void)s;
    if (spr == 268 || spr == 269) {                 // the time base: 50 MHz on the console
        static unsigned reads;
        if ((++reads & 0xFFF) == 0) rt_yield();     // a loop that only watches the clock lets the others run
        return (rt_now_ns() - start_ns) / 20;
    }
    return 0;
}

void ppc_import(PPC* s, int library, int ordinal, uint32_t thunk) {
    Import* i = (library < 2 && ordinal < 1024) ? by_ordinal[library][ordinal] : NULL;
    (void)thunk;
    if (!i) rt_fatal("an import that is not in imports.inc");
    ++i->calls;
    if (imports_marked_at) imports_who(i, s);
    if (rt_thread) rt_thread->last_import = i->name;
    if (rt_log > 1 || (rt_log && i->calls <= 3))
        fprintf(stderr, "rt: [%u] %s(%08x, %08x, %08x, %08x) from %08x\n", rt_thread ? rt_thread->id : 0, i->name,
                A(0), A(1), A(2), A(3), (uint32_t)s->lr);
    if (i->handler) {
        // the first thread's time in the system, for the report: only when asked for (RT_IMPORT_TIMES or RT_IMPORTS).
        // Two readings of the clock around each of some 2,300 calls a second were 1.5 % of the SS1's CPU time
        // (clock_gettime in the profile of 2026-12-20).
        static int timed = -1;
        if (timed < 0) timed = getenv("RT_IMPORT_TIMES") != NULL || getenv("RT_IMPORTS") != NULL;
        if (timed && rt_thread && rt_thread->id == 1) {
            uint64_t before = rt_now_ns();
            i->handler(s);
            i->ns += rt_now_ns() - before;
        } else {
            i->handler(s);
        }
    } else {
        if (i->calls == 1) fprintf(stderr, "rt: not implemented: %s (returns 0); first called from %08x\n", i->name, (uint32_t)s->lr);
        RET(0);
    }
    if (rt_log > 1) fprintf(stderr, "rt:      -> %08x\n", A(0));
}

static void* watchdog(void* seconds) {
    // by the clock: a sleep() ends early when the profile's signal lands on this thread
    uint64_t end = rt_now_ns() + (uint64_t)(uintptr_t)seconds * 1000000000ull;
    while (rt_now_ns() < end) usleep(100000);
    // without the lock: the thread that holds it may be the one that never gives it up
    for (int i = 0; i < rt_thread_count; i++) {
        GuestThread* t = rt_threads[i];
        fprintf(stderr, "rt: thread %u%s: lr %08x, r1 %08x, last system call %s\n", t->id, t->exited ? " (ended)" : "",
                (uint32_t)t->state.lr, (uint32_t)t->state.r[1], t->last_import ? t->last_import : "-");
    }
    rt_fatal("the time given with RT_SECONDS is over");
    return NULL;
}

void rt_start_thread(GuestThread* t);   // rt_kernel.c

int main(int argc, char** argv) {
    if (argc < 3) { fprintf(stderr, "rt <image.bin> <package folder> [save folder]\n"); return 64; }
    rt_game_root = argv[2];
    if (argc > 3) rt_save_root = argv[3];
    if (getenv("RT_LOG")) rt_log = atoi(getenv("RT_LOG"));
    start_ns = rt_now_ns();
    ppc_mem = mmap(NULL, 0x10000000u, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (ppc_mem == MAP_FAILED) { perror("arena"); return 1; }
    FILE* f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 1; }
    size_t n = fread(HOSTP(0x82000000u), 1, 0x00800000, f);
    fclose(f);

    unsigned implemented = 0, total = 0;
    for (Import* i = imports; i->name; i++) {
        ++total;
        by_ordinal[i->library][i->ordinal] = i;
        const ImportEntry* tables[4] = {rt_kernel_imports, rt_video_imports, rt_xam_imports, rt_audio_imports};
        for (int t = 0; t < 4 && !i->handler; t++)
            for (const ImportEntry* e = tables[t]; e->name; e++)
                if (!strcmp(e->name, i->name)) { i->handler = e->handler; break; }
        implemented += i->handler != NULL;
    }
    fprintf(stderr, "rt: image of %zu bytes at 82000000, %u functions; %u of the %u imported system functions implemented\n",
            n, ppc_function_count, implemented, total);
    profile_start();
    { pthread_t t; pthread_create(&t, NULL, ticker, NULL); }
    if (getenv("RT_SECONDS")) {
        pthread_t w;
        pthread_create(&w, NULL, watchdog, (void*)(uintptr_t)atoi(getenv("RT_SECONDS")));
    }

    {   // a front end (the MiSTer's: games/SmashTV/x360core) sets its hooks before the program starts
        extern void rt_frontend_start(void) __attribute__((weak));
        if (rt_frontend_start) rt_frontend_start();
    }
    static GuestThread first;
    first.id = 1;
    first.start = 0x82062370u;      // the image's entry point
    pthread_mutex_lock(&rt_gil);
    rt_start_thread(&first);        // runs it on this host thread and returns when it ends
    rt_fatal("the program's first thread ended");
    return 0;
}

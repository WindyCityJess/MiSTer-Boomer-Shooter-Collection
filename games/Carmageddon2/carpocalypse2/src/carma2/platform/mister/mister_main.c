/*
 * The MiSTer platform (mister.h): the program's start, its clocks and its end.
 *
 * The end: the Pinedra driver sends SIGTERM when the core is taken away (another
 * core or the menu loaded) and gives the program 3 seconds. The handler only
 * notes it; the game then leaves through its own QuitGame() the next time it
 * services the system or polls its keys (MiSTer_CheckQuit), so its options and
 * saved games are written. A timer ends the program after 2.5 s if the game did
 * not get there (a long load). WindyCityJess, 2026-12-29.
 */
#define _GNU_SOURCE
#include "mister.h"

#include "errors.h"
#include "globvars.h"
#include "init.h"
#include "loading.h"
#include "main.h"
#include "pedestrn.h"

#include <mister_hybrid.h>

#include <errno.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include <ucontext.h>
#include <unistd.h>

/* common/init.c: set once InitialiseDeathRace() is through (the options are loaded from then on) */
extern int gInitialisation_finished;

void* gHWnd;
char gPathNetworkIni[256];

static struct timespec start_time;
static struct timespec start_time_coarse;
static volatile sig_atomic_t quit_requested;
static int quitting;

uint32_t MiSTer_Millis(void) {
    struct timespec now;

#ifdef __arm__
    /* The game asks for the time very often. The Cortex-A9 has no user readable timer, so CLOCK_MONOTONIC is a
     * system call; the coarse clock (1 ms on the MiSTer's kernel) is answered from the vDSO (as Dethrace's mister.c) */
    clock_gettime(CLOCK_MONOTONIC_COARSE, &now);
    return (uint32_t)((now.tv_sec - start_time_coarse.tv_sec) * 1000 + (now.tv_nsec - start_time_coarse.tv_nsec) / 1000000);
#else
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (uint32_t)((now.tv_sec - start_time.tv_sec) * 1000 + (now.tv_nsec - start_time.tv_nsec) / 1000000);
#endif
}

uint64_t MiSTer_Micros(void) {
    struct timespec now;

    clock_gettime(CLOCK_MONOTONIC, &now);
    return (uint64_t)((int64_t)(now.tv_sec - start_time.tv_sec) * 1000000 + (int64_t)(now.tv_nsec - start_time.tv_nsec) / 1000);
}

void MiSTer_SleepUs(uint64_t microseconds) {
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

static void on_alarm(int sig) {
    static const char msg[] = "mister: the game did not reach its exit in time: ending now (options not saved)\n";

    (void)sig;
    if (write(STDOUT_FILENO, msg, sizeof(msg) - 1) < 0) {
    }
    _exit(0);
}

static void on_signal(int sig) {
    struct itimerval timer;

    (void)sig;
    if (quit_requested) {
        return;
    }
    quit_requested = 1;
    memset(&timer, 0, sizeof(timer));
    timer.it_value.tv_sec = 2;
    timer.it_value.tv_usec = 500000;
    setitimer(ITIMER_REAL, &timer, NULL);
}

/* a crash: where, into the log (addr2line on the build's carpocalypse2 names the line), then the default end */
static void on_crash(int sig, siginfo_t* si, void* ctx) {
    ucontext_t* uc = ctx;
    char line[160];
    int n;

#if defined(__arm__)
    n = snprintf(line, sizeof(line), "mister: signal %d at pc 0x%08lx lr 0x%08lx, address %p\n", sig,
        (unsigned long)uc->uc_mcontext.arm_pc, (unsigned long)uc->uc_mcontext.arm_lr, si->si_addr);
#elif defined(__x86_64__)
    n = snprintf(line, sizeof(line), "mister: signal %d at pc 0x%llx, address %p\n", sig,
        (unsigned long long)uc->uc_mcontext.gregs[REG_RIP], si->si_addr);
#else
    (void)uc;
    n = snprintf(line, sizeof(line), "mister: signal %d, address %p\n", sig, si->si_addr);
#endif
    if (n > 0 && write(STDOUT_FILENO, line, (size_t)n) < 0) {
    }
    signal(sig, SIG_DFL);
    raise(sig);
}

#if defined(__arm__)
/*
 * Unaligned floats. The game's code is a decompilation of x86 code that reads floats at any address (its collision
 * shapes sit at odd offsets in their buffers, for one). GCC loads a float with VLDR, and on ARMv7 VLDR and VSTR
 * fault on an address that is not a multiple of 4, always; the kernel's alignment fix-up does integer loads only.
 * So the access is done here, for the program: the instruction is decoded, the value moved between memory and the
 * VFP register saved in the signal's frame, and the program goes on after it. Every such access costs a signal
 * (tens of microseconds): the count is in the log (C2_MISTER_STATS), and code that does it often wants its data
 * aligned instead. WindyCityJess, 2026-12-29.
 */
#define VFP_FRAME_MAGIC 0x56465001ul

unsigned gMister_unaligned_fixed;

static unsigned long long* vfp_registers(ucontext_t* uc) {
    unsigned long* p = uc->uc_regspace;
    int guard;

    /* the coprocessor frames after the core registers: { magic, size, data } until a magic of 0 */
    for (guard = 0; guard < 8 && p[0] != 0 && p[1] >= 8 && p[1] <= sizeof(uc->uc_regspace); guard++) {
        if (p[0] == VFP_FRAME_MAGIC) {
            return (unsigned long long*)(p + 2);
        }
        p = (unsigned long*)((char*)p + p[1]);
    }
    return NULL;
}

static int fix_unaligned_vfp_at(ucontext_t* uc, unsigned long pc, void* fault_address);

/* Where the faulting instruction is: user-mode qemu reports it as the pc. The MiSTer's kernel (alignment fix-up
 * mode) has already stepped the pc past the instruction when it finds that it cannot do a VFP access itself, and
 * sends the signal with the pc after it: seen on the SS1, 2026-12-29 ("signal 7 at pc 0xc0480", the VLDR at
 * 0xc047c). Both are tried; the one whose address is the signal's own and is not aligned is the instruction. */
static int fix_unaligned_vfp(ucontext_t* uc, void* fault_address) {
    unsigned long pc = uc->uc_mcontext.arm_pc;

    /* at the pc itself any unaligned VLDR/VSTR is the one; the instruction before must match the signal's address */
    return fix_unaligned_vfp_at(uc, pc, NULL) || (fault_address != NULL && fix_unaligned_vfp_at(uc, pc - 4, fault_address));
}

static int fix_unaligned_vfp_at(ucontext_t* uc, unsigned long pc, void* fault_address) {
    unsigned long* r = &uc->uc_mcontext.arm_r0;
    int thumb = (uc->uc_mcontext.arm_cpsr & 0x20) != 0;
    unsigned long long* fp = vfp_registers(uc);
    uint32_t insn, base, offset, address;
    int load, is_double, rn, vd, d;

    if (fp == NULL) {
        return 0;
    }
    if (thumb) {
        uint16_t hw[2];

        memcpy(hw, (void*)pc, 4);
        insn = (uint32_t)hw[0] << 16 | hw[1];
    } else {
        memcpy(&insn, (void*)pc, 4);
    }
    /* VLDR / VSTR: xxxx 1101 UD0L nnnn dddd 101z iiiiiiii */
    if ((insn & 0x0f200e00) != 0x0d000a00) {
        return 0;
    }
    load = (insn >> 20) & 1;
    is_double = (insn >> 8) & 1;
    rn = (insn >> 16) & 15;
    vd = (insn >> 12) & 15;
    d = (insn >> 22) & 1;
    offset = (insn & 0xff) << 2;
    base = rn == 15 ? ((uint32_t)pc + (thumb ? 4 : 8)) & ~3u : (uint32_t)r[rn];
    address = (insn & (1u << 23)) ? base + offset : base - offset;
    if ((address & 3) == 0 || (fault_address != NULL && (uint32_t)(uintptr_t)fault_address != address)) {
        return 0;   /* not the access that faulted */
    }
    if (is_double) {
        int reg = d << 4 | vd;

        if (load) {
            memcpy(&fp[reg], (void*)address, 8);
        } else {
            memcpy((void*)address, &fp[reg], 8);
        }
    } else {
        int reg = vd << 1 | d;
        char* half = (char*)&fp[reg >> 1] + (reg & 1) * 4;

        if (load) {
            memcpy(half, (void*)address, 4);
        } else {
            memcpy((void*)address, half, 4);
        }
    }
    uc->uc_mcontext.arm_pc = pc + 4;
    gMister_unaligned_fixed++;
    return 1;
}
#endif

static void on_bus(int sig, siginfo_t* si, void* ctx) {
#if defined(__arm__)
    if (fix_unaligned_vfp(ctx, si != NULL ? si->si_addr : NULL)) {
        return;
    }
#endif
    on_crash(sig, si, ctx);
}

void MiSTer_RequestQuit(void) {
    on_signal(0);
}

int MiSTer_QuitRequested(void) {
    return quit_requested;
}

void MiSTer_CheckQuit(void) {
    if (!quit_requested || quitting) {
        return;
    }
    quitting = 1;
    printf("mister: asked to quit (%u ms after the start)\n", (unsigned)MiSTer_Millis());
    if (!gInitialisation_finished) {
        /* nothing loaded yet that could be saved */
        exit(0);
    }
    QuitGame();
}

/* the test loop of structur.c (CARMA2_TEST_TRACK) asks these */
int carpocalypse2_MenuQuitRequested(void) {
    return quit_requested;
}

void carpocalypse2_RequestQuit(void) {
    MiSTer_RequestQuit();
}

static void at_exit(void) {
    MiSTer_AudioShutdown();
    if (MH_IsOpen()) {
        MH_Close();
    }
    fflush(stdout);
}

int main(int argc, char* argv[]) {
    const char* args[] = { "carpocalypse2", NULL };
    struct sigaction sa;
    int i;

    /* what is printed is the log: line by line, so that nothing is lost when the game is stopped */
    setvbuf(stdout, NULL, _IOLBF, 0);
    clock_gettime(CLOCK_MONOTONIC, &start_time);
    clock_gettime(CLOCK_MONOTONIC_COARSE, &start_time_coarse);

    gAFE = 0;
    SetDefaultPedFolderNames();
    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-NOCUTSCENE") == 0 || strcmp(argv[i], "-NOCUTSCENES") == 0) {
            gNoCutscenes = 1;
        } else if (strcmp(argv[i], "-ZOMBIE") == 0) {
            ConfigurePedZombiePaths();
        } else if (strcmp(argv[i], "-BLOOD") == 0) {
            ConfigurePedBloodPaths();
        } else if (strcmp(argv[i], "-ALIEN") == 0) {
            ConfigurePedAlienPaths();
        } else if (strcmp(argv[i], "-AFE") == 0) {
            gAFE = 1;
        } else {
            fprintf(stderr, "mister: unknown argument \"%s\"\n", argv[i]);
            return 1;
        }
    }

    if (getcwd(gPathNetworkIni, sizeof(gPathNetworkIni)) == NULL) {
        fprintf(stderr, "mister: getcwd: %s\n", strerror(errno));
        return 1;
    }

#ifdef __arm__
    /* the game on CPU0 (Main_MiSTer owns CPU1; helper threads go there, MH_PinThreadToCPU1). Not on a PC, where the
     * test builds share the cores with other programs */
    {
        cpu_set_t cpus;

        CPU_ZERO(&cpus);
        CPU_SET(0, &cpus);
        sched_setaffinity(0, sizeof(cpus), &cpus);
    }
#endif

    if (getenv("C2_MISTER_HEADLESS") == NULL && MH_Open()) {
        printf("mister: hybrid library on the %s\n", MH_CoreName());
    } else {
        printf("mister: no core: keyboard and mouse from SDL, sound to SDL\n");
    }
    atexit(at_exit);

    if (!MiSTer_VideoInit()) {
        return 1;
    }

    /* after SDL_Init(): SDL would turn SIGTERM into an SDL_QUIT event of its own (also handled, mister_video.c) */
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = on_signal;
    sa.sa_flags = SA_RESTART;
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGHUP, &sa, NULL);
    sa.sa_handler = on_alarm;
    sigaction(SIGALRM, &sa, NULL);
    /* (glrend's fixed-function path puts its own SIGSEGV handler before this one, for its write tracking) */
    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = on_crash;
    sa.sa_flags = SA_SIGINFO | SA_RESETHAND;
    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGFPE, &sa, NULL);
    sigaction(SIGILL, &sa, NULL);
    /* (not one-shot: on the MiSTer it also does the unaligned float accesses, fix_unaligned_vfp) */
    sa.sa_sigaction = on_bus;
    sa.sa_flags = SA_SIGINFO;
    sigaction(SIGBUS, &sa, NULL);

    MiSTer_InputInit();
    GameMain(1, args);
    return 0;
}

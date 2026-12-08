// SPDX-License-Identifier: GPL-2.0-or-later
// Part of Hybrid_MiSTer (hps/LICENSE).
//
// The library against a Pinedra core, on the PC (docs/PINEDRA.md): a file
// stands for Pinedra's control block (MISTER_HYBRID_PND_MEM), with its
// identity, a refresh count that a thread moves at 60 Hz, the option and
// pulse words and the input ring, which the test writes as the core would.
//
// Built without MISTER_PINEDRA (every hybrid build): MH_Open() must refuse
// while the core runs, and write nothing. Built with it: MH_Open() runs on the
// bridge; the pad, the remapped OSD bits, the triggers, the menu mask, the
// sound and the reset (exit 44) are checked, and that nothing but the word at
// 0x60 is written in the control block.
// pinedra/build_probe.sh builds and runs both:
//   gcc [-DMISTER_PINEDRA] -Ihps -o guard_test pinedra/guard_test.c hps/*.c -lpthread -lm -ldl

#define _GNU_SOURCE
#include "mister_hybrid.h"
#include "mister_pinedra.h"

#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define SIZE 0x10000

static volatile uint32_t* mem;
static volatile int ticking = 1, ticker_quit;
static uint8_t before[SIZE];
static int failures;
static char path[64];

#define CHECK(cond, what)                                                                                          \
    do {                                                                                                           \
        if (cond) {                                                                                                \
            printf("  ok   %s\n", what);                                                                           \
        } else {                                                                                                   \
            printf("  FAIL %s\n", what);                                                                           \
            failures++;                                                                                            \
        }                                                                                                          \
    } while (0)

static void sleep_ms(int ms) {
    struct timespec ts = { ms / 1000, (ms % 1000) * 1000000L };

    nanosleep(&ts, NULL);
}

static void* ticker(void* arg) {
    (void)arg;
    while (!ticker_quit) {
        sleep_ms(16);
        if (ticking) {
            mem[0x2008 / 4] = (mem[0x2008 / 4] + 1) & 0xffff;
        }
    }
    return NULL;
}

static void set64(uint32_t off, uint64_t v) {
    mem[off / 4] = (uint32_t)v;
    mem[off / 4 + 1] = (uint32_t)(v >> 32);
}

static __attribute__((unused)) uint64_t get64(uint32_t off) {
    return mem[off / 4] | (uint64_t)mem[off / 4 + 1] << 32;
}

// An event into the input ring, as the core's input bridge writes it
static __attribute__((unused)) void event(unsigned type, uint32_t payload) {
    uint32_t n = mem[0x2000 / 4];
    uint32_t off = 0x2800 + 8 * (n % 256);

    mem[off / 4] = payload;
    mem[off / 4 + 1] = (n & 0xffff) << 16 | (type & 15) << 12;
    __sync_synchronize();
    mem[0x2000 / 4] = n + 1;
}

// The control block as the core leaves it after its reset
static void core_reset(void) {
    memset((void*)mem, 0, SIZE);
    set64(0x10, 0x52444E50 | (uint64_t)19 << 32);   // "PNDR", identity level 19 (core 1.5.0+)
    set64(0x58, (uint64_t)1 << 32 | 6 << 16 | 2);   // 1.6.2
    mem[0x2000 / 4] = 1000;                         // events so far
}

// stderr into a file while `fn` runs, for the library's lines
static __attribute__((unused)) int run_captured(int (*fn)(void), char* out, size_t size) {
    char name[] = "/tmp/guard_test_err.XXXXXX";
    int fd = mkstemp(name), saved = dup(2), r;
    ssize_t n;

    fflush(stderr);
    dup2(fd, 2);
    r = fn();
    fflush(stderr);
    dup2(saved, 2);
    close(saved);
    lseek(fd, 0, SEEK_SET);
    n = read(fd, out, size - 1);
    out[n > 0 ? n : 0] = 0;
    close(fd);
    unlink(name);
    return r;
}

static __attribute__((unused)) int open_fn(void) {
    return MH_Open();
}

int main(void) {
    pthread_t th;
    int fd;
    char err[2048] __attribute__((unused));

    snprintf(path, sizeof(path), "/tmp/guard_test_pnd.%d", (int)getpid());
    fd = open(path, O_RDWR | O_CREAT | O_TRUNC, 0600);
    if (fd < 0 || ftruncate(fd, SIZE) != 0) {
        perror(path);
        return 2;
    }
    mem = mmap(NULL, SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (mem == MAP_FAILED) {
        perror("mmap");
        return 2;
    }
    setenv("MISTER_HYBRID_PND_MEM", path, 1);
    unsetenv("MISTER_HYBRID_SHM");
    unsetenv("MISTER_HYBRID_BITMAP");
    setenv("MISTER_HYBRID_PND_AUDIO", "pull", 1); // no /dev/MrAudio on the PC
    core_reset();
    pthread_create(&th, NULL, ticker, NULL);

#ifndef MISTER_PINEDRA
    printf("guard test, a hybrid build (no MISTER_PINEDRA):\n");
    CHECK(mh_pinedra_loaded() == 1, "a running Pinedra core is found");
    memcpy(before, (const void*)mem, SIZE);
    {
        int r = run_captured(open_fn, err, sizeof(err));

        CHECK(r == 0, "MH_Open() refuses on it");
        CHECK(strstr(err, "Pinedra GPU core is loaded") != NULL, "and says why");
    }
    ticking = 0;
    sleep_ms(50);
    CHECK(memcmp(before + 0x10, (const void*)(mem + 4), 0x1ff0) == 0 && memcmp(before + 0x2010, (const void*)(mem + 0x2010 / 4), SIZE - 0x2010) == 0,
        "nothing in the control block written");
    CHECK(mh_pinedra_loaded() == 0, "a Pinedra identity whose count stands still (another core loaded since) is no core");
    ticking = 1;
    MH_Close();
#else
    printf("guard test, a Pinedra build (MISTER_PINEDRA):\n");
    CHECK(mh_pinedra_loaded() == 1, "a running Pinedra core is found");
    {
        // the OSD's Reset (R0: Pinedra pulse 0): the program ends with 44.
        // In a child of its own, before this process starts its bridge
        pid_t pid = fork();
        int st = 0;

        if (pid == 0) {
            if (!MH_Open()) {
                _exit(3);
            }
            for (;;) {
                sleep_ms(10);
            }
        }
        sleep_ms(400);
        set64(0x2018, get64(0x2018) ^ 1);
        waitpid(pid, &st, 0);
        CHECK(WIFEXITED(st) && WEXITSTATUS(st) == MH_EXIT_RESET, "the OSD's Reset ends the program with 44");
        core_reset();
    }
    memcpy(before, (const void*)mem, SIZE);
    CHECK(MH_Open() == 1, "MH_Open() runs on the bridge");
    CHECK(MH_PndActive() == 1, "MH_PndActive()");
    CHECK(MH_HostVersion() == 18, "host version 18 (the model's)");
    {
        char v[32];
        int level = MH_PndCoreVersion(v, sizeof(v));

        CHECK(level == 19 && strcmp(v, "1.6.2") == 0, "the core's identity level and version");
    }
    {
        mh_input in;
        uint32_t f0 = MH_FieldCounter();

        sleep_ms(200);
        CHECK(MH_FieldCounter() - f0 >= 10, "the field counter follows the refreshes");
        event(3, MH_JOY_UP | MH_JOY_BUTTON(0));
        event(4, (uint8_t)-100 | (uint32_t)(uint8_t)50 << 8 | (uint32_t)(uint8_t)7 << 16 | (uint32_t)(uint8_t)-7 << 24);
        event(1, 0x200 | 0x1C);               // A pressed
        event(1, 0x200 | 0x100 | 0x75);       // up (E0 75) pressed
        event(2, 0x01 | 0x10 | (uint32_t)0xF6 << 8 | (uint32_t)5 << 16 | (uint32_t)1 << 24); // left button, dx -10, dy 5, wheel 1
        event(5, MH_JOY_BUTTON(3));
        event(6, (uint32_t)(uint8_t)20 | (uint32_t)(uint8_t)-20 << 8 | 1u << 16); // pad 1's right stick
        sleep_ms(50);
        MH_ReadInput(&in);
        CHECK(in.joystick[0] == (MH_JOY_UP | MH_JOY_BUTTON(0)), "pad 0's buttons");
        CHECK(in.analog_lx[0] == -100 && in.analog_ly[0] == 50 && in.analog_rx[0] == 7 && in.analog_ry[0] == -7,
            "pad 0's sticks");
        CHECK(in.joystick[1] == MH_JOY_BUTTON(3) && in.analog_rx[1] == 20 && in.analog_ry[1] == -20, "pad 1");
        CHECK((in.keys[0x1C >> 5] >> (0x1C & 31) & 1) && (in.keys[0x175 >> 5] >> (0x175 & 31) & 1), "keys, E0 too");
        CHECK(in.mouse_x == -10 && in.mouse_y == 5 && in.mouse_buttons == 1 && in.mouse_wheel == 1, "the mouse");
        event(1, 0x1C); // A released
        sleep_ms(30);
        MH_ReadInput(&in);
        CHECK(!(in.keys[0x1C >> 5] >> (0x1C & 31) & 1), "a key released");
    }
    {
        // the default map: Pinedra 25 = FPS (15), 27..29 = Rumble (107..109), 30..31 = Stereo Mix (5..6)
        MH_OSDTriggers();
        set64(0x2010, 1ull << 25 | 2ull << 27 | 3ull << 30 | 1ull << 7 | 1ull << 3);
        sleep_ms(50);
        CHECK(MH_OSD_FPS(MH_OSDStatus()) == 1, "FPS Counter: Pinedra bit 25 is hybrid bit 15");
        CHECK(((MH_OSDStatus() >> 5) & 3) == 3, "Stereo Mix: Pinedra 31:30 are hybrid 6:5");
        CHECK(MH_RumbleStrength() == 150, "Rumble: Pinedra 29:27 are hybrid 109:107 (entry 2 = 150%)");
        CHECK((MH_OSDStatus() & (1u << 7 | 1u << 3)) == 0, "Pinedra's own Video page bits do not show");
        set64(0x2018, get64(0x2018) ^ 1ull << 26);
        sleep_ms(50);
        CHECK((MH_OSDStatus() >> 16 & 1) == 1, "Save Diagnostic Report: Pinedra pulse 26 flips hybrid bit 16");
    }
    {
        MH_SetMenuMask(5);
        sleep_ms(50);
        CHECK(mem[0x60 / 4] == 5 && mem[0x64 / 4] == 0x45444948, "MH_SetMenuMask() writes Pinedra's 0x60 with HIDE");
    }
    {
        static uint32_t frames[4410];
        static int16_t out[9600 * 2];
        int i, made, nonzero = 0;

        for (i = 0; i < 4410; i++) {
            frames[i] = (uint32_t)(uint16_t)-2000 << 16 | 1000; // L 1000, R -2000
        }
        MH_AudioEnable(1);
        sleep_ms(50);
        MH_AudioWrite(frames, 4410, 16384);
        // what the core mixes: Stereo Mix at 100 % is mono here
        made = MH_PndAudioPull(out, 480);
        CHECK(made == 480 && out[2 * 100] == -500 && out[2 * 100 + 1] == -500,
            "MH_AudioWrite()'s ring at 48 kHz, Stereo Mix applied (mono at 100 %)");
        set64(0x2010, 0);
        sleep_ms(50);
        MH_PndAudioPull(out, 480);
        CHECK(out[2 * 100] == 1000 && out[2 * 100 + 1] == -2000, "and in stereo with Stereo Mix None");
        MH_FMEnable(1);
        CHECK(MH_FMAvailable(), "the FM chip (Nuked OPL3)");
        MH_FMWrite(0x20, 0x21, 0);
        MH_FMWrite(0x40, 0x10, 0);
        MH_FMWrite(0x60, 0xF0, 0);
        MH_FMWrite(0x80, 0x77, 0);
        MH_FMWrite(0x23, 0x21, 0);
        MH_FMWrite(0x43, 0x00, 0);
        MH_FMWrite(0x63, 0xF0, 0);
        MH_FMWrite(0x83, 0x77, 0);
        MH_FMWrite(0xA0, 0x98, 0);
        MH_FMWrite(0xB0, 0x31, 0);
        sleep_ms(50);
        made = MH_PndAudioPull(out, 9600);
        for (i = 4800; i < 9600; i++) {
            nonzero += out[2 * i] != out[2 * i - 2];
        }
        CHECK(made == 9600 && nonzero > 1000, "an FM note sounds");
        MH_FMEnable(0);
        MH_AudioEnable(0);
    }
    {
        int i, other = 0;

        for (i = 0; i < SIZE; i++) {
            if ((i < 0x60 || i >= 0x68) && (i < 0x2000 || i >= 0x2020) && (i < 0x2800 || i >= 0x3000)
                && before[i] != ((const uint8_t*)mem)[i]) {
                other++;
            }
        }
        CHECK(other == 0, "nothing in the control block written but 0x60 (the words the test wrote aside)");
    }
    MH_Close();
    ticking = 0;
    sleep_ms(200);
#endif
    ticker_quit = 1;
    pthread_join(th, NULL);
    unlink(path);
    printf("%s: %d failure%s\n", failures ? "FAILED" : "passed", failures, failures == 1 ? "" : "s");
    return failures != 0;
}

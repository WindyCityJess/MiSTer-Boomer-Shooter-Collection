// SPDX-License-Identifier: GPL-2.0-or-later
// Part of Hybrid_MiSTer (hps/LICENSE).
//
// The library on the Pinedra GPU core (mister_pinedra.h, docs/PINEDRA.md):
// a model of the hybrid core (hybrid/rtl/hybrid_host.sv) in the program's own
// memory, fed from Pinedra's control block, so that mister_hybrid.c runs on it
// unchanged, as it runs on tools/fakecore.c's file. Built only with
// -DMISTER_PINEDRA; in every other build this file has the stubs of the
// MH_Pnd* calls alone.
//
// What the model does at each of its fields (tick()), as hybrid_host.sv at
// a vblank:
//   - the control block (the program's words) latched: framebuffer, mode,
//     audio, FM and MIDI enables, the menu mask, the info box, the overlay
//   - the status block written: field counter, the OSD's options remapped
//     from Pinedra's option word (0x3100_2010) and pulse word (0x2018) to the
//     hybrid positions (MISTER_HYBRID_BITMAP), the reset count (the Reset
//     line's pulse), the overlay's handover (the game's logo), the MIDI
//     synthesizer's voices
// and between them, every millisecond, the input: Pinedra's input ring
// (0x3100_2800) into the joystick, stick, mouse and keyboard words.
//
// Its fields follow Pinedra's refresh count (0x3100_2008 [15:0]): one at each
// refresh, and more when the screen refreshes slower than the hybrid core's
// 59.64 Hz (50 Hz), so that MH_CheckAlive() never finds the count behind. A
// count that stands still for 100 ms is a core gone: the fields stop, and
// MH_CheckAlive() sees that.
//
// Sound: the audio ring at 44.1 kHz, the FM chip (Nuked OPL3, tools/nuked/)
// and the MIDI synthesizer (its C model, tools/midisynth/) mixed as the core
// mixes them, Stereo Mix applied, resampled to 48 kHz and written to
// /dev/MrAudio by a thread of its own (the only writer: the game's SDL audio
// must not be open beside it), or handed to the game's own audio callback
// (MH_PndAudioPull()).

#define _GNU_SOURCE
#include "mister_pinedra.h"

#ifndef MISTER_PINEDRA

// A hybrid build: no bridge. mister_hybrid.c refuses a Pinedra core itself.
int MH_PndActive(void) {
    return 0;
}

int MH_PndCoreVersion(char* buf, int size) {
    if (buf != 0 && size > 0) {
        buf[0] = 0;
    }
    return 0;
}

int MH_PndAudioPull(int16_t* out, int frames) {
    (void)out;
    (void)frames;
    return 0;
}

int MH_PndScreen(mh_pnd_screen* s) {
    (void)s;
    return 0;
}

void MH_PndStereoMix(int16_t* frames, int count) {
    (void)frames;
    (void)count;
}

#else

#include "mister_hybrid.h"
#include "mister_midi.h"

#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

// The FM chip and the synthesizer, compiled in here under names of their own
// (a game may link another copy of Nuked OPL3)
#define OPL3_Generate mhpnd_OPL3_Generate
#define OPL3_GenerateResampled mhpnd_OPL3_GenerateResampled
#define OPL3_Reset mhpnd_OPL3_Reset
#define OPL3_WriteReg mhpnd_OPL3_WriteReg
#define OPL3_WriteRegBuffered mhpnd_OPL3_WriteRegBuffered
#define OPL3_GenerateStream mhpnd_OPL3_GenerateStream
#define OPL3_Generate4Ch mhpnd_OPL3_Generate4Ch
#define OPL3_Generate4ChResampled mhpnd_OPL3_Generate4ChResampled
#define OPL3_Generate4ChStream mhpnd_OPL3_Generate4ChStream
#define ms_new mhpnd_ms_new
#define ms_free mhpnd_ms_free
#define ms_reset mhpnd_ms_reset
#define ms_push mhpnd_ms_push
#define ms_queued mhpnd_ms_queued
#define ms_frame mhpnd_ms_frame
#define ms_effects mhpnd_ms_effects
#define ms_output mhpnd_ms_output
#define ms_aligned mhpnd_ms_aligned
#define ms_playing mhpnd_ms_playing
#include "../tools/nuked/opl3.c"
// The synthesizer's C model works in 128-bit integers (its filter, sample
// exact to the RTL), which a 32-bit ARM compiler does not have: on the MiSTer
// there is no synthesizer yet (docs/PINEDRA.md, "Open"), MH_MidiWanted() is 0
// and a game plays its FM music, as with a hybrid core built without one.
// On a 64-bit PC (pinedra/guard_test.c) it is there.
#if defined(__SIZEOF_INT128__) && !defined(MISTER_PINEDRA_NO_SYNTH)
#define PND_SYNTH 1
#include "../tools/midisynth/midisynth.c"
#else
#define PND_SYNTH 0
typedef struct midisynth midisynth;
static void ms_reset(midisynth* ms) { (void)ms; }
static int ms_queued(const midisynth* ms) { (void)ms; return 0; }
static int ms_push(midisynth* ms, const uint64_t* cmd) { (void)ms; (void)cmd; return 0; }
static void ms_frame(midisynth* ms, uint32_t frame, int64_t* sums) { (void)ms; (void)frame; sums[0] = sums[1] = sums[2] = sums[3] = 0; }
static void ms_effects(midisynth* ms, int64_t* sums) { (void)ms; (void)sums; }
static void ms_output(const int64_t* sums, int volume, int16_t* out) { (void)sums; (void)volume; out[0] = out[1] = 0; }
static int ms_playing(const midisynth* ms, uint32_t* bits) { (void)ms; (void)bits; return 0; }
#endif

// ---- Pinedra's control block (pinedra-gpu doc/CORE.md section 6) ----
#define PND_CTRL_PHYS 0x31000000
#define PND_CTRL_MAP 0x3000
#define PND_ID 0x10         // [31:0] "PNDR", [63:32] identity level
#define PND_ID_MAGIC 0x52444E50
#define PND_FRAMES 0x08     // [31:0] frames rendered
#define PND_BUSY 0x40       // [31:0] DDR wait clocks, [47:32] scanout underruns, [63:48] frames that waited
#define PND_VERSION 0x58    // [15:0] patch, [31:16] minor, [47:32] major (level 15 on)
#define PND_HIDE 0x60       // [15:0] the OSD's hidden lines, [63:32] "HIDE" (level 16 on)
#define PND_HIDE_TAG 0x45444948
#define PND_IN_COUNT 0x2000 // input events written
#define PND_DISPLAY 0x2008  // [15:0] refreshes, [16] HDMI, [63:32] framebuffer shown
#define PND_OPTIONS 0x2010  // the OSD's option word [63:0]
#define PND_PULSES 0x2018   // bit i flips at each rise of option bit i (level 17 on)
#define PND_RING 0x2800     // 256 input events of 8 bytes

// ---- the hybrid core's memory (hybrid_host.sv), in the file ----
#define SHM_SIZE 0x400000
#define SHM_FILE_SIZE 0x05000000 // and the MIDI sample memory, 64 MB at 0x01000000 (as fakecore's)
#define SAMPLES_OFFSET 0x01000000
#define CTRL_MAGIC 0x4259484D
#define STATUS_MAGIC 0x5359484D
#define MSG_MAGIC 0x534D484D
#define HOST_VERSION 18
#define FIELD_NS 16768000 // the hybrid core's field: 400 x 262 pixels at 6.25 MHz
#define MIDI_QUEUE 64

// ---- the output ----
#define OUT_RATE 48000
#define IN_RATE 44100
#define PERIOD 512   // frames a write, as the runtime's SDL "mraudio"
#define QUEUE 3      // periods queued at most (PND_AUDIO_MS)
#define MRAUDIO "/dev/MrAudio"

static pthread_mutex_t attach_lock = PTHREAD_MUTEX_INITIALIZER;
static int attached;     // the bridge runs
static char shm_path[64];
static int ctl_fd = -1, shm_fd = -1;
static volatile uint8_t* pnd;     // Pinedra's control block (0x3100_0000, PND_CTRL_MAP bytes)
static volatile uint8_t* shm;     // the hybrid core's memory
static volatile uint32_t* ctrl;
static volatile uint32_t* status;
static int log_on;
// MISTER_HYBRID_PND_ANYPAD=1: players 3 to 6 as pad 1 (input_poll); pad 1's own word and theirs, kept apart
static int any_pad;
static uint32_t pad1_buttons, any_buttons[4];

// A pad's buttons from Pinedra's order (A, B, X, Y, L, R, Select, Start from bit 4) into the game's
// (MISTER_HYBRID_JN: mister_joymap.c); the d-pad and the buttons after those eight stay
int mh_pnd_jn_index(int i);
static uint32_t game_order(uint32_t w) {
    uint32_t out = w & ~0xff0u;
    int i;

    for (i = 0; i < 8; i++) {
        if (w & (1u << (4 + mh_pnd_jn_index(i)))) {
            out |= 1u << (4 + i);
        }
    }
    return out;
}
static volatile int gone; // the Pinedra core went away: nothing is touched any more
static pthread_t bridge_thread;

// ---- the OSD's bit map ----
typedef struct {
    uint8_t h, p, pulse;
} bitmap_entry;
static bitmap_entry bitmap[128];
static int bitmap_n;
static int reset_p = -1; // the Pinedra bit of the Reset line (hybrid bit 0, a pulse)

// ---- MH_OSDInfo()'s texts ----
#define INFO_TEXTS 256
static char* info_text[INFO_TEXTS];
static const char* const info_framework[] = {
    [14] = "No SoundFont found\nFM music instead\nCopy GeneralUser-GS.sf2 to\ngames/dnk/SoundFonts/",
    [15] = "The SoundFont is damaged\nor no SoundFont 2 file\nFM music instead",
    [16] = "The SoundFont is too big\n(over 64 MB)\nFM music instead",
    [17] = "Diagnostic report saved\nin games/dnk/diagnostics/",
    [18] = "Diagnostic report not saved\n(no space or the folder\ncannot be written)",
};

// ---- the model's state (the bridge thread's, but for the locked parts) ----
static uint32_t field = 1000; // the core's intro is over (mister_hybrid.c LOGO_INTRO 300)
static int ctrl_valid, fb_index, fb_format, fb_mode, resets, msg_shown;
static int ovl_on, ovl_t, ovl_fade, ovl_gone, game_on;
static unsigned hide_written;
// MISTER_HYBRID_PND_HIDE=<mask>: the hidden-lines mask written whatever the game's menu mask is. On Pinedra
// Collection's core mask bit 0 shows its Cheats page (h0 lines), which its daemon sets for its own games only:
// a cores.d program asks for it with 1 (WindyCityJess, 2026-12-13)
static int hide_force = -1;
static uint32_t pulses_seen;
static uint64_t options_now, pulses_now;
static uint32_t in_pos = UINT32_MAX, in_events, in_lost;
static int32_t mouse_x, mouse_y;
static int16_t mouse_wheel;
static uint32_t toast_seq, toast_n;
static struct timespec toast_time;
static pthread_mutex_t screen_lock = PTHREAD_MUTEX_INITIALIZER;

// ---- sound (under audio_lock) ----
static pthread_mutex_t audio_lock = PTHREAD_MUTEX_INITIALIZER;
static int audio_on, fm_on, midi_on, stereo_mix;
static uint32_t fm_volume, midi_volume, fm_count, midi_count;
static uint32_t audio_fetch, fm_fetch, midi_fetch;
static opl3_chip fm_chip;
static midisynth* midi_ms;
static const int16_t* midi_samples __attribute__((unused));
static int32_t rs_prev[2], rs_cur[2];
static uint32_t rs_acc;
static volatile int pull_mode; // MH_PndAudioPull() was called
static int audio_mode;         // 0 writer, 1 pull (MISTER_HYBRID_PND_AUDIO=pull), 2 off
static pthread_t writer_thread;
static int writer_on;
static volatile int writer_stop;
static uint32_t periods_written, queue_empty;

// ---- diagnostics: one slot a second, the last 60 ----
#define DIAG_SLOTS 60
typedef struct {
    uint32_t fields, refreshes, frames_core, frames_drv, ddr_wait, underruns, waited;
} diag_slot;
static diag_slot diag_slots[DIAG_SLOTS];
static int diag_n, diag_head;

static uint32_t rd32(uint32_t off) {
    return ((volatile uint32_t*)(pnd + off))[0];
}

// MISTER_HYBRID_PND_TESTPULSE="<seconds>:<bit> ...": a pulsed OSD line pressed without the OSD, for tests
// (a core whose string lacks the line, or nobody at the MiSTer): from <seconds> after the open on, bit <bit>
// of the pulse word reads flipped (WindyCityJess, 2026-12-13)
static struct { double at; int bit; } test_pulse[16];
static int test_pulse_n;
static struct timespec test_pulse_t0;

static uint64_t test_pulses(void) {
    struct timespec t;
    uint64_t x = 0;
    double s;
    int i;

    if (test_pulse_n == 0) {
        return 0;
    }
    clock_gettime(CLOCK_MONOTONIC, &t);
    s = (double)(t.tv_sec - test_pulse_t0.tv_sec) + (t.tv_nsec - test_pulse_t0.tv_nsec) * 1e-9;
    for (i = 0; i < test_pulse_n; i++) {
        if (s >= test_pulse[i].at) {
            x ^= 1ULL << test_pulse[i].bit;
        }
    }
    return x;
}

static uint64_t rd64(uint32_t off) {
    uint32_t hi, lo;

    do {
        hi = rd32(off + 4);
        lo = rd32(off);
    } while (rd32(off + 4) != hi);
    return (uint64_t)hi << 32 | lo;
}

static int64_t now_ns(void) {
    struct timespec t;

    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000000000 + t.tv_nsec;
}

static void sleep_us(long us) {
    struct timespec ts = { us / 1000000, (us % 1000000) * 1000 };

    nanosleep(&ts, NULL);
}

// The driver's word that the core is gone (libGL.so.1's pnd_gl_core_gone, as
// the runtime's SDL "mraudio" looks for it): NULL while the program has no
// Pinedra driver loaded
static int driver_core_gone(void) {
    static int (*fn)(void);
    static int look;

    if (fn == NULL && look-- <= 0) {
        look = 100;
        fn = (int (*)(void))dlsym(RTLD_DEFAULT, "pnd_gl_core_gone");
    }
    return fn != NULL && fn();
}

// ---- the bit map ----

static void bitmap_parse(const char* s) {
    bitmap_n = 0;
    reset_p = -1;
    while (s != NULL && *s && bitmap_n < 128) {
        int h, p, n = 0;

        if (sscanf(s, "%d:%d%n", &h, &p, &n) == 2 && h >= 0 && h < 128 && p >= 0 && p < 64) {
            bitmap_entry* e = &bitmap[bitmap_n++];

            e->h = (uint8_t)h;
            e->p = (uint8_t)p;
            e->pulse = s[n] == 't';
            if (h == 0) {
                reset_p = p;
            }
        }
        s = strchr(s, ',');
        s = s ? s + 1 : NULL;
    }
}

// Option fields the stock Pinedra core's OSD cannot show (its string has no room for a game's lines): held at
// values from the environment and from the entry's settings file instead.
//   MISTER_HYBRID_PND_FIXED="hi:lo=value,..."   hybrid status fields as they are (bit numbers of the game's core)
//   MISTER_HYBRID_PND_STICKS="hi:lo,hi:lo"      where the game's core has L. and R. Stick Sensitivity (the list
//                                               100,125,150,200,300,25,50,75 %, as EDuke32's and jfSW's cores)
//   /media/fat/pinedra/settings/<slug>.cfg      rumble=100|125|150|200|0|25|50|75 (0 off; status 109:107, every
//                                               core's Rumble line), lstick= / rstick= the percentages above
// <slug> is the menu entry's name (/tmp/CORENAME) without " (Pinedra)", in lower case, every run of other
// characters than letters and digits one '_'. A stick without a line in the file follows the OSD's line.
static uint32_t fixed_mask[4], fixed_value[4];
// the game's stick sensitivity fields (MISTER_HYBRID_PND_STICKS) and the Pinedra option bits their OSD lines have in
// the collection's own core text (pinedra/corepatch: "h0O[34:32],L. Stick Sensitivity", "h0O[37:35],R. ..."), which
// are copied into them unless the settings file holds a value
static int stick_field_hi[2] = { -1, -1 }, stick_field_lo[2] = { -1, -1 };
#define PND_STICK_L_BIT 32
#define PND_STICK_R_BIT 35

// The entry's settings file: /media/fat/pinedra/settings/<slug>.cfg, "" without a name
static void entry_settings_path(char* path, size_t size) {
    char name[80] = "", slug[80];
    size_t n = 0, i;
    FILE* f = fopen("/tmp/CORENAME", "r");

    path[0] = 0;
    if (f != NULL) {
        if (fgets(name, sizeof(name), f) == NULL) {
            name[0] = 0;
        }
        fclose(f);
    }
    name[strcspn(name, "\r\n")] = 0;
    i = strlen(name);
    if (i > 10 && strcmp(name + i - 10, " (Pinedra)") == 0) {
        name[i - 10] = 0;
    }
    for (i = 0; name[i] != 0 && n < sizeof(slug) - 1; i++) {
        char c = name[i];

        if (c >= 'A' && c <= 'Z') {
            c = (char)(c - 'A' + 'a');
        }
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            slug[n++] = c;
        } else if (n > 0 && slug[n - 1] != '_') {
            slug[n++] = '_';
        }
    }
    while (n > 0 && slug[n - 1] == '_') {
        n--;
    }
    slug[n] = 0;
    if (n > 0) {
        snprintf(path, size, "/media/fat/pinedra/settings/%s.cfg", slug);
    }
}

static void fixed_field(int hi, int lo, unsigned value) {
    int b;

    if (lo < 0 || hi < lo || hi > 127) {
        return;
    }
    for (b = lo; b <= hi; b++) {
        fixed_mask[b >> 5] |= 1u << (b & 31);
        if ((value >> (b - lo)) & 1) {
            fixed_value[b >> 5] |= 1u << (b & 31);
        } else {
            fixed_value[b >> 5] &= ~(1u << (b & 31));
        }
    }
}

static int percent_index(const int* list, int percent) {
    int i;

    for (i = 0; i < 8; i++) {
        if (list[i] == percent) {
            return i;
        }
    }
    return -1;
}

static void fixed_parse(void) {
    static const int stick_list[8] = { 100, 125, 150, 200, 300, 25, 50, 75 };
    static const int rumble_list[8] = { 100, 125, 150, 200, 0, 25, 50, 75 };
    const char* env = getenv("MISTER_HYBRID_PND_FIXED");
    const char* sticks = getenv("MISTER_HYBRID_PND_STICKS");
    int stick_hi[2] = { -1, -1 }, stick_lo[2] = { -1, -1 }, stick_pct[2] = { -1, -1 }, rumble = -1;
    char name[80] = "", slug[80], path[160], line[128];
    size_t n = 0, i;
    FILE* f;

    while (env != NULL && *env != 0) {
        int hi, lo;
        unsigned value;

        if (sscanf(env, "%d:%d=%u", &hi, &lo, &value) == 3) {
            fixed_field(hi, lo, value);
        }
        env = strchr(env, ',');
        if (env != NULL) {
            env++;
        }
    }
    if (sticks != NULL) {
        sscanf(sticks, "%d:%d,%d:%d", &stick_hi[0], &stick_lo[0], &stick_hi[1], &stick_lo[1]);
        for (i = 0; i < 2; i++) {
            if (stick_lo[i] >= 0 && stick_hi[i] - stick_lo[i] == 2 && stick_hi[i] <= 127) {
                stick_field_hi[i] = stick_hi[i];
                stick_field_lo[i] = stick_lo[i];
            }
        }
    }
    f = fopen("/tmp/CORENAME", "r");
    if (f != NULL) {
        if (fgets(name, sizeof(name), f) == NULL) {
            name[0] = 0;
        }
        fclose(f);
    }
    name[strcspn(name, "\r\n")] = 0;
    i = strlen(name);
    if (i > 10 && strcmp(name + i - 10, " (Pinedra)") == 0) {
        name[i - 10] = 0;
    }
    for (i = 0; name[i] != 0 && n < sizeof(slug) - 1; i++) {
        char c = name[i];

        if (c >= 'A' && c <= 'Z') {
            c = (char)(c - 'A' + 'a');
        }
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            slug[n++] = c;
        } else if (n > 0 && slug[n - 1] != '_') {
            slug[n++] = '_';
        }
    }
    while (n > 0 && slug[n - 1] == '_') {
        n--;
    }
    slug[n] = 0;
    if (n > 0) {
        snprintf(path, sizeof(path), "/media/fat/pinedra/settings/%s.cfg", slug);
        f = fopen(path, "r");
        if (f != NULL) {
            while (fgets(line, sizeof(line), f) != NULL) {
                int v;

                if (sscanf(line, "rumble=%d", &v) == 1) rumble = v;
                else if (sscanf(line, "lstick=%d", &v) == 1) stick_pct[0] = v;
                else if (sscanf(line, "rstick=%d", &v) == 1) stick_pct[1] = v;
            }
            fclose(f);
        }
    }
    if (rumble >= 0 && percent_index(rumble_list, rumble) >= 0) {
        fixed_field(109, 107, (unsigned)percent_index(rumble_list, rumble));
    }
    for (i = 0; i < 2; i++) {
        if (stick_hi[i] >= 0 && percent_index(stick_list, stick_pct[i]) >= 0) {
            fixed_field(stick_hi[i], stick_lo[i], (unsigned)percent_index(stick_list, stick_pct[i]));
        }
    }
    if (fixed_mask[0] | fixed_mask[1] | fixed_mask[2] | fixed_mask[3]) {
        printf("mister pinedra: option fields held (settings %s): mask %08x %08x %08x %08x\n", slug, fixed_mask[0],
               fixed_mask[1], fixed_mask[2], fixed_mask[3]);
    }
}

// The hybrid OSD status [127:0] from Pinedra's option and pulse words
static void virtual_status(uint64_t options, uint64_t pulses, uint32_t v[4]) {
    int i;

    v[0] = v[1] = v[2] = v[3] = 0;
    for (i = 0; i < bitmap_n; i++) {
        const bitmap_entry* e = &bitmap[i];
        uint64_t w = e->pulse ? pulses : options;

        if (e->h != 0 && ((w >> e->p) & 1)) {
            v[e->h >> 5] |= 1u << (e->h & 31);
        }
    }
    // the OSD's stick sensitivity lines into the game's fields
    for (i = 0; i < 2; i++) {
        if (stick_field_lo[i] >= 0) {
            unsigned value = (unsigned)(options >> (i ? PND_STICK_R_BIT : PND_STICK_L_BIT)) & 7;
            int b;

            for (b = 0; b < 3; b++) {
                int h = stick_field_lo[i] + b;

                if ((value >> b) & 1) {
                    v[h >> 5] |= 1u << (h & 31);
                } else {
                    v[h >> 5] &= ~(1u << (h & 31));
                }
            }
        }
    }
    for (i = 0; i < 4; i++) {
        v[i] = (v[i] & ~fixed_mask[i]) | fixed_value[i];
    }
}

static void info_parse(const char* s) {
    int n = 24;

    while (s != NULL && n < INFO_TEXTS) {
        const char* end = strchr(s, '|');
        size_t len = end ? (size_t)(end - s) : strlen(s);
        char* t = malloc(len + 1);
        size_t i, k = 0;

        if (t == NULL) {
            return;
        }
        // "\n" written as two characters in a shell variable
        for (i = 0; i < len; i++) {
            if (s[i] == '\\' && i + 1 < len && s[i + 1] == 'n') {
                t[k++] = '\n';
                i++;
            } else {
                t[k++] = s[i];
            }
        }
        t[k] = 0;
        info_text[n++] = t;
        s = end ? end + 1 : NULL;
    }
}

// ---- input: Pinedra's ring into the hybrid core's input words ----

// A pad button stays in the game's word from its press until it is let go AND the game has seen it: two reads
// of the input (MH_ReadInput) and 40 ms, or one second without them. The ring's events are applied by this
// thread, which shares its CPU with Main_MiSTer: after a wait it applied a press and its release in one pass,
// and a game that reads the pad once a frame (UT's menus at 1 to 2 frames a second, Ion Fury at 10) saw no
// press at all from a tap shorter than its frame (the confirm button "did nothing", 2026-12-15).
// MISTER_HYBRID_PND_TAPHOLD=0: off, the words follow the ring's events as before.
static int pad_latch = 1;
static uint32_t pad_want[2], pad_shown[2], pad_new[2];
static int64_t pad_since[2][32];
static uint32_t pad_reads_at[2][32];
static volatile uint32_t pad_reads;

// the game read its input (MH_ReadInput)
void mh_pnd_input_read(void) {
    pad_reads++;
}

static void pad_set(int pad, uint32_t word) {
    if (!pad_latch) {
        status[4 + pad] = word;
        return;
    }
    pad_new[pad] |= word & ~pad_want[pad];
    pad_want[pad] = word;
}

static void pad_apply(void) {
    int64_t t;
    uint32_t reads;
    int pad, b;

    if (!pad_latch || (!(pad_new[0] | pad_new[1]) && pad_shown[0] == pad_want[0] && pad_shown[1] == pad_want[1])) {
        return;
    }
    t = now_ns();
    reads = pad_reads;
    for (pad = 0; pad < 2; pad++) {
        uint32_t rise = (pad_want[pad] | pad_new[pad]) & ~pad_shown[pad];
        uint32_t fall = pad_shown[pad] & ~pad_want[pad];

        pad_new[pad] = 0;
        for (b = 0; b < 32 && (rise | fall) >> b; b++) {
            if (rise >> b & 1) {
                pad_shown[pad] |= 1u << b;
                pad_since[pad][b] = t;
                pad_reads_at[pad][b] = reads;
            } else if (fall >> b & 1) {
                int64_t held = t - pad_since[pad][b];

                if ((held >= 40000000 && (uint32_t)(reads - pad_reads_at[pad][b]) >= 2) || held >= 1000000000) {
                    pad_shown[pad] &= ~(1u << b);
                }
            }
        }
        status[4 + pad] = pad_shown[pad];
    }
}

static void key_set(int index, int down) {
    volatile uint32_t* w = &status[16 + ((index & 0x1ff) >> 5)];

    if (down) {
        *w |= 1u << (index & 31);
    } else {
        *w &= ~(1u << (index & 31));
    }
}

static void input_poll(void) {
    uint32_t n = rd32(PND_IN_COUNT);

    if (in_pos == UINT32_MAX) {
        in_pos = n;
    } else if ((int32_t)(n - in_pos) < 0) {
        // the count went back: the ring started again (the core reset after the bridge attached). Without
        // this, n - in_pos wrapped, in_pos went to n - 256 (wrapping too below 256) and no entry's sequence
        // number matched again until 256 new events: a game saw no pad at all (Ion Fury on Pinedra, 2026-12-12)
        in_pos = n;
    } else if (n - in_pos > 256) {
        in_lost += n - in_pos - 256;
        in_pos = n - 256;
    }
    for (; in_pos != n; in_pos++) {
        uint32_t off = PND_RING + 8u * (in_pos % 256);
        uint32_t payload = rd32(off), hi = rd32(off + 4);
        unsigned type = (hi >> 12) & 0xF;

        if ((hi >> 16) != (in_pos & 0xFFFF)) {
            break; // not in memory yet
        }
        in_events++;
        switch (type) {
        case 1: // key: [9] pressed, [8] E0, [7:0] PS/2 set 2
            key_set((int)(payload & 0x1ff), (payload >> 9) & 1);
            break;
        case 2: { // mouse: PS/2 status, dx, dy (up positive), wheel
            uint32_t st = payload & 0xff;
            int dx = (int)((payload >> 8) & 0xff) - ((st & 0x10) ? 256 : 0);
            int dy = (int)((payload >> 16) & 0xff) - ((st & 0x20) ? 256 : 0);

            mouse_x += dx;
            mouse_y += dy;
            mouse_wheel = (int16_t)(mouse_wheel + (int8_t)(payload >> 24));
            status[10] = (uint32_t)mouse_x;
            status[11] = (uint32_t)mouse_y;
            status[12] = (st & 7) | ((uint32_t)(uint16_t)mouse_wheel << 16);
            break;
        }
        case 3: // pad 0's buttons: the same word as the hybrid core's joystick_0
            pad_set(0, game_order(payload));
            break;
        case 4: // pad 0's sticks: lx, ly, rx, ry, as the hybrid core's word 3 low half
            status[6] = payload;
            break;
        case 5: // pad 1's buttons (core 1.6.0)
            pad1_buttons = game_order(payload);
            pad_set(1, pad1_buttons | (any_pad ? any_buttons[0] | any_buttons[1] | any_buttons[2] | any_buttons[3] : 0));
            break;
        case 6: { // one stick of pad 1: [16] the right one
            uint32_t xy = payload & 0xffff;

            status[7] = (payload >> 16) & 1 ? (status[7] & 0xffff) | xy << 16 : (status[7] & 0xffff0000u) | xy;
            break;
        }
        default: // players 3 to 6: the hybrid core has two
            // MISTER_HYBRID_PND_ANYPAD=1 (a game played alone): their buttons OR'd into pad 1's word, their sticks
            // as pad 1's, so a pad Main_MiSTer made player 3 or later (another pad, a virtual controller came first)
            // still plays (Ion Fury on Pinedra, 2026-12-12)
            if (any_pad && type >= 7 && type <= 14) {
                unsigned p = (type - 7) / 2; // players 3..6 as 0..3
                if (type & 1) {
                    any_buttons[p] = game_order(payload);
                    pad_set(1, pad1_buttons | any_buttons[0] | any_buttons[1] | any_buttons[2] | any_buttons[3]);
                } else {
                    uint32_t xy = payload & 0xffff;
                    status[7] = (payload >> 16) & 1 ? (status[7] & 0xffff) | xy << 16 : (status[7] & 0xffff0000u) | xy;
                }
            }
            break;
        }
        if (log_on) {
            printf("mister pinedra: input type %u, %08x\n", type, payload);
        }
    }
    pad_apply();
}

// ---- sound ----

// The FM ring's entries due at `frame` (register writes; MIDI bytes for an
// MT32-pi have nowhere to go here)
static void fm_ring_frame(uint32_t frame) {
    while (fm_fetch != fm_count) {
        volatile uint32_t* e = (volatile uint32_t*)(shm + 0x20000 + (fm_fetch % MH_FM_RING_WRITES) * 8);

        if ((int32_t)(frame - e[0]) < 0) {
            break;
        }
        if (((e[1] >> 24) & 3) == 0 && fm_on) {
            OPL3_WriteReg(&fm_chip, (e[1] >> 8) & 0xff, e[1] & 0xff);
        }
        fm_fetch++;
    }
}

static void midi_frame(uint32_t frame, int* l, int* r) {
    int64_t sums[4];
    int16_t out[2];
    uint64_t cmd[MH_MIDI_CMD_WORDS];
    int i;

    while (midi_fetch != midi_count && ms_queued(midi_ms) < MIDI_QUEUE) {
        const volatile uint32_t* e = (const volatile uint32_t*)(shm + 0x30000 + (midi_fetch % MH_MIDI_RING_CMDS) * 128);

        for (i = 0; i < MH_MIDI_CMD_WORDS; i++) {
            cmd[i] = e[2 * i] | (uint64_t)e[2 * i + 1] << 32;
        }
        ms_push(midi_ms, cmd);
        midi_fetch++;
    }
    ms_frame(midi_ms, frame, sums);
    ms_effects(midi_ms, sums);
    ms_output(sums, (int)midi_volume, out);
    *l += out[0];
    *r += out[1];
}

static int clamp16(int v) {
    return v > 32767 ? 32767 : v < -32768 ? -32768 : v;
}

// One 44.1 kHz frame of the core's mix (audio_lock held)
static void next44(int32_t* lr) {
    uint32_t v = ((volatile uint32_t*)(shm + 0x10000))[audio_fetch % MH_AUDIO_RING_FRAMES];
    int l = (int16_t)(v & 0xffff), r = (int16_t)(v >> 16);

    if (fm_on || midi_on) {
        fm_ring_frame(audio_fetch);
        if (fm_on) {
            int16_t o[2];
            int fm;

            OPL3_GenerateResampled(&fm_chip, o);
            fm = clamp16(o[0] * (int)fm_volume / 32);
            l += fm;
            r += fm;
        }
        if (midi_on && midi_ms != NULL) {
            midi_frame(audio_fetch, &l, &r);
        }
    }
    audio_fetch++;
    *(volatile uint32_t*)(shm + 0xC0) = audio_fetch;
    // Stereo Mix (OSD bits 6:5): None, 25 %, 50 %, 100 % of the way to mono
    if (stereo_mix) {
        int d = (l - r) * stereo_mix / 8; // 1/8, 2/8, 4/8 of the difference
        l -= d;
        r += d;
    }
    lr[0] = clamp16(l);
    lr[1] = clamp16(r);
}

// `frames` frames at 48 kHz (audio_lock held): linear interpolation between
// the 44.1 kHz frames, the rates exact in the long run
static void render48(int16_t* out, int frames) {
    int i;

    for (i = 0; i < frames; i++) {
        out[2 * i] = (int16_t)(rs_prev[0] + (int32_t)((int64_t)(rs_cur[0] - rs_prev[0]) * rs_acc / OUT_RATE));
        out[2 * i + 1] = (int16_t)(rs_prev[1] + (int32_t)((int64_t)(rs_cur[1] - rs_prev[1]) * rs_acc / OUT_RATE));
        rs_acc += IN_RATE;
        while (rs_acc >= OUT_RATE) {
            rs_acc -= OUT_RATE;
            rs_prev[0] = rs_cur[0];
            rs_prev[1] = rs_cur[1];
            next44(rs_cur);
        }
    }
}

int MH_PndAudioPull(int16_t* out, int frames) {
    int made = 0;

    pull_mode = 1;
    if (!attached || out == NULL || frames <= 0) {
        return 0;
    }
    pthread_mutex_lock(&audio_lock);
    if (audio_on && !gone) {
        render48(out, frames);
        made = frames;
    }
    pthread_mutex_unlock(&audio_lock);
    return made;
}

void MH_PndStereoMix(int16_t* frames, int count) {
    int k = attached && !gone ? stereo_mix : 0, i;

    for (i = 0; k != 0 && frames != NULL && i < count; i++) {
        int d = (frames[2 * i] - frames[2 * i + 1]) * k / 8;

        frames[2 * i] = (int16_t)(frames[2 * i] - d);
        frames[2 * i + 1] = (int16_t)(frames[2 * i + 1] + d);
    }
}

// Bytes /dev/MrAudio still has to play, or -1 (the runtime's SDL "mraudio"
// reads them the same way)
static int mraudio_queued(void) {
    char msg[96];
    const char* p;
    ssize_t n;
    int fd = open(MRAUDIO, O_RDONLY | O_CLOEXEC);

    if (fd < 0) {
        return -1;
    }
    n = read(fd, msg, sizeof(msg) - 1);
    close(fd);
    if (n <= 0) {
        return -1;
    }
    msg[n] = 0;
    p = strstr(msg, "len:");
    return p ? atoi(p + 4) : -1;
}

static void* writer_main(void* arg) {
    int16_t buf[PERIOD * 2];
    const int bytes = (int)sizeof(buf);
    int target = QUEUE * bytes;
    const char* ms = getenv("PND_AUDIO_MS");
    int fd = open(MRAUDIO, O_WRONLY | O_CLOEXEC);

    (void)arg;
    // Named as SDL's audio thread, which the Pinedra driver places on the
    // core with room for it (driver/src/thread.c)
    pthread_setname_np(pthread_self(), "SDLAudioMH");
    if (fd < 0) {
        fprintf(stderr, "mister pinedra: cannot open %s (%s): no sound\n", MRAUDIO, strerror(errno));
        return NULL;
    }
    if (ms != NULL && atoi(ms) > 0) {
        int k = (atoi(ms) * (OUT_RATE / 1000) + PERIOD / 2) / PERIOD;
        target = (k < 2 ? 2 : k > 24 ? 24 : k) * bytes;
    }
    // a period of silence first: a core that has played nothing since it was
    // loaded skips to the first write it sees
    memset(buf, 0, sizeof(buf));
    if (write(fd, buf, sizeof(buf)) < 0) {
        fprintf(stderr, "mister pinedra: %s: %s\n", MRAUDIO, strerror(errno));
    }
    printf("mister pinedra: sound to %s, 48 kHz, %d frames whenever fewer than %d are queued\n", MRAUDIO, PERIOD,
        target / 4);
    fflush(stdout);
    while (!writer_stop && !pull_mode) {
        int q, last = -1;

        if (gone || driver_core_gone()) {
            sleep_us(PERIOD * 1000000 / OUT_RATE);
            continue;
        }
        for (;;) {
            q = mraudio_queued();
            // a queue that does not shrink is not being played: write anyway
            if (q <= target || (last >= 0 && q >= last) || writer_stop) {
                break;
            }
            last = q;
            sleep_us((long)(q - target) * 1000 / (OUT_RATE * 4 / 1000) + 1000);
        }
        if (q == 0) {
            queue_empty++;
        }
        pthread_mutex_lock(&audio_lock);
        if (audio_on) {
            render48(buf, PERIOD);
        } else {
            memset(buf, 0, sizeof(buf));
        }
        pthread_mutex_unlock(&audio_lock);
        {
            const uint8_t* p = (const uint8_t*)buf;
            size_t left = sizeof(buf);

            while (left > 0) {
                ssize_t n = write(fd, p, left);

                if (n < 0 && errno == EINTR) {
                    continue;
                }
                if (n <= 0) {
                    break;
                }
                p += n;
                left -= (size_t)n;
            }
        }
        periods_written++;
    }
    close(fd);
    return NULL;
}

static void writer_start(void) {
    if (writer_on || pull_mode || audio_mode != 0) {
        return;
    }
    writer_stop = 0;
    writer_on = pthread_create(&writer_thread, NULL, writer_main, NULL) == 0;
}

static void writer_end(void) {
    if (writer_on) {
        writer_stop = 1;
        pthread_join(writer_thread, NULL);
        writer_on = 0;
    }
}

// ---- the core's work at a field (hybrid_host.sv's vblank) ----

static void hide_write(unsigned mask) {
    volatile uint32_t* w = (volatile uint32_t*)(pnd + PND_HIDE);

    // the tag last (and cleared first), so that no mask half written is taken
    w[1] = 0;
    __sync_synchronize();
    w[0] = mask & 0xffff;
    __sync_synchronize();
    w[1] = PND_HIDE_TAG;
    __sync_synchronize();
    hide_written = mask;
}

// The display settings Pinedra Collection keeps for every game (settings/all.cfg: analog, crt_lines, crt_50hz,
// vsync_analog, hdmi_fill = Full screen), held in the core as its daemon holds them for its own games: the option
// word's bits 2:1, 4:3, 5, 6 and 7, the mask of the held bits above them, then the tag "HOLD".
// MISTER_HYBRID_PND_FILL=0|1 goes over hdmi_fill.
#define PND_HOLD 0x68
#define PND_HOLD_TAG 0x444C4F48
static void hold_write(void) {
    volatile uint32_t* w = (volatile uint32_t*)(pnd + PND_HOLD);
    unsigned an = 0, ln = 0, hz = 0, va = 0, fl = 0;
    const char* env = getenv("MISTER_HYBRID_PND_FILL");
    char line[128];
    FILE* f = fopen("/media/fat/pinedra/settings/all.cfg", "r");

    if (f != NULL) {
        while (fgets(line, sizeof(line), f) != NULL) {
            int v;

            if (sscanf(line, "analog=%d", &v) == 1 && v >= 0 && v <= 2) an = (unsigned)v;
            else if (sscanf(line, "crt_lines=%d", &v) == 1 && v >= 0 && v <= 2) ln = (unsigned)v;
            else if (sscanf(line, "crt_50hz=%d", &v) == 1 && v >= 0 && v <= 1) hz = (unsigned)v;
            else if (sscanf(line, "vsync_analog=%d", &v) == 1 && v >= 0 && v <= 1) va = (unsigned)v;
            else if (sscanf(line, "hdmi_fill=%d", &v) == 1 && v >= 0 && v <= 1) fl = (unsigned)v;
        }
        fclose(f);
    }
    if (env != NULL && env[0] != 0) {
        fl = atoi(env) != 0;
    }
    // the entry's own analog video, as Pinedra Collection has it for its games (pinedrad.sh game_scan()): its
    // settings file's analog_scan=15|31 (15 or 31 kHz over all.cfg's) and crt_240p=1 (progressive at 15 kHz)
    {
        char path[160];

        entry_settings_path(path, sizeof(path));
        f = path[0] != 0 ? fopen(path, "r") : NULL;
        if (f != NULL) {
            while (fgets(line, sizeof(line), f) != NULL) {
                int v;

                if (sscanf(line, "analog_scan=%d", &v) == 1 && (v == 15 || v == 31)) an = v == 15 ? 2 : 1;
                else if (sscanf(line, "crt_240p=%d", &v) == 1 && v == 1) ln = 2;
            }
            fclose(f);
        }
    }
    w[1] = 0;
    __sync_synchronize();
    w[0] = 0xFEu << 16 | fl << 7 | va << 6 | hz << 5 | ln << 3 | an << 1;
    __sync_synchronize();
    w[1] = PND_HOLD_TAG;
    __sync_synchronize();
    printf("mister pinedra: display settings held as Pinedra Collection's (full screen %u, analog %u)\n", fl, an);
}

static void tick(void) {
    uint32_t c0 = ctrl[0], c1 = ctrl[1], c3 = ctrl[3], c4 = ctrl[4], c5 = ctrl[5];
    uint64_t options = rd64(PND_OPTIONS), pulses = rd64(PND_PULSES) ^ test_pulses();
    uint32_t v[4];
    int audio_en, fm_en, midi_en;

    ctrl_valid = c0 == CTRL_MAGIC;
    // the game's reset: the Reset line's pulse (hybrid bit 0) counted, and
    // the control block forgotten, as hybrid_host does
    if (reset_p >= 0 && (((uint32_t)(pulses >> reset_p) ^ pulses_seen) & 1)) {
        resets++;
        ctrl[0] = 0;
        ctrl_valid = 0;
        printf("mister pinedra: field %u: the OSD's Reset (%d)\n", field, resets);
        fflush(stdout);
    }
    pulses_seen = reset_p >= 0 ? (uint32_t)(pulses >> reset_p) & 1 : 0;
    if (log_on && (options != options_now || pulses != pulses_now)) {
        printf("mister pinedra: options %016llx, pulses %016llx\n", (unsigned long long)options,
            (unsigned long long)pulses);
        {   // and the status the game reads from them (its own bit numbers)
            uint32_t v[4];

            virtual_status(options, pulses, v);
            printf("mister pinedra: game status %08x %08x %08x %08x\n", v[3], v[2], v[1], v[0]);
        }
    }
    options_now = options;
    pulses_now = pulses;

    // the overlay (the game's logo): its handover, given up the picture
    // going out, then the game (as tools/fakecore.c, hybrid_host.sv's timing)
    {
        int want = ctrl_valid && ((c1 >> 26) & 1);
        int out = want && ((c5 >> 26) & 1);

        if (want && !ovl_on && !game_on) {
            ovl_on = 1;
            ovl_t = 0;
            ovl_gone = 0;
        } else if (ovl_on && want) {
            if (out && ovl_t > 61) {
                ovl_t = (ovl_t > 92 ? 92 : ovl_t) - 1;
            } else if (!(out && ovl_t == 61) && ovl_t < 127) {
                ovl_t++;
            }
            ovl_gone = out && ovl_t == 61;
        } else if (ovl_on && !want) {
            ovl_on = 0;
            ovl_fade = ctrl_valid ? 43 : 0;
        }
        if (!ctrl_valid) {
            game_on = 0;
            ovl_fade = 0;
        } else if (!want && !game_on) {
            if (ovl_fade > 0) {
                ovl_fade--;
            } else {
                game_on = 1;
            }
        }
    }
    // a message (0x1800): logged when it changes; the GL helper draws it
    {
        static uint32_t shown_seq = 0xFFFFFFFF;
        volatile uint32_t* m = (volatile uint32_t*)(shm + 0x1800);
        uint32_t seq = m[0] == MSG_MAGIC ? m[1] : 0xFFFFFFFF;

        msg_shown = seq != 0xFFFFFFFF;
        if (seq != shown_seq && msg_shown) {
            int l;

            printf("mister pinedra: %s:\n", (seq >> 17) & 1 ? "list" : "message");
            for (l = 0; l < 4; l++) {
                printf("  |%.71s\n", (const char*)(shm + 0x1808 + l * 80));
            }
            fflush(stdout);
        }
        shown_seq = seq;
    }
    // MH_OSDInfo(): a new request shows its text (a toast of the GL helper's).
    // Here and below, unlike hybrid_host, without the control block's magic:
    // a GL game never presents a frame through the library (MH_Present()),
    // which is what sets it; the words are written while the library is open
    if (((c5 >> 16) & 0xff) != toast_seq) {
        toast_seq = (c5 >> 16) & 0xff;
        if (((c5 >> 8) & 0xff) != 0) {
            pthread_mutex_lock(&screen_lock);
            toast_n = (c5 >> 8) & 0xff;
            clock_gettime(CLOCK_MONOTONIC, &toast_time);
            pthread_mutex_unlock(&screen_lock);
            printf("mister pinedra: info %u: %s\n", toast_n,
                info_text[toast_n] ? info_text[toast_n] : toast_n < 19 && info_framework[toast_n] ? info_framework[toast_n] : "");
            fflush(stdout);
        }
    }
    // the menu mask (w0[63:60]) into Pinedra's hidden lines, H0..H3 = 0..3
    {
        unsigned want = hide_force >= 0 ? (unsigned)hide_force & 15 : (c1 >> 28) & 15;

        if (want != hide_written) {
            hide_write(want);
        }
    }
    virtual_status(options, pulses, v);

    // sound: what is enabled, as hybrid_host takes it at the vblank
    audio_en = (c1 >> 24) & 1;
    fm_en = audio_en && ((c1 >> 25) & 1);
    midi_en = audio_en && ((c5 >> 7) & 1);
    pthread_mutex_lock(&audio_lock);
    if (fm_en && !fm_on) {
        OPL3_Reset(&fm_chip, IN_RATE);
    }
    if (!fm_en && !midi_en) {
        fm_fetch = 0;
    }
    if (!midi_en && midi_on && midi_ms != NULL) {
        ms_reset(midi_ms);
    }
    if (!midi_en) {
        midi_fetch = 0;
    }
    if (!audio_en) {
        audio_fetch = 0;
        rs_acc = 0;
        rs_prev[0] = rs_prev[1] = rs_cur[0] = rs_cur[1] = 0;
    }
    audio_on = audio_en;
    fm_on = fm_en;
    midi_on = midi_en;
    fm_volume = (c1 >> 17) & 127;
    midi_volume = c5 & 127;
    fm_count = c3;
    midi_count = c4;
    stereo_mix = (int)((v[0] >> 5) & 3) == 3 ? 4 : (int)((v[0] >> 5) & 3);
    status[15] = fm_fetch;
    {
        uint32_t bits[4] = { 0, 0, 0, 0 };
        int n = midi_ms != NULL ? ms_playing(midi_ms, bits) : 0;

        status[36] = midi_fetch;
        status[37] = (uint32_t)n << 16;
        status[38] = bits[0];
        status[39] = bits[1];
        status[40] = bits[2];
        status[41] = bits[3];
        status[42] = audio_fetch;
    }
    pthread_mutex_unlock(&audio_lock);
    if (audio_en) {
        writer_start();
    } else if (writer_on) {
        writer_end();
    }

    if (ctrl_valid) {
        fb_index = (c1 & 0xff) > 2 ? 0 : (int)(c1 & 3);
        fb_format = (c1 >> 8) & 1;
        fb_mode = (c1 >> 12) & 15;
        if (fb_mode > 7 || fb_mode == 5 || fb_mode == 6) {
            fb_mode = 0;
        }
    } else {
        fb_mode = 4; // the core's own picture, 640x480
    }
    field++;
    status[8] = v[0];
    status[9] = v[1];
    status[34] = v[2];
    status[35] = v[3];
    // word 1: mode, valid, shown (17), 31 kHz (18: HDMI), the game has the
    // screen, a message, the synthesizer, the overlay, the resets. No OSD-open
    // flag (Pinedra does not pass it: docs/PINEDRA.md), no MT32-pi, no flicker
    // filter (Pinedra's Video page has its own)
    status[2] = (uint32_t)fb_index | (uint32_t)fb_format << 8 | (uint32_t)ctrl_valid << 10 | (uint32_t)fb_mode << 12
        | 1u << 17 | 1u << 18 | (uint32_t)game_on << 19 | (uint32_t)(msg_shown && !game_on) << 20
        | (uint32_t)(midi_ms != NULL) << 28 | (uint32_t)ovl_on << 29 | (uint32_t)ovl_gone << 30
        | (uint32_t)(resets & 15) << 4;
    status[3] = HOST_VERSION;
    status[13] = 0;
    status[0] = STATUS_MAGIC;
    __sync_synchronize();
    status[1] = field;
}

// ---- diagnostics: Pinedra's counters, the last minute, for the report ----

static void diag_second(uint32_t fields, uint32_t refreshes) {
    static uint32_t last_frames, last_drv, last_wait, last_under, last_waited;
    static int primed;
    typedef struct { uint32_t frame; } counters;
    static const counters* (*stats)(void);
    static int looked;
    uint64_t busy = rd64(PND_BUSY);
    uint32_t frames = rd32(PND_FRAMES), drv = 0;
    uint32_t wait = (uint32_t)busy, under = (uint32_t)(busy >> 32) & 0xffff, waited = (uint32_t)(busy >> 48);
    diag_slot* s;
    char text[8192];
    char version[32];
    int level, len = 0, i;

    if (!looked) {
        looked = 1;
        stats = (const counters* (*)(void))dlsym(RTLD_DEFAULT, "pnd_gl_get_stats");
    }
    // before the program has made its GL context the driver hands back a pointer into no context (0xb8 seen,
    // Ion Fury on Pinedra 2026-12-12, which loads for seconds before its window): no count then
    if (stats != NULL) {
        const counters* c = stats();
        if ((uintptr_t)c >= 0x10000) {
            drv = c->frame;
        }
    }
    if (primed) {
        s = &diag_slots[diag_head];
        diag_head = (diag_head + 1) % DIAG_SLOTS;
        if (diag_n < DIAG_SLOTS) {
            diag_n++;
        }
        s->fields = fields;
        s->refreshes = refreshes;
        s->frames_core = frames - last_frames;
        s->frames_drv = drv - last_drv;
        s->ddr_wait = wait - last_wait;
        s->underruns = (under - last_under) & 0xffff;
        s->waited = (waited - last_waited) & 0xffff;
    }
    primed = 1;
    last_frames = frames;
    last_drv = drv;
    last_wait = wait;
    last_under = under;
    last_waited = waited;

    level = MH_PndCoreVersion(version, sizeof(version));
    len += snprintf(text + len, sizeof(text) - len,
        "Pinedra core %s, identity level %d (docs/PINEDRA.md)\n"
        "Field %u; option word %016llx, pulse word %016llx\n"
        "Input events %u, lost %u; the menu mask written %x\n"
        "Sound: %s; periods written %u, the queue found empty %u times\n"
        "Bit map: %s\n\n"
        "Last %d seconds, oldest first: fields, Pinedra refreshes, frames rendered by the core, frames swapped by the "
        "driver, DDR wait (ms of the core's clock), scanout underruns, frames that waited for the screen\n",
        version[0] ? version : "(before 1.1.0)", level, field, (unsigned long long)options_now,
        (unsigned long long)pulses_now, in_events, in_lost, hide_written,
        audio_mode == 2 ? "off (MISTER_HYBRID_PND_AUDIO=off)" : pull_mode ? "pulled by the game (MH_PndAudioPull)"
        : writer_on ? "written to " MRAUDIO : "not playing",
        periods_written, queue_empty, getenv("MISTER_HYBRID_BITMAP") ? getenv("MISTER_HYBRID_BITMAP") : MH_PND_DEFAULT_BITMAP,
        diag_n);
    for (i = 0; i < diag_n && len < (int)sizeof(text) - 96; i++) {
        const diag_slot* d = &diag_slots[(diag_head - diag_n + i + DIAG_SLOTS) % DIAG_SLOTS];

        len += snprintf(text + len, sizeof(text) - len, "%3u %3u %3u %3u %6.1f %3u %3u\n", d->fields, d->refreshes,
            d->frames_core, d->frames_drv, d->ddr_wait / 100000.0, d->underruns, d->waited);
    }
    MH_DiagAdd("pinedra.txt", text);
}

// ---- the bridge thread ----

// The bridge's thread wakes every millisecond. It starts in mh_pnd_attach(), before MH_Open() gives the game's
// thread CPU0 to itself and sends helper threads to CPU1, so it kept both CPUs and woke on CPU0 whenever CPU1 was
// busy (the Pinedra driver's thread and the audio are there): about 7 % of CPU0 taken from the game's thread
// (Gunman Chronicles, rust1, 2026-12-22). Now on CPU1 when the process may use both.
// MISTER_HYBRID_PND_BRIDGE_CPU=any leaves it on both; MISTER_HYBRID_PND_BRIDGE_AB=S switches between CPU1 and both
// every S seconds of CLOCK_MONOTONIC (CPU1 in even periods) for an A/B in one run.
static cpu_set_t bridge_both;
static int bridge_pin_ok;   // the process may use CPU0 and CPU1
static int bridge_pinned = -1;

static void bridge_pin(int on) {
    cpu_set_t c;

    if (!bridge_pin_ok || on == bridge_pinned) {
        return;
    }
    CPU_ZERO(&c);
    CPU_SET(1, &c);
    pthread_setaffinity_np(pthread_self(), sizeof(c), on ? &c : &bridge_both);
    bridge_pinned = on;
}

static void* bridge_main(void* arg) {
    uint32_t last_count = rd32(PND_DISPLAY) & 0xffff;
    int64_t t = now_ns(), last_change = t, anchor = t, second = t;
    uint32_t anchor_field = field, fields_second = 0, refresh_second = 0;
    int polls = 0;
    const char* cpu_env = getenv("MISTER_HYBRID_PND_BRIDGE_CPU");
    const char* ab_env = getenv("MISTER_HYBRID_PND_BRIDGE_AB");
    int64_t ab_ns = ab_env != NULL ? (int64_t)(atof(ab_env) * 1e9) : 0;

    (void)arg;
    pthread_setname_np(pthread_self(), "mh_pinedra");
    bridge_pin_ok = pthread_getaffinity_np(pthread_self(), sizeof(bridge_both), &bridge_both) == 0
        && CPU_ISSET(0, &bridge_both) && CPU_ISSET(1, &bridge_both);
    if (ab_ns <= 0) {
        bridge_pin(cpu_env == NULL || strcmp(cpu_env, "any") != 0);
    }
    if (bridge_pin_ok) {
        printf("mister pinedra: the bridge's thread %s\n",
            ab_ns > 0 ? "switched between CPU1 and both CPUs (A/B)" : bridge_pinned == 1 ? "on CPU1" : "on both CPUs");
    }
    while (!gone) {
        uint32_t count;

        sleep_us(1000);
        t = now_ns();
        if (ab_ns > 0) {
            bridge_pin((t / ab_ns & 1) == 0);
        }
        if (++polls >= 100) {
            polls = 0;
            if (rd32(PND_ID) != PND_ID_MAGIC || driver_core_gone()) {
                // another core: its memory from now on, never touched again
                gone = 1;
                printf("mister pinedra: the Pinedra core is gone\n");
                fflush(stdout);
                break;
            }
        }
        input_poll();
        count = rd32(PND_DISPLAY) & 0xffff;
        if (count != last_count) {
            refresh_second += (count - last_count) & 0xffff;
            if (t - last_change > 100000000) {
                // it moves again after standing still: count from here
                anchor = t;
                anchor_field = field;
            }
            last_count = count;
            last_change = t;
            tick();
            fields_second++;
        } else if (t - last_change < 100000000 && (t - anchor) / FIELD_NS > (int64_t)(field - anchor_field)) {
            // slower than 59.64 Hz (a 50 Hz screen): a field in between
            tick();
            fields_second++;
        }
        if (t - second >= 1000000000) {
            second += 1000000000;
            diag_second(fields_second, refresh_second);
            fields_second = refresh_second = 0;
        }
    }
    return NULL;
}

// ---- attaching ----

static int map_control_block(void) {
    const char* file = getenv("MISTER_HYBRID_PND_MEM");
    int is_file = file != NULL && file[0] != 0;
    void* p;

    ctl_fd = open(is_file ? file : "/dev/mem", O_RDWR | O_SYNC | O_CLOEXEC);
    if (ctl_fd < 0) {
        return 0;
    }
    p = mmap(NULL, PND_CTRL_MAP, PROT_READ | PROT_WRITE, MAP_SHARED, ctl_fd, is_file ? 0 : PND_CTRL_PHYS);
    if (p == MAP_FAILED) {
        close(ctl_fd);
        ctl_fd = -1;
        return 0;
    }
    pnd = p;
    return 1;
}

// The file for the hybrid core's memory: memory of the process's own (a
// memfd), named through /proc so that mister_hybrid.c opens it as fakecore's
static int make_shm_file(void) {
#ifdef SYS_memfd_create
    shm_fd = (int)syscall(SYS_memfd_create, "mister_hybrid", 0);
    if (shm_fd >= 0) {
        snprintf(shm_path, sizeof(shm_path), "/proc/self/fd/%d", shm_fd);
    }
#endif
    if (shm_fd < 0) {
        // an older kernel: a file in /tmp (MiSTer's is in memory), gone once unlinked
        snprintf(shm_path, sizeof(shm_path), "/tmp/mister_hybrid_pnd.%d", (int)getpid());
        shm_fd = open(shm_path, O_RDWR | O_CREAT | O_EXCL, 0600);
        if (shm_fd < 0) {
            return 0;
        }
        unlink(shm_path);
        snprintf(shm_path, sizeof(shm_path), "/proc/self/fd/%d", shm_fd);
    }
    if (ftruncate(shm_fd, SHM_FILE_SIZE) != 0) {
        close(shm_fd);
        shm_fd = -1;
        return 0;
    }
    return 1;
}

const char* mh_pnd_attach(void) {
    const char* env;
    void* p;

    pthread_mutex_lock(&attach_lock);
    if (attached) {
        pthread_mutex_unlock(&attach_lock);
        return gone ? NULL : shm_path;
    }
    if (pnd == NULL && !map_control_block()) {
        fprintf(stderr, "mister pinedra: cannot map the Pinedra core's control block\n");
        pthread_mutex_unlock(&attach_lock);
        return NULL;
    }
    if (rd32(PND_ID) != PND_ID_MAGIC || !make_shm_file()) {
        fprintf(stderr, "mister pinedra: no Pinedra core, or no memory for the bridge\n");
        pthread_mutex_unlock(&attach_lock);
        return NULL;
    }
    p = mmap(NULL, SHM_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    if (p == MAP_FAILED) {
        fprintf(stderr, "mister pinedra: cannot map the bridge's memory\n");
        pthread_mutex_unlock(&attach_lock);
        return NULL;
    }
    shm = p;
    ctrl = (volatile uint32_t*)shm;
    status = (volatile uint32_t*)(shm + 0x40);
#if PND_SYNTH
    // the synthesizer's sample memory, which mister_hybrid.c fills when a
    // game plays MIDI (untouched pages of the file take no memory)
    p = mmap(NULL, MH_MIDI_MAX_SAMPLES * 2, PROT_READ, MAP_SHARED, shm_fd, SAMPLES_OFFSET);
    if (p != MAP_FAILED) {
        midi_samples = p;
        midi_ms = ms_new(midi_samples, MH_MIDI_MAX_SAMPLES);
    }
#endif
    log_on = getenv("MISTER_HYBRID_PND_LOG") != NULL && atoi(getenv("MISTER_HYBRID_PND_LOG")) != 0;
    pad_latch = getenv("MISTER_HYBRID_PND_TAPHOLD") == NULL || atoi(getenv("MISTER_HYBRID_PND_TAPHOLD")) != 0;
    env = getenv("MISTER_HYBRID_PND_TESTPULSE");
    test_pulse_n = 0;
    clock_gettime(CLOCK_MONOTONIC, &test_pulse_t0);
    while (env != NULL && *env != 0 && test_pulse_n < 16) {
        double at = 0;
        int bit = -1;

        if (sscanf(env, "%lf:%d", &at, &bit) == 2 && bit >= 0 && bit < 64) {
            test_pulse[test_pulse_n].at = at;
            test_pulse[test_pulse_n].bit = bit;
            test_pulse_n++;
        }
        env = strchr(env, ' ');
        if (env != NULL) {
            env++;
        }
    }
    env = getenv("MISTER_HYBRID_PND_HIDE");
    hide_force = env != NULL && env[0] != 0 ? atoi(env) : -1;
    any_pad = getenv("MISTER_HYBRID_PND_ANYPAD") != NULL && atoi(getenv("MISTER_HYBRID_PND_ANYPAD")) != 0;
    env = getenv("MISTER_HYBRID_BITMAP");
    bitmap_parse(env != NULL && env[0] != 0 ? env : MH_PND_DEFAULT_BITMAP);
    info_parse(getenv("MISTER_HYBRID_INFO"));
    fixed_parse();
    env = getenv("MISTER_HYBRID_PND_AUDIO");
    audio_mode = env == NULL ? 0 : strcmp(env, "pull") == 0 ? 1 : strcmp(env, "off") == 0 ? 2 : 0;
    pull_mode = audio_mode == 1;
    // the pulses as they are now are no presses: only their changes are
    pulses_now = rd64(PND_PULSES);
    pulses_seen = reset_p >= 0 ? (uint32_t)(pulses_now >> reset_p) & 1 : 0;
    // the hidden lines as the core has them after its reset (none) unless
    // the tag says another program set some
    hide_written = rd32(PND_HIDE + 4) == PND_HIDE_TAG ? rd32(PND_HIDE) & 15 : 0;
    // With mask bit 0 the OSD's Video page is hidden too, as for Pinedra Collection's own games, whose display
    // settings its daemon holds (pinedrad.sh osd()): Collection's Settings, Display then stand for this game as
    // well. Without this a cores.d game had no Aspect ratio line and stayed 4:3 on a 16:9 screen (Jess, 2026-12-14)
    if (hide_force >= 0 && (hide_force & 1)) {
        hold_write();
    }
    input_poll();
    tick();
    if (pthread_create(&bridge_thread, NULL, bridge_main, NULL) != 0) {
        fprintf(stderr, "mister pinedra: cannot start the bridge's thread\n");
        pthread_mutex_unlock(&attach_lock);
        return NULL;
    }
    attached = 1;
    {
        char version[32];
        int level = MH_PndCoreVersion(version, sizeof(version));

        const char* map = getenv("MISTER_HYBRID_BITMAP");

        printf("mister pinedra: Pinedra core %s (identity level %d), the hybrid framework through the bridge; "
            "OSD bit map %s\n",
            version[0] ? version : "before 1.1.0", level, map != NULL && map[0] != 0 ? map : MH_PND_DEFAULT_BITMAP);
        fflush(stdout);
    }
    pthread_mutex_unlock(&attach_lock);
    return shm_path;
}

int MH_PndActive(void) {
    return attached && !gone;
}

int MH_PndCoreVersion(char* buf, int size) {
    int level;

    if (buf != NULL && size > 0) {
        buf[0] = 0;
    }
    if (pnd == NULL || rd32(PND_ID) != PND_ID_MAGIC) {
        return 0;
    }
    level = (int)rd32(PND_ID + 4);
    if (level >= 15 && buf != NULL && size > 0) {
        uint64_t v = rd64(PND_VERSION);

        snprintf(buf, (size_t)size, "%u.%u.%u", (unsigned)(v >> 32) & 0xffff, (unsigned)(v >> 16) & 0xffff,
            (unsigned)v & 0xffff);
    }
    return level;
}

int MH_PndScreen(mh_pnd_screen* s) {
    volatile uint32_t* m;
    struct timespec now;
    int l;

    memset(s, 0, sizeof(*s));
    if (!attached || gone) {
        return 0;
    }
    m = (volatile uint32_t*)(shm + 0x1800);
    if (m[0] == MSG_MAGIC) {
        uint32_t w = m[1];

        s->message = 1;
        s->error = (w >> 16) & 1;
        s->list = (w >> 17) & 1;
        s->selected = (w >> 18) & 3;
        for (l = 0; l < 4; l++) {
            int c;

            for (c = 0; c < 71; c++) {
                char ch = (char)shm[0x1808 + l * 80 + c];

                s->lines[l][c] = ch >= 32 && ch <= 126 ? ch : ' ';
            }
            s->lines[l][71] = 0;
        }
    }
    s->game = game_on;
    s->fps_on = MH_OSD_FPS(((uint64_t)status[9] << 32) | status[8]);
    pthread_mutex_lock(&screen_lock);
    clock_gettime(CLOCK_MONOTONIC, &now);
    if (toast_n != 0 && (now.tv_sec - toast_time.tv_sec) * 1000 + (now.tv_nsec - toast_time.tv_nsec) / 1000000 < 2000) {
        const char* t = info_text[toast_n] ? info_text[toast_n] : toast_n < 19 ? info_framework[toast_n] : NULL;

        if (t != NULL) {
            snprintf(s->toast, sizeof(s->toast), "%s", t);
        } else {
            snprintf(s->toast, sizeof(s->toast), "Info %u", toast_n);
        }
    }
    pthread_mutex_unlock(&screen_lock);
    return 1;
}

#endif

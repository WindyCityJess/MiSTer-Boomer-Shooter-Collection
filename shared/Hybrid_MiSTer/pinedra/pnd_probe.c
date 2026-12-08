// SPDX-License-Identifier: GPL-2.0-or-later
// Part of Hybrid_MiSTer (hps/LICENSE).
//
// pnd_probe: the first device test of the library on the Pinedra GPU core
// (docs/PINEDRA.md, "Testing on the MiSTer"). Built with -DMISTER_PINEDRA
// against the runtime's SDL2 and libGL.so.1 (pinedra/build_probe.sh). It
// goes through the library as a game does: MH_Open() on the bridge, the
// input, the OSD's options and triggers, the field counter, a tone through
// MH_AudioWrite() and a note of the FM chip (the bridge's writer of
// /dev/MrAudio), rumble, a message, the info box and the GL helper over a
// GL picture (a purple clear and a turning triangle).
//
// Twice a second a line on stdout:
//   field F (+N/s) joy0 J joy1 J L(x,y) R(x,y) osd O high H trig T
//     L2 l R2 r L3 a R3 b keys K mouse X,Y,B pnd opt P pulse Q
// and each change of the OSD's word, each trigger, as it happens.
//
// Controls: the pad's first button (J1's first) held: the tone; the second:
// a note of the FM chip; the third: rumble. Start + Select held 2 seconds, or
// Escape: the end. The OSD's Reset line ends it with 44 (the library).
// usage: pnd_probe [seconds, 120 by default]

#include "mister_hybrid.h"
#include "mister_pinedra.h"

#include <SDL2/SDL.h>
#include <GL/gl.h>
#include <fcntl.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#define W 640
#define H 480

static volatile int tone_on, quit_audio;

// The tone: 440 Hz while asked, through the library's audio ring at 44.1 kHz
// (the bridge plays it at 48 kHz on /dev/MrAudio)
static void* audio_main(void* arg) {
    static uint32_t buf[1024];
    double phase = 0;
    int i;

    (void)arg;
    while (!quit_audio) {
        for (i = 0; i < 1024; i++) {
            int16_t v = tone_on ? (int16_t)(sin(phase) * 6000) : 0;

            phase += 2 * M_PI * 440.0 / MH_AUDIO_RATE;
            if (phase > 2 * M_PI) {
                phase -= 2 * M_PI;
            }
            buf[i] = (uint32_t)(uint16_t)v << 16 | (uint16_t)v;
        }
        MH_AudioWrite(buf, 1024, 2048);
    }
    return NULL;
}

// An organ-like instrument on channel 0 of the FM chip (OPL2), as
// tools/fm_tone.c's note
static void fm_setup(void) {
    static const int regs[][2] = {
        { 0x01, 0x20 }, { 0x20, 0x21 }, { 0x40, 0x10 }, { 0x60, 0xF0 }, { 0x80, 0x77 }, { 0xC0, 0x0E },
        { 0x23, 0x21 }, { 0x43, 0x00 }, { 0x63, 0xF0 }, { 0x83, 0x77 },
    };
    size_t i;

    for (i = 0; i < sizeof(regs) / sizeof(regs[0]); i++) {
        MH_FMWrite(regs[i][0], regs[i][1], 0);
    }
}

static void fm_note(int on) {
    MH_FMWrite(0xA0, 0x98, 0);
    MH_FMWrite(0xB0, on ? 0x31 : 0x11, 0);
}

// Pinedra's own words, read only, for comparing with what the library makes
// of them
static volatile uint32_t* pnd_words(void) {
    int fd = open("/dev/mem", O_RDONLY | O_SYNC);
    void* p;

    if (fd < 0) {
        return NULL;
    }
    p = mmap(NULL, 0x3000, PROT_READ, MAP_SHARED, fd, 0x31000000);
    close(fd);
    return p == MAP_FAILED ? NULL : p;
}

static double seconds(void) {
    struct timespec t;

    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

int main(int argc, char** argv) {
    double limit = argc > 1 ? atof(argv[1]) : 120, t0, last_print = 0, start_select = 0;
    volatile uint32_t* pw;
    SDL_Window* win;
    SDL_GLContext gl;
    pthread_t audio;
    uint64_t last_osd = 0;
    uint32_t last_field = 0, last_joy = 0;
    int frames = 0, fm_was = 0, running = 1;
    char version[32];

    setvbuf(stdout, NULL, _IOLBF, 0);
    printf("probe: Pinedra core loaded: %s\n", mh_pinedra_loaded() ? "yes" : "NO (the library will run headless)");
    if (!MH_Open()) {
        printf("probe: MH_Open() failed: no bridge. A build without -DMISTER_PINEDRA refuses here, as it must.\n");
        return 1;
    }
    printf("probe: MH_Open() on the bridge: %s, core %s (identity level %d), host version %d, set name %s\n",
        MH_PndActive() ? "yes" : "no", MH_PndCoreVersion(version, sizeof(version)) ? version : "?",
        MH_PndCoreVersion(NULL, 0), MH_HostVersion(), MH_SetName());
    pw = pnd_words();

    // video first: the runtime's SDL2 "pinedra" driver; no SDL audio (the
    // library's writer is the only one of /dev/MrAudio)
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        printf("probe: SDL_Init: %s\n", SDL_GetError());
        MH_Close();
        return 1;
    }
    win = SDL_CreateWindow("pnd_probe", 0, 0, W, H, SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN);
    gl = win ? SDL_GL_CreateContext(win) : NULL;
    if (gl == NULL) {
        printf("probe: no GL context: %s\n", SDL_GetError());
    } else {
        SDL_GL_SetSwapInterval(1);
        printf("probe: GL %s, %s\n", (const char*)glGetString(GL_VERSION), (const char*)glGetString(GL_RENDERER));
    }

    MH_AudioEnable(1);
    MH_FMEnable(1);
    printf("probe: FM chip %s\n", MH_FMAvailable() ? "there (Nuked OPL3 in the bridge)" : "not there");
    fm_setup();
    pthread_create(&audio, NULL, audio_main, NULL);
    MH_DiagAdd("probe.txt", "pnd_probe was running\n");
    MH_ShowMessage("Pinedra probe: hold J1's first button for a tone, the second for an FM note, the third for rumble. "
                   "Start + Select for 2 seconds ends it.", 0);
    MH_OSDInfo(17);
    tone_on = 1;
    t0 = seconds();

    while (running && seconds() - t0 < limit && MH_CheckAlive()) {
        mh_input in;
        SDL_Event ev;
        double t = seconds() - t0;
        int l2 = 0, r2 = 0, l3 = 0, r3 = 0, trig, keys = 0, i;
        uint64_t high = MH_OSDStatusHigh();

        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT || (ev.type == SDL_KEYDOWN && ev.key.keysym.sym == SDLK_ESCAPE)) {
                running = 0;
            }
        }
        MH_ReadInput(&in);
        MH_ReadTriggers(&l2, &r2);
        MH_ReadStickButtons(&l3, &r3);
        trig = MH_OSDTriggers();
        for (i = 0; i < 16; i++) {
            keys += __builtin_popcount(in.keys[i]);
        }
        if (t > 1.0 && t < 1.1) {
            tone_on = 0; // the beep at the start
        }
        if (t > 4.0) {
            MH_ClearMessage();
        }
        if (t > 1.1) {
            tone_on = (in.joystick[0] & MH_JOY_BUTTON(0)) != 0;
        }
        if (((in.joystick[0] & MH_JOY_BUTTON(1)) != 0) != fm_was) {
            fm_was = !fm_was;
            fm_note(fm_was);
        }
        MH_Rumble((in.joystick[0] & MH_JOY_BUTTON(2)) ? 200 : 0, (in.joystick[0] & MH_JOY_BUTTON(2)) ? 120 : 0);
        // Start and Select: J1's last two in the SDK's own string; any
        // two buttons 10 and 11 of ours (UT's J1: Scores, Menu)
        if ((in.joystick[0] & (MH_JOY_BUTTON(6) | MH_JOY_BUTTON(7))) == (MH_JOY_BUTTON(6) | MH_JOY_BUTTON(7))) {
            if (start_select == 0) {
                start_select = t;
            } else if (t - start_select > 2) {
                running = 0;
            }
        } else {
            start_select = 0;
        }
        if (in.osd_status != last_osd) {
            printf("probe: OSD %016llx -> %016llx (FPS %d, rumble %d%%)\n", (unsigned long long)last_osd,
                (unsigned long long)in.osd_status, MH_OSD_FPS(in.osd_status), MH_RumbleStrength());
            last_osd = in.osd_status;
        }
        if (trig) {
            printf("probe: OSD triggers %x (bits 56..59)\n", trig);
        }
        if (in.joystick[0] != last_joy) {
            printf("probe: joy0 %08x\n", in.joystick[0]);
            last_joy = in.joystick[0];
        }
        if (t - last_print >= 0.5) {
            printf("probe: field %u (+%.0f/s) joy0 %08x joy1 %08x L(%d,%d) R(%d,%d) osd %016llx high %016llx L2 %d R2 %d "
                   "L3 %d R3 %d keys %d mouse %d,%d,%d frames %d",
                in.frame, (in.frame - last_field) / (t - last_print), in.joystick[0], in.joystick[1], in.analog_lx[0],
                in.analog_ly[0], in.analog_rx[0], in.analog_ry[0], (unsigned long long)in.osd_status,
                (unsigned long long)high, l2, r2, l3, r3, keys, in.mouse_x, in.mouse_y, in.mouse_buttons, frames);
            if (pw != NULL) {
                printf(" | pnd refresh %u opt %08x%08x pulse %08x%08x events %u", pw[0x2008 / 4] & 0xffff, pw[0x2014 / 4],
                    pw[0x2010 / 4], pw[0x201C / 4], pw[0x2018 / 4], pw[0x2000 / 4]);
            }
            printf("\n");
            last_print = t;
            last_field = in.frame;
        }
        if (gl != NULL) {
            float a = (float)t;

            glViewport(0, 0, W, H);
            glClearColor(0.25f + 0.1f * sinf(a), 0.08f, 0.35f, 1);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            glMatrixMode(GL_PROJECTION);
            glLoadIdentity();
            glMatrixMode(GL_MODELVIEW);
            glLoadIdentity();
            glRotatef(a * 45, 0, 0, 1);
            glBegin(GL_TRIANGLES);
            glColor3f(1, 0.2f, 0.2f);
            glVertex2f(0, 0.6f);
            glColor3f(0.2f, 1, 0.2f);
            glVertex2f(-0.52f, -0.3f);
            glColor3f(0.2f, 0.4f, 1);
            glVertex2f(0.52f, -0.3f);
            glEnd();
            MH_PndOverlay(W, H);
            SDL_GL_SwapWindow(win);
        } else {
            MH_WaitField(MH_FieldCounter());
        }
        frames++;
    }
    printf("probe: done after %.1f s, %d frames%s\n", seconds() - t0, frames, MH_CheckAlive() ? "" : " (the core went away)");
    quit_audio = 1;
    tone_on = 0;
    MH_Rumble(0, 0);
    pthread_join(audio, NULL);
    MH_FMEnable(0);
    MH_AudioEnable(0);
    if (gl != NULL) {
        SDL_GL_DeleteContext(gl);
    }
    if (win != NULL) {
        SDL_DestroyWindow(win);
    }
    SDL_Quit();
    MH_Close();
    return 0;
}

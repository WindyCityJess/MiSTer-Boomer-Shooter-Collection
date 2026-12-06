/* xnengine on the MiSTer: the hybrid library (hybrid/hps) directly, 320 x 200 at 8 bits with the game's palette.
 *
 *   xnengine [-fs] [-map N] [gamedata dir]     (default: the current folder's GAMEDATA, else the current folder)
 *
 * Pad: left stick move and strafe, right stick turn and look, d-pad walk and turn, A fire, B jump (R + B crouch),
 * X use, Y next gun (R + Y back), L throw, R held run and d-pad strafe, Select next thrown item, Start the menu. */
#include "xn.h"
#include "mister_hybrid.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include <pthread.h>

/* the audio thread: the mixer and the music's MIDI, paced by the core's sample clock */
static volatile int s_audio_run = 1;
static void midi_out(int ahead, int st, int d1, int d2) { MH_MidiEvent(ahead, st, d1, d2); }
static void midi_reset(int ahead) { MH_MidiReset(ahead); }
static void *audio_thread(void *arg) {
    static uint32_t buf[512];
    (void)arg;
    while (s_audio_run && MH_IsOpen()) {
        sound_fill(buf, 512);
        MH_AudioWrite(buf, 512, 1536);
    }
    return NULL;
}

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

static float axis(int v) {
    float f = v / 127.f;
    if (f > 1) f = 1;
    if (f < -1) f = -1;
    if (fabsf(f) < 0.2f) return 0;
    return f > 0 ? (f - 0.2f) / 0.8f : (f + 0.2f) / 0.8f;
}

int main(int argc, char **argv) {
    int game = GAME_SKYNET, map = -1, i, frames = 0;
    const char *dir = NULL;
    struct stat st;
    double last, stat_t, draw_ms = 0;
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-fs")) game = GAME_FSHOCK;
        else if (!strcmp(argv[i], "-map") && i + 1 < argc) map = atoi(argv[++i]);
        else dir = argv[i];
    }
    if (!dir) dir = stat("GAMEDATA", &st) == 0 ? "GAMEDATA" : ".";
    if (!MH_Open()) fprintf(stderr, "xn: no hybrid core: running headless\n");
    MH_SetFormat(MH_FORMAT_INDEX8);
    if (!front_init(dir, game, map)) { MH_Close(); return 1; }
    if (MH_IsOpen()) {
        pthread_t th;
        MH_AudioEnable(1);
        if (MH_MidiAvailable()) { MH_MidiEnable(1); g_midi_out = midi_out; g_midi_reset = midi_reset; }
        pthread_create(&th, NULL, audio_thread, NULL);
    }
    last = stat_t = now();
    for (;;) {
        mh_input mi; input_t in; double t, t0; uint32_t j;
        if (!MH_CheckAlive()) { int code = MH_CoreReloaded() ? 43 : 0; MH_Close(); return code; }
        MH_ReadInput(&mi);
        j = mi.joystick[0];
        { static uint32_t lj; static int nlog; if (j != lj && nlog < 40 && getenv("XN_PADLOG")) { fprintf(stderr, "xn: pad %08x\n", j); nlog++; } lj = j; }
        memset(&in, 0, sizeof in);
        in.fwd = -axis(mi.analog_ly[0]);
        in.strafe = axis(mi.analog_lx[0]);
        in.turn = -axis(mi.analog_rx[0]);
        in.look = -axis(mi.analog_ry[0]);
        in.steer = axis(mi.analog_lx[0]);
        in.aim = -axis(mi.analog_rx[0]);
        if (j & MH_JOY_LEFT) in.steer = -1;
        if (j & MH_JOY_RIGHT) in.steer = 1;
        if (j & MH_JOY_UP) in.fwd = 1;
        if (j & MH_JOY_DOWN) in.fwd = -1;
        if (j & MH_JOY_BUTTON(0)) {   /* R (the jfSW core's button 0) held: the d-pad strafes */
            if (j & MH_JOY_LEFT) in.strafe = -1;
            if (j & MH_JOY_RIGHT) in.strafe = 1;
        } else {
            if (j & MH_JOY_LEFT) in.turn = 1;
            if (j & MH_JOY_RIGHT) in.turn = -1;
        }
        /* A fire, B jump (R + B crouch), X use, Y next gun (R + Y the one before), L throw, Select next thrown item,
         * Start the menu; R held: run, and the d-pad strafes */
        {
            static uint32_t prev;
            /* the jfSW core's buttons: R, B, A, L, Y, X, Select, Start (its CONF_STR's order) */
            enum { BR = 0, BB = 1, BA = 2, BL = 3, BY = 4, BX = 5, BSEL = 6, BSTART = 7 };
            uint32_t edge = j & ~prev;
            int r = (j & MH_JOY_BUTTON(BR)) != 0;
            in.fire = (j & MH_JOY_BUTTON(BA)) != 0;
            in.jump = !r && (j & MH_JOY_BUTTON(BB)) != 0;
            in.crouch = r && (j & MH_JOY_BUTTON(BB)) != 0;
            in.use = (edge & MH_JOY_BUTTON(BX)) != 0;
            in.next_weapon = !r && (edge & MH_JOY_BUTTON(BY)) != 0;
            in.prev_weapon = r && (edge & MH_JOY_BUTTON(BY)) != 0;
            in.throw_ = (j & MH_JOY_BUTTON(BL)) != 0;
            in.run = r;
            in.next_thrown = (edge & MH_JOY_BUTTON(BSEL)) != 0;
            in.menu = (edge & MH_JOY_BUTTON(BSTART)) != 0;
            in.up = (edge & MH_JOY_UP) != 0; in.down = (edge & MH_JOY_DOWN) != 0;
            in.left = (edge & MH_JOY_LEFT) != 0; in.right = (edge & MH_JOY_RIGHT) != 0;
            in.ok = (edge & MH_JOY_BUTTON(BA)) != 0; in.back = (edge & MH_JOY_BUTTON(BB)) != 0;
            prev = j;
        }
        t = now();
        front_tick(&in, (float)(t - last));
        if (front_quit()) { MH_Close(); return 0; }
        last = t;
        t0 = now();
        front_draw();
        if (g_pal_dirty) { MH_SetPalette(g_pal); g_pal_dirty = 0; }
        draw_ms += (now() - t0) * 1000.0;
        /* one frame a field (59.6 Hz): the core shows one anyway, and a frame drawn in the same field as the one
         * before is never seen (2026-12-06: 115 frames a second were drawn, half of them lost) */
        {
            uint32_t field = MH_FieldCounter();
            MH_Present(g_fb, SCR_W);
            if (MH_IsOpen()) MH_WaitFrame(field);
        }
        frames++;
        if (t - stat_t >= 5.0) {
            fprintf(stderr, "xn: %.1f fps, draw %.1f ms, %d triangles, %d pixels; %s\n", frames / (t - stat_t), draw_ms / frames,
                    r_stat_tris, r_stat_px, game_status());
            frames = 0; draw_ms = 0; stat_t = t;
        }
    }
}

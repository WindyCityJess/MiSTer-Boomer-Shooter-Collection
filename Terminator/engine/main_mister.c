/* xnengine on the MiSTer: the hybrid library (hybrid/hps) directly, 320 x 200 at 8 bits with the game's palette.
 *
 *   xnengine [-fs] [-map N] [gamedata dir]     (default: the current folder's GAMEDATA, else the current folder)
 *
 * Pad: left stick move and strafe, right stick turn and look, d-pad walk and turn, A fire, B jump, X use,
 * Y crouch, L run (held), R strafe with the d-pad (held), Start the menu. */
#include "xn.h"
#include "mister_hybrid.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>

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
    if (map < 0) map = game == GAME_SKYNET ? 210 : 10;
    if (!MH_Open()) fprintf(stderr, "xn: no hybrid core: running headless\n");
    MH_SetFormat(MH_FORMAT_INDEX8);
    if (!game_init(dir, game, map)) { MH_Close(); return 1; }
    MH_SetPalette(g_pal);
    last = stat_t = now();
    for (;;) {
        mh_input mi; input_t in; double t, t0; uint32_t j;
        if (!MH_CheckAlive()) { int code = MH_CoreReloaded() ? 43 : 0; MH_Close(); return code; }
        MH_ReadInput(&mi);
        j = mi.joystick[0];
        memset(&in, 0, sizeof in);
        in.fwd = -axis(mi.analog_ly[0]);
        in.strafe = axis(mi.analog_lx[0]);
        in.turn = -axis(mi.analog_rx[0]);
        in.look = -axis(mi.analog_ry[0]);
        if (j & MH_JOY_UP) in.fwd = 1;
        if (j & MH_JOY_DOWN) in.fwd = -1;
        if (j & MH_JOY_BUTTON(5)) {   /* R held: the d-pad strafes */
            if (j & MH_JOY_LEFT) in.strafe = -1;
            if (j & MH_JOY_RIGHT) in.strafe = 1;
        } else {
            if (j & MH_JOY_LEFT) in.turn = 1;
            if (j & MH_JOY_RIGHT) in.turn = -1;
        }
        in.fire = (j & MH_JOY_BUTTON(0)) != 0;
        in.jump = (j & MH_JOY_BUTTON(1)) != 0;
        in.use = (j & MH_JOY_BUTTON(2)) != 0;
        in.crouch = (j & MH_JOY_BUTTON(3)) != 0;
        in.run = (j & MH_JOY_BUTTON(4)) != 0;
        t = now();
        game_tick(&in, (float)(t - last));
        last = t;
        t0 = now();
        game_draw();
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

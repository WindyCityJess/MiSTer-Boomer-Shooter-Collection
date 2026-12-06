/* xnengine on a PC: headless pictures and timings for testing (no SDL), or a window with SDL2 (-DXN_SDL).
 *
 *   xnhost <gamedata> [-fs] [-map N] [-shot out.ppm] [-pos x,y,z,yawdeg] [-walk s] [-bench n]
 *     -fs      Future Shock's data (default SkyNET)
 *     -shot    draw one frame (after -walk seconds of walking forward) and write it as a PPM
 *     -bench   draw n frames turning on the spot and print the time a frame
 */
#include "xn.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#ifdef XN_SDL
#include <SDL.h>
#endif

void game_set_fly(int on);

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

static void write_ppm(const char *path) {
    FILE *f = fopen(path, "wb"); int i;
    if (!f) { perror(path); return; }
    fprintf(f, "P6\n%d %d\n255\n", SCR_W, SCR_H);
    for (i = 0; i < SCR_W * SCR_H; i++) {
        uint32_t c = g_pal[g_fb[i]];
        fputc((c >> 16) & 255, f); fputc((c >> 8) & 255, f); fputc(c & 255, f);
    }
    fclose(f);
}

int main(int argc, char **argv) {
    int game = GAME_SKYNET, map = 210, bench = 0, i, setpos = 0;
    const char *shot = NULL;
    int vmode = 0;
    float walk = 0, turn = 0, px = 0, py = 0, pz = 0, pyaw = 0;
    input_t in;
    if (argc < 2) { fprintf(stderr, "usage: xnhost <gamedata> [-fs] [-map N] [-shot out.ppm] [-walk s] [-bench n]\n"); return 2; }
    for (i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "-fs")) game = GAME_FSHOCK;
        else if (!strcmp(argv[i], "-map") && i + 1 < argc) map = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-shot") && i + 1 < argc) shot = argv[++i];
        else if (!strcmp(argv[i], "-walk") && i + 1 < argc) walk = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "-bench") && i + 1 < argc) bench = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-pos") && i + 1 < argc) { setpos = sscanf(argv[++i], "%f,%f,%f,%f", &px, &py, &pz, &pyaw) == 4; }
        else if (!strcmp(argv[i], "-turn") && i + 1 < argc) turn = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "-mode") && i + 1 < argc) vmode = atoi(argv[++i]);
    }
    if (getenv("XN_HMI")) {
        int music_events(void); static uint32_t buf[512];
        snprintf(g_datadir, sizeof g_datadir, "%s", argv[1]); g_game = game;
        music_play(getenv("XN_HMI"));
        sound_fill(buf, 512);
        printf("%s: %d events\n", getenv("XN_HMI"), music_events());
        return 0;
    }
    if (getenv("XN_FRONT")) {
        const char *k = getenv("XN_FRONT"); int step = 0; char nm[64];
        if (!front_init(argv[1], game, 0)) return 1;
        for (; *k; k++, step++) {
            input_t e; int f;
            memset(&e, 0, sizeof e);
            if (*k == 'o') e.ok = 1; else if (*k == 'b') e.back = 1; else if (*k == 'm') e.menu = 1; else if (*k == 'l') e.left = 1; else if (*k == 'r') e.right = 1;
            front_tick(&e, 0.02f);
            memset(&e, 0, sizeof e);
            for (f = 0; f < (*k == 'w' ? 50 : 30); f++) front_tick(&e, 0.02f);
            front_draw();
            snprintf(nm, sizeof nm, "%s_%02d.ppm", getenv("XN_FRONT_OUT") ? getenv("XN_FRONT_OUT") : "/tmp/front", step);
            write_ppm(nm);
            printf("%s  %c  %s\n", nm, *k, game_status());
        }
        return 0;
    }
    if (!game_init(argv[1], game, map)) return 1;
    if (vmode) { int level_load(int, int); g_pl.vmode = vmode; level_load(map, 0); }
    memset(&in, 0, sizeof in);
    game_tick(&in, 0.02f);
    if (setpos) {
        void player_place(float x, float eye_y, float z, float yaw);
        player_place(px, py, -pz, pyaw * (float)M_PI / 180.f);
    }
    if (turn != 0) { extern camera_t g_cam; g_cam.yaw += turn * (float)M_PI / 180.f; }
    if (shot || bench) {
        float t;
        in.fwd = 1; in.steer = getenv("XN_STEER") ? (float)atof(getenv("XN_STEER")) : 0;
        for (t = 0; t < walk; t += 0.02f) {
            game_tick(&in, 0.02f);
            if (getenv("XN_TRACE") && ((int)(t * 50) % 25) == 0) printf("  t %.1f  %s\n", t, game_status());
        }
        in.fwd = 0;
        if (getenv("XN_WAIT")) {
            float w = (float)atof(getenv("XN_WAIT")), tt;
            for (tt = 0; tt < w; tt += 0.02f) { game_tick(&in, 0.02f); if (((int)(tt * 50) % 250) == 0) printf("  wait %.0f  %s\n", tt, game_status()); }
        }
        if (getenv("XN_DUMP")) { void actors_dump(void); actors_dump(); }
        if (getenv("XN_RULES")) rules_dump();
        if (getenv("XN_USE")) { int k; in.use = 1; game_tick(&in, 0.02f); in.use = 0; for (k = 0; k < atoi(getenv("XN_USE")); k++) game_tick(&in, 0.02f);
            if (getenv("XN_USE2")) { printf("  after use: %s\n", game_status()); in.use = 1; game_tick(&in, 0.02f); in.use = 0; for (k = 0; k < 30; k++) game_tick(&in, 0.02f); } }
        if (getenv("XN_FIRE")) { in.fire = 1; game_tick(&in, 0.02f); game_tick(&in, 0.05f); in.fire = 0; }
        game_tick(&in, 0.02f);
        if (bench) {
            double t0 = now(); int tris = 0, px2 = 0;
            for (i = 0; i < bench; i++) {
                in.turn = 1; game_tick(&in, 2.f * (float)M_PI / 3.f / bench * 3.f);
                game_draw(); tris += r_stat_tris; px2 += r_stat_px;
            }
            printf("%d frames, %.2f ms a frame, %d triangles, %d pixels a frame\n", bench, (now() - t0) * 1000.0 / bench, tris / bench, px2 / bench);
        }
        if (shot) { game_draw(); write_ppm(shot); printf("%s  %s  (%d triangles, %d pixels)\n", shot, game_status(), r_stat_tris, r_stat_px); }
        return 0;
    }
#ifdef XN_SDL
    {
        SDL_Window *win; SDL_Renderer *ren; SDL_Texture *tex; static uint32_t rgb[SCR_W * SCR_H]; int run = 1;
        double last = now();
        if (!front_init(argv[1], game, getenv("XN_PLAY") ? map : 0)) return 1;
        SDL_Init(SDL_INIT_VIDEO);
        win = SDL_CreateWindow("xnengine", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 960, 720, 0);
        ren = SDL_CreateRenderer(win, -1, 0);
        tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, SCR_W, SCR_H);
        while (run && !front_quit()) {
            SDL_Event e; const uint8_t *k; double t = now();
            input_t ev; memset(&ev, 0, sizeof ev);
            while (SDL_PollEvent(&e)) {
                if (e.type == SDL_QUIT) run = 0;
                if (e.type == SDL_KEYDOWN && !e.key.repeat) switch (e.key.keysym.sym) {
                    case SDLK_ESCAPE: ev.menu = 1; break;
                    case SDLK_RETURN: ev.ok = 1; break;
                    case SDLK_BACKSPACE: ev.back = 1; break;
                    case SDLK_LEFT: ev.left = 1; break;
                    case SDLK_RIGHT: ev.right = 1; break;
                    case SDLK_UP: ev.up = 1; break;
                    case SDLK_DOWN: ev.down = 1; break;
                    case SDLK_e: ev.use = 1; break;
                    case SDLK_q: ev.next_weapon = 1; break;
                    case SDLK_TAB: ev.next_thrown = 1; break;
                    case SDLK_p: write_ppm("xnshot.ppm"); break;
                    default: break;
                }
            }
            k = SDL_GetKeyboardState(NULL);
            memset(&in, 0, sizeof in);
            in = ev;
            in.fwd = (k[SDL_SCANCODE_W] || k[SDL_SCANCODE_UP]) - (k[SDL_SCANCODE_S] || k[SDL_SCANCODE_DOWN]);
            in.strafe = k[SDL_SCANCODE_D] - k[SDL_SCANCODE_A];
            in.turn = k[SDL_SCANCODE_LEFT] - k[SDL_SCANCODE_RIGHT];
            in.look = k[SDL_SCANCODE_PAGEUP] - k[SDL_SCANCODE_PAGEDOWN];
            in.run = k[SDL_SCANCODE_LSHIFT]; in.jump = k[SDL_SCANCODE_SPACE]; in.crouch = k[SDL_SCANCODE_C];
            in.fire = k[SDL_SCANCODE_LCTRL]; in.throw_ = k[SDL_SCANCODE_LALT];
            front_tick(&in, (float)(t - last)); last = t;
            front_draw();
            for (i = 0; i < SCR_W * SCR_H; i++) rgb[i] = g_pal[g_fb[i]] | 0xFF000000u;
            SDL_UpdateTexture(tex, NULL, rgb, SCR_W * 4);
            SDL_RenderCopy(ren, tex, NULL, NULL);
            SDL_RenderPresent(ren);
            SDL_SetWindowTitle(win, game_status());
        }
        SDL_Quit();
    }
#else
    fprintf(stderr, "built without SDL: use -shot or -bench\n");
#endif
    return 0;
}

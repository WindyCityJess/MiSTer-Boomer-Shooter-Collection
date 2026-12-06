/* xnengine vehicles (docs/game-logic/vehicles.md): the jeep (missions with mode 4) and the HK (mode 8) on the
 * mission's start map. The jeep: throttle 1148.4 / max(1, v / 21.449) u/s^2 to 683.59 u/s, brake 459.4 to -140,
 * drag 153.1 coasting, steering only above 21.45 u/s (wheel x 721.58 / v rad/s, at most 1.0738), its wheels falling
 * at 392 and landing when they meet the ground; the view is the turret (360 degrees of yaw, +-45 of pitch); ramming
 * hits what the hull meets with v / 2. The HK: 800 / 400 u/s ahead / back (900 u/s^2), strafe 400 (700), climb 200
 * (700), no gravity, the ceiling the first marker of type 3; on a hit the eye goes 80 over what it met. The hull
 * takes the damage (1000 / 1500). The map border: pairs of markers 30-39 make boxes; a move that ends outside all of
 * them is undone. */
#include "xn.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

void rotation(int yaw, int pitch, int roll, float R[9]);

static float s_x, s_y, s_z, s_vy, s_speed, s_wheel, s_car_yaw, s_turret, s_vs, s_vc;
static float s_ceiling;
static int s_has_ceiling, s_mode;
static float s_engine_t;
static struct { float x0, z0, x1, z1; } s_box[10];
static int s_nbox;

/* the border boxes and the HK's ceiling of a map */
void vehicles_level(const map_t *m) {
    int t, i;
    s_nbox = 0; s_has_ceiling = 0;
    for (i = 0; i < m->nent; i++) if (m->ent[i].variant == 3 && m->ent[i].marker == 3) { s_ceiling = (float)-m->ent[i].y; s_has_ceiling = 1; break; }
    for (t = 30; t <= 39 && s_nbox < 10; t++) {
        int first = -1;
        for (i = 0; i < m->nent && s_nbox < 10; i++) {
            const ent_t *e = &m->ent[i];
            if (e->variant != 3 || e->marker != t) continue;
            if (first < 0) { first = i; continue; }
            {
                const ent_t *a = &m->ent[first];
                float x0 = (float)(a->x < e->x ? a->x : e->x), x1 = (float)(a->x < e->x ? e->x : a->x);
                float z0 = (float)-(a->z > e->z ? a->z : e->z), z1 = (float)-(a->z > e->z ? e->z : a->z);
                s_box[s_nbox].x0 = x0; s_box[s_nbox].x1 = x1; s_box[s_nbox].z0 = z0; s_box[s_nbox].z1 = z1; s_nbox++;
            }
            first = -1;
        }
    }
}

int border_ok(float x, float z) {
    int i;
    if (s_nbox == 0) return 1;
    for (i = 0; i < s_nbox; i++) if (x >= s_box[i].x0 && x <= s_box[i].x1 && z >= s_box[i].z0 && z <= s_box[i].z1) return 1;
    return 0;
}

/* entering: the jeep on the ground where the soldier stood, the HK 400 units up */
void vehicles_enter(int mode, float x, float feet, float z, float yaw) {
    s_mode = mode; s_x = x; s_y = feet; s_z = z; s_vy = 0; s_speed = 0; s_wheel = 0; s_car_yaw = yaw; s_turret = 0;
    s_vs = s_vc = 0;
    if (mode == 8) s_y = feet + 400.f;
    g_pl.hull = mode == 8 ? 1500.f : 1000.f;
    sound_play(123, NULL);
}

static float approach(float v, float t, float s) { if (v < t) return v + s > t ? t : v + s; return v - s < t ? t : v - s; }

/* the jeep's ground under (x, z) near its height */
static float ground(float x, float z, float y, int *found) {
    int walk, own;
    return world_floor(x, z, y - 400.f, y + 60.f, found, &walk, &own);
}

static void ram(float v) {
    /* the hull box against the meshes with hit points: the first newly met takes v / 2 */
    int i;
    float fx = -sinf(s_car_yaw), fz = -cosf(s_car_yaw);
    if (v < 2.f) return;
    for (i = 0; i < g_ninst; i++) {
        inst_t *in = &g_inst[i];
        float dx, dz, along, side;
        if (in->hidden || !in->m || in->ent < 0 || g_map->ent[in->ent].hp <= 0) continue;
        dx = in->x - s_x; dz = in->z - s_z;
        along = dx * fx + dz * fz; side = dx * -fz + dz * fx;
        if (along < 0 || along > 118.f + in->m->rad * 0.5f || fabsf(side) > 57.f + in->m->rad * 0.5f) continue;
        rules_obj_hit(i, floorf(v / 2.f), 0);
        sound_play(30, NULL);
        break;
    }
}

/* one tick of the vehicle; the camera (eye, yaw, pitch) follows */
void vehicles_tick(const input_t *in, float dt) {
    float ox = s_x, oz = s_z;
    if (s_mode == 4) {
        float v = s_speed, thr = in->fwd > 0 ? in->fwd : 0, brk = in->fwd < 0 ? -in->fwd : 0, wheel_target = in->steer;
        int found; float g;
        /* the wheel: lock to lock in 0.305 s */
        s_wheel = approach(s_wheel, wheel_target, 2.f / 0.305f * dt);
        if (thr > 0) {
            float a = 1148.4f / (fabsf(v) / 21.449f > 1.f ? fabsf(v) / 21.449f : 1.f);
            v += a * thr * dt;
            if (v > 683.59f) v = 683.59f;
        } else if (brk > 0) {
            v -= 459.4f * brk * dt;
            if (v < -140.f) v = -140.f;
        } else v = approach(v, 0, 153.1f * dt);
        if (fabsf(v) > 21.45f) {
            float rate = s_wheel * 721.58f / fabsf(v);
            if (rate > 1.0738f) rate = 1.0738f;
            if (rate < -1.0738f) rate = -1.0738f;
            if (v < 0) rate = -rate;
            s_car_yaw += rate * dt;
            g_cam.yaw += rate * dt;   /* the turret turns with the car */
        }
        s_speed = v;
        {
            float nx = s_x - sinf(s_car_yaw) * v * dt, nz = s_z - cosf(s_car_yaw) * v * dt, h[2] = { 40.f, 80.f };
            float px = nx, pz = nz;
            world_push(&px, s_y, &pz, 45.f, h, 2, NULL);
            if (fabsf(px - nx) > 1.f || fabsf(pz - nz) > 1.f) {
                ram(fabsf(v));
                s_speed = -s_speed * 0.25f;   /* bounced off */
                sound_play(30, NULL);
            } else { s_x = nx; s_z = nz; }
        }
        /* the wheels: fall at 392, land on the ground (up to 60 above), fly off edges */
        g = ground(s_x, s_z, s_y, &found);
        s_vy -= 392.f * dt;
        s_y += s_vy * dt;
        if (found && s_y <= g) { s_y = g; s_vy = 0; }
        /* the turret: free yaw, pitch +-45 */
        g_cam.yaw += in->aim * 3.0f * dt;
        g_cam.pitch += in->look * (float)M_PI * dt;
        if (g_cam.pitch > 0.785f) g_cam.pitch = 0.785f;
        if (g_cam.pitch < -0.785f) g_cam.pitch = -0.785f;
        g_cam.x = s_x; g_cam.y = s_y + 92.f; g_cam.z = s_z;
        /* the engine: careng1 at (70 + |v| * 100 / 256) / 128 of its rate, a note every so often */
        s_engine_t -= dt;
        if (s_engine_t <= 0) { sound_play(69, NULL); s_engine_t = 0.6f / (0.55f + fabsf(v) / 683.59f * 2.08f); }
    } else if (s_mode == 8) {
        float sy, cy, fx, fz, rx, rz, tf = in->fwd > 0 ? in->fwd * 800.f : in->fwd * 400.f, ts = in->strafe * (in->run ? 550.f : 400.f);
        float tc = (in->jump ? 200.f : 0) - (in->crouch ? 200.f : 0), ny, nx, nz;
        int found;
        g_cam.yaw += in->turn * (float)M_PI / 2.f * dt;   /* 90 degrees a second */
        g_cam.pitch += in->look * (float)M_PI * dt;
        if (g_cam.pitch > 0.785f) g_cam.pitch = 0.785f;
        if (g_cam.pitch < -0.785f) g_cam.pitch = -0.785f;
        s_speed = approach(s_speed, tf, 900.f * dt);
        s_vs = approach(s_vs, ts, 700.f * dt);
        s_vc = approach(s_vc, tc, 700.f * dt);
        sy = sinf(g_cam.yaw); cy = cosf(g_cam.yaw);
        fx = -sy; fz = -cy; rx = cy; rz = -sy;
        nx = s_x + (fx * s_speed + rx * s_vs) * dt;
        nz = s_z + (fz * s_speed + rz * s_vs) * dt;
        ny = s_y + s_vc * dt;
        if (s_has_ceiling && ny + 110.f > s_ceiling) ny = s_ceiling - 110.f;
        {
            /* the hull: what is under the eye within 80 lifts it; a wall stops the move */
            float h[2] = { 60.f, 110.f }, px = nx, pz = nz, g;
            world_push(&px, ny, &pz, 40.f, h, 2, NULL);
            if (fabsf(px - nx) > 1.f || fabsf(pz - nz) > 1.f) { nx = s_x; nz = s_z; s_speed *= -0.25f; s_vs = 0; }
            g = world_floor(nx, nz, ny - 1e5f, ny + 110.f, &found, NULL, NULL);
            if (found && ny < g) {
                if (!s_has_ceiling || g + 80.f + 110.f <= s_ceiling) ny = g;
                else { nx = s_x; nz = s_z; ny = s_y; s_speed *= -0.25f; }
            }
        }
        s_x = nx; s_y = ny; s_z = nz;
        g_cam.x = s_x; g_cam.y = s_y + 110.f; g_cam.z = s_z;
        s_engine_t -= dt;
        if (s_engine_t <= 0) { sound_play(48, NULL); s_engine_t = 0.5f; }
    }
    if (!border_ok(s_x, s_z)) { s_x = ox; s_z = oz; s_speed = 0; s_vs = 0; }
}

/* the cockpit: the vehicle's model at the eye with the vehicle's turn (HUD table 0x44700: jeep hummer.3d at
 * (26, 22, 8), HK hkcockpt.3d at (0, 4, 16)) */
void vehicles_draw(void) {
    mesh_t *m;
    float R[9], ox, oy, oz;
    if (s_mode == 4) {
        m = mesh_get("HUMMER");
        if (!m) return;
        rotation((int)(s_car_yaw * 2048.f / (2.f * (float)M_PI)), 0, 0, R);
        /* DOS (x right, y down, z ahead) (26, 22, 8): the model 26 right, 22 down and 8 ahead of the eye */
        ox = 26.f; oy = -22.f; oz = -8.f;
    } else if (s_mode == 8) {
        m = mesh_get("HKCOCKPT");
        if (!m) return;
        rotation((int)(g_cam.yaw * 2048.f / (2.f * (float)M_PI)), (int)(-g_cam.pitch * 2048.f / (2.f * (float)M_PI)), 0, R);
        ox = 0; oy = -4.f; oz = -16.f;
    } else return;
    { extern int r_nocull; r_nocull = 1; }
    r_mesh(m, R, g_cam.x + R[0] * ox + R[1] * oy + R[2] * oz, g_cam.y + R[3] * ox + R[4] * oy + R[5] * oz,
           g_cam.z + R[6] * ox + R[7] * oy + R[8] * oz);
    { extern int r_nocull; r_nocull = 0; }
}

int vehicles_mode(void) { return s_mode; }
void vehicles_leave(void) { s_mode = 0; }
void vehicles_pos(float *x, float *feet, float *z) { *x = s_x; *feet = s_y; *z = s_z; }

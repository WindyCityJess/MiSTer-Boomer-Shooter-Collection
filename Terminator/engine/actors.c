/* xnengine actors: the robots and the props that take damage (stage 3 fills this in) */
#include "xn.h"
#include <math.h>

void actors_blast(float x, float y, float z, float s, float R, int from_enemy) { (void)x; (void)y; (void)z; (void)s; (void)R; (void)from_enemy; }
int actors_ray(const float a[3], const float b[3], float *t) { (void)a; (void)b; (void)t; return -1; }
void actor_damage(int actor, float dmg, int from_enemy) { (void)actor; (void)dmg; (void)from_enemy; }
void actor_hit(int inst, float dmg, int from_enemy) { (void)inst; (void)dmg; (void)from_enemy; }

/* damage-hud.md: 1000 points; armour A takes A' = max(0, A - 82/65536 D) and the loss is (1 - A') D */
void player_damage(float dmg, int direct) {
    float a;
    if (g_pl.god || g_pl.health <= 0) return;
    (void)direct;
    a = g_pl.armour - 82.f / 65536.f * dmg;
    if (a < 0) a = 0;
    g_pl.armour = a;
    g_pl.health -= (1.f - a) * dmg;
    if (g_pl.health <= 0) { g_pl.health = 0; g_pl.dead = 1; sound_play(108, NULL); }
}

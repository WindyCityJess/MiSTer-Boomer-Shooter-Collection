/* xnengine rules: the map's objects (stage 4: doors, switches, exits, destructibles) */
#include "xn.h"
void rules_obj_hit(int inst, float dmg, int from_enemy) { (void)inst; (void)dmg; (void)from_enemy; }
void rules_blast(float x, float y, float z, float s, float R) { (void)x; (void)y; (void)z; (void)s; (void)R; }
void rules_enemy_died(int ent) { (void)ent; }
void rules_path_vehicle(int actor, float dt) { (void)actor; (void)dt; }

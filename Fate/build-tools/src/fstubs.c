// Fate on the MiSTer: the routines the ported modules call before their own module is
// ported. Each goes away when its module arrives. (WindyCityJess, written with AI assistance)

#include "fate.h"

int move_listed_sprite(int cliphit, int xvect, int yvect) { (void)cliphit; (void)xvect; (void)yvect; return 0; }
void adjust_player_status(short p, int delta) { gPlayer[p].health += delta * 10; }
void dispatch_hit_event(int hitag) { buildprintf("fate: hit event %d\n", hitag); }
void activate_sector(short sect) { buildprintf("fate: activate sector %d (lotag %d)\n", sect, sector[sect].lotag); }
void refresh_inventory(void) {}
void play_sound(int num, int a, int b, int c) { (void)num; (void)a; (void)b; (void)c; }
void play_positioned_sound(int num, int pitch, int vol, const int *pos, int flag) { (void)num; (void)pitch; (void)vol; (void)pos; (void)flag; }

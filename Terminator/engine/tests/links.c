#include "xn.h"
#include <stdlib.h>
int level_load(int, int);
void rules_who_links(int);
int main(int argc, char **argv) {
    int t, depth;
    if (!game_init(argv[1], argc > 4 ? GAME_FSHOCK : GAME_SKYNET, atoi(argv[2]))) return 1;
    t = atoi(argv[3]);
    for (depth = 0; depth < 8 && t >= 0; depth++) {
        int k, found = -1;
        fprintf(stderr, "who links to %d (act %02x):\n", t, g_map->ent[t].act);
        rules_who_links(t);
        for (k = 0; k < g_map->nent; k++) if (g_map->ent[k].next == t) { found = k; break; }
        t = found;
    }
    return 0;
}

"""Cap the game ticks run before each frame (MiSTer): no catch-up death spiral.

When a tick costs more than its 33 ms (Ion Fury on the Cortex-A9: ~90 ms), the
main loop ran every pending tick before drawing, fell further behind each time
and drew a frame every ~15 s. With the cap the backlog is dropped instead: the
game runs slower than real time while overloaded, but draws and takes input.
MISTER_HYBRID_MAXTICS=<n> in the environment (default 2; 0 = no cap, upstream).
"""
import sys

path = sys.argv[1]
src = open(path, encoding='utf-8').read()
if 'misterMaxTics' in src:
    print('already patched'); sys.exit(0)

helper_anchor = '#ifdef MISTER_HYBRID\n// The core is gone: quit without the end screens'
helper = '''#ifdef MISTER_HYBRID
// The most game ticks run before a frame is drawn (MISTER_HYBRID_MAXTICS,
// default 2, 0: no limit). A tick that takes longer than its 33ms otherwise
// makes the loop fall further behind with every frame, and frames stop.
static int misterMaxTics(void)
{
    static int maxTics = -1;
    if (maxTics < 0)
    {
        char const *env = getenv("MISTER_HYBRID_MAXTICS");
        maxTics = env ? max(atoi(env), 0) : 2;
        LOG_F(INFO, "mister: at most %d game tics a frame (MISTER_HYBRID_MAXTICS)", maxTics);
    }
    return maxTics;
}
#endif

'''
assert src.count(helper_anchor) == 1
src = src.replace(helper_anchor, helper + helper_anchor)

old_head = '''        if (((g_netClient || g_netServer) || (myplayer.gm & (MODE_MENU|MODE_DEMO)) == 0) && (int32_t)(totalclock - ototalclock) >= TICSPERFRAME)
        {
            do
            {
                do
                {'''
new_head = '''#ifdef MISTER_HYBRID
        int misterTics = 0;
#endif
        if (((g_netClient || g_netServer) || (myplayer.gm & (MODE_MENU|MODE_DEMO)) == 0) && (int32_t)(totalclock - ototalclock) >= TICSPERFRAME)
        {
            do
            {
                do
                {'''
assert src.count(old_head) == 1
src = src.replace(old_head, new_head)

old_inc = '''                    ototalclock += TICSPERFRAME;

                    if (((ud.show_help == 0'''
new_inc = '''                    ototalclock += TICSPERFRAME;
#ifdef MISTER_HYBRID
                    misterTics++;
#endif

                    if (((ud.show_help == 0'''
assert src.count(old_inc) == 1
src = src.replace(old_inc, new_inc)

old_cond = '''                while (((g_netClient || g_netServer) || (myplayer.gm & (MODE_MENU | MODE_DEMO)) == 0) && (int32_t)(totalclock - ototalclock) >= TICSPERFRAME && !g_saveRequested);
'''
new_cond = '''                while (((g_netClient || g_netServer) || (myplayer.gm & (MODE_MENU | MODE_DEMO)) == 0) && (int32_t)(totalclock - ototalclock) >= TICSPERFRAME && !g_saveRequested
#ifdef MISTER_HYBRID
                       && (misterMaxTics() == 0 || misterTics < misterMaxTics())
#endif
                       );

#ifdef MISTER_HYBRID
                // the ticks still owed are dropped: slower than real time, but a frame now
                if (misterMaxTics() && !g_netClient && !g_netServer && (int32_t)(totalclock - ototalclock) >= TICSPERFRAME)
                    ototalclock += ((int32_t)(totalclock - ototalclock) / TICSPERFRAME) * TICSPERFRAME;
#endif
'''
assert src.count(old_cond) == 1
src = src.replace(old_cond, new_cond)
open(path, 'w', encoding='utf-8').write(src)
print('patched')

"""MiSTer: MISTER_HYBRID_MAXTICS=auto, game ticks paced by the renderer.

With the view drawn on the other CPU, the game's thread runs ticks while the
renderer draws the last view: at least one, and more (up to 3) only while
the renderer is still busy, so that neither CPU waits for the other. A fixed
number (2, the default) stays the alternative.
usage: patch_autotics.py <eduke32/source>
"""
import os, sys

root = sys.argv[1]

def load(rel):
    p = os.path.join(root, rel)
    return p, open(p, encoding='utf-8').read()

def save(p, s):
    open(p, 'w', encoding='utf-8', newline='\n').write(s)

def replace_once(s, old, new, what):
    if new in s:
        return s
    assert s.count(old) == 1, f'{what}: expected 1 occurrence, got {s.count(old)}'
    return s.replace(old, new)

p, s = load('duke3d/src/mister_port.h')
s = replace_once(s, '''// 1 on the renderer's thread
int MiSTer_OnRenderThread(void);
''', '''// 1 on the renderer's thread
int MiSTer_OnRenderThread(void);
// 1 while a view is being drawn there
int MiSTer_RenderBusy(void);
''', 'header')
save(p, s)

p, s = load('duke3d/src/mister_port.cpp')
s = replace_once(s, '''int MiSTer_OnRenderThread(void)
{
    return renderThreadStarted && pthread_equal(pthread_self(), renderThread);
}
''', '''int MiSTer_OnRenderThread(void)
{
    return renderThreadStarted && pthread_equal(pthread_self(), renderThread);
}

int MiSTer_RenderBusy(void)
{
    return __atomic_load_n(&renderBusy, __ATOMIC_ACQUIRE);
}
''', 'busy')
save(p, s)

p, s = load('duke3d/src/game.cpp')
s = replace_once(s, '''// The most game ticks run before a frame is drawn (MISTER_HYBRID_MAXTICS,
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
''', '''// The most game ticks run before a frame is drawn (MISTER_HYBRID_MAXTICS,
// default 2, 0: no limit). A tick that takes longer than its 33ms otherwise
// makes the loop fall further behind with every frame, and frames stop.
// "auto": paced by the renderer on the other CPU (mister_port.cpp): one tick,
// and more, up to 3, only while the last view is still being drawn.
static int misterAutoTics;

static int misterMaxTics(void)
{
    static int maxTics = -1;
    if (maxTics < 0)
    {
        char const *env = getenv("MISTER_HYBRID_MAXTICS");
        misterAutoTics = env && Bstrcasecmp(env, "auto") == 0;
        maxTics = misterAutoTics ? 3 : env ? max(atoi(env), 0) : 2;
        if (misterAutoTics)
            LOG_F(INFO, "mister: game tics a frame paced by the renderer, at most %d (MISTER_HYBRID_MAXTICS=auto)", maxTics);
        else
            LOG_F(INFO, "mister: at most %d game tics a frame (MISTER_HYBRID_MAXTICS)", maxTics);
    }
    return maxTics;
}

// Another tick before the frame, `done` run so far
static int misterMoreTics(int done)
{
    int const cap = misterMaxTics();
    if (misterAutoTics)
        return done < 1 || (done < cap && MiSTer_RenderBusy());
    return cap == 0 || done < cap;
}
''', 'maxtics')
s = replace_once(s, '''                       && (misterMaxTics() == 0 || misterTics < misterMaxTics())
''', '''                       && misterMoreTics(misterTics)
''', 'loop condition')
save(p, s)
print('patched')

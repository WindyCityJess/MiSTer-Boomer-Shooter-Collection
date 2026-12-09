"""MiSTer, the renderer's thread: every script the view runs goes to the game's
thread. The mirror code (G_HandleMirror) runs EVENT_DISPLAYROOMS and
EVENT_RESETGOTPICS; on the renderer's thread they ran concurrently with the
game's scripts and crashed in the interpreter when a mirror came into view.
The request mechanism becomes general: MiSTer_RenderCall(fn, arg) runs fn on
the game's thread; the sprite animation and the mirror events use it.
usage: patch_rpc.py <eduke32/source>
"""
import os, re, sys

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

def replace_function(s, head, new, what):
    """replace the function starting with `head` up to its closing brace line"""
    if new in s:
        return s
    a = s.index(head)
    b = s.index('\n}\n', a) + len('\n}\n')
    return s[:a] + new + s[b:]

# ---- mister_port.h ----
p, s = load('duke3d/src/mister_port.h')
s = replace_once(s, '''// From the renderer's thread: G_DoSpriteAnimations() run by the game's thread
void MiSTer_RenderAnimateSprites(int32_t x, int32_t y, int32_t z, int32_t a, int32_t smoothratio);
''', '''// From the renderer's thread: fn(arg) run by the game's thread, which alone
// may run the scripts; the renderer waits for it
void MiSTer_RenderCall(void (*fn)(void *), void *arg);
// G_DoSpriteAnimations() that way
void MiSTer_RenderAnimateSprites(int32_t x, int32_t y, int32_t z, int32_t a, int32_t smoothratio);
''', 'header')
save(p, s)

# ---- mister_port.cpp ----
p, s = load('duke3d/src/mister_port.cpp')
s = replace_once(s, '''static volatile int renderWanted;  // the renderer waits for G_DoSpriteAnimations(renderArgs)
static int32_t renderArgs[5];
static int renderServed;
''', '''static volatile int renderWanted;  // the renderer waits for renderCallFn(renderCallArg)
static void (*renderCallFn)(void *);
static void *renderCallArg;
static int renderServed;
''', 'call fields')
s = replace_function(s, 'static void RenderServe(void)\n{', '''static void RenderServe(void)
{
    void (*const fn)(void *) = renderCallFn;
    void *const arg = renderCallArg;

    renderWanted = 0;
    pthread_mutex_unlock(&renderLock);
    if (misterTrace)
        misterTrace->mainRpcDepth++;
    fn(arg);
    MISTER_TRACE(mainRpcDepth, misterTrace->mainRpcDepth - 1);
    pthread_mutex_lock(&renderLock);
    renderServed = 1;
    pthread_cond_broadcast(&gameToRender);
}
''', 'RenderServe')
s = replace_function(s, 'void MiSTer_RenderAnimateSprites(int32_t x, int32_t y, int32_t z, int32_t a, int32_t smoothratio)\n{', '''void MiSTer_RenderCall(void (*fn)(void *), void *arg)
{
    pthread_mutex_lock(&renderLock);
    renderCallFn = fn;
    renderCallArg = arg;
    renderServed = 0;
    renderWanted = 1;
    MISTER_TRACE(renderPhase, 4);
    pthread_cond_broadcast(&renderToGame);
    while (!renderServed)
        pthread_cond_wait(&gameToRender, &renderLock);
    MISTER_TRACE(renderPhase, 5);
    pthread_mutex_unlock(&renderLock);
}

struct AnimateArgs { int32_t x, y, z, a, smoothratio; };

static void AnimateOnGameThread(void *p)
{
    auto const args = (AnimateArgs *)p;
    if (misterTrace)
        memcpy(misterTrace->rpcArgs, args, sizeof(misterTrace->rpcArgs));
    G_DoSpriteAnimations(args->x, args->y, args->z, args->a, args->smoothratio);
}

void MiSTer_RenderAnimateSprites(int32_t x, int32_t y, int32_t z, int32_t a, int32_t smoothratio)
{
    AnimateArgs args = { x, y, z, a, smoothratio };
    MiSTer_RenderCall(AnimateOnGameThread, &args);
}
''', 'RenderCall')
assert 'renderArgs' not in s, 'renderArgs left'
save(p, s)

# ---- game.cpp: the mirror's events on the game's thread ----
p, s = load('duke3d/src/game.cpp')
s = replace_once(s, '''void G_HandleMirror(int32_t x, int32_t y, int32_t z, fix16_t a, fix16_t q16horiz, int32_t smoothratio)
{
''', '''#ifdef MISTER_HYBRID
// The mirror's script events, from the renderer's thread: run by the game's thread
struct MirrorEvent { int event, spriteNum, playerNum, ret; };

static void G_MirrorEventOnGameThread(void *p)
{
    auto const e = (MirrorEvent *)p;
    e->ret = VM_OnEventWithReturn(e->event, e->spriteNum, e->playerNum, e->ret);
}

static int G_MirrorEvent(int event, int spriteNum, int playerNum, int ret)
{
    MirrorEvent e = { event, spriteNum, playerNum, ret };
    if (MiSTer_OnRenderThread())
        MiSTer_RenderCall(G_MirrorEventOnGameThread, &e);
    else
        G_MirrorEventOnGameThread(&e);
    return e.ret;
}
#else
# define G_MirrorEvent(event, spriteNum, playerNum, ret) VM_OnEventWithReturn(event, spriteNum, playerNum, ret)
#endif

void G_HandleMirror(int32_t x, int32_t y, int32_t z, fix16_t a, fix16_t q16horiz, int32_t smoothratio)
{
''', 'mirror event helper')
a = s.index('void G_HandleMirror(int32_t x')
b = s.index('static void G_ClearGotMirror()', a)
body = s[a:b]
n1 = body.count('VM_OnEvent(EVENT_RESETGOTPICS, -1, -1);')
n2 = body.count('VM_OnEventWithReturn(EVENT_DISPLAYROOMS, g_player[0].ps->i, 0, 0);')
assert (n1, n2) == (2, 1) or 'G_MirrorEvent(EVENT_RESETGOTPICS' in body, (n1, n2)
body = body.replace('VM_OnEvent(EVENT_RESETGOTPICS, -1, -1);', 'G_MirrorEvent(EVENT_RESETGOTPICS, -1, -1, 0);')
body = body.replace('VM_OnEventWithReturn(EVENT_DISPLAYROOMS, g_player[0].ps->i, 0, 0);', 'G_MirrorEvent(EVENT_DISPLAYROOMS, g_player[0].ps->i, 0, 0);')
s = s[:a] + body + s[b:]
assert 'VM_OnEvent' not in s[a:s.index('static void G_ClearGotMirror()', a)]
save(p, s)
print('patched')

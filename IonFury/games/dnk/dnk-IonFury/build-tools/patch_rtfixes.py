"""MiSTer, with the renderer's thread: guards and a crash trace.

- classicScanSector(): sectorborder[] holds 256 sectors to scan and was pushed
  to without a bound; a scan gone wrong (the world changing under the
  renderer) overran it. Full: the scan stops, logged once a run.
- A crash (SIGSEGV, SIGABRT, SIGBUS, SIGILL, SIGFPE) logs the thread it was on
  and a backtrace of return addresses (nm -nC resolves them), then dies as
  before (mister_port.cpp). Needs -funwind-tables (wsl_pgo.sh).
usage: patch_rtfixes.py <eduke32/source>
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

p, s = load('build/src/engine.cpp')
s = replace_once(s, '''                        if (mulscale5(tempint,tempint) <= (x2-x1)*(x2-x1)+(y2-y1)*(y2-y1))
                        {
                            sectorborder[sectorbordercnt++] = nextsectnum;
                            bitmap_set(gotsector, nextsectnum);
                        }
''', '''                        if (mulscale5(tempint,tempint) <= (x2-x1)*(x2-x1)+(y2-y1)*(y2-y1))
                        {
                            if (sectorbordercnt >= (int32_t)ARRAY_SIZE(sectorborder))
                            {
                                // a scan gone wrong (MiSTer: the world changing under the renderer) stops here
                                static int said;
                                if (!said++)
                                    LOG_F(ERROR, "!!sectorborder: %d sectors to scan from sector %d", sectorbordercnt, startsectnum);
                                return;
                            }
                            sectorborder[sectorbordercnt++] = nextsectnum;
                            bitmap_set(gotsector, nextsectnum);
                        }
''', 'sectorborder guard')
save(p, s)

p, s = load('duke3d/src/mister_port.cpp')
s = replace_once(s, '''static pthread_t renderThread;
static int renderThreadStarted;
''', '''// A crash: which thread, and the return addresses on its stack (nm -nC of
// the binary tells the functions), in the log before the game dies as before
#include <execinfo.h>
#include <signal.h>
#include <sys/syscall.h>

static pid_t crashGameTid;

static void CrashTrace(int sig)
{
    void *frames[48];
    int const n = backtrace(frames, ARRAY_SIZE(frames));
    char line[128];
    int len = snprintf(line, sizeof(line), "mister: signal %d on thread %ld (the game's thread is %ld), backtrace:\\n", sig,
                       (long)syscall(SYS_gettid), (long)crashGameTid);
    write(1, line, len);
    for (int i = 0; i < n; i++)
    {
        len = snprintf(line, sizeof(line), "  %p\\n", frames[i]);
        write(1, line, len);
    }
    signal(sig, SIG_DFL);
    raise(sig);
}

static void CrashTraceInstall(void)
{
    static int const sigs[] = { SIGSEGV, SIGABRT, SIGBUS, SIGILL, SIGFPE };

    crashGameTid = syscall(SYS_gettid);
    for (int s : sigs)
    {
        struct sigaction sa = {};
        sa.sa_handler = CrashTrace;
        sa.sa_flags = SA_RESETHAND;
        sigaction(s, &sa, NULL);
    }
}

static pthread_t renderThread;
static int renderThreadStarted;
''', 'crash trace')
s = replace_once(s, '''    if (!renderThreadStarted)
    {
        if (pthread_create(&renderThread, NULL, RenderMain, NULL) != 0)
''', '''    if (!renderThreadStarted)
    {
        CrashTraceInstall();
        if (pthread_create(&renderThread, NULL, RenderMain, NULL) != 0)
''', 'crash trace install')
save(p, s)
print('patched')

"""MiSTer, the renderer's thread: a 16 MB stack for it, and the crash trace on
an alternate signal stack on both threads, so that a crash with a bad stack
pointer (a stack overflow) is still reported.
usage: patch_rtfixes2.py <eduke32/source>
"""
import os, sys

root = sys.argv[1]
p = os.path.join(root, 'duke3d/src/mister_port.cpp')
s = open(p, encoding='utf-8').read()

def replace_once(s, old, new, what):
    if new in s:
        return s
    assert s.count(old) == 1, f'{what}: expected 1 occurrence, got {s.count(old)}'
    return s.replace(old, new)

s = replace_once(s, '''static void CrashTraceInstall(void)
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
''', '''// this thread's own stack for the handler: a crash with a bad stack pointer
// (a stack overflow) could not run it otherwise
static void CrashTraceStack(void)
{
    stack_t ss = {};
    ss.ss_size = 1 << 16;
    ss.ss_sp = Xmalloc(ss.ss_size);
    sigaltstack(&ss, NULL);
}

static void CrashTraceInstall(void)
{
    static int const sigs[] = { SIGSEGV, SIGABRT, SIGBUS, SIGILL, SIGFPE };

    crashGameTid = syscall(SYS_gettid);
    CrashTraceStack();
    for (int s : sigs)
    {
        struct sigaction sa = {};
        sa.sa_handler = CrashTrace;
        sa.sa_flags = SA_RESETHAND | SA_ONSTACK;
        sigaction(s, &sa, NULL);
    }
}
''', 'altstack')
s = replace_once(s, '''static void *RenderMain(void *)
{
    MH_PinThreadToCPU1();
''', '''static void *RenderMain(void *)
{
    MH_PinThreadToCPU1();
    CrashTraceStack();
''', 'render altstack')
s = replace_once(s, '''        if (pthread_create(&renderThread, NULL, RenderMain, NULL) != 0)
''', '''        pthread_attr_t attr;
        pthread_attr_init(&attr);
        pthread_attr_setstacksize(&attr, 16 << 20);
        if (pthread_create(&renderThread, &attr, RenderMain, NULL) != 0)
''', 'stack size')
open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('patched')

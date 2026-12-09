// ---- Where a crash happened ----
// backtrace() in a signal handler stops at the signal frame on ARM: this prints the
// faulting pc, lr and sp from the signal context (addr2line -e eduke32.debug -f -C -i)
// and hands the signal on to the default action (the launcher reports the exit code).
#include <signal.h>
#include <ucontext.h>
#include <unistd.h>
static void misterCrashHex(char *p, unsigned long v)
{
    static const char hex[] = "0123456789abcdef";
    for (int i = 7; i >= 0; i--) { p[i] = hex[v & 15]; v >>= 4; }
}
static void misterCrashHandler(int sig, siginfo_t *info, void *ctx)
{
    ucontext_t const *uc = (ucontext_t const *)ctx;
    char line[] = "mister crash: SIG???? pc 0x........ lr 0x........ sp 0x........ addr 0x........\n";
    char const *name = sig == SIGSEGV ? "SEGV" : sig == SIGFPE ? "FPE " : sig == SIGBUS ? "BUS " : sig == SIGILL ? "ILL " : "??  ";
    memcpy(line + 17, name, 4);
#if defined(__arm__)
    misterCrashHex(line + 27, uc->uc_mcontext.arm_pc);
    misterCrashHex(line + 41, uc->uc_mcontext.arm_lr);
    misterCrashHex(line + 55, uc->uc_mcontext.arm_sp);
#else
    (void)uc;
#endif
    misterCrashHex(line + 71, (unsigned long)info->si_addr);
    ssize_t w = write(2, line, sizeof(line) - 1);
    // the words on the stack that look like return addresses into the program (a
    // non-PIE build: its code is below 16 MB), for addr2line; the division helpers
    // of libgcc raise SIGFPE from inside libc, so pc and lr are in the libraries
#if defined(__arm__)
    {
        unsigned long const *sp = (unsigned long const *)uc->uc_mcontext.arm_sp;
        char word[] = "mister crash: stack 0x........\n";
        for (int i = 0; i < 512; i++)
        {
            unsigned long const v = sp[i];
            if (v >= 0x10000 && v < 0x1000000)
            {
                misterCrashHex(word + 22, v);
                w = write(2, word, sizeof(word) - 1);
            }
        }
    }
#endif
    (void)w;
    signal(sig, SIG_DFL);
    raise(sig);
}
void MiSTer_InstallCrashHandler(void)
{
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = misterCrashHandler;
    sa.sa_flags = SA_SIGINFO | SA_RESETHAND;
    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGFPE, &sa, NULL);
    sigaction(SIGBUS, &sa, NULL);
    sigaction(SIGILL, &sa, NULL);
}

// the id of the game picked (Games[].id, "" for one of the list by its GRP), for the
// games the engine treats specially; esc_key for Electric Highways (see screens.cpp)
char misterPickedId[32];
int32_t misterEscKey;


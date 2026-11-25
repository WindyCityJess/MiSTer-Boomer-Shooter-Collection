"""EDuke32 MiSTer (2026-11-19): where a crash happened, in the log. backtrace() from a signal
handler stops at the signal frame on ARM, so a handler of our own (SA_SIGINFO) prints the
faulting program counter, link register and stack pointer from the signal context:
  mister crash: SIGFPE  pc 0x........ lr 0x........ sp 0x........ addr 0x........
and then every word on the stack that looks like a return address into the program (a
non-PIE build: its code is below 16 MB), one per line, as "mister crash: stack 0x........":
the division helpers of libgcc raise SIGFPE from inside libc, so pc and lr alone say nothing
(that is how the Electric Highways SIGFPE was found: addr2line -e eduke32.debug -f -C <words>
listed dukeConsoleGetColumnWidth). Then the signal goes on to the default action.
Installed at the top of MiSTer_SelectGroup() (after the logger installed its own: ours runs
first). usage: patch_sigpc.py <eduke32 tree>  (idempotent)"""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'source/duke3d/src/mister_port.cpp'); s = open(p, encoding='utf-8', newline='').read()
LF, CRLF = chr(10), chr(13) + chr(10)
crlf = CRLF in s
HANDLER = r'''// ---- Where a crash happened ----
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
'''
if '// ---- Where a crash happened ----' not in s:
    old = '#define MAX_GAMES 16' + LF
    new = old + LF + HANDLER
    if crlf: old, new = old.replace(LF, CRLF), new.replace(LF, CRLF)
    assert s.count(old) == 1, 'MAX_GAMES line not found'
    s = s.replace(old, new)
CALL = 'grpfile_t const *MiSTer_SelectGroup(void)' + LF + '{' + LF + '    MiSTer_InstallCrashHandler();   // after the logger installed its own: ours runs first' + LF
if (CALL.replace(LF, CRLF) if crlf else CALL) not in s:
    old = 'grpfile_t const *MiSTer_SelectGroup(void)' + LF + '{' + LF
    new = CALL
    if crlf: old, new = old.replace(LF, CRLF), new.replace(LF, CRLF)
    assert s.count(old) == 1, 'MiSTer_SelectGroup not found'
    s = s.replace(old, new)
open(p, 'w', encoding='utf-8', newline='').write(s); print('crash handler OK')

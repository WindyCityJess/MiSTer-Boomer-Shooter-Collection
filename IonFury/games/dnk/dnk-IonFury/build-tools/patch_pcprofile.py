"""EDuke32 MiSTer (WindyCityJess, written with AI assistance, 2026-12-04; the perf goal): a sampling profiler of the
program counter. The CON and world-phase profilers read the clock per actor, and on the SS1 a clock read is a system
call (1.3 us, more in its wake), so they slowed Electric Highways by a third and could not say where its tic goes.
This one costs nothing per actor: with MISTER_HYBRID_PCPROFILE=1 a SIGPROF every millisecond of CPU time puts the
program counter into a histogram of 128-byte buckets over the text segment, and every 2 s the log gets the top
buckets:
  mister pc: 1990 samples (12 outside): 2a3f80:310 1b2c00:120 ...
resolved afterwards with the cross addr2line against the unstripped binary (wsl_duke.sh debug -> eduke32.debug):
  arm-linux-gnueabihf-addr2line -f -e eduke32.debug 0x2a3f80 ...
usage: patch_pcprofile.py <eduke32 tree>  (idempotent; after patch_conprofile.py)"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel); s = open(p, encoding='utf-8', newline='').read(); crlf = '\r\n' in s; n = 0
    for old, new in pairs:
        if crlf: old, new = old.replace('\n', '\r\n'), new.replace('\n', '\r\n')
        if new in s: continue
        assert s.count(old) == 1, f'{rel}: {old[:70]!r} x{s.count(old)}'
        s = s.replace(old, new); n += 1
    if n: open(p, 'w', encoding='utf-8', newline='').write(s)
    print(rel, 'patched' if n else 'already')

PROFILER = r'''
// A sampling profiler of the program counter (MISTER_HYBRID_PCPROFILE=1; patch_pcprofile.py, 2026-12-04): SIGPROF
// every millisecond of the process's CPU time, the PC into a histogram of 128-byte buckets over the text segment,
// the top buckets in the log every 2 s, for addr2line against the unstripped binary. Nothing per actor.
#include <sys/time.h>
static uint32_t *pcHist;
static uintptr_t pcBase, pcEnd;
static volatile uint32_t pcSamples, pcOutside;
extern "C" char __executable_start, etext;
static void MiSTer_PcHandler(int, siginfo_t *, void *ucv)
{
    ucontext_t *uc = (ucontext_t *)ucv;
    uintptr_t const pc = uc->uc_mcontext.arm_pc;
    if (pc >= pcBase && pc < pcEnd) pcHist[(pc - pcBase) >> 7]++; else pcOutside++;
    pcSamples++;
}
void MiSTer_PcProfileTick(void)
{
    static int state = -1;
    if (state < 0)
    {
        state = (getenv("MISTER_HYBRID_PCPROFILE") && atoi(getenv("MISTER_HYBRID_PCPROFILE"))) ? 1 : 0;
        if (!state) return;
        pcBase = (uintptr_t)&__executable_start; pcEnd = (uintptr_t)&etext;
        pcHist = (uint32_t *)calloc(((pcEnd - pcBase) >> 7) + 1, sizeof(uint32_t));
        struct sigaction sa; memset(&sa, 0, sizeof sa);
        sa.sa_sigaction = MiSTer_PcHandler; sa.sa_flags = SA_SIGINFO | SA_RESTART;
        sigaction(SIGPROF, &sa, nullptr);
        struct itimerval it; it.it_interval.tv_sec = 0; it.it_interval.tv_usec = 1000; it.it_value = it.it_interval;
        setitimer(ITIMER_PROF, &it, nullptr);
        LOG_F(INFO, "mister pc: sampling the program counter every ms of CPU, text %p..%p", (void *)pcBase, (void *)pcEnd);
        return;
    }
    if (!state) return;
    static uint32_t last;
    uint32_t const now = timerGetTicks();
    if (now - last < 2000) return;
    last = now;
    size_t const n = ((pcEnd - pcBase) >> 7) + 1;
    char buf[1024];
    int len = Bsnprintf(buf, sizeof buf, "mister pc: %u samples (%u outside the text):", pcSamples, pcOutside);
    for (int k = 0; k < 16 && len < (int)sizeof buf - 24; k++)
    {
        size_t best = 0; uint32_t bv = 0;
        for (size_t i = 0; i < n; i++) if (pcHist[i] > bv) { bv = pcHist[i]; best = i; }
        if (!bv) break;
        len += Bsnprintf(buf + len, sizeof buf - len, " %x:%u", (unsigned)(pcBase + (best << 7)), bv);
        pcHist[best] = 0;
    }
    LOG_F(INFO, "%s", buf);
    memset(pcHist, 0, n * sizeof(uint32_t));
    pcSamples = pcOutside = 0;
}
'''
edit('source/duke3d/src/mister_port.cpp', [
    ('''void MiSTer_RenderPoll(void)
{''', PROFILER + '''
void MiSTer_RenderPoll(void)
{'''),
])
edit('source/duke3d/src/game.cpp', [
    ('''            extern void MiSTer_ConProfileLog(double updateMs, double frameMs);
            MiSTer_ConProfileLog(g_gameUpdateAvgTime, (double)g_lastFrameDuration * 1000.0 / (double)timerGetNanoTickRate());
''', '''            extern void MiSTer_ConProfileLog(double updateMs, double frameMs);
            MiSTer_ConProfileLog(g_gameUpdateAvgTime, (double)g_lastFrameDuration * 1000.0 / (double)timerGetNanoTickRate());
            extern void MiSTer_PcProfileTick(void);
            MiSTer_PcProfileTick();
'''),
])
print('PC profiler OK')

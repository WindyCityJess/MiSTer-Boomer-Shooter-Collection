"""Corridor 8, debug builds only (C8DEBUG=1 q_c8full.sh): a trap in jfaudiolib's multivoc.c for the
crash of 2026-12-14 on les2 (the audio thread called MV_CallBackFunc = garbage; it lies right after
VoicePool, so the voice lists were probably corrupted). MV_Trap_Check() verifies the callback pointer
and both voice lists (every node a voice of MV_Voices or the list head, next->prev == node), and the
lock records which thread holds it. Checked at every lock and unlock and before and after each mix
(MV_ServiceVoc). On the first fault it writes what it found, the thread, and the last 64 lock events
(thread, caller address) to stderr, then aborts: the crash handler adds the backtrace.
usage: patch_c8mvtrap.py <tree>
WindyCityJess, 2026-12-14, developed with the assistance of AI."""
import os, sys
p = os.path.join(sys.argv[1], 'jfaudiolib', 'src', 'multivoc.c')
s = open(p, encoding='latin1', newline='').read()
crlf = '\r\n' in s
s = s.replace('\r\n', '\n')   # multivoc.c has CRLF line ends

def sub(old, new, count=1):
    global s
    n = s.count(old)
    if n != count:
        sys.exit('patch_c8mvtrap: %d matches (want %d) for %r' % (n, count, old[:60]))
    s = s.replace(old, new)

trap = r'''
/* ---- debug trap (patch_c8mvtrap.py, 2026-12-14) ---- */
#include <unistd.h>
#include <sys/syscall.h>
#include <stdlib.h>
static int MV_MaxVoices_trap;
static void ( *MV_Trap_cb )( unsigned int );
static volatile int MV_Trap_owner, MV_Trap_tripped;
static struct { int tid, depth; void *caller; char what; } MV_Trap_ev[64];
static volatile unsigned MV_Trap_n;
static int MV_Trap_tid(void) { return (int)syscall(SYS_gettid); }
static void MV_Trap_note(char what, void *caller, int depth)
{
   unsigned i = MV_Trap_n++ & 63;
   MV_Trap_ev[i].tid = MV_Trap_tid(); MV_Trap_ev[i].depth = depth;
   MV_Trap_ev[i].caller = caller; MV_Trap_ev[i].what = what;
}
static void MV_Trap_fail(const char *where, const char *why, const void *a, const void *b)
{
   unsigned i, k;
   if (MV_Trap_tripped++) return;
   fprintf(stderr, "MVTRAP %s: %s (%p %p) thread %d lockdepth-owner %d cb %p want %p voices %p x%d\n",
      where, why, a, b, MV_Trap_tid(), MV_Trap_owner, (void *)MV_CallBackFunc, (void *)MV_Trap_cb,
      (void *)MV_Voices, MV_MaxVoices_trap);
   for (k = 0; k < 64; k++) {
      i = (MV_Trap_n + k) & 63;
      if (MV_Trap_ev[i].what)
         fprintf(stderr, "MVTRAP ev %c thread %d depth %d caller %p\n", MV_Trap_ev[i].what,
            MV_Trap_ev[i].tid, MV_Trap_ev[i].depth, MV_Trap_ev[i].caller);
   }
   fflush(stderr);
   abort();
}
static int MV_Trap_isnode(VoiceNode *v, VoiceNode *head)
{
   if (v == head) return 1;
   if (MV_Voices == NULL || v < MV_Voices || v >= MV_Voices + MV_MaxVoices_trap) return 0;
   return ((char *)v - (char *)MV_Voices) % sizeof(VoiceNode) == 0;
}
static void MV_Trap_list(const char *where, VoiceNode *head, const char *name)
{
   VoiceNode *v = head;
   int n = 0;
   do {
      if (!MV_Trap_isnode(v->next, head)) MV_Trap_fail(where, name, v, v->next);
      if (v->next->prev != v) MV_Trap_fail(where, name, v, v->next->prev);
      v = v->next;
      if (++n > MV_MaxVoices_trap + 2) MV_Trap_fail(where, "list loop", head, v);
   } while (v != head);
}
static void MV_Trap_Check(const char *where)
{
   if (MV_Voices == NULL || MV_Trap_tripped) return;
   if (MV_CallBackFunc != MV_Trap_cb) MV_Trap_fail(where, "callback changed", (void *)MV_CallBackFunc, (void *)MV_Trap_cb);
   MV_Trap_list(where, (VoiceNode *)&VoiceList, "VoiceList");
   MV_Trap_list(where, (VoiceNode *)&VoicePool, "VoicePool");
}
/* ---- end of the trap ---- */
'''

# the trap goes after the lists' definitions (VoiceList, VoicePool) and before the lock functions
sub('static int lockdepth = 0;\n', trap + 'static int lockdepth = 0;\n')
sub('''   if (lockdepth++ > 0) {
      return 0;
   }
   SoundDriver_PCM_Lock();
   return 0;''', '''   if (lockdepth > 0 && MV_Trap_owner != MV_Trap_tid()) {
      MV_Trap_fail("DisableInterrupts", "lock held by another thread", (void *)(long)MV_Trap_owner, __builtin_return_address(0));
   }
   MV_Trap_note('L', __builtin_return_address(0), lockdepth);
   if (lockdepth++ > 0) {
      return 0;
   }
   SoundDriver_PCM_Lock();
   MV_Trap_owner = MV_Trap_tid();
   MV_Trap_Check("lock");
   return 0;''')
sub('''   if (--lockdepth > 0) {
      return;
   }
   SoundDriver_PCM_Unlock();''', '''   MV_Trap_note('U', __builtin_return_address(0), lockdepth);
   if (lockdepth == 1) {
      MV_Trap_Check("unlock");
      MV_Trap_owner = 0;
   }
   if (--lockdepth > 0) {
      return;
   }
   SoundDriver_PCM_Unlock();''')
# around the mix (audio thread, the driver holds the lock)
sub('''   // Play any waiting voices
   //flags = DisableInterrupts();
''', '''   // Play any waiting voices
   //flags = DisableInterrupts();
   MV_Trap_note('S', __builtin_return_address(0), lockdepth);
   MV_Trap_Check("service start");
''')
sub('''   //RestoreInterrupts(flags);
   }


/*---------------------------------------------------------------------
   Function: MV_GetNextVOCBlock''', '''   //RestoreInterrupts(flags);
   MV_Trap_Check("service end");
   }


/*---------------------------------------------------------------------
   Function: MV_GetNextVOCBlock''')
# remember the callback and the voice count
sub('   MV_CallBackFunc = function;', '   MV_CallBackFunc = function;\n   MV_Trap_cb = function;')
sub('   MV_Voices = ( VoiceNode * )ptr;', '   MV_Voices = ( VoiceNode * )ptr;\n   MV_MaxVoices_trap = Voices;')
open(p, 'w', encoding='latin1', newline='').write(s.replace('\n', '\r\n') if crlf else s)
print('patch_c8mvtrap: done')

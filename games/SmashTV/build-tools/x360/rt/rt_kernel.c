// rt_kernel.c: the Xbox 360 system functions the translated program needs for itself: memory, threads, events
// and timers, critical sections, thread-local slots, files, strings and formatted text, the clock.
// One host thread per guest thread; only the holder of rt_gil runs guest code, and every wait gives the lock up
// (pthread_cond_wait on rt_wake), so the guest's own locking is never raced by the host's.
// MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
#include "rt.h"
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <stdarg.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define STATUS_SUCCESS 0u
#define STATUS_TIMEOUT 0x102u
#define STATUS_NO_SUCH_FILE 0xC000000Fu
#define STATUS_END_OF_FILE 0xC0000011u
#define STATUS_OBJECT_NAME_NOT_FOUND 0xC0000034u
#define STATUS_INVALID_HANDLE 0xC0000008u

// ---------------------------------------------------------------- memory
static uint32_t virtual_next = 0x83000000u, physical_next = 0xA8000000u;

static uint32_t stacks[64];             // the guest threads' stacks (0x40000 each), for rt_state.c
static unsigned stack_count;
int rt_kernel_is_stack(uint32_t address) {
    for (unsigned i = 0; i < stack_count; i++) if (address >= stacks[i] && address < stacks[i] + 0x40000u) return 1;
    return 0;
}

void rt_kernel_memory(uint32_t* virtual_used, uint32_t* physical_used) { *virtual_used = virtual_next; *physical_used = physical_next; }

uint32_t rt_alloc_virtual(uint32_t size, uint32_t align) {
    if (align < 16) align = 16;
    uint32_t at = (virtual_next + align - 1) & ~(align - 1);
    if (at + size > 0x88000000u) rt_fatal("the virtual heap (80 MB) is full");
    virtual_next = at + size;
    return at;
}

uint32_t rt_alloc_physical(uint32_t size, uint32_t align) {
    if (align < 4096) align = 4096;
    uint32_t at = (physical_next + align - 1) & ~(align - 1);
    if (at + size > 0xAE000000u) rt_fatal("the physical heap (96 MB) is full");
    physical_next = at + size;
    return at;
}

static void NtAllocateVirtualMemory(PPC* s) {
    uint32_t base = M32(A(0)), size = M32(A(1));
    if (!base) {
        size = (size + 0xFFFF) & ~0xFFFFu;
        base = rt_alloc_virtual(size, 0x10000);
    }
    W32(A(0), base);
    W32(A(1), size);
    RET(STATUS_SUCCESS);
}
static void NtFreeVirtualMemory(PPC* s) { RET(STATUS_SUCCESS); }
static void NtQueryVirtualMemory(PPC* s) {
    uint32_t info = A(1), base = A(0) & ~0xFFFu;
    W32(info, base); W32(info + 4, base & ~0xFFFFu); W32(info + 8, 4); W32(info + 12, 0x10000); W32(info + 16, 0x1000);
    W32(info + 20, 4); W32(info + 24, 0x20000);
    RET(STATUS_SUCCESS);
}
static void MmAllocatePhysicalMemoryEx(PPC* s) { RET(rt_alloc_physical(A(1), A(5))); }
static void MmFreePhysicalMemory(PPC* s) { RET(0); }
static void MmGetPhysicalAddress(PPC* s) { RET(A(0) & 0x1FFFFFFFu); }
static void MmQueryStatistics(PPC* s) {
    uint32_t p = A(0);
    W32(p + 4, 0x1E000); W32(p + 8, 0x1000); W32(p + 12, 0x10000); W32(p + 16, 0x20000000); W32(p + 20, 0x01000000);
    W32(p + 24, 0x8000);
    RET(STATUS_SUCCESS);
}
static void XamAlloc(PPC* s) { W32(A(2), rt_alloc_virtual(A(1), 16)); RET(0); }
static void XamFree(PPC* s) { RET(0); }

// ---------------------------------------------------------------- objects and handles
enum { OBJ_FREE, OBJ_EVENT, OBJ_THREAD, OBJ_FILE, OBJ_TIMER, OBJ_OTHER };
typedef struct {
    int type, manual, signaled, directory;
    FILE* file;
    uint64_t size, due_ns, period_ns;
    GuestThread* thread;
    char* path;
} Object;
#define MAX_OBJECTS 1024
static Object objects[MAX_OBJECTS];

static uint32_t new_handle(int type) {
    for (int i = 1; i < MAX_OBJECTS; i++)
        if (objects[i].type == OBJ_FREE) {
            memset(&objects[i], 0, sizeof objects[i]);
            objects[i].type = type;
            return 0xF8000000u + (uint32_t)i * 4;
        }
    rt_fatal("out of handles");
    return 0;
}
uint32_t rt_new_plain_handle(void) { return new_handle(OBJ_OTHER); }
static Object* object_of(uint32_t handle) {
    uint32_t i = (handle - 0xF8000000u) / 4;
    return (handle >= 0xF8000004u && i < MAX_OBJECTS && objects[i].type != OBJ_FREE) ? &objects[i] : NULL;
}

// a wait: until ready() says so or the time is over; rt_gil is given up meanwhile
static uint64_t deadline_of(uint32_t timeout_ptr) {       // 0: no end
    if (!timeout_ptr) return 0;
    int64_t t = (int64_t)M64(timeout_ptr);
    if (t >= 0) return rt_now_ns() + 1;                   // an absolute time: taken as "now" (not used by this program's waits)
    return rt_now_ns() + (uint64_t)(-t) * 100;
}
static int wait_until(int (*ready)(void*), void* arg, uint64_t deadline) {
    for (int first = 1;; first = 0) {
        if (ready(arg)) return 1;
        if (first) pthread_cond_signal(&rt_gpu_wake);      // what this thread waits for may come out of the command stream
        uint64_t now = rt_now_ns();
        if (deadline && now >= deadline) return 0;
        // until the wait's own end or the next timer that is due, whichever is first (a change of an object wakes
        // at once); with neither, a second. Looking every 4 ms regardless, as before, woke every waiting thread
        // 250 times a second, each time through the one lock: on the MiSTer a visible part of the profile.
        uint64_t until = now + 1000000000ull;
        if (deadline && deadline < until) until = deadline;
        for (int i = 0; i < MAX_OBJECTS; i++)
            if (objects[i].type == OBJ_TIMER && objects[i].due_ns > now && objects[i].due_ns < until) until = objects[i].due_ns;
        // (a timer already due is this wait's own business only if it waits for it, and then ready() has said so)
        struct timespec ts;
        clock_gettime(CLOCK_REALTIME, &ts);
        uint64_t real = (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec + (until - now);
        ts.tv_sec = (time_t)(real / 1000000000ull);
        ts.tv_nsec = (long)(real % 1000000000ull);
        pthread_cond_timedwait(&rt_wake, &rt_gil, &ts);
    }
}

static int object_ready(void* arg) {
    Object* o = arg;
    if (o->type == OBJ_TIMER && o->due_ns && rt_now_ns() >= o->due_ns) {
        o->signaled = 1;
        o->due_ns = o->period_ns ? o->due_ns + o->period_ns : 0;
    }
    if (o->type == OBJ_THREAD) return o->thread->exited;
    if (o->type == OBJ_FILE || o->type == OBJ_OTHER) return 1;
    if (!o->signaled) return 0;
    if (!o->manual) o->signaled = 0;
    return 1;
}

static void NtCreateEvent(PPC* s) {
    uint32_t h = new_handle(OBJ_EVENT);
    object_of(h)->manual = A(2) == 0;
    object_of(h)->signaled = A(3) != 0;
    W32(A(0), h);
    RET(STATUS_SUCCESS);
}
static void NtSetEvent(PPC* s) {
    Object* o = object_of(A(0));
    if (!o) { RET(STATUS_INVALID_HANDLE); return; }
    if (A(1)) W32(A(1), (uint32_t)o->signaled);
    o->signaled = 1;
    pthread_cond_broadcast(&rt_wake);
    RET(STATUS_SUCCESS);
}
static void NtClearEvent(PPC* s) {
    Object* o = object_of(A(0));
    if (o) o->signaled = 0;
    RET(o ? STATUS_SUCCESS : STATUS_INVALID_HANDLE);
}
static void NtCreateTimer(PPC* s) {
    uint32_t h = new_handle(OBJ_TIMER);
    object_of(h)->manual = A(2) == 0;
    W32(A(0), h);
    RET(STATUS_SUCCESS);
}
static void NtSetTimerEx(PPC* s) {
    Object* o = object_of(A(0));
    if (!o) { RET(STATUS_INVALID_HANDLE); return; }
    int64_t due = (int64_t)M64(A(1));
    o->signaled = 0;
    o->due_ns = rt_now_ns() + (due < 0 ? (uint64_t)(-due) * 100 : 1);
    o->period_ns = (uint64_t)A(6) * 1000000ull;
    pthread_cond_broadcast(&rt_wake);
    RET(STATUS_SUCCESS);
}
static void NtCancelTimer(PPC* s) {
    Object* o = object_of(A(0));
    if (o) o->due_ns = 0;
    RET(STATUS_SUCCESS);
}
static void NtWaitForSingleObjectEx(PPC* s) {
    Object* o = object_of(A(0));
    if (!o) { RET(STATUS_INVALID_HANDLE); return; }
    RET(wait_until(object_ready, o, deadline_of(A(3))) ? STATUS_SUCCESS : STATUS_TIMEOUT);
}
static void NtClose(PPC* s) {
    Object* o = object_of(A(0));
    if (o && o->type != OBJ_THREAD) {
        if (o->file) fclose(o->file);
        free(o->path);
        o->type = OBJ_FREE;
    }
    RET(STATUS_SUCCESS);
}
static void NtDuplicateObject(PPC* s) { if (A(1)) W32(A(1), A(0)); RET(STATUS_SUCCESS); }
static void ObDereferenceObject(PPC* s) { RET(0); }

// kernel objects kept in guest memory (a dispatcher header: type at +0, the signal state at +4)
static int guest_object_ready(void* arg) {
    uint32_t p = (uint32_t)(uintptr_t)arg;
    if (!M32(p + 4)) return 0;
    if (M8(p) == 1) W32(p + 4, 0);          // a synchronization event resets itself
    return 1;
}
static void KeWaitForSingleObject(PPC* s) {
    RET(wait_until(guest_object_ready, (void*)(uintptr_t)A(0), deadline_of(A(4))) ? STATUS_SUCCESS : STATUS_TIMEOUT);
}
static void KeSetEvent(PPC* s) {
    uint32_t before = M32(A(0) + 4);
    W32(A(0) + 4, 1);
    pthread_cond_broadcast(&rt_wake);
    RET(before);
}
static void KeResetEvent(PPC* s) {
    uint32_t before = M32(A(0) + 4);
    W32(A(0) + 4, 0);
    RET(before);
}

// ---------------------------------------------------------------- threads
static unsigned thread_count = 1;

// a guest thread's stack and processor block; the host thread that calls this runs it from here on
void rt_prepare_thread(GuestThread* t) {
    rt_thread = t;
    if (rt_thread_count < 64) rt_threads[rt_thread_count++] = t;
    PPC* s = &t->state;
    uint32_t stack = rt_alloc_virtual(0x40000, 0x10000);
    if (stack_count < 64) stacks[stack_count++] = stack;
    t->pcr = rt_alloc_virtual(0x3000, 0x1000);
    W32(t->pcr, t->pcr + 0x2000);               // the static thread-local block
    W32(t->pcr + 0x100, t->pcr + 0x1000);       // the current thread's block
    W32(t->pcr + 0x1000 + 0x14C, t->id);        // its id
    s->r[1] = stack + 0x40000 - 0x100;
    s->r[13] = t->pcr;
}

void rt_start_thread(GuestThread* t) {
    rt_prepare_thread(t);
    PPC* s = &t->state;
    uint32_t entry = t->start;
    if (t->startup) {                           // the program's own thread start-up routine, given the routine and its argument
        s->r[3] = t->start;
        s->r[4] = t->context;
        entry = t->startup;
    } else {
        s->r[3] = t->context;
    }
    ppc_call(s, entry);
    t->exited = 1;
    pthread_cond_broadcast(&rt_wake);
}

static void* host_thread(void* arg) {
    pthread_mutex_lock(&rt_gil);
    rt_start_thread(arg);
    pthread_mutex_unlock(&rt_gil);
    return NULL;
}

static void ExCreateThread(PPC* s) {
    GuestThread* t = calloc(1, sizeof *t);
    t->id = ++thread_count;
    t->startup = A(3);
    t->start = A(4);
    t->context = A(5);
    uint32_t h = new_handle(OBJ_THREAD);
    object_of(h)->thread = t;
    t->handle = h;
    if (A(0)) W32(A(0), h);
    if (A(2)) W32(A(2), t->id);
    fprintf(stderr, "rt: thread %u created: routine %08x, argument %08x, start-up %08x\n", t->id, t->start, t->context, t->startup);
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, 8u << 20);
    pthread_create(&t->host, &attr, host_thread, t);
    RET(STATUS_SUCCESS);
}
static void ExTerminateThread(PPC* s) {
    (void)s;
    rt_thread->exited = 1;
    pthread_cond_broadcast(&rt_wake);
    pthread_mutex_unlock(&rt_gil);
    pthread_exit(NULL);
}
static void KeDelayExecutionThread(PPC* s) {
    int64_t t = (int64_t)M64(A(2));
    uint64_t end = rt_now_ns() + (t < 0 ? (uint64_t)(-t) * 100 : 0);
    pthread_mutex_unlock(&rt_gil);
    for (;;) {
        uint64_t now = rt_now_ns();
        if (now >= end) break;
        struct timespec ts = {(time_t)((end - now) / 1000000000ull), (long)((end - now) % 1000000000ull)};
        nanosleep(&ts, NULL);
    }
    sched_yield();
    pthread_mutex_lock(&rt_gil);
    RET(STATUS_SUCCESS);
}
static void NtYieldExecution(PPC* s) { rt_yield(); RET(STATUS_SUCCESS); }
static void KeSetBasePriorityThread(PPC* s) { RET(0); }
static void nothing(PPC* s) { RET(0); }
static void KeGetCurrentProcessType(PPC* s) { RET(1); }
static void KfAcquireSpinLock(PPC* s) { RET(0); }

// thread-local slots
static uint32_t tls_used = 0;
static void KeTlsAlloc(PPC* s) { RET(tls_used < 64 ? tls_used++ : 0xFFFFFFFFu); }
static void KeTlsFree(PPC* s) { RET(1); }
static void KeTlsGetValue(PPC* s) { RET(A(0) < 64 ? rt_thread->tls[A(0)] : 0); }
static void KeTlsSetValue(PPC* s) { if (A(0) < 64) rt_thread->tls[A(0)] = A(1); RET(1); }

// critical sections: the guest's structure (lock count at +0x10, recursion at +0x14, owner at +0x18)
static void RtlInitializeCriticalSection(PPC* s) {
    uint32_t cs = A(0);
    memset(HOSTP(cs), 0, 0x1C);
    W32(cs + 0x10, 0xFFFFFFFFu);
    RET(STATUS_SUCCESS);
}
static unsigned cs_waiters;      // threads waiting for some critical section: only then a release wakes anybody
static void RtlEnterCriticalSection(PPC* s) {
    uint32_t cs = A(0), me = rt_thread->id;
    if (M32(cs + 0x18) == me) { W32(cs + 0x14, M32(cs + 0x14) + 1); RET(0); return; }
    while (M32(cs + 0x18) != 0) {
        ++cs_waiters;
        pthread_cond_wait(&rt_cs_wake, &rt_gil);
        --cs_waiters;
    }
    W32(cs + 0x18, me);
    W32(cs + 0x14, 1);
    RET(0);
}
static void RtlTryEnterCriticalSection(PPC* s) {
    uint32_t cs = A(0), me = rt_thread->id;
    if (M32(cs + 0x18) == me) { W32(cs + 0x14, M32(cs + 0x14) + 1); RET(1); return; }
    if (M32(cs + 0x18)) { RET(0); return; }
    W32(cs + 0x18, me);
    W32(cs + 0x14, 1);
    RET(1);
}
static void RtlLeaveCriticalSection(PPC* s) {
    uint32_t cs = A(0), n = M32(cs + 0x14);
    if (n <= 1) {
        W32(cs + 0x14, 0);
        W32(cs + 0x18, 0);
        if (cs_waiters) pthread_cond_broadcast(&rt_cs_wake);
    } else {
        W32(cs + 0x14, n - 1);
    }
    RET(0);
}

// ---------------------------------------------------------------- the clock
static void KeQueryPerformanceFrequency(PPC* s) { RET(50000000u); }
static void KeQuerySystemTime(PPC* s) {
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    W64(A(0), ((uint64_t)ts.tv_sec + 11644473600ull) * 10000000ull + (uint64_t)ts.tv_nsec / 100);
}

// ---------------------------------------------------------------- strings
static uint32_t guest_strlen(uint32_t p) { uint32_t n = 0; while (M8(p + n)) n++; return n; }
static void RtlInitAnsiString(PPC* s) {
    uint32_t n = A(1) ? guest_strlen(A(1)) : 0;
    W16(A(0), n); W16(A(0) + 2, A(1) ? n + 1 : 0); W32(A(0) + 4, A(1));
}
static void RtlInitUnicodeString(PPC* s) {
    uint32_t n = 0;
    if (A(1)) while (M16(A(1) + n * 2)) n++;
    W16(A(0), n * 2); W16(A(0) + 2, A(1) ? n * 2 + 2 : 0); W32(A(0) + 4, A(1));
}
static void RtlFreeAnsiString(PPC* s) { RET(0); }
static void RtlMultiByteToUnicodeN(PPC* s) {       // (wide, max bytes, written*, narrow, narrow bytes)
    uint32_t n = A(4) < A(1) / 2 ? A(4) : A(1) / 2;
    for (uint32_t i = 0; i < n; i++) W16(A(0) + i * 2, M8(A(3) + i));
    if (A(2)) W32(A(2), n * 2);
    RET(STATUS_SUCCESS);
}
static void RtlUnicodeToMultiByteN(PPC* s) {       // (narrow, max bytes, written*, wide, wide bytes)
    uint32_t n = A(4) / 2 < A(1) ? A(4) / 2 : A(1);
    for (uint32_t i = 0; i < n; i++) W8(A(0) + i, (uint8_t)M16(A(3) + i * 2));
    if (A(2)) W32(A(2), n);
    RET(STATUS_SUCCESS);
}
static void RtlUnicodeStringToAnsiString(PPC* s) {  // (ansi string*, unicode string*, allocate)
    uint32_t n = M16(A(1)) / 2, src = M32(A(1) + 4), dst = M32(A(0) + 4);
    if (A(2)) { dst = rt_alloc_virtual(n + 1, 16); W32(A(0) + 4, dst); W16(A(0) + 2, n + 1); }
    for (uint32_t i = 0; i < n; i++) W8(dst + i, (uint8_t)M16(src + i * 2));
    W8(dst + n, 0);
    W16(A(0), n);
    RET(STATUS_SUCCESS);
}
static void RtlCompareMemoryUlong(PPC* s) {
    uint32_t n = 0;
    while (n + 4 <= A(1) && M32(A(0) + n) == A(2)) n += 4;
    RET(n);
}
static void RtlFillMemoryUlong(PPC* s) { for (uint32_t i = 0; i + 4 <= A(1); i += 4) W32(A(0) + i, A(2)); }
static void RtlNtStatusToDosError(PPC* s) {
    uint32_t st = A(0);
    RET(st == 0 ? 0 : st == STATUS_OBJECT_NAME_NOT_FOUND || st == STATUS_NO_SUCH_FILE ? 2 : st == STATUS_END_OF_FILE ? 38 : 317);
}

// formatted text with the guest's arguments: next() hands out one 64-bit argument slot after the other
typedef struct { PPC* s; uint32_t list; int index; } ArgSource;
static uint64_t next_arg(ArgSource* a) {
    if (a->list) { uint64_t v = M64(a->list); a->list += 8; return v; }
    int i = a->index++;
    if (i < 8) return a->s->r[3 + i];
    return M64((uint32_t)a->s->r[1] + 0x54 + (uint32_t)(i - 8) * 8);
}
static size_t guest_format(char* out, size_t size, const char* fmt, ArgSource* a, int wide) {
    size_t n = 0;
#define PUT(c) do { if (n + 1 < size) out[n] = (char)(c); n++; } while (0)
    for (const char* p = fmt; *p; p++) {
        if (*p != '%') { PUT(*p); continue; }
        char spec[32], text[512];
        size_t k = 0;
        spec[k++] = '%';
        p++;
        while (*p && strchr("-+ #0123456789.", *p) && k < 20) spec[k++] = *p++;
        if (*p == '*') { k += (size_t)snprintf(spec + k, 12, "%d", (int)next_arg(a)); p++; }
        int longlong = 0, lng = 0;
        if (!strncmp(p, "I64", 3)) { longlong = 1; p += 3; }
        while (*p == 'l' || *p == 'h' || *p == 'L' || *p == 'w') { if (*p == 'l') { if (lng) longlong = 1; lng = 1; } if (*p == 'w') lng = 1; p++; }
        char c = *p;
        if (!c) break;
        if (c == '%') { PUT('%'); continue; }
        if (c == 's' || c == 'S') {
            uint32_t sp = (uint32_t)next_arg(a);
            int is_wide = (c == 'S') != (wide || lng);
            spec[k++] = 's'; spec[k] = 0;
            char str[400];
            size_t m = 0;
            if (!sp) { strcpy(str, "(null)"); }
            else {
                for (; m < sizeof str - 1; m++) {
                    unsigned ch = is_wide ? M16(sp + (uint32_t)m * 2) : M8(sp + (uint32_t)m);
                    if (!ch) break;
                    str[m] = (char)ch;
                }
                str[m] = 0;
            }
            snprintf(text, sizeof text, spec, str);
        } else if (strchr("dixXuc", c)) {
            if (longlong) { spec[k++] = 'l'; spec[k++] = 'l'; }
            spec[k++] = c; spec[k] = 0;
            uint64_t v = next_arg(a);
            if (longlong) snprintf(text, sizeof text, spec, (long long)v);
            else if (c == 'd' || c == 'i') snprintf(text, sizeof text, spec, (int)(int32_t)v);
            else snprintf(text, sizeof text, spec, (unsigned)(uint32_t)v);
        } else if (strchr("feEgG", c)) {
            spec[k++] = c; spec[k] = 0;
            uint64_t v = next_arg(a);
            double d;
            memcpy(&d, &v, 8);
            snprintf(text, sizeof text, spec, d);
        } else if (c == 'p') {
            snprintf(text, sizeof text, "%08X", (unsigned)(uint32_t)next_arg(a));
        } else {
            text[0] = '%'; text[1] = c; text[2] = 0;
        }
        for (char* t = text; *t; t++) PUT(*t);
    }
    if (size) out[n < size ? n : size - 1] = 0;
#undef PUT
    return n;
}
static void k_sprintf(PPC* s) {            // (buffer, format, ...)
    char fmt[1024], out[4096];
    strncpy(fmt, (const char*)HOSTP(A(1)), sizeof fmt - 1); fmt[sizeof fmt - 1] = 0;
    ArgSource a = {s, 0, 2};
    size_t n = guest_format(out, sizeof out, fmt, &a, 0);
    memcpy(HOSTP(A(0)), out, n + 1);
    RET(n);
}
static void k_vsnprintf(PPC* s) {          // (buffer, count, format, list)
    char fmt[1024], out[4096];
    strncpy(fmt, (const char*)HOSTP(A(2)), sizeof fmt - 1); fmt[sizeof fmt - 1] = 0;
    ArgSource a = {s, A(3), 0};
    size_t n = guest_format(out, sizeof out, fmt, &a, 0), count = A(1);
    if (count) { size_t m = n < count ? n : count - 1; memcpy(HOSTP(A(0)), out, m); if (n < count) W8(A(0) + (uint32_t)n, 0); }
    RET(n < count ? n : 0xFFFFFFFFu);
}
static void k_vswprintf(PPC* s) {          // (wide buffer, wide format, list)
    char fmt[1024], out[4096];
    size_t k = 0;
    for (; k < sizeof fmt - 1; k++) { unsigned ch = M16(A(1) + (uint32_t)k * 2); if (!ch) break; fmt[k] = (char)ch; }
    fmt[k] = 0;
    ArgSource a = {s, A(2), 0};
    size_t n = guest_format(out, sizeof out, fmt, &a, 1);
    for (size_t i = 0; i <= n; i++) W16(A(0) + (uint32_t)i * 2, (unsigned char)out[i]);
    RET(n);
}
static void DbgPrint(PPC* s) {
    char fmt[1024], out[4096];
    strncpy(fmt, (const char*)HOSTP(A(0)), sizeof fmt - 1); fmt[sizeof fmt - 1] = 0;
    ArgSource a = {s, 0, 1};
    guest_format(out, sizeof out, fmt, &a, 0);
    fprintf(stderr, "guest: %s%s", out, strchr(out, '\n') ? "" : "\n");
    RET(0);
}

// ---------------------------------------------------------------- files
// "game:\classic\smash.sr" and the like: the device before the colon chooses the folder (game and d: the package;
// anything else the save folder); each part of the path is matched without regard to case.
static int resolve_path(uint32_t object_attributes, char* out, size_t size, int* writable) {
    uint32_t name = M32(object_attributes + 4);
    uint32_t len = M16(name), text = M32(name + 4);
    char guest[512];
    if (len >= sizeof guest) len = sizeof guest - 1;
    memcpy(guest, HOSTP(text), len);
    guest[len] = 0;
    char* rest = strchr(guest, ':');
    const char* root = rt_game_root;
    *writable = 0;
    if (rest) {
        *rest++ = 0;
        if (strcasecmp(guest, "game") && strcasecmp(guest, "d") && strcasecmp(guest, "dvd")) { root = rt_save_root; *writable = 1; }
    } else {
        rest = guest;
        const char* devices[] = {"\\Device\\Cdrom0", "\\Device\\Harddisk0\\Partition1", NULL};
        for (int i = 0; devices[i]; i++)
            if (!strncasecmp(rest, devices[i], strlen(devices[i]))) rest += strlen(devices[i]);
    }
    snprintf(out, size, "%s", root);
    for (char* part = strtok(rest, "\\/"); part; part = strtok(NULL, "\\/")) {
        size_t at = strlen(out);
        DIR* dir = opendir(out);
        const char* found = part;
        struct dirent* e;
        static char keep[256];
        while (dir && (e = readdir(dir)))
            if (!strcasecmp(e->d_name, part)) { snprintf(keep, sizeof keep, "%s", e->d_name); found = keep; break; }
        if (dir) closedir(dir);
        snprintf(out + at, size - at, "/%s", found);
    }
    if (rt_log) fprintf(stderr, "rt: path %s%s%s -> %s\n", guest, rest != guest ? ":" : "", rest != guest ? "..." : "", out);
    return 1;
}
static void NtCreateFile(PPC* s) {         // (handle*, access, attributes*, io status*, size*, file attributes, share, disposition)
    char path[1024];
    int writable = 0;
    resolve_path(A(2), path, sizeof path, &writable);
    uint32_t disposition = A(7);
    struct stat st;
    int exists = stat(path, &st) == 0;
    FILE* f = NULL;
    int directory = exists && S_ISDIR(st.st_mode);
    if (!directory) {
        const char* mode = "rb";
        if (writable) {
            if (disposition == 1) mode = "r+b";                              // open
            else if (disposition == 3) mode = exists ? "r+b" : "w+b";       // open or create
            else mode = "w+b";                                               // create, overwrite, supersede
        }
        if (writable || exists) f = fopen(path, mode);
        if (!f && writable && disposition == 1 && exists) f = fopen(path, "rb");
        if (!f) {
            if (rt_log) fprintf(stderr, "rt: file not opened: %s\n", path);
            if (A(3)) { W32(A(3), STATUS_OBJECT_NAME_NOT_FOUND); W32(A(3) + 4, 0); }
            W32(A(0), 0);
            RET(STATUS_OBJECT_NAME_NOT_FOUND);
            return;
        }
    }
    uint32_t h = new_handle(OBJ_FILE);
    Object* o = object_of(h);
    o->file = f;
    o->directory = directory;
    o->path = strdup(path);
    if (f) { fseek(f, 0, SEEK_END); o->size = (uint64_t)ftell(f); fseek(f, 0, SEEK_SET); }
    fprintf(stderr, "rt: file opened: %s (%llu bytes)\n", path, (unsigned long long)o->size);
    W32(A(0), h);
    if (A(3)) { W32(A(3), STATUS_SUCCESS); W32(A(3) + 4, exists ? 1 : 2); }
    RET(STATUS_SUCCESS);
}
static void NtReadFile(PPC* s) {           // (handle, event, apc, apc context, io status*, buffer, length, offset*)
    Object* o = object_of(A(0));
    uint32_t io = A(4);
    if (!o || !o->file) { RET(STATUS_INVALID_HANDLE); return; }
    if (A(7)) fseek(o->file, (long)M64(A(7)), SEEK_SET);
    size_t n = fread(HOSTP(A(5)), 1, A(6), o->file);
    uint32_t status = n ? STATUS_SUCCESS : (A(6) ? STATUS_END_OF_FILE : STATUS_SUCCESS);
    if (io) { W32(io, status); W32(io + 4, (uint32_t)n); }
    Object* event = A(1) ? object_of(A(1)) : NULL;
    if (event) { event->signaled = 1; pthread_cond_broadcast(&rt_wake); }
    RET(status);
}
static void NtWriteFile(PPC* s) {
    Object* o = object_of(A(0));
    uint32_t io = A(4);
    if (!o || !o->file) { RET(STATUS_INVALID_HANDLE); return; }
    if (A(7)) fseek(o->file, (long)M64(A(7)), SEEK_SET);
    size_t n = fwrite(HOSTP(A(5)), 1, A(6), o->file);
    if (io) { W32(io, STATUS_SUCCESS); W32(io + 4, (uint32_t)n); }
    RET(STATUS_SUCCESS);
}
static void NtFlushBuffersFile(PPC* s) {
    Object* o = object_of(A(0));
    if (o && o->file) fflush(o->file);
    RET(STATUS_SUCCESS);
}
static void fill_network_info(uint32_t p, uint64_t size, int directory) {
    memset(HOSTP(p), 0, 56);
    W64(p + 32, (size + 0xFFF) & ~0xFFFull);
    W64(p + 40, size);
    W32(p + 48, directory ? 0x10 : 0x80);
}
static void NtQueryInformationFile(PPC* s) {   // (handle, io status*, info, length, class)
    Object* o = object_of(A(0));
    uint32_t p = A(2), cls = A(4), written = 0;
    if (!o) { RET(STATUS_INVALID_HANDLE); return; }
    memset(HOSTP(p), 0, A(3));
    if (cls == 5) {
        W64(p, (o->size + 0xFFF) & ~0xFFFull); W64(p + 8, o->size); W32(p + 16, 1); W8(p + 21, (uint64_t)o->directory);
        written = 24;
    } else if (cls == 14) {
        W64(p, o->file ? (uint64_t)ftell(o->file) : 0);
        written = 8;
    } else if (cls == 34) {
        fill_network_info(p, o->size, o->directory);
        written = 56;
    } else {
        fprintf(stderr, "rt: NtQueryInformationFile class %u answered with zeros\n", cls);
    }
    if (A(1)) { W32(A(1), STATUS_SUCCESS); W32(A(1) + 4, written); }
    RET(STATUS_SUCCESS);
}
static void NtSetInformationFile(PPC* s) {     // (handle, io status*, info, length, class)
    Object* o = object_of(A(0));
    if (o && o->file && A(4) == 14) fseek(o->file, (long)M64(A(2)), SEEK_SET);
    if (A(1)) { W32(A(1), STATUS_SUCCESS); W32(A(1) + 4, 0); }
    RET(STATUS_SUCCESS);
}
static void NtQueryFullAttributesFile(PPC* s) {
    char path[1024];
    int writable;
    struct stat st;
    resolve_path(A(0), path, sizeof path, &writable);
    if (stat(path, &st) != 0) { RET(STATUS_OBJECT_NAME_NOT_FOUND); return; }
    fill_network_info(A(1), (uint64_t)st.st_size, S_ISDIR(st.st_mode));
    RET(STATUS_SUCCESS);
}

// ---------------------------------------------------------------- the rest
static void RtlImageXexHeaderField(PPC* s) { RET(0); }
static void XexCheckExecutablePrivilege(PPC* s) { RET(0); }
static void ExGetXConfigSetting(PPC* s) {
    memset(HOSTP(A(2)), 0, A(3));
    if (A(4)) W32(A(4), A(3));
    RET(STATUS_SUCCESS);
}
static void HalReturnToFirmware(PPC* s) { (void)s; rt_fatal("the program asked for a restart (HalReturnToFirmware)"); }
static void KeBugCheck(PPC* s) { (void)s; rt_fatal("the program stopped itself (KeBugCheck)"); }
static void RtlRaiseException(PPC* s) { (void)s; rt_fatal("the program raised an exception (RtlRaiseException)"); }
static void DbgBreakPoint(PPC* s) { (void)s; rt_fatal("the program hit a breakpoint (DbgBreakPoint)"); }

const ImportEntry rt_kernel_imports[] = {
    {"NtAllocateVirtualMemory", NtAllocateVirtualMemory}, {"NtFreeVirtualMemory", NtFreeVirtualMemory},
    {"NtQueryVirtualMemory", NtQueryVirtualMemory}, {"MmAllocatePhysicalMemoryEx", MmAllocatePhysicalMemoryEx},
    {"MmFreePhysicalMemory", MmFreePhysicalMemory}, {"MmGetPhysicalAddress", MmGetPhysicalAddress},
    {"MmQueryStatistics", MmQueryStatistics}, {"XamAlloc", XamAlloc}, {"XamFree", XamFree},
    {"NtCreateEvent", NtCreateEvent}, {"NtSetEvent", NtSetEvent}, {"NtClearEvent", NtClearEvent},
    {"NtCreateTimer", NtCreateTimer}, {"NtSetTimerEx", NtSetTimerEx}, {"NtCancelTimer", NtCancelTimer},
    {"NtWaitForSingleObjectEx", NtWaitForSingleObjectEx}, {"NtClose", NtClose}, {"NtDuplicateObject", NtDuplicateObject},
    {"ObDereferenceObject", ObDereferenceObject}, {"KeWaitForSingleObject", KeWaitForSingleObject},
    {"KeSetEvent", KeSetEvent}, {"KeResetEvent", KeResetEvent},
    {"ExCreateThread", ExCreateThread}, {"ExTerminateThread", ExTerminateThread},
    {"KeDelayExecutionThread", KeDelayExecutionThread}, {"NtYieldExecution", NtYieldExecution},
    {"KeSetBasePriorityThread", KeSetBasePriorityThread}, {"KeGetCurrentProcessType", KeGetCurrentProcessType},
    {"KeEnterCriticalRegion", nothing}, {"KeLeaveCriticalRegion", nothing}, {"KeEnableFpuExceptions", nothing},
    {"KeLockL2", nothing}, {"KeUnlockL2", nothing}, {"KeRaiseIrqlToDpcLevel", nothing}, {"KfLowerIrql", nothing},
    {"KfAcquireSpinLock", KfAcquireSpinLock}, {"KfReleaseSpinLock", nothing},
    {"KeAcquireSpinLockAtRaisedIrql", nothing}, {"KeReleaseSpinLockFromRaisedIrql", nothing},
    {"RtlCaptureContext", nothing}, {"KiApcNormalRoutineNop", nothing},
    {"KeTlsAlloc", KeTlsAlloc}, {"KeTlsFree", KeTlsFree}, {"KeTlsGetValue", KeTlsGetValue}, {"KeTlsSetValue", KeTlsSetValue},
    {"RtlInitializeCriticalSection", RtlInitializeCriticalSection}, {"RtlEnterCriticalSection", RtlEnterCriticalSection},
    {"RtlTryEnterCriticalSection", RtlTryEnterCriticalSection}, {"RtlLeaveCriticalSection", RtlLeaveCriticalSection},
    {"KeQueryPerformanceFrequency", KeQueryPerformanceFrequency}, {"KeQuerySystemTime", KeQuerySystemTime},
    {"RtlInitAnsiString", RtlInitAnsiString}, {"RtlInitUnicodeString", RtlInitUnicodeString},
    {"RtlFreeAnsiString", RtlFreeAnsiString}, {"RtlMultiByteToUnicodeN", RtlMultiByteToUnicodeN},
    {"RtlUnicodeToMultiByteN", RtlUnicodeToMultiByteN}, {"RtlUnicodeStringToAnsiString", RtlUnicodeStringToAnsiString},
    {"RtlCompareMemoryUlong", RtlCompareMemoryUlong}, {"RtlFillMemoryUlong", RtlFillMemoryUlong},
    {"RtlNtStatusToDosError", RtlNtStatusToDosError},
    {"sprintf", k_sprintf}, {"_vsnprintf", k_vsnprintf}, {"vswprintf", k_vswprintf}, {"DbgPrint", DbgPrint},
    {"NtCreateFile", NtCreateFile}, {"NtReadFile", NtReadFile}, {"NtWriteFile", NtWriteFile},
    {"NtFlushBuffersFile", NtFlushBuffersFile}, {"NtQueryInformationFile", NtQueryInformationFile},
    {"NtSetInformationFile", NtSetInformationFile}, {"NtQueryFullAttributesFile", NtQueryFullAttributesFile},
    {"RtlImageXexHeaderField", RtlImageXexHeaderField}, {"XexCheckExecutablePrivilege", XexCheckExecutablePrivilege},
    {"ExGetXConfigSetting", ExGetXConfigSetting}, {"HalReturnToFirmware", HalReturnToFirmware},
    {"KeBugCheck", KeBugCheck}, {"KeBugCheckEx", KeBugCheck}, {"RtlRaiseException", RtlRaiseException},
    {"DbgBreakPoint", DbgBreakPoint},
    {NULL, NULL}};

// ---------------------------------------------------------------- for saved games (rt_state.c)
void rt_kernel_heaps(uint32_t* virtual_end, uint32_t* physical_end) { *virtual_end = virtual_next; *physical_end = physical_next; }
// The heaps' ends and what the events and timers stand at (their times as "from now"). Threads and files stay as
// they are: the threads sit in their waits at a save and at a load alike, the files are the same files.
size_t rt_kernel_state(uint8_t* buf, int load) {
    struct { uint32_t virtual_next, physical_next; struct { int32_t type, signaled; uint64_t due, period; } o[MAX_OBJECTS]; } st;
    uint64_t now = rt_now_ns();
    if (!load) {
        st.virtual_next = virtual_next; st.physical_next = physical_next;
        for (int i = 0; i < MAX_OBJECTS; i++) {
            st.o[i].type = objects[i].type; st.o[i].signaled = objects[i].signaled;
            st.o[i].due = objects[i].due_ns ? (objects[i].due_ns > now ? objects[i].due_ns - now : 1) : 0;
            st.o[i].period = objects[i].period_ns;
        }
        memcpy(buf, &st, sizeof st);
    } else {
        memcpy(&st, buf, sizeof st);
        virtual_next = st.virtual_next; physical_next = st.physical_next;
        for (int i = 0; i < MAX_OBJECTS; i++) {
            if (objects[i].type != st.o[i].type || (st.o[i].type != OBJ_EVENT && st.o[i].type != OBJ_TIMER)) continue;
            objects[i].signaled = st.o[i].signaled;
            objects[i].due_ns = st.o[i].due ? now + st.o[i].due : 0;
            objects[i].period_ns = st.o[i].period;
        }
        pthread_cond_broadcast(&rt_wake);
    }
    return sizeof st;
}

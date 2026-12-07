// bigalloc.so: LD_PRELOAD shim that logs every malloc/calloc/realloc/memalign of
// BIGALLOC_MIN bytes or more (default 1 MB) with a short backtrace, to stderr.
// Symbolize with addr2line -e <unstripped binary> <addr - load base> (the load
// base is the first mapping of the binary in /proc/<pid>/maps; PIE) or directly
// for a non-PIE executable.
// Build: arm-linux-gnueabihf-gcc -O2 -shared -fPIC -o bigalloc.so bigalloc.c -ldl
#define _GNU_SOURCE
#include <dlfcn.h>
#include <execinfo.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void *(*real_malloc)(size_t);
static void *(*real_calloc)(size_t, size_t);
static void *(*real_realloc)(void *, size_t);
static void *(*real_memalign)(size_t, size_t);
static int (*real_posix_memalign)(void **, size_t, size_t);
static size_t minsize = 1 << 20;
static int initializing, inside;
static char bootstrap[65536];
static size_t bootstrap_used;

static void init(void) {
    if (real_malloc) return;
    initializing = 1;
    real_malloc = dlsym(RTLD_NEXT, "malloc");
    real_calloc = dlsym(RTLD_NEXT, "calloc");
    real_realloc = dlsym(RTLD_NEXT, "realloc");
    real_memalign = dlsym(RTLD_NEXT, "memalign");
    real_posix_memalign = dlsym(RTLD_NEXT, "posix_memalign");
    const char *e = getenv("BIGALLOC_MIN");
    if (e) minsize = (size_t)atol(e);
    initializing = 0;
}

static void note(const char *what, size_t n) {
    void *frames[8];
    char buf[256];
    int i, nf, len;
    if (inside) return;
    inside = 1;
    nf = backtrace(frames, 8);
    len = snprintf(buf, sizeof buf, "bigalloc: %s %zu bytes (%zu kB) at", what, n, n >> 10);
    for (i = 2; i < nf && len < (int)sizeof buf - 16; i++)
        len += snprintf(buf + len, sizeof buf - len, " %p", frames[i]);
    buf[len++] = '\n';
    write(2, buf, len);
    inside = 0;
}

void *malloc(size_t n) {
    if (initializing) { void *p = bootstrap + bootstrap_used; bootstrap_used += (n + 15) & ~15; return p; }
    init();
    if (n >= minsize) note("malloc", n);
    return real_malloc(n);
}
void *calloc(size_t a, size_t b) {
    if (initializing || !real_calloc) { void *p = bootstrap + bootstrap_used; bootstrap_used += (a * b + 15) & ~15; memset(p, 0, a * b); return p; }
    if (a * b >= minsize) note("calloc", a * b);
    return real_calloc(a, b);
}
void *realloc(void *p, size_t n) {
    init();
    if (n >= minsize) note("realloc", n);
    return real_realloc(p, n);
}
void *memalign(size_t al, size_t n) {
    init();
    if (n >= minsize) note("memalign", n);
    return real_memalign(al, n);
}
int posix_memalign(void **out, size_t al, size_t n) {
    init();
    if (n >= minsize) note("posix_memalign", n);
    return real_posix_memalign(out, al, n);
}

// rt_main.c: a first host for the translated Xbox 360 program: loads the program image into the arena, gives it
// a stack and a processor block, calls its entry point and reports how far it gets. Every import the program calls
// is logged the first time (library, ordinal, how often) and returns 0: the list of what a real runtime must
// provide, in the order the program asks for it.
//   rt <image.bin> [max imports before stopping]
// MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
#include "ppc.h"
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>

uint8_t* ppc_mem;
static jmp_buf stop;
static unsigned import_calls[2][1024];
static unsigned imports_seen, import_limit = 400, total_imports;
static uint32_t heap_next = 0x83000000u;

static PPCFunction lookup(uint32_t address) {
    unsigned lo = 0, hi = ppc_function_count;
    while (lo < hi) {
        unsigned mid = (lo + hi) / 2;
        if (ppc_functions[mid].address < address) lo = mid + 1; else hi = mid;
    }
    return lo < ppc_function_count && ppc_functions[lo].address == address ? ppc_functions[lo].function : NULL;
}

void ppc_call(PPC* s, uint32_t address) {
    PPCFunction f = lookup(address);
    if (!f) {
        fprintf(stderr, "rt: indirect call to %08x, which is no known function (lr %08x)\n", address, (uint32_t)s->lr);
        longjmp(stop, 2);
    }
    f(s);
}

void ppc_bad_target(PPC* s, uint32_t from, uint32_t to) {
    fprintf(stderr, "rt: branch from %08x to %08x, which is no known function\n", from, to);
    (void)s;
    longjmp(stop, 3);
}

void ppc_trap(PPC* s, uint32_t at) {
    fprintf(stderr, "rt: trap at %08x (lr %08x, r3 %08x)\n", at, (uint32_t)s->lr, (uint32_t)s->r[3]);
    longjmp(stop, 4);
}

void ppc_unimpl(PPC* s, uint32_t at, uint32_t word, const char* what) {
    fprintf(stderr, "rt: instruction not translated at %08x: %08x (%s)\n", at, word, what);
    (void)s;
    longjmp(stop, 5);
}

uint64_t ppc_mfspr(PPC* s, int spr) {
    (void)s;
    static uint64_t ticks;
    if (spr == 268 || spr == 269) return ticks += 1000;         // the time base
    return 0;
}

void ppc_import(PPC* s, int library, int ordinal, uint32_t thunk) {
    ++total_imports;
    if (library < 2 && ordinal < 1024 && import_calls[library][ordinal]++ == 0) {
        fprintf(stderr, "rt: import %s ordinal %d (0x%x) first called from %08x; r3 %08x r4 %08x r5 %08x\n",
                library ? "xboxkrnl" : "xam", ordinal, ordinal, (uint32_t)s->lr, (uint32_t)s->r[3], (uint32_t)s->r[4], (uint32_t)s->r[5]);
        if (++imports_seen >= import_limit) longjmp(stop, 1);
    }
    (void)thunk;
    s->r[3] = 0;
    if (total_imports > 2000000) { fprintf(stderr, "rt: two million import calls: stopping\n"); longjmp(stop, 6); }
}

int main(int argc, char** argv) {
    if (argc < 2) { fprintf(stderr, "rt <image.bin> [import limit]\n"); return 64; }
    if (argc > 2) import_limit = (unsigned)atoi(argv[2]);
    ppc_mem = mmap(NULL, 0x10000000u, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (ppc_mem == MAP_FAILED) { perror("arena"); return 1; }
    FILE* f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 1; }
    size_t n = fread(HOSTP(0x82000000u), 1, 0x00800000, f);
    fclose(f);
    fprintf(stderr, "rt: image of %zu bytes at 82000000, %u functions\n", n, ppc_function_count);

    static PPC state;
    PPC* s = &state;
    s->r[1] = 0x8F000000u - 0x100;             // the stack, 1 MB below its top
    s->r[13] = 0x8E000000u;                    // the processor block; its first word points at the thread's TLS block
    W32(0x8E000000u, 0x8E001000u);
    W32(0x8E000100u, 0x8E002000u);             // the current thread
    (void)heap_next;
    uint32_t entry = 0x82062370u;
    int why = setjmp(stop);
    if (!why) {
        ppc_call(s, entry);
        fprintf(stderr, "rt: the entry point returned (r3 %08x)\n", (uint32_t)s->r[3]);
    }
    fprintf(stderr, "rt: stopped (%d) after %u import calls, %u different imports\n", why, total_imports, imports_seen);
    return 0;
}

// rt_state.c: the arcade machine inside the translated program (its memory, for cheats and the front end) and
// saved games (the whole program's memory at one fixed point of a frame, written to a file and put back later).
//
// The arcade machine's memory. The emulator inside the program keeps a table (at 82361978) of where each 64 KB of
// the machine's byte addresses is in the program's memory; the machine's addresses count bits, so the byte address
// is the address >> 3. 16-bit words are kept in the arcade machine's order, the low byte first.
//
// Saved games. The program is a console program with several threads, not an emulator with a tidy state. What is
// saved is the memory of the emulator inside it: the program's variables and its heap, in 64 KB pieces, but not
// what belongs to the console side and must stay as it is now: the threads' stacks, the graphics memory (command
// buffers, textures) and the Direct3D device (whose counters the first thread waits on: a first try that put
// everything back left that thread waiting for a frame number from the other time line). It is done at the swap,
// once a frame, while the first thread stands in its wait for the GPU stand-in. A "baseline" is taken first, at
// a fixed frame of the attract mode before any pad is read (the same in every run: the start is scripted): a
// check value of every piece and a copy. A saved game is then the pieces that differ from the baseline, plus
// the sound player's state. Loading puts those pieces in and every other piece back to its baseline.
// From one run of the program to the next the baseline is the same except for the pieces in which the arcade
// machine lives (it has been running its attract mode for a while, never quite the same) - and those are in
// every saved game anyway. So a file carries its run's baseline checks, and a load compares piece by piece: a
// piece that is not in the file must have the same baseline here as there. The few that do not (a value that is
// set once in a run, like a time) stay as they are in this run; more than a few, or another list of pieces
// (another build), and the file is refused.
// MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
#include "rt.h"
#include <stdlib.h>

// ---------------------------------------------------------------- the arcade machine's memory
#define ARCADE_MAP 0x82361978u
uint8_t* rt_arcade_ptr(uint32_t bit_address) {
    uint32_t byte = bit_address >> 3;
    uint32_t base = M32(ARCADE_MAP + (byte >> 16) * 4);
    return base ? HOSTP(base + (byte & 0xFFFFu)) : NULL;
}
uint32_t rt_arcade_r16(uint32_t a) { uint8_t* p = rt_arcade_ptr(a); return p ? (uint32_t)p[1] << 8 | p[0] : 0; }
void rt_arcade_w16(uint32_t a, uint32_t v) { uint8_t* p = rt_arcade_ptr(a); if (p) { p[1] = (uint8_t)(v >> 8); p[0] = (uint8_t)v; } }
// a 32-bit value: two words, the low one first
uint32_t rt_arcade_r32(uint32_t a) { return rt_arcade_r16(a) | rt_arcade_r16(a + 16) << 16; }

// ---------------------------------------------------------------- saved games
#define PIECE 0x10000u
#define MAX_PIECES 4096
void rt_kernel_heaps(uint32_t* virtual_end, uint32_t* physical_end);
int rt_kernel_is_stack(uint32_t address);
uint32_t rt_d3d_device;                 // the Direct3D device's address (natives.py notes it at the device's wait)
size_t rt_kernel_state(uint8_t* buf, int load);
size_t rt_video_state(uint8_t* buf, int load);
size_t rt_rec_state(uint8_t* buf, int load);

typedef struct { uint32_t address; uint64_t check; uint8_t* copy; } Piece;
static Piece baseline[MAX_PIECES];
static unsigned baseline_count;
static uint64_t baseline_mark;          // one value for the whole baseline (shown in the log)
static uint64_t code_check;             // of the program's first 64 KB of code: a file belongs to this program only

static uint64_t check_of(const uint8_t* p) {
    uint64_t h = 0x9E3779B97F4A7C15ull;
    for (unsigned i = 0; i < PIECE; i += 8) {
        uint64_t w;
        memcpy(&w, p + i, 8);
        h = (h ^ w) * 0x100000001B3ull;
        h ^= h >> 29;
    }
    return h;
}

// the pieces of the program's memory that are in use, in a fixed order
static unsigned pieces_now(uint32_t* out) {
    uint32_t v, ph;
    unsigned n = 0;
    rt_kernel_heaps(&v, &ph);
    (void)ph;                               // (the graphics memory is not part of a saved game)
    // the program's variables (the image's writable sections: .data and .idata, 822B0000..823C0376), then its heap
    for (uint32_t a = 0x822B0000u; a < 0x823D0000u && n < MAX_PIECES; a += PIECE) out[n++] = a;
    for (uint32_t a = 0x83000000u; a < v && n < MAX_PIECES; a += PIECE) {
        if (rt_kernel_is_stack(a)) continue;
        if (rt_d3d_device && a + PIECE > rt_d3d_device && a < rt_d3d_device + 0x10000u) continue;
        out[n++] = a;
    }
    return n;
}

int rt_state_has_baseline(void) { return baseline_count != 0; }

// taken once, at a fixed frame; returns the number of bytes copied
size_t rt_state_baseline(void) {
    static uint32_t list[MAX_PIECES];
    size_t copied = 0;
    if (baseline_count) return 0;
    if (!rt_d3d_device) fprintf(stderr, "state: the Direct3D device is not known yet: its memory would be in the saved games\n");
    unsigned n = pieces_now(list);
    uint64_t mark = 0;
    for (unsigned i = 0; i < n; i++) {
        const uint8_t* p = HOSTP(list[i]);
        baseline[i].address = list[i];
        baseline[i].check = check_of(p);
        mark = (mark ^ baseline[i].check) * 0x100000001B3ull + list[i];
        baseline[i].copy = malloc(PIECE);
        if (!baseline[i].copy) rt_fatal("no memory for the saved games' baseline");
        memcpy(baseline[i].copy, p, PIECE);
        copied += PIECE;
    }
    baseline_count = n;
    baseline_mark = mark;
    code_check = check_of(HOSTP(0x82000000u) + 0x10000) ^ check_of(HOSTP(0x82200000u));
    if (getenv("RT_STATE_PIECES")) {        // (a study: the baseline's pieces themselves, one file)
        FILE* f = fopen(getenv("RT_STATE_PIECES"), "wb");
        if (f) { for (unsigned i = 0; i < n; i++) fwrite(baseline[i].copy, 1, PIECE, f); fclose(f); }
    }
    if (getenv("RT_STATE_LIST")) {          // (a study: which pieces differ from run to run)
        FILE* f = fopen(getenv("RT_STATE_LIST"), "w");
        if (f) { for (unsigned i = 0; i < n; i++) fprintf(f, "%08x %016llx\n", baseline[i].address, (unsigned long long)baseline[i].check); fclose(f); }
    }
    fprintf(stderr, "state: baseline of %u pieces at swap %u (%.1f MB kept), mark %016llx\n", n, rt_frames, (double)copied / 1048576.0,
            (unsigned long long)mark);
    return copied;
}

static const char magic[8] = "STVX360";
#define STATE_BLOB 262144

// writes a saved game; returns its size, 0 when it could not be written
size_t rt_state_save(const char* path) {
    static uint32_t list[MAX_PIECES];
    if (!baseline_count) return 0;
    char temporary[600];
    snprintf(temporary, sizeof temporary, "%s.tmp", path);
    FILE* f = fopen(temporary, "wb");
    if (!f) return 0;
    unsigned n = pieces_now(list), written = 0;
    fwrite(magic, 1, 8, f);
    fwrite(&code_check, 8, 1, f);
    fwrite(&baseline_count, 4, 1, f);
    for (unsigned i = 0; i < baseline_count; i++) { fwrite(&baseline[i].address, 4, 1, f); fwrite(&baseline[i].check, 8, 1, f); }
    static uint8_t blob[STATE_BLOB];
    uint32_t sizes[3];
    size_t at = 0;
    sizes[0] = sizes[1] = 0;                // (once the kernel objects and the GPU stand-in: they stay as they are)
    at += sizes[2] = (uint32_t)rt_rec_state(blob + at, 0);
    fwrite(sizes, 4, 3, f);
    fwrite(blob, 1, at, f);
    for (unsigned i = 0; i < n; i++) {
        const uint8_t* p = HOSTP(list[i]);
        if (i < baseline_count && check_of(p) == baseline[i].check) continue;
        fwrite(&list[i], 4, 1, f);
        fwrite(p, 1, PIECE, f);
        written++;
    }
    uint32_t end = 0;
    fwrite(&end, 4, 1, f);
    long size = ftell(f);
    int bad = ferror(f);
    if (fclose(f) || bad || rename(temporary, path)) { remove(temporary); return 0; }
    fprintf(stderr, "state: saved %u of %u pieces, %.1f MB, at swap %u\n", written, n, (double)size / 1048576.0, rt_frames);
    return (size_t)size;
}

// puts a saved game back; 1 done, 0 no file, -1 the file does not belong to this build or run
int rt_state_load(const char* path) {
    static uint32_t list[MAX_PIECES];
    static uint8_t in_file[MAX_PIECES];
    if (!baseline_count) return -1;
    FILE* f = fopen(path, "rb");
    if (!f) return 0;
    char head[8];
    uint64_t code = 0;
    uint32_t sizes[3], count = 0;
    static uint8_t blob[STATE_BLOB];
    static uint64_t their_check[MAX_PIECES];
    int good = fread(head, 1, 8, f) == 8 && !memcmp(head, magic, 8) && fread(&code, 8, 1, f) == 1 && code == code_check &&
        fread(&count, 4, 1, f) == 1 && count == baseline_count;
    for (unsigned i = 0; good && i < count; i++) {
        uint32_t address = 0;
        good = fread(&address, 4, 1, f) == 1 && fread(&their_check[i], 8, 1, f) == 1 && address == baseline[i].address;
    }
    good = good && fread(sizes, 4, 3, f) == 3 && sizes[0] + sizes[1] + sizes[2] <= STATE_BLOB &&
        fread(blob, 1, sizes[0] + sizes[1] + sizes[2], f) == sizes[0] + sizes[1] + sizes[2];
    if (!good) {
        fclose(f);
        fprintf(stderr, "state: %s is not a saved game of this program (or of this build of it)\n", path);
        return -1;
    }
    // first pass over the file: which pieces it has (nothing is changed before the file is known to fit)
    static uint8_t piece[PIECE];
    memset(in_file, 0, sizeof in_file);
    long pieces_at = ftell(f);
    for (;;) {
        uint32_t address = 0;
        if (fread(&address, 4, 1, f) != 1 || !address) break;
        if (fseek(f, (long)PIECE, SEEK_CUR)) break;
        for (unsigned i = 0; i < baseline_count; i++) if (baseline[i].address == address) { in_file[i] = 1; break; }
    }
    unsigned own = 0;
    for (unsigned i = 0; i < baseline_count; i++) if (!in_file[i] && their_check[i] != baseline[i].check) own++;
    if (own > 64) {                         // (some two dozen pieces hold a time of this run: the moment a sound or a file was set up)
        fclose(f);
        fprintf(stderr, "state: %s: %u pieces outside the file differ between its run and this one: not loaded\n", path, own);
        return -1;
    }
    fseek(f, pieces_at, SEEK_SET);
    rt_rec_state(blob + sizes[0] + sizes[1], 1);
    unsigned n = pieces_now(list), put = 0, back = 0;
    for (;;) {
        uint32_t address = 0;
        if (fread(&address, 4, 1, f) != 1 || !address) break;
        if (fread(piece, 1, PIECE, f) != PIECE) break;
        // only pieces that are part of a saved game in this run too (the list is the same unless the heap grew)
        for (unsigned i = 0; i < n; i++) if (list[i] == address) { memcpy(HOSTP(address), piece, PIECE); put++; break; }
    }
    fclose(f);
    for (unsigned i = 0; i < n; i++) {
        if (in_file[i]) continue;
        uint8_t* p = HOSTP(list[i]);
        if (i < baseline_count) {
            if (their_check[i] != baseline[i].check) continue;      // this run's own value: stays
            if (baseline[i].copy && check_of(p) != baseline[i].check) { memcpy(p, baseline[i].copy, PIECE); back++; }
        }                                   // (a piece in use only since the baseline and not in the file stays)
    }
    fprintf(stderr, "state: loaded %u pieces, %u back to the baseline, %u left as this run has them, at swap %u\n", put, back, own, rt_frames);
    return 1;
}

// ---------------------------------------------------------------- where the first thread is
// A save or a load is only done while the program's first thread stands in its wait for the GPU stand-in (ppc_spin
// notes it), and a load only at the same wait as the save: then the host's own stack is the same both times.
uint32_t rt_main_spin_site;             // 0: the first thread is not in that wait now

// RT_STATE="base:1600,save:2600,load:3300" (swap numbers; any subset): the test of all this without a front end,
// with the file <save folder>/state.sav
void rt_state_test(void) {
    static const char* script;
    static int looked, pending_save, pending_load;
    static unsigned base_at, save_at, load_at;
    if (!looked) {
        looked = 1;
        script = getenv("RT_STATE");
        for (const char* q = script; q && *q; q = strchr(q, ',') ? strchr(q, ',') + 1 : "") {
            unsigned v = 0;
            if (sscanf(q, "base:%u", &v) == 1) base_at = v;
            if (sscanf(q, "save:%u", &v) == 1) save_at = v;
            if (sscanf(q, "load:%u", &v) == 1) load_at = v;
        }
    }
    if (!script) return;
    char path[600];
    snprintf(path, sizeof path, "%s/state.sav", rt_save_root);
    if (base_at && rt_frames >= base_at && !rt_state_has_baseline() && rt_main_spin_site) rt_state_baseline();
    if (save_at && rt_frames == save_at) pending_save = 1;
    if (load_at && rt_frames == load_at) pending_load = 1;
    if ((pending_save || pending_load) && !rt_main_spin_site) { fprintf(stderr, "state: swap %u: the first thread is not in its wait; next frame\n", rt_frames); return; }
    if (pending_save) { pending_save = 0; fprintf(stderr, "state: save at swap %u, wait site %08x\n", rt_frames, rt_main_spin_site); rt_state_save(path); }
    if (pending_load) { pending_load = 0; fprintf(stderr, "state: load at swap %u, wait site %08x: %d\n", rt_frames, rt_main_spin_site, rt_state_load(path)); }
}

// everything back to the baseline: the arcade machine as it stood in its attract mode (the front end's "back to
// the title"). Under the same conditions as a load.
int rt_state_reset(void) {
    static uint32_t list[MAX_PIECES];
    if (!baseline_count) return 0;
    unsigned n = pieces_now(list), back = 0;
    for (unsigned i = 0; i < n && i < baseline_count; i++) {
        uint8_t* p = HOSTP(list[i]);
        if (baseline[i].copy && check_of(p) != baseline[i].check) { memcpy(p, baseline[i].copy, PIECE); back++; }
    }
    fprintf(stderr, "state: %u pieces back to the baseline at swap %u\n", back, rt_frames);
    return 1;
}

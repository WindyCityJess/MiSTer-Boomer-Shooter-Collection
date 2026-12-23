// rt_video.c: the Xbox 360's video calls of the translated program, and a stand-in for the console's GPU.
//
// The program's Direct3D is linked into it and writes GPU commands (PM4 packets) into a ring buffer; it then waits
// for the GPU to take them, to answer its fences and to raise interrupts. Nothing is drawn here. The stand-in
// reads the packets only for what the program waits for: the read pointer, register and memory writes, waits,
// interrupts, the swap; and it notes which textures the draws use, to find the emulator's screen texture.
// The packet formats and register numbers are those documented in the Xenia project's GPU sources.
// MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
#include "rt.h"
#include <stdlib.h>
#include <time.h>

void rt_prepare_thread(GuestThread* t);

#define REG_COUNT 0x6000
#define REG_SCRATCH_UMSK 0x01DC
#define REG_SCRATCH_ADDR 0x01DD
#define REG_CP_RB_WPTR 0x01C5
#define REG_SCRATCH_REG0 0x0578
#define MMIO(reg) (0x7FC80000u + (uint32_t)(reg) * 4)

static uint32_t regs[REG_COUNT];
static uint32_t ring_ptr, ring_dwords, read_index, rptr_writeback;
// guest memory for a packet that goes over the ring's end (64 KB at most): above both heaps' limits (rt_kernel.c:
// virtual to 0x88000000, physical to 0x0E000000), so no allocation moves (the screen texture's address is known)
static const uint32_t ring_copy = 0x8EF00000u;
static uint32_t interrupt_callback, interrupt_data;
static GuestThread gpu_thread;          // the guest state the interrupt callback runs on
static unsigned frames, draws_this_frame, packets;
static int video_log;

// ---- textures seen at draws
typedef struct { uint32_t base, width, height, format, tiled, endian, uses, last_frame, pitch; } Texture;
void rt_texture_dump(const char* path, uint32_t base, uint32_t width, uint32_t height, uint32_t format, int tiled, uint32_t endian, uint32_t pitch);
unsigned rt_frames;                     // swaps so far, for the others (the scripted pad)

// RT_PACE_LOG=<swap> (a study): from that swap on, the times of the next 900 events of the frame pacing, written
// when the program ends: S a swap, W the command stream begins to wait, w it waits again, E the wait is over,
// B a vertical blank on its grid, b an early one.
static struct { char what; uint32_t us; } pace_event[900];
static unsigned pace_events;
static void pace_note(char what) {
    static unsigned from = ~0u;
    static uint64_t start;
    if (from == ~0u) { const char* e = getenv("RT_PACE_LOG"); from = e ? (unsigned)atoi(e) : 0; }
    if (!from || rt_frames < from || pace_events == 900) return;
    uint64_t now = rt_now_ns();
    if (!start) start = now;
    pace_event[pace_events].what = what;
    pace_event[pace_events++].us = (uint32_t)((now - start) / 1000);
}
void rt_pace_report(void) {
    if (!pace_events) return;
    fprintf(stderr, "pace: (milliseconds since the first; the time since the event before in brackets)");
    for (unsigned i = 0; i < pace_events; i++) {
        if (pace_event[i].what == 'S') fprintf(stderr, "\npace:");
        fprintf(stderr, " %c %.1f (%.1f)", pace_event[i].what, pace_event[i].us / 1000.0, i ? (pace_event[i].us - pace_event[i - 1].us) / 1000.0 : 0.0);
    }
    fprintf(stderr, "\n");
}
void (*rt_frame_hook)(void);            // called at every swap, in the GPU stand-in's thread, rt_gil held
void rt_state_test(void);
static uint64_t frame_ns = 16666667ull;    // the recent frames' length, smoothed
unsigned rt_skipped;                    // screen conversions left out so far
uint64_t rt_video_field_ns = 16666667ull;   // a field's length: a front end shortens it to run the console's start fast
int rt_frameskip_allowed = -1;          // -1: as RT_FRAMESKIP says (1 without it); a front end sets 0 or 1

// The emulator converts the arcade machine's screen to the texture it shows once a frame (the translated
// function 820b7d58; natives.py asks here first). When the machine is behind (the recent frames took longer
// than a 60 Hz field) every other frame's conversion is left out: that frame shows the picture before it, and
// the time goes to the game, which otherwise runs slow. Never two frames in a row. RT_FRAMESKIP=0: never.
int rt_skip_screen(void) {
    static int allowed = -1, skipped_last;
    static unsigned decided_at = ~0u;
    static int decision;
    if (allowed < 0) { const char* e = getenv("RT_FRAMESKIP"); allowed = e && *e ? atoi(e) : 1; }     // 2: every other frame, always (a test)
    if (rt_frameskip_allowed >= 0 && allowed != 2) allowed = rt_frameskip_allowed;
    if (!allowed) { allowed = -1; return 0; }
    if (decided_at != rt_frames) {              // one decision for all of a frame's calls
        decided_at = rt_frames;
        decision = !skipped_last && (allowed == 2 || frame_ns > 17500000);
        skipped_last = decision;
        if (decision) rt_skipped++;
    }
    return decision;
}
static Texture textures[64];
static unsigned texture_count;

static void note_textures(void) {
    for (int n = 0; n < 4; n++) {
        uint32_t d0 = regs[0x4800 + n * 6], d1 = regs[0x4801 + n * 6], d2 = regs[0x4802 + n * 6];
        if ((d0 & 3) != 2) continue;        // not a texture fetch constant
        Texture t = {(d1 >> 12) << 12, (d2 & 0x1FFF) + 1, ((d2 >> 13) & 0x1FFF) + 1, d1 & 0x3F, d0 >> 31, (d1 >> 6) & 3, 1, frames, ((d0 >> 22) & 0x1FF) * 32};
        unsigned i = 0;
        for (; i < texture_count; i++)
            if (textures[i].base == t.base && textures[i].width == t.width && textures[i].height == t.height && textures[i].format == t.format) break;
        if (i < texture_count) { textures[i].uses++; textures[i].last_frame = frames; continue; }
        if (texture_count < 64) {
            textures[texture_count++] = t;
            fprintf(stderr, "gpu: a draw uses texture %08x, %u x %u, format %u, %s, endian %u, pitch %u (sampler %d, frame %u)\n",
                    t.base, t.width, t.height, t.format, t.tiled ? "tiled" : "linear", t.endian, t.pitch, n, frames);
        }
    }
}

// ---- memory as the GPU sees it (physical addresses; the low two bits of an address say how to swap)
static uint32_t gpu_swap(uint32_t v, unsigned endian) {
    switch (endian) {
    case 1: return ((v << 8) & 0xFF00FF00u) | ((v >> 8) & 0x00FF00FFu);
    case 2: return __builtin_bswap32(v);
    case 3: return (v << 16) | (v >> 16);
    default: return v;
    }
}
static void gpu_store(uint32_t address, uint32_t value) { W32R(address & ~3u, gpu_swap(value, address & 3)); }
static uint32_t gpu_load(uint32_t address) { return gpu_swap(M32R(address & ~3u), address & 3); }

static uint32_t current_packet, current_head;
static void write_register(uint32_t index, uint32_t value) {
    if ((index == REG_SCRATCH_UMSK || index == REG_SCRATCH_ADDR) && video_log >= 0) {
        static int said;
        if (said++ < 12) fprintf(stderr, "gpu: scratch register %04x = %08x by the packet at %08x (%08x), frame %u\n", index, value, current_packet, current_head, frames);
    }
    if (index >= REG_COUNT) return;
    regs[index] = value;
    if (index >= REG_SCRATCH_REG0 && index < REG_SCRATCH_REG0 + 8) {
        uint32_t n = index - REG_SCRATCH_REG0;
        // the mask and the address may have been set through the command stream or by a plain register write
        // (which is a memory write here)
        uint32_t mask = regs[REG_SCRATCH_UMSK] | M32(MMIO(REG_SCRATCH_UMSK));
        uint32_t address = regs[REG_SCRATCH_ADDR] ? regs[REG_SCRATCH_ADDR] : M32(MMIO(REG_SCRATCH_ADDR));
        if (mask & (1u << n)) W32(address + n * 4, value);
    }
}

// registers the program reads as memory (they are plain memory here): what the console's would say, put back
// before every interrupt because the program also writes to them (to acknowledge an interrupt)
static void console_registers(void) {
    W32(MMIO(0x0F00), 0x08100748); W32(MMIO(0x0F01), 0x0000200E); W32(MMIO(0x194C), 0x000002D0);
    W32(MMIO(0x1951), 1); W32(MMIO(0x1961), 0x050002D0);
}

static void guest_interrupt(uint32_t source) {
    if (!interrupt_callback) return;
    console_registers();
    PPC* s = &gpu_thread.state;
    uint64_t r1 = s->r[1];
    s->r[3] = source;
    s->r[4] = interrupt_data;
    ppc_call(s, interrupt_callback);
    s->r[1] = r1;
}

static int compare(unsigned how, uint32_t value, uint32_t ref) {
    switch (how & 7) {
    case 1: return value < ref;
    case 2: return value <= ref;
    case 3: return value == ref;
    case 4: return value != ref;
    case 5: return value >= ref;
    case 6: return value > ref;
    case 7: return 1;
    default: return 0;
    }
}

uint64_t rt_next_vblank;                // (read without the lock by rt_main.c's ticker: a stale value costs one early look)
#define next_vblank rt_next_vblank
static uint64_t last_blank;             // when the last vertical blank interrupt went out
uint64_t rt_wait_ns[2];                 // a thread's waits for the vertical blank (here) and for the stand-in (ppc_spin), for the report
// When the machine is behind, the blank a waiting thread wants comes early (below). "Behind": the recent frames'
// smoothed length is over behind_ns; "early": no sooner than gap_ns after the blank before.
// RT_BEHIND_US and RT_BLANK_GAP_US set the two (microseconds).
static uint64_t behind_ns = 17500000, gap_ns = 8000000;
static int grid_on, overrun_on = 1;
static unsigned blanks_out, blanks_seen;
static void pacing(void) {
    static int asked;
    if (asked) return;
    asked = 1;
    const char* e = getenv("RT_BEHIND_US");
    if (e && atoi(e) > 0) behind_ns = (uint64_t)atoi(e) * 1000;
    e = getenv("RT_BLANK_GAP_US");
    if (e && atoi(e) > 0) gap_ns = (uint64_t)atoi(e) * 1000;
    e = getenv("RT_BLANK_GRID");
    if (e && *e == '0') grid_on = 0;
    e = getenv("RT_OVERRUN");
    if (e && *e == '0') overrun_on = 0;
}
// The early blank does not move the blanks after it: they stay on their 60 Hz grid, so a frame that was late is
// followed by a shorter wait and the lost time comes back when the next frames are quick (an early blank that
// set a new grid from its own time lost every lateness for good: the SS1 stood at 57 frames a second with a
// tenth of its processor time unused). RT_BLANK_GRID=0: as before.
static int grid_on = 1;
static uint64_t grid_next;              // the grid's next blank, kept across an early one (0: none is kept)
static void early_blank(uint64_t now) {
    if (grid_on && !grid_next) grid_next = next_vblank;
    next_vblank = now;
}
static void vertical_blank_if_due(void) {
    uint64_t now = rt_now_ns();
    if (now < next_vblank) return;
    last_blank = now;
    ++blanks_out;
    pace_note(grid_next ? 'b' : 'B');
    next_vblank += rt_video_field_ns;
    if (next_vblank < now) next_vblank = now + rt_video_field_ns;
    if (grid_next) {                    // this was an early blank: the next one is the grid's, when that is not too soon
        uint64_t next = grid_next;
        grid_next = 0;
        while (next < now + gap_ns) next += rt_video_field_ns;
        if (next < now + 2 * rt_video_field_ns) next_vblank = next;
    }
    guest_interrupt(0);
}

// The vertical blank interrupt from the thread that is running the program (ppc_preempt in rt_main.c, when the
// ticker says one is due): the interrupt routine runs on the GPU stand-in's guest state, but no host thread is
// switched for it. On the MiSTer the switch to the stand-in's own thread and back, 60 times a second on top of
// the hand-overs, was a visible part of the profile.
// A thread waits for the stand-in (ppc_spin) and the command stream is empty: what it waits for is the next
// vertical blank. It sleeps until then itself and runs the interrupt right here: the stand-in's thread is not
// woken at all. When the machine is behind (the recent frames took longer than a field) the blank comes at once,
// though never sooner than 8 ms after the one before: a frame that took 20 ms is then followed by the next after
// 20 ms, not after two whole fields. Returns 0 when the stream is not empty (the caller wakes the stand-in).
void rt_video_tick(void);
int rt_video_spin(void) {
    if (!gpu_thread.id || !interrupt_callback || !ring_ptr) return 0;
    if (read_index != M32(MMIO(REG_CP_RB_WPTR)) % ring_dwords) return 0;
    uint64_t now = rt_now_ns();
    pacing();
    if (now < next_vblank) {
        uint64_t until = next_vblank;
        if (frame_ns > behind_ns) {
            uint64_t soonest = last_blank + gap_ns;
            if (soonest < until) until = soonest;
        }
        if (until > now) {
            struct timespec ts;
            clock_gettime(CLOCK_REALTIME, &ts);
            uint64_t n = (uint64_t)ts.tv_nsec + (until - now);
            ts.tv_sec += (time_t)(n / 1000000000ull);
            ts.tv_nsec = (long)(n % 1000000000ull);
            pthread_cond_timedwait(&rt_spin_wake, &rt_gil, &ts);
            rt_wait_ns[0] += rt_now_ns() - now;
            now = rt_now_ns();
        }
        if (now < next_vblank && frame_ns > behind_ns && now >= last_blank + gap_ns) early_blank(now);   // behind: the blank now
    }
    if (now >= next_vblank) rt_video_tick();
    return 1;
}

void rt_video_tick(void) {
    static int inside;
    if (inside || !gpu_thread.id || !interrupt_callback) return;
    inside = 1;
    GuestThread* me = rt_thread;
    rt_thread = &gpu_thread;
    vertical_blank_if_due();
    rt_thread = me;
    inside = 0;
}

// The GPU stand-in sleeps (rt_gil given up: the program's threads run) until it is told there is something to
// look at (rt_gpu_wake: a thread waits for the GPU or goes to sleep itself) or the time is over.
static void gpu_sleep(uint64_t ns) {
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    uint64_t t = (uint64_t)ts.tv_nsec + ns;
    ts.tv_sec += (time_t)(t / 1000000000ull);
    ts.tv_nsec = (long)(t % 1000000000ull);
    pthread_cond_timedwait(&rt_gpu_wake, &rt_gil, &ts);
}
// The command stream waits for something that a vertical blank brings: the stand-in sleeps until the blank is
// due, not a millisecond at a time. When the machine is behind (the recent frames took longer than a field) the
// blank comes early, though never sooner than 8 ms after the one before: a frame that took 20 ms is followed by
// the next after 20 ms, not after two whole fields.
// A frame that ran over its blank (one went out since the swap before, while the program was still working on
// the frame: `first` wait of a WAIT_REG_MEM only) gets its blank 2 ms after that one, whatever the
// recent frames' length: one slow frame among quick ones costs its own lateness, not a whole field more. The
// blanks after it stay on the grid (early_blank), so the pace never passes 60. RT_OVERRUN=0: without.
static unsigned blanks_out, blanks_seen;    // blanks so far; and at the last swap
static void wait_a_moment(int first) {
    uint64_t now = rt_now_ns(), until = next_vblank;
    pacing();
    const int overrun = first && overrun_on && grid_on && blanks_out != blanks_seen;
    const int behind = overrun || frame_ns > behind_ns;
    const uint64_t gap = overrun && gap_ns > 2000000 ? 2000000 : gap_ns;
    if (behind && last_blank + gap < until) until = last_blank + gap;
    if (until > now) { gpu_sleep(until - now); now = rt_now_ns(); }
    if (behind && now < next_vblank && now >= last_blank + gap) early_blank(now);
}

static void execute(uint32_t address, uint32_t dwords);

// the last packets, for the report when the stream stops at a wait
static struct { uint32_t at, head, d[4]; unsigned frame; } history[48];
static unsigned history_count;
static void show_history(void) {
    for (unsigned i = history_count > 48 ? history_count - 48 : 0; i < history_count; i++) {
        typeof(history[0])* h = &history[i % 48];
        if ((h->head >> 30) == 3)
            fprintf(stderr, "gpu:   frame %u, at %08x: packet %02x (%u dwords): %08x %08x %08x %08x\n", h->frame, h->at, (h->head >> 8) & 0x7F,
                    ((h->head >> 16) & 0x3FFF) + 1, h->d[0], h->d[1], h->d[2], h->d[3]);
        else if ((h->head >> 30) == 0)
            fprintf(stderr, "gpu:   frame %u, at %08x: registers from %04x (%u): %08x %08x %08x %08x\n", h->frame, h->at, h->head & 0x7FFF,
                    ((h->head >> 16) & 0x3FFF) + 1, h->d[0], h->d[1], h->d[2], h->d[3]);
    }
}

// one packet at p (a guest address); returns the number of dwords it takes
static uint32_t packet_at(uint32_t p, uint32_t available) {
    uint32_t head = M32(p);
    current_packet = p; current_head = head;
    ++packets;
    if ((head >> 30) != 2) {
        typeof(history[0])* h = &history[history_count++ % 48];
        h->at = p; h->head = head; h->frame = frames;
        for (int i = 0; i < 4; i++) h->d[i] = M32(p + 4 + (uint32_t)i * 4);
    }
    switch (head >> 30) {
    case 0: {
        uint32_t count = ((head >> 16) & 0x3FFF) + 1, base = head & 0x7FFF, one = (head >> 15) & 1;
        if (base + (one ? 1 : count) > REG_COUNT || count > 0x800) {    // not a packet: the reading has lost its place
            static int said;
            if (!said++) {
                fprintf(stderr, "gpu: the command stream is out of step at %08x (%08x), frame %u; the packets before:\n", p, head, frames);
                show_history();
            }
            if (said <= 4 && getenv("RT_STEP_DUMP")) {
                extern uint32_t rt_exec_at, rt_exec_dwords;
                fprintf(stderr, "gpu: out of step at %08x, frame %u, inside the buffer %08x of %u dwords (ring read %u):", p, frames, rt_exec_at, rt_exec_dwords, read_index);
                for (int i = -24; i < 40; i++) fprintf(stderr, "%s%08x", (i & 7) == 0 ? "\n  " : " ", M32(p + (uint32_t)(i * 4)));
                fprintf(stderr, "\n");
            }
            return 1;
        }
        for (uint32_t m = 0; m < count && m + 1 < available; m++) write_register(one ? base : base + m, M32(p + 4 + m * 4));
        return count + 1;
    }
    case 1:
        write_register(head & 0x7FF, M32(p + 4));
        write_register((head >> 11) & 0x7FF, M32(p + 8));
        return 3;
    case 2:
        return 1;
    }
    uint32_t opcode = (head >> 8) & 0x7F, count = ((head >> 16) & 0x3FFF) + 1;
    uint32_t d = p + 4;
#define D(n) M32(d + (n) * 4)
    if (video_log > 1) fprintf(stderr, "gpu: packet %02x, %u dwords\n", opcode, count);
    switch (opcode) {
    case 0x54:                                  // INTERRUPT
        for (int n = 0; n < 6; n++) if (D(0) & (1u << n)) guest_interrupt(1);
        break;
    case 0x64: {                                // the swap (written by VdSwap below)
        // RT_DUMP="300,620": at those swaps every texture the frame's draws used becomes a picture file
        const char* list = getenv("RT_DUMP");
        for (const char* q = list; q && *q; q = strchr(q, ',') ? strchr(q, ',') + 1 : "") {
            if ((unsigned)atoi(q) != frames) continue;
            for (unsigned i = 0; i < texture_count; i++) {
                Texture* t = &textures[i];
                if (t->last_frame != frames) continue;
                char path[512];
                snprintf(path, sizeof path, "%s/tex_%05u_%08x_%ux%u_f%u.ppm", rt_save_root, frames, t->base, t->width, t->height, t->format);
                rt_texture_dump(path, t->base, t->width, t->height, t->format, (int)t->tiled, t->endian, t->pitch);
            }
        }
        ++frames;
        pace_note('S');
        blanks_seen = blanks_out;               // (the next frame's work begins: a blank from here on is one it ran over)
        if (video_log || frames <= 3 || frames % 300 == 0) {
            static uint64_t before;
            uint64_t now = rt_now_ns();
            fprintf(stderr, "gpu: swap %u (%u draws; %.1f swaps a second over the last 300)\n", frames, draws_this_frame,
                    before && frames % 300 == 0 ? 300e9 / (double)(now - before) : 0.0);
            if (frames % 300 == 0) {
                // the screen conversion's work over the same 300: pieces converted of those looked at, table pieces made
                extern unsigned rt_conv_table_pieces, rt_conv_row_pieces, rt_conv_row_pieces_done;
                static unsigned was[3];
                fprintf(stderr, "gpu:   conversion over the last 300: %u of %u row pieces, %u table pieces\n", rt_conv_row_pieces_done - was[0],
                        rt_conv_row_pieces - was[1], rt_conv_table_pieces - was[2]);
                was[0] = rt_conv_row_pieces_done; was[1] = rt_conv_row_pieces; was[2] = rt_conv_table_pieces;
                {   // and the processor time all threads used in that time (100 %: one processor, busy all the time)
                    static uint64_t cpu_before;
                    struct timespec ts;
                    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts);
                    uint64_t cpu = (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
                    static uint64_t wait_before[2];
                    if (before) fprintf(stderr, "gpu:   processor time over the last 300: %.0f %%; waits for the blank %.0f %%, for the stand-in %.0f %%\n",
                                        100.0 * (double)(cpu - cpu_before) / (double)(now - before),
                                        100.0 * (double)(rt_wait_ns[0] - wait_before[0]) / (double)(now - before),
                                        100.0 * (double)(rt_wait_ns[1] - wait_before[1]) / (double)(now - before));
                    cpu_before = cpu; wait_before[0] = rt_wait_ns[0]; wait_before[1] = rt_wait_ns[1];
                }
                before = now;
            }
        }
        draws_this_frame = 0;
        rt_frames = frames;
        rt_imports_mark();                      // (RT_IMPORTS: the count of the system calls starts at a swap)
        rt_state_test();                       // (RT_STATE: the saved games' test)
        if (rt_frame_hook) rt_frame_hook();     // the front end: the picture, the pad, pause, saved games
        {   // how long the last frames took, for the frame skip (rt_skip_screen)
            static uint64_t last;
            uint64_t now = rt_now_ns();
            if (last) frame_ns = (frame_ns * 7 + (now - last)) / 8;
            last = now;
        }
        break;
    }
    case 0x3F: case 0x37:                       // INDIRECT_BUFFER
        execute(D(0) & 0x1FFFFFFFu, D(1) & 0xFFFFF);
        break;
    case 0x3C: {                                // WAIT_REG_MEM
        uint32_t info = D(0), poll = D(1), ref = D(2), mask = D(3);
        unsigned spins = 0;
        for (;;) {
            uint32_t value = (info & 0x10) ? gpu_load(poll) : regs[poll % REG_COUNT];
            if (compare(info, value & mask, ref)) { if (spins) pace_note('E'); break; }
            pace_note(spins ? 'w' : 'W');
            wait_a_moment(spins == 0);
            vertical_blank_if_due();        // what the stream waits for may be the interrupt's doing
            if (++spins == 600) {
                fprintf(stderr, "gpu: a WAIT_REG_MEM has waited 3 s (info %x, at %08x, wants %08x of mask %08x; it reads %08x)\n", info, poll, ref, mask, value);
                fprintf(stderr, "gpu:   scratch write-back: mask %08x (as memory %08x), address %08x (as memory %08x), registers 0578.. %08x %08x\n",
                        regs[REG_SCRATCH_UMSK], M32(MMIO(REG_SCRATCH_UMSK)), regs[REG_SCRATCH_ADDR], M32(MMIO(REG_SCRATCH_ADDR)),
                        regs[REG_SCRATCH_REG0], regs[REG_SCRATCH_REG0 + 1]);
                show_history();
            }
        }
        break;
    }
    case 0x21: {                                // REG_RMW
        uint32_t info = D(0), value = regs[(info & 0x1FFF) % REG_COUNT];
        value &= (info >> 31) ? regs[(D(1) & 0x1FFF) % REG_COUNT] : D(1);
        value |= ((info >> 30) & 1) ? regs[(D(2) & 0x1FFF) % REG_COUNT] : D(2);
        write_register(info & 0x1FFF, value);
        break;
    }
    case 0x3E:                                  // REG_TO_MEM
        gpu_store(D(1), regs[D(0) % REG_COUNT]);
        break;
    case 0x3D:                                  // MEM_WRITE
        for (uint32_t i = 0; i + 1 < count; i++) gpu_store(D(0) + i * 4, D(1 + i));
        break;
    case 0x45: {                                // COND_WRITE
        uint32_t info = D(0), value = (info & 0x10) ? gpu_load(D(1)) : regs[D(1) % REG_COUNT];
        if (compare(info, value & D(3), D(2))) {
            if (info & 0x100) gpu_store(D(4), D(5)); else write_register(D(4), D(5));
        }
        break;
    }
    case 0x46: case 0x58: case 0x59: case 0x5A: case 0x5B:      // EVENT_WRITE and its kin
        write_register(0x21F9, D(0) & 0x3F);
        if (opcode == 0x58 && count >= 3) {                     // a write of a value when the shaders are done: at once
            if (D(0) & 0x80000000u) gpu_store(D(1), 0);         // (the vertex and pixel counters: zero)
            else gpu_store(D(1), D(2));
        }
        if (opcode == 0x5A && count >= 2) {                     // the screen extent: all of it
            uint32_t a = D(1) & ~3u;
            for (int i = 0; i < 6; i++) W16(a + (uint32_t)i * 2, i == 3 ? 0x0FFF : 0);
        }
        break;
    case 0x2D: {                                // SET_CONSTANT
        uint32_t index = D(0) & 0x7FF, type = (D(0) >> 16) & 0xFF;
        static const uint32_t bases[5] = {0x4000, 0x4800, 0x4900, 0x4908, 0x2000};
        if (type < 5) for (uint32_t i = 0; i + 1 < count; i++) write_register(bases[type] + index + i, D(1 + i));
        break;
    }
    case 0x55: case 0x56:                       // SET_CONSTANT2, SET_SHADER_CONSTANTS
        for (uint32_t i = 0; i + 1 < count; i++) write_register((D(0) & 0xFFFF) + i, D(1 + i));
        break;
    case 0x2F: {                                // LOAD_ALU_CONSTANT
        uint32_t address = D(0) & 0x3FFFFFFFu, index = D(1) & 0x7FF, type = (D(1) >> 16) & 0xFF, n = D(2) & 0xFFF;
        static const uint32_t bases[5] = {0x4000, 0x4800, 0x4900, 0x4908, 0x2000};
        if (type < 5) for (uint32_t i = 0; i < n; i++) write_register(bases[type] + index + i, M32(address + i * 4));
        break;
    }
    case 0x22: case 0x36:                       // DRAW_INDX, DRAW_INDX_2
        ++draws_this_frame;
        note_textures();
        break;
    default:
        break;                                  // everything else only matters to a GPU that draws
    }
#undef D
    return count + 1;
}

uint32_t rt_exec_at, rt_exec_dwords;    // the indirect buffer being read (for the out-of-step report)
static void execute(uint32_t address, uint32_t dwords) {
    uint32_t at = rt_exec_at, n = rt_exec_dwords;
    rt_exec_at = address; rt_exec_dwords = dwords;
    for (uint32_t i = 0; i < dwords;) i += packet_at(address + i * 4, dwords - i);
    rt_exec_at = at; rt_exec_dwords = n;
}

// ---- the GPU's thread: packets as the write pointer moves, a vertical blank interrupt 60 times a second
static void* gpu_host_thread(void* arg) {
    (void)arg;
    pthread_mutex_lock(&rt_gil);
    gpu_thread.id = 1000;
    rt_prepare_thread(&gpu_thread);
    W8(gpu_thread.pcr + 0x10C, 2);          // interrupts arrive on processor 2, and the program's handler looks
    next_vblank = rt_now_ns() + rt_video_field_ns;
    for (;;) {
        if (ring_ptr) {
            uint32_t write_index = M32(MMIO(REG_CP_RB_WPTR)) % ring_dwords;
            unsigned guard = 0;
            while (read_index != write_index && guard++ < 100000) {
                uint32_t available = write_index > read_index ? write_index - read_index : ring_dwords - read_index;
                uint32_t at = ring_ptr + read_index * 4;
                // A packet that goes over the ring's end continues at its start: it is read from a copy in one
                // piece. (Read straight on, an INDIRECT_BUFFER packet there took its length from the memory behind
                // the ring: thousands of dwords of other data were then read as packets, "out of step", and one
                // of them was sooner or later an INTERRUPT packet the program did not expect: its Direct3D stopped
                // with "Unanticipated CPU_INTERRUPT". The ring is 8192 dwords and a quiet frame takes 4, so that
                // was first possible some 34 seconds after the start and then every 34 seconds; 2026-12-23.)
                {
                    uint32_t head = M32(at), kind = head >> 30;
                    uint32_t need = kind == 1 ? 3 : kind == 2 ? 1 : ((head >> 16) & 0x3FFF) + 2;
                    if (need > ring_dwords - read_index && ring_copy) {
                        for (uint32_t i = 0; i < need; i++) W32(ring_copy + i * 4, M32(ring_ptr + ((read_index + i) % ring_dwords) * 4));
                        at = ring_copy;
                        available = need;
                    }
                }
                uint32_t used = packet_at(at, available);
                read_index = (read_index + used) % ring_dwords;
                if (rptr_writeback) W32(rptr_writeback, read_index);
                write_index = M32(MMIO(REG_CP_RB_WPTR)) % ring_dwords;
            }
        }
        vertical_blank_if_due();
        pthread_cond_broadcast(&rt_spin_wake);      // a thread that waits for the GPU (ppc_spin) looks again
        // until the next vertical blank at most. A thread that goes to sleep or waits for the stand-in wakes it
        // (rt_gpu_wake), so commands written without a wait after them are not left lying.
        uint64_t now = rt_now_ns(), sleep = next_vblank > now ? next_vblank - now : 0;
        gpu_sleep(sleep + 200000);
    }
    return NULL;
}

// ---- the system calls
static void fill_video_mode(uint32_t p) {
    memset(HOSTP(p), 0, 48);
    W32(p, 1280); W32(p + 4, 720);      // display width and height
    W32(p + 8, 0);                      // not interlaced
    W32(p + 12, 1);                     // widescreen
    W32(p + 16, 1);                     // high definition
    W32(p + 20, 0x42700000);            // 60.0 Hz
    W32(p + 24, 1);                     // NTSC-M
    W32(p + 28, 0x4A);
    W32(p + 32, 1);
}
static void XGetLanguage(PPC* s) { RET(1); }                 // English
static void XGetGameRegion(PPC* s) { RET(0x00FF); }          // North America, all
static void XGetVideoMode(PPC* s) { fill_video_mode(A(0)); }
static void VdQueryVideoMode(PPC* s) { fill_video_mode(A(0)); }
static void VdQueryVideoFlags(PPC* s) { RET(3); }            // widescreen, high definition
static void VdGetCurrentDisplayInformation(PPC* s) {
    uint32_t p = A(0);
    memset(HOSTP(p), 0, 0x58);
    W16(p, 1280); W16(p + 2, 720);                           // the front buffer
    W32(p + 4 + 8, 1280); W32(p + 4 + 12, 720);              // the scaler's source rectangle
    W32(p + 4 + 16, 1280); W32(p + 4 + 20, 720);             // its output
    W32(p + 4 + 24, 1); W32(p + 4 + 28, 1);
    W16(p + 0x4C, 1280); W16(p + 0x4E, 720);
    W32(p + 0x50, 0x42700000);
}
static void VdInitializeEngines(PPC* s) { RET(1); }
static void VdGetGraphicsAsicID(PPC* s) { RET(0x11); }
static void VdIsHSIOTrainingSucceeded(PPC* s) { RET(1); }
static void zero(PPC* s) { RET(0); }
static void VdSetGraphicsInterruptCallback(PPC* s) {
    interrupt_callback = A(0);
    interrupt_data = A(1);
    fprintf(stderr, "gpu: interrupt callback %08x (data %08x)\n", interrupt_callback, interrupt_data);
}
static void VdInitializeRingBuffer(PPC* s) {
    ring_ptr = A(0);
    ring_dwords = (1u << (A(1) + 3)) / 4;
    read_index = 0;
    fprintf(stderr, "gpu: ring buffer at %08x, %u dwords\n", ring_ptr, ring_dwords);
    static int started;
    if (!started) {
        started = 1;
        if (getenv("RT_VIDEO_LOG")) video_log = atoi(getenv("RT_VIDEO_LOG"));
        console_registers();
        pthread_t host;
        pthread_create(&host, NULL, gpu_host_thread, NULL);
    }
}
static void VdEnableRingBufferRPtrWriteBack(PPC* s) {
    rptr_writeback = A(0);
    fprintf(stderr, "gpu: read pointer written back to %08x\n", rptr_writeback);
}
static void VdGetSystemCommandBuffer(PPC* s) {
    memset(HOSTP(A(0)), 0, 0x94);
    W32(A(0), 0xBEEF0000u);
    W32(A(1), 0xBEEF0001u);
}
static void VdInitializeScalerCommandBuffer(PPC* s) {
    uint32_t dest = (uint32_t)s->r[13] ? M32((uint32_t)s->r[1] + 0x54 + 2 * 8 + 4) : 0, n = M32((uint32_t)s->r[1] + 0x54 + 3 * 8 + 4);
    // the eleventh and twelfth arguments are on the stack: where the commands go and how many dwords
    if (n > 0x1000) n = 0;
    for (uint32_t i = 0; i < n; i++) W32(dest + i * 4, 0x80000000u);
    RET(n);
}
static void VdPersistDisplay(PPC* s) {
    if (A(1)) W32(A(1), rt_alloc_physical(0x1000, 0x1000));
    RET(1);
}
static void VdSwap(PPC* s) {            // (buffer, fetch constant, ?, ?, ?, front buffer*, format*, colour space*, width*, height*)
    // The 64 dwords the program left free in its command stream for the system: all "no operation" packets, and
    // the swap packet (4 dwords of data: its mark, the front buffer, two unused) at their end. Nothing else is put
    // there: this program's Direct3D (2005) writes a packet of its own over the block's first four dwords after
    // the call, and a register write of ours ahead of the swap packet threw the reading out of step.
    uint32_t buffer = A(0), fetch = A(1);
    uint32_t front = (M32(fetch + 4) >> 12) << 12;
    for (uint32_t i = 0; i < 59; i++) W32(buffer + i * 4, 0x80000000u);
    W32(buffer + 59 * 4, (3u << 30) | (3u << 16) | (0x64u << 8));
    W32(buffer + 60 * 4, 0x53574150);
    W32(buffer + 61 * 4, front & 0x1FFFFFFFu);
    W32(buffer + 62 * 4, 0);
    W32(buffer + 63 * 4, 0);
}

const ImportEntry rt_video_imports[] = {
    {"XGetLanguage", XGetLanguage}, {"XGetGameRegion", XGetGameRegion}, {"XGetVideoMode", XGetVideoMode},
    {"VdQueryVideoMode", VdQueryVideoMode}, {"VdQueryVideoFlags", VdQueryVideoFlags},
    {"VdGetCurrentDisplayInformation", VdGetCurrentDisplayInformation}, {"VdGetCurrentDisplayGamma", zero},
    {"VdInitializeEngines", VdInitializeEngines}, {"VdShutdownEngines", zero}, {"VdGetGraphicsAsicID", VdGetGraphicsAsicID},
    {"VdIsHSIOTrainingSucceeded", VdIsHSIOTrainingSucceeded}, {"VdEnableDisableClockGating", zero},
    {"VdSetDisplayMode", zero}, {"VdCallGraphicsNotificationRoutines", zero},
    {"VdSetSystemCommandBufferGpuIdentifierAddress", zero}, {"VdInitializeEDRAM", zero}, {"VdRetrainEDRAM", zero},
    {"VdRetrainEDRAMWorker", zero},
    {"VdSetGraphicsInterruptCallback", VdSetGraphicsInterruptCallback}, {"VdInitializeRingBuffer", VdInitializeRingBuffer},
    {"VdEnableRingBufferRPtrWriteBack", VdEnableRingBufferRPtrWriteBack}, {"VdGetSystemCommandBuffer", VdGetSystemCommandBuffer},
    {"VdInitializeScalerCommandBuffer", VdInitializeScalerCommandBuffer}, {"VdPersistDisplay", VdPersistDisplay},
    {"VdSwap", VdSwap},
    {NULL, NULL}};

// ---------------------------------------------------------------- for saved games (rt_state.c)
// The stand-in's registers and its place in the command stream. A save and a load both happen inside the swap
// packet, so the place is the same point of the stream both times.
size_t rt_video_state(uint8_t* buf, int load) {
    uint32_t small[6];
    if (!load) {
        small[0] = ring_ptr; small[1] = ring_dwords; small[2] = read_index; small[3] = rptr_writeback;
        small[4] = interrupt_callback; small[5] = interrupt_data;
        memcpy(buf, small, sizeof small);
        memcpy(buf + sizeof small, regs, sizeof regs);
    } else {
        memcpy(small, buf, sizeof small);
        ring_ptr = small[0]; ring_dwords = small[1]; read_index = small[2]; rptr_writeback = small[3];
        interrupt_callback = small[4]; interrupt_data = small[5];
        memcpy(regs, buf + sizeof small, sizeof regs);
    }
    return sizeof small + sizeof regs;
}
// the game's picture: the texture the program shows it from (400 x 256, 16 bits a pixel, 512 pixels a row)
const uint8_t* rt_video_picture(void) { return HOSTP(0x08B38000u); }

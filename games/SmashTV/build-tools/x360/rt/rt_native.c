// rt_native.c: the screen conversion's two loops with a memory of what they did last time (called from the
// hand-written stretches in natives.py).
//
// Once a frame the emulator inside the program (1) makes a table "pixel value -> 16-bit colour" from the arcade
// machine's palette, up to 65536 entries, and (2) converts every pixel of the arcade screen through it into the
// texture that is shown. Most of both is the same from one frame to the next: the palette rarely changes, and
// most of the picture stands still. So each loop keeps a copy of its input and redoes only the parts whose input
// changed: the table in pieces of 64 entries, a screen row in pieces of 16 pixels. When a few of the table's pieces
// change (the game cycles some colours every frame while it is played), the row pieces that use one of them are
// converted again: each row piece remembers which table pieces its pixels use (32 bits: the table piece's number
// modulo 32). When all of the table is made again, so is every row. Other code that writes the same table or texture rows tells
// (rt_conv_invalidate, rt_conv_row_written), and once a second everything is redone regardless.
// RT_CONV_CACHE=0 switches the memory off (every call converts everything, as the program's own loops do).
// MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
#include "rt.h"
#include <stdlib.h>
#ifdef __ARM_NEON
#include <arm_neon.h>
#endif

#define TABLE_BYTES 131072
#define ROW_SLOTS 1024
#define ROW_PIXELS 512

static int cache_on = -1;
static uint32_t generation = 1;         // goes up whenever the table's contents change: rows of an older one are redone
static uint8_t* seen_source;            // the table's input last time (palette numbers)
static uint8_t* seen_palette;           // and the palette's colours
static uint32_t table_key[4];           // source, table, palette, entries
static unsigned table_calls;
unsigned rt_conv_table_pieces, rt_conv_row_pieces, rt_conv_row_pieces_done;     // for the report

static struct { uint32_t dst, generation, pixels, frame; } row_tag[ROW_SLOTS];
static uint8_t (*row_seen)[ROW_PIXELS * 2];
static uint32_t (*row_uses)[ROW_PIXELS / 16 + 1];      // for each piece of a row: the table pieces its pixels use
static uint32_t conv_frame;             // counts the conversions (frame_begins)
static uint32_t frame_changed;          // the table pieces that changed in this conversion (the same 32 bits)
static int uses_on = -1;                // RT_CONV_USES=0: as before (any change of the table: every row again)
#define USES_BIT(index) (1u << (((index) >> 6) & 31))
static uint32_t row_key[2];             // mask, table
// When nearly all of the picture changes from frame to frame (a scrolling or zooming scene) the compares only
// cost: after three such frames the rows are converted without them for the next 12 frames, then it is tried again.
static unsigned frame_pieces, frame_pieces_done, plain_frames;

// a new frame's conversion begins (the table is made first)
static void frame_begins(void) {
    static unsigned settling;                           // frames after a restart that do not count (the first redoes all)
    if (plain_frames) {
        if (--plain_frames == 0) { generation++; settling = 2; }       // the rows' memory is stale: all of them once
    } else if (settling) {
        settling--;
    } else if (frame_pieces > 1000) {
        static unsigned busy;                           // frames in a row with more than 9 pieces of 10 changed
        busy = frame_pieces_done * 10 > frame_pieces * 9 ? busy + 1 : 0;
        if (busy >= 3) { plain_frames = 12; busy = 0; }
    }
    frame_pieces = frame_pieces_done = 0;
    conv_frame++;
    frame_changed = 0;
}
// table entries first..first+63 changed (their place in the colour table)
static inline void table_piece_changed(uint32_t first) {
    if (uses_on) frame_changed |= USES_BIT(first) | USES_BIT(first + 63);
    else generation++;
}

static int on(void) {
    if (cache_on < 0) {
        const char* e = getenv("RT_CONV_CACHE");
        cache_on = !(e && *e == '0');
        seen_source = malloc(TABLE_BYTES);
        seen_palette = malloc(TABLE_BYTES);
        row_seen = malloc(sizeof *row_seen * ROW_SLOTS);
        row_uses = malloc(sizeof *row_uses * ROW_SLOTS);
        if (!seen_source || !seen_palette || !row_seen || !row_uses) cache_on = 0;
        e = getenv("RT_CONV_USES");
        uses_on = !(e && *e == '0');
    }
    return cache_on;
}

// The palette's colours (a fixed table of the emulator's: arcade colour -> the texture's colour) against the copy:
// a sixteenth of it on each call, in turn, so a change is seen within 16 frames at the latest (comparing all
// 128 KB every frame showed in the MiSTer's profile; the table changes only when the emulator's picture settings do).
static int palette_changed(const uint8_t* pp) {
    static unsigned turn;
    const unsigned part = TABLE_BYTES / 16, at = (turn++ & 15) * part;
    return memcmp(pp + at, seen_palette + at, part) != 0;
}

// A front end's picture, made right here (rt_conv_direct): the screen rows as 32-bit pixels into its own buffer,
// instead of the program's 16-bit texture that the front end would convert a second time. For that the colour
// table has a twin with the front end's 32-bit colours (argb_table, the same index), kept up wherever the table
// is made; the front end gives the two byte tables that turn a 16-bit colour into its 32 bits.
static uint32_t* direct_picture;        // width x height pixels, or null: the texture as the program makes it
static int direct_width, direct_height;
static uint32_t direct_texture;         // the texture's address (row 0), 1024 bytes a row
static const uint32_t* direct_high;     // 256 entries each: the colour's first byte, its second byte
static const uint32_t* direct_low;
static int direct_plain;                // the two tables' green parts cannot pass 255 together: a plain sum
int rt_conv_direct_both;                // a check: the texture is written as well
unsigned rt_conv_direct_why[5];         // misses: a row copied by other code, another colour table, another place; the last place and length
static uint32_t* argb_table;            // 65536 + 64 entries
static uint32_t argb_table_base;        // the colour table's address the twin belongs to
unsigned rt_conv_direct_missed;         // rows that went to the texture only (another path wrote them): the front end
                                        // then takes that frame from the texture

static inline uint32_t argb_of(const uint8_t* c) {
    uint32_t high = direct_high[c[0]], low = direct_low[c[1]];
    if (direct_plain) return high + low;
    uint32_t green = (high & 0xFF00u) + (low & 0xFF00u);
    return (high & 0xFFFF0000u) | (green > 0xFF00u ? 0xFF00u : green) | (low & 0xFFu);
}
void rt_conv_invalidate(void);
// the front end's buffer and colour tables (null picture: off). Every call makes everything again.
void rt_conv_direct(uint32_t* picture, int width, int height, uint32_t texture, const uint32_t* high, const uint32_t* low, int plain) {
    if (picture && !argb_table) argb_table = calloc(65536 + 64, sizeof *argb_table);
    direct_picture = argb_table ? picture : NULL;
    direct_width = width; direct_height = height; direct_texture = texture & PPC_ARENA_MASK;
    direct_high = high; direct_low = low; direct_plain = plain;
    rt_conv_invalidate();
}

// table entries first..end-1 at dp (its place in the colour table: `index` entries from the table's start)
static inline void entries_at(const uint8_t* sp, uint8_t* dp, const uint8_t* pp, uint32_t first, uint32_t end, uint32_t index) {
    for (uint32_t i = first; i < end; i++) {
        uint16_t v, c;
        __builtin_memcpy(&v, sp + i * 2, 2);
        __builtin_memcpy(&c, pp + __builtin_bswap16(v) * 2u, 2);
        __builtin_memcpy(dp + i * 2, &c, 2);
        if (direct_picture && index + i < 65536 + 64) argb_table[index + i] = argb_of((const uint8_t*)&c);
    }
}
static inline void entries(const uint8_t* sp, uint8_t* dp, const uint8_t* pp, uint32_t first, uint32_t end) {
    entries_at(sp, dp, pp, first, end, 0);
}

// somebody else wrote into the table: the next call makes all of it, and every row is converted again
void rt_conv_invalidate(void) {
    table_key[3] = 0;
    generation++;
}

// table[i] = palette[source[i]] for n entries (guest addresses; the 16-bit values are copied as they are)
void rt_conv_table(uint32_t n, uint32_t source, uint32_t table, uint32_t palette) {
    const uint8_t* sp = HOSTP(source);
    uint8_t* dp = HOSTP(table);
    const uint8_t* pp = HOSTP(palette);
    frame_begins();
    argb_table_base = table;
    if (!on() || n * 2 > TABLE_BYTES || !n) { entries(sp, dp, pp, 0, n); generation++; return; }
    int all = table_key[0] != source || table_key[1] != table || table_key[2] != palette || table_key[3] != n
        || (++table_calls & 63) == 0 || palette_changed(pp);
    if (all) {
        table_key[0] = source; table_key[1] = table; table_key[2] = palette; table_key[3] = n;
        memcpy(seen_palette, pp, TABLE_BYTES);
        memcpy(seen_source, sp, n * 2);
        entries(sp, dp, pp, 0, n);
        generation++;
        rt_conv_table_pieces += (n + 63) / 64;
        return;
    }
    for (uint32_t i = 0; i < n; i += 64) {
        uint32_t end = i + 64 < n ? i + 64 : n;
        if (!memcmp(sp + i * 2, seen_source + i * 2, (end - i) * 2)) continue;
        memcpy(seen_source + i * 2, sp + i * 2, (end - i) * 2);
        entries(sp, dp, pp, i, end);
        table_piece_changed(i);
        rt_conv_table_pieces++;
    }
}

// The table's other form (another screen mode of the emulator): `count` banks of 64 colours; bank j goes to the
// table at entry list[j] (16-bit numbers), from the next 64 palette numbers of the source.
void rt_conv_bank(uint32_t count, uint32_t list, uint32_t source, uint32_t table, uint32_t palette) {
    const uint8_t* lp = HOSTP(list);
    const uint8_t* sp = HOSTP(source);
    uint8_t* dp = HOSTP(table);
    const uint8_t* pp = HOSTP(palette);
    static uint8_t seen_list[1024];
    frame_begins();
    const uint32_t marker = 0xB0000000u | count;
    int usable = on() && count && count <= 512 && count * 128 <= TABLE_BYTES;
    argb_table_base = table;
    int all = !usable || table_key[0] != source || table_key[1] != table || table_key[2] != palette || table_key[3] != marker
        || (++table_calls & 63) == 0 || memcmp(lp, seen_list, count * 2) != 0 || palette_changed(pp);
    if (all && usable) {
        table_key[0] = source; table_key[1] = table; table_key[2] = palette; table_key[3] = marker;
        memcpy(seen_list, lp, count * 2);
        memcpy(seen_palette, pp, TABLE_BYTES);
    }
    if (all) generation++;
    for (uint32_t j = 0; j < count; j++) {
        const uint8_t* src = sp + j * 128;
        if (!all && !memcmp(src, seen_source + j * 128, 128)) continue;
        if (usable) memcpy(seen_source + j * 128, src, 128);
        uint16_t at;
        __builtin_memcpy(&at, lp + j * 2, 2);
        entries_at(src, dp + __builtin_bswap16(at) * 2u, pp, 0, 64, __builtin_bswap16(at));
        if (!all) table_piece_changed(__builtin_bswap16(at));
        rt_conv_table_pieces++;
    }
}

// where a texture row's pixels are in the front end's picture, or null (not the game's texture, outside it, or
// another colour table than the twin's)
static uint32_t* direct_row;
static inline void direct_row_of(uint32_t dst, uint32_t n, uint32_t table) {
    direct_row = NULL;
    if (!direct_picture || table != argb_table_base) return;
    uint32_t offset = (dst & PPC_ARENA_MASK) - direct_texture;
    uint32_t row = offset >> 10, column = (offset & 1023) >> 1;
    if (row < (uint32_t)direct_height && column + n <= (uint32_t)direct_width) direct_row = direct_picture + row * (uint32_t)direct_width + column;
}
// 16 pixels' places in the colour table (idx) and the table pieces they use (USES_BIT of each). On the MiSTer the
// byte swap, the mask and the 16 bits are vector work: what is left for each pixel is one table read and one store.
static inline uint32_t indices16(const uint8_t* sp, uint32_t mask, uint16_t* idx) {
#ifdef __ARM_NEON
    const uint16x8_t m = vdupq_n_u16((uint16_t)mask), five = vdupq_n_u16(31);
    const uint16x8_t a = vandq_u16(vreinterpretq_u16_u8(vrev16q_u8(vld1q_u8(sp))), m);
    const uint16x8_t b = vandq_u16(vreinterpretq_u16_u8(vrev16q_u8(vld1q_u8(sp + 16))), m);
    vst1q_u16(idx, a);
    vst1q_u16(idx + 8, b);
    const uint16x8_t pa = vandq_u16(vshrq_n_u16(a, 6), five), pb = vandq_u16(vshrq_n_u16(b, 6), five);
    const uint32x4_t one = vdupq_n_u32(1);
    uint32x4_t u = vshlq_u32(one, vreinterpretq_s32_u32(vmovl_u16(vget_low_u16(pa))));
    u = vorrq_u32(u, vshlq_u32(one, vreinterpretq_s32_u32(vmovl_u16(vget_high_u16(pa)))));
    u = vorrq_u32(u, vshlq_u32(one, vreinterpretq_s32_u32(vmovl_u16(vget_low_u16(pb)))));
    u = vorrq_u32(u, vshlq_u32(one, vreinterpretq_s32_u32(vmovl_u16(vget_high_u16(pb)))));
    const uint32x2_t h = vorr_u32(vget_low_u32(u), vget_high_u32(u));
#ifdef RT_CONV_SELFTEST     // (a test build: the vector work against the plain loop below, a line for the first difference and every million pieces)
    {
        static unsigned pieces, wrong;
        uint32_t plain = 0;
        int differ = 0;
        for (int k = 0; k < 16; k++) {
            uint16_t v;
            __builtin_memcpy(&v, sp + k * 2, 2);
            const uint16_t index = (uint16_t)(__builtin_bswap16(v) & mask);
            differ |= index != idx[k];
            plain |= USES_BIT(index);
        }
        differ |= plain != (vget_lane_u32(h, 0) | vget_lane_u32(h, 1));
        if (differ && !wrong++) fprintf(stderr, "conv check: the vector work differs at piece %u\n", pieces);
        if (++pieces % 1000000 == 0) fprintf(stderr, "conv check: %u pieces, %u differ\n", pieces, wrong);
    }
#endif
    return vget_lane_u32(h, 0) | vget_lane_u32(h, 1);
#else
    uint32_t uses = 0;
    for (int k = 0; k < 16; k++) {
        uint16_t v;
        __builtin_memcpy(&v, sp + k * 2, 2);
        idx[k] = (uint16_t)(__builtin_bswap16(v) & mask);
        uses |= USES_BIT(idx[k]);
    }
    return uses;
#endif
}
// (returns the table pieces the pixels use: USES_BIT of each)
static inline uint32_t pixels(const uint8_t* sp, uint8_t* dp, const uint8_t* tp, uint32_t mask, uint32_t first, uint32_t end) {
    uint32_t uses = 0;
    if (end - first == 16) {                    // a whole piece
        uint16_t idx[16];
        uses = indices16(sp + first * 2, mask, idx);
        if (direct_row) {
            uint32_t* out = direct_row + first;
            for (int k = 0; k < 16; k++) out[k] = argb_table[idx[k]];
            if (!rt_conv_direct_both) return uses;
        }
        uint8_t* out = dp + first * 2;
        for (int k = 0; k < 16; k++) __builtin_memcpy(out + k * 2, tp + idx[k] * 2u, 2);
        return uses;
    }
    if (direct_row) {                           // the front end's picture: one table read a pixel, the texture left alone
        for (uint32_t i = first; i < end; i++) {
            uint16_t v;
            __builtin_memcpy(&v, sp + i * 2, 2);
            uint32_t index = __builtin_bswap16(v) & mask;
            uses |= USES_BIT(index);
            direct_row[i] = argb_table[index];
        }
        if (!rt_conv_direct_both) return uses;
    }
    for (uint32_t i = first; i < end; i++) {
        uint16_t v, c;
        __builtin_memcpy(&v, sp + i * 2, 2);
        uint32_t index = __builtin_bswap16(v) & mask;
        uses |= USES_BIT(index);
        __builtin_memcpy(&c, tp + index * 2u, 2);
        __builtin_memcpy(dp + i * 2, &c, 2);
    }
    return uses;
}

// somebody else wrote this texture row: its next conversion does all of it
void rt_conv_row_written(uint32_t dst, uint32_t source) {
    if (direct_picture) {
        // the emulator copies a ready texture row (a blank one, for the lines the arcade machine does not show)
        // over this one: the same for the front end's picture, when the row is in it
        uint32_t offset = (dst & PPC_ARENA_MASK) - direct_texture;
        uint32_t row = offset >> 10;
        if (!(offset & 1023) && row < (uint32_t)direct_height) {
            const uint8_t* sp = HOSTP(source);
            uint32_t* out = direct_picture + row * (uint32_t)direct_width;
            for (int x = 0; x < direct_width; x++) out[x] = argb_of(sp + x * 2);
        } else if (row < (uint32_t)direct_height) { rt_conv_direct_missed++; rt_conv_direct_why[0]++; }
    }
    unsigned slot = (dst >> 10) & (ROW_SLOTS - 1);
    if (row_tag[slot].dst == dst) row_tag[slot].generation = 0;
}

// one screen row: dst[i] = table[source[i] & mask] for n pixels
void rt_conv_row(uint32_t source, uint32_t dst, uint32_t n, uint32_t mask, uint32_t table) {
    const uint8_t* sp = HOSTP(source);
    uint8_t* dp = HOSTP(dst);
    const uint8_t* tp = HOSTP(table);
    direct_row_of(dst, n, table);
    if (direct_picture && !direct_row) {
        rt_conv_direct_missed++; rt_conv_direct_why[table != argb_table_base ? 1 : 2]++;
        rt_conv_direct_why[3] = dst; rt_conv_direct_why[4] = n;
    }
    if (!on() || n > ROW_PIXELS || plain_frames) {
        pixels(sp, dp, tp, mask, 0, n);
        rt_conv_row_pieces += (n + 15) / 16; rt_conv_row_pieces_done += (n + 15) / 16;
        return;
    }
    const unsigned done_before = rt_conv_row_pieces_done;
    frame_pieces += (n + 15) / 16;
    if (row_key[0] != mask || row_key[1] != table) { row_key[0] = mask; row_key[1] = table; generation++; }
    unsigned slot = (dst >> 10) & (ROW_SLOTS - 1);
    uint8_t* seen = row_seen[slot];
    uint32_t* uses = row_uses[slot];
    rt_conv_row_pieces += (n + 15) / 16;
    // the table pieces that changed since this row was converted: this conversion's when the row was there in the
    // one before (or already in this one); all of them otherwise
    const uint32_t stale = row_tag[slot].frame == conv_frame || row_tag[slot].frame + 1 == conv_frame ? frame_changed : 0xFFFFFFFFu;
    if (row_tag[slot].dst != dst || row_tag[slot].generation != generation || row_tag[slot].pixels != n) {
        row_tag[slot].dst = dst; row_tag[slot].generation = generation; row_tag[slot].pixels = n; row_tag[slot].frame = conv_frame;
        memcpy(seen, sp, n * 2);
        for (uint32_t i = 0; i < n; i += 16) uses[i >> 4] = pixels(sp, dp, tp, mask, i, i + 16 < n ? i + 16 : n);
        rt_conv_row_pieces_done += (n + 15) / 16;
        frame_pieces_done += (n + 15) / 16;
        return;
    }
    row_tag[slot].frame = conv_frame;
    uint32_t i = 0;
    for (; i + 16 <= n; i += 16) {              // whole pieces: the compare and the copy in line
        {   // (eight words compared in the ordinary registers: no library call, no move out of the vector unit)
            uint32_t a[8], o[8];
            // (the SS1's profile of 2026-12-20: a seventh of this function's time was the wait for the first word of
            // the row's memory: asked for three pieces ahead, with the pixels)
            __builtin_prefetch(seen + i * 2 + 96);
            __builtin_prefetch(sp + i * 2 + 96);
            __builtin_memcpy(a, sp + i * 2, 32);
            __builtin_memcpy(o, seen + i * 2, 32);
            if (!((a[0] ^ o[0]) | (a[1] ^ o[1]) | (a[2] ^ o[2]) | (a[3] ^ o[3]) | (a[4] ^ o[4]) | (a[5] ^ o[5]) | (a[6] ^ o[6]) | (a[7] ^ o[7]))) {
                if (!(uses[i >> 4] & stale)) continue;          // the same pixels, and none of their colours changed
            } else __builtin_memcpy(seen + i * 2, a, 32);
        }
        uses[i >> 4] = pixels(sp, dp, tp, mask, i, i + 16);
        rt_conv_row_pieces_done++;
    }
    if (i < n) {
        int same = !memcmp(sp + i * 2, seen + i * 2, (n - i) * 2);
        if (!same || (uses[i >> 4] & stale)) {
            if (!same) memcpy(seen + i * 2, sp + i * 2, (n - i) * 2);
            uses[i >> 4] = pixels(sp, dp, tp, mask, i, n);
            rt_conv_row_pieces_done++;
        }
    }
    frame_pieces_done += rt_conv_row_pieces_done - done_before;
}

// The emulator's sprite copy (the translated functions 820b3268 and, for a mirrored sprite, 820b32c8): h rows of
// w pixels, one byte a pixel in the source (read backwards when mirrored), two in the destination (1024 bytes a
// row). A pixel that is not 0 is stored as the two bytes (palette, pixel); 0 is see-through. Sprites are mostly
// see-through at their edges: four source pixels that are all 0 are passed over with one compare.
void rt_blit(uint32_t w, uint32_t h, uint32_t source, uint32_t dst, uint32_t palette, uint32_t pitch, int mirrored) {
    const uint8_t high = (uint8_t)palette;
    do {
        const uint8_t* sp = HOSTP(source);
        uint8_t* dp = HOSTP(dst);
        uint32_t x = 0;
#ifdef __ARM_NEON
        // eight pixels at a time: the (palette, pixel) pairs take the place of the destination where the pixel is not 0
        const uint8x8_t highs = vdup_n_u8(high);
        for (; x + 8 <= w; x += 8) {
            uint8x8_t p = mirrored ? vrev64_u8(vld1_u8(sp - x - 7)) : vld1_u8(sp + x);
            uint8x8_t zero = vceq_u8(p, vdup_n_u8(0));     // (no early way out for eight see-through pixels: moving the
                                                           // answer from the vector unit to a branch costs more than the blend)
            uint8x8x2_t pairs = vzip_u8(highs, p), keep = vzip_u8(zero, zero);
            uint8x16_t old = vld1q_u8(dp + x * 2);
            vst1q_u8(dp + x * 2, vbslq_u8(vcombine_u8(keep.val[0], keep.val[1]), old, vcombine_u8(pairs.val[0], pairs.val[1])));
        }
#endif
        if (!mirrored) {
            for (; x + 4 <= w; x += 4) {
                uint32_t four;
                __builtin_memcpy(&four, sp + x, 4);
                if (!four) continue;
                for (uint32_t k = x; k < x + 4; k++) { uint8_t p = sp[k]; if (p) { dp[k * 2] = high; dp[k * 2 + 1] = p; } }
            }
            for (; x < w; x++) { uint8_t p = sp[x]; if (p) { dp[x * 2] = high; dp[x * 2 + 1] = p; } }
        } else {
            for (; x + 4 <= w; x += 4) {
                uint32_t four;
                __builtin_memcpy(&four, sp - x - 3, 4);
                if (!four) continue;
                for (uint32_t k = x; k < x + 4; k++) { uint8_t p = *(sp - k); if (p) { dp[k * 2] = high; dp[k * 2 + 1] = p; } }
            }
            for (; x < w; x++) { uint8_t p = *(sp - x); if (p) { dp[x * 2] = high; dp[x * 2 + 1] = p; } }
        }
        source += pitch;
        dst += 1024;
    } while (--h);
}

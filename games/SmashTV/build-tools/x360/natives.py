"""natives.py: hand-written C for stretches of the Xbox 360 program that the MiSTer's profile (RT_PROF) shows as
its hottest, in place of the translated instructions. NATIVES maps the address of a stretch's first instruction
to (the address after its last instruction, or None for "to the end of the function", the C text).

The C is written against the guest state as the translator writes it (s->r[n], s->cr[n]: ppc2c.py turns those
into the function's locals) and must leave every register that is read afterwards as the instructions would.
Each entry says what the instructions do and which registers it leaves different, with the reason that is safe.

MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
"""

NATIVES = {
    # The emulator's write to one of the arcade machine's ports: f(r3 = the port's address, r4 = the value).
    # Put in front of the function (a stretch of no instructions, the function itself follows unchanged): the
    # writes to the sound board's port (01E00000..01E0001F) also go to the recorded sound's player
    # (rt/rt_recsound.c), which ignores them unless RT_REC is set.
    0x820a4988: (0x820a4988, """
if (((uint32_t)s->r[3] & 0xFFFFFFE0u) == 0x01E00000u) rt_rec_port((uint32_t)s->r[4]);
"""),

    # The emulator's screen conversion (arcade video memory -> the texture shown), asked for once a frame: in
    # front of the function, the runtime's frame skip (rt_video.c: rt_skip_screen). A frame left out returns at
    # once, before the function has touched the stack or a register.
    0x820b7d58: (0x820b7d58, """
if (rt_skip_screen()) { FA return; }
"""),

    # The emulator's sprite row copy: the whole function at 820b3268 (31 instructions).
    #   r3 width in pixels, r4 rows, r5 source (one byte a pixel), r6 destination (two bytes a pixel, 1024 bytes a
    #   row), r7 the palette number that becomes the high byte, r8 the source's row length.
    # For every row: a pixel that is not 0 is stored as (palette << 8) | pixel, big-endian; 0 is see-through.
    # As the instructions: at least one row (the count is tested after the row), no pixel when the width is 0.
    # Left different: r3, r9, r10, r11 (scratch registers the function used; the calling convention lets a callee
    # clobber them). r4, r5, r6 end as the instructions leave them.
    0x820b3268: (None, """
{
    uint32_t w = (uint32_t)s->r[3] & 0x7FFFFFFFu, h = (uint32_t)s->r[4], src = (uint32_t)s->r[5], dst = (uint32_t)s->r[6];
    uint32_t pitch = (uint32_t)s->r[8];
    uint8_t high = (uint8_t)s->r[7];
    do {
        const uint8_t* sp = HOSTP(src);
        uint8_t* dp = HOSTP(dst);
        for (uint32_t x = 0; x < w; x++) {
            uint8_t p = sp[x];
            if (p) { dp[x * 2] = high; dp[x * 2 + 1] = p; }
        }
        src += pitch;
        dst += 1024;
    } while (--h);
    s->r[4] = 0; s->r[5] = src; s->r[6] = dst;
}
{ FA return; }
"""),

    # The emulator's screen conversion, one row: the inner loop at 820b7fec..820b8010 of the function 820b7d58.
    #   r10 source (the arcade's video memory, 16 bits a pixel), r11 destination (the screen texture), r9 the
    #   destination's end, r30 a mask for the pixel, r3 a table of 16-bit colours.
    # For every pixel: destination = table[source & mask], the table's two bytes copied as they are.
    # The loop is entered only when r11 != r9 (the test before it stays translated).
    # Left different: r8 (the last colour; not read again before it is set). r10, r11, r29 and the condition
    # field end as the instructions leave them.
    0x820b7fec: (0x820b8014, """
{
    uint32_t src = (uint32_t)s->r[10], dst = (uint32_t)s->r[11], n = ((uint32_t)s->r[9] - dst) >> 1;
    uint32_t mask = (uint32_t)s->r[30] & 0xFFFFu;
    const uint8_t* sp = HOSTP(src);
    uint8_t* dp = HOSTP(dst);
    const uint8_t* tp = HOSTP((uint32_t)s->r[3]);
    for (uint32_t i = 0; i < n; i++) {
        uint16_t v, c;
        __builtin_memcpy(&v, sp + i * 2, 2);
        __builtin_memcpy(&c, tp + (__builtin_bswap16(v) & mask) * 2u, 2);
        __builtin_memcpy(dp + i * 2, &c, 2);
    }
    s->r[10] = src + n * 2; s->r[11] = dst + n * 2; s->r[29] = mask; s->cr[6] = 2;
}
"""),

    # The same function's table of colours, made again at each frame's first line: the loop at 820b7f34..820b7f54.
    #   r11 entries (the pixel mask + 1: up to 65536), r10 the source (16-bit palette numbers), r8 the palette (16-bit
    #   colours), r9 the table. For every entry: table[i] = palette[source[i]], the two bytes copied as they are.
    # On the MiSTer this loop was most of the function's time. Left different: r4, r5, r6 (the last entry's
    # values; all three are set again before they are read). r9, r10, r11 and the condition field end as the
    # instructions leave them.
    0x820b7f34: (0x820b7f58, """
{
    uint32_t n = (uint32_t)s->r[11], src = (uint32_t)s->r[10], dst = (uint32_t)s->r[9];
    const uint8_t* sp = HOSTP(src);
    uint8_t* dp = HOSTP(dst);
    const uint8_t* pp = HOSTP((uint32_t)s->r[8]);
    uint32_t i = 0;
    do {
        uint16_t v, c;
        __builtin_memcpy(&v, sp + i * 2, 2);
        __builtin_memcpy(&c, pp + __builtin_bswap16(v) * 2u, 2);
        __builtin_memcpy(dp + i * 2, &c, 2);
    } while (++i != n);
    s->r[11] = 0; s->r[10] = src + n * 2; s->r[9] = dst + n * 2; s->cr[6] = 2;
}
"""),
}

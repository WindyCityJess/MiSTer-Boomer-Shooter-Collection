"""natives.py: hand-written C for stretches of the Xbox 360 program that the MiSTer's profile (RT_PROF) shows as
its hottest, in place of the translated instructions. NATIVES maps the address of a stretch's first instruction
to (the address after its last instruction, or None for "to the end of the function", the C text).

The C is written against the guest state as the translator writes it (s->r[n], s->cr[n]: ppc2c.py turns those
into the function's locals) and must leave every register that is read afterwards as the instructions would.
Each entry says what the instructions do and which registers it leaves different, with the reason that is safe.

MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
"""

NATIVES = {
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
        uint32_t v = ((((uint32_t)sp[i * 2] << 8) | sp[i * 2 + 1]) & mask) * 2;
        dp[i * 2] = tp[v];
        dp[i * 2 + 1] = tp[v + 1];
    }
    s->r[10] = src + n * 2; s->r[11] = dst + n * 2; s->r[29] = mask; s->cr[6] = 2;
}
"""),
}

"""natives.py: hand-written C for stretches of the Xbox 360 program that the MiSTer's profile (RT_PROF) shows as
its hottest, in place of the translated instructions. NATIVES maps the address of a stretch's first instruction
to (the address after its last instruction, or None for "to the end of the function", the C text).

The C is written against the guest state as the translator writes it (s->r[n], s->cr[n]: ppc2c.py turns those
into the function's locals) and must leave every register that is read afterwards as the instructions would.
Each entry says what the instructions do and which registers it leaves different, with the reason that is safe.

MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
"""

NATIVES = {
    # Direct3D's wait for the GPU (r3 = the device): in front of it, the device's address is noted for the saved
    # games (rt/rt_state.c), which leave the device's memory alone.
    0x820ca540: (0x820ca540, """
rt_d3d_device = (uint32_t)s->r[3];
"""),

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
    uint32_t h = (uint32_t)s->r[4], src = (uint32_t)s->r[5], dst = (uint32_t)s->r[6], pitch = (uint32_t)s->r[8];
    rt_blit((uint32_t)s->r[3] & 0x7FFFFFFFu, h, src, dst, (uint32_t)s->r[7], pitch, 0);
    s->r[4] = 0; s->r[5] = src + h * pitch; s->r[6] = dst + h * 1024;
}
{ FA return; }
"""),

    # The same for a mirrored sprite: the whole function at 820b32c8. As above, but the source is read backwards
    # from r5 within a row. Left different: r3, r9, r10, r11 (scratch); r31, which the function saved and
    # restored without changing it, is not touched.
    0x820b32c8: (None, """
{
    uint32_t h = (uint32_t)s->r[4], src = (uint32_t)s->r[5], dst = (uint32_t)s->r[6], pitch = (uint32_t)s->r[8];
    rt_blit((uint32_t)s->r[3] & 0x7FFFFFFFu, h, src, dst, (uint32_t)s->r[7], pitch, 1);
    s->r[4] = 0; s->r[5] = src + h * pitch; s->r[6] = dst + h * 1024;
}
{ FA return; }
"""),

    # The emulator's screen conversion, one row: the inner loop at 820b7fec..820b8010 of the function 820b7d58.
    #   r10 source (the arcade's video memory, 16 bits a pixel), r11 destination (the screen texture), r9 the
    #   destination's end, r30 a mask for the pixel, r3 a table of 16-bit colours.
    # For every pixel: destination = table[source & mask], the table's two bytes copied as they are. Done by
    # rt/rt_native.c, which converts only the pieces of the row whose source changed since the last frame.
    # The loop is entered only when r11 != r9 (the test before it stays translated).
    # Left different: r8 (the last colour; not read again before it is set). r10, r11, r29 and the condition
    # field end as the instructions leave them.
    0x820b7fec: (0x820b8014, """
{
    uint32_t src = (uint32_t)s->r[10], dst = (uint32_t)s->r[11], n = ((uint32_t)s->r[9] - dst) >> 1;
    uint32_t mask = (uint32_t)s->r[30] & 0xFFFFu;
    rt_conv_row(src, dst, n, mask, (uint32_t)s->r[3]);
    s->r[10] = src + n * 2; s->r[11] = dst + n * 2; s->r[29] = mask; s->cr[6] = 2;
}
"""),

    # The same function's table of colours, made again at each frame's first line: the loop at 820b7f34..820b7f54.
    #   r11 entries (the pixel mask + 1: up to 65536), r10 the source (16-bit palette numbers), r8 the palette (16-bit
    #   colours), r9 the table. For every entry: table[i] = palette[source[i]], the two bytes copied as they are.
    # Done by rt/rt_native.c, which makes again only the pieces whose source changed. On the MiSTer this loop was
    # most of the function's time. Left different: r4, r5, r6 (the last entry's values; all three are set again
    # before they are read). r9, r10, r11 and the condition field end as the instructions leave them.
    0x820b7f34: (0x820b7f58, """
{
    uint32_t n = (uint32_t)s->r[11], src = (uint32_t)s->r[10], dst = (uint32_t)s->r[9];
    rt_conv_table(n, src, dst, (uint32_t)s->r[8]);
    s->r[11] = 0; s->r[10] = src + n * 2; s->r[9] = dst + n * 2; s->cr[6] = 2;
}
"""),

    # The function's other way of filling the same table, for the screen mode Smash T.V. runs in: the loops at
    # 820b7ea4..820b7f18. 64 banks (r5) of 64 colours: bank j goes to the table (r3) at the entry the list (r6,
    # 16-bit numbers) names, from the next 64 palette numbers of the source (r10) through the palette (r8).
    # Done by rt/rt_native.c, which makes again only the banks whose source changed.
    # Left different: r4, r5, r6, r7, r9, r10, r11 and the condition field (all set again after the loop before
    # they are read; r3 and r8 are not changed, as in the instructions).
    0x820b7ea4: (0x820b7f1c, """
rt_conv_bank((uint32_t)s->r[5], (uint32_t)s->r[6], (uint32_t)s->r[10], (uint32_t)s->r[3], (uint32_t)s->r[8]);
"""),

    # The function's copy of whole rows into the texture (the call at 820b809c: r3 is the row): in front of it,
    # word to rt_native.c that its memory of that row no longer holds.
    0x820b809c: (0x820b809c, """
rt_conv_row_written((uint32_t)s->r[3], (uint32_t)s->r[4]);
"""),

    # The program's memcpy(r3 = destination, r4 = source, r5 = bytes): the whole function at 82271000, which goes
    # on into the block loops behind it (8227106c..: 8 bytes and 128 bytes at a time, each 64-bit word turned
    # around twice by the translation). Here the host's copy. The instructions copy forward, so a destination that
    # lies inside the source's bytes behind its start gets the forward byte copy; everything else is memmove.
    # Left different: r4..r11, ctr, cr and the 8 bytes under the stack pointer (scratch: the function kept its r3
    # there); r3 stays the destination, as the function returns it.
    0x82271000: (None, """
{
    const uint32_t to = (uint32_t)(s)->r[3], from = (uint32_t)(s)->r[4], bytes = (uint32_t)(s)->r[5];
    if (to - from < bytes && to != from) { for (uint32_t i = 0; i < bytes; i++) *HOSTP(to + i) = *HOSTP(from + i); }
    else memmove(HOSTP(to), HOSTP(from), bytes);
    return;
}
"""),

    # The emulator's main loop: the whole function at 820a5b90. The emulator keeps the arcade machine's program
    # as a list of records (a routine's address and two arguments) and this loop runs them: four records, then
    # the count of instructions left (at 8231CDF8) goes down by four; when it is below zero, 820a3c38 (the end of
    # a time slice) says whether to stop. The pointer to the next record is at 8236A96C; a routine may change it.
    # Written against the state itself ("(s)->r": no locals, so nothing is written back and reloaded around each
    # of the machine's instructions), the routine found with one table read. As the instructions: the stack
    # pointer is 112 lower while the loop runs. Left different: r30, r31 (the loop kept two addresses there and
    # restored them at its end: here they are never changed), r10, r11 (scratch).
    0x820a5b90: (None, """
{
    const uint32_t sp = (uint32_t)(s)->r[1];
    const uint64_t lr = (s)->lr;
    W32(sp - 112, sp);
    (s)->r[1] = sp - 112;
    for (;;) {
        for (int k = 0; k < 4; k++) {
            uint32_t p = M32(0x8236A96Cu);
            W32(0x8236A96Cu, p + 12);
            (s)->r[4] = M32(p + 8);
            (s)->r[3] = M32(p + 4);
            uint32_t routine = M32(p);
            (s)->ctr = routine;
            (s)->lr = 0x820a5bccu;
#ifdef RT_PAIRS
            { extern void rt_pairs_note(uint32_t routine, uint32_t record); rt_pairs_note(routine, p); }
#endif
            PPC_CALLI(s, routine);
        }
        int32_t left = (int32_t)M32(0x8231CDF8u) - 4;
        W32(0x8231CDF8u, (uint32_t)left);
        if (left >= 0) { PREEMPT(); continue; }
        (s)->lr = 0x820a5c44u;
        f_820a3c38(s);
        if (((s)->r[3] & 0xFF) == 0) { PREEMPT(); continue; }
        break;
    }
    (s)->r[1] = sp;
    (s)->lr = lr;
    return;
}
"""),
}

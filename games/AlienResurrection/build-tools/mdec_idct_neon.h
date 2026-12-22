/* mdec_idct_neon.h: the MDEC's 8x8 inverse DCT (src/hw/mdec.c of AlienReRecomp) with NEON, for the MiSTer's
 * Cortex-A9. The films (the intro, the logos) took a whole processor on the MiSTer, 27 % of it in this one
 * function (perf, 2026-12-22): 1024 multiplications a block in scalar code, six blocks a macroblock.
 *
 * The same numbers as the original, bit for bit (test_idct.sh compares them on random blocks and
 * scale tables). The original, for reference:
 *
 *     pass 1:  tmp[x + y*8] = (sum over z of src[y + z*8] * (scale[x + z*8] / 8) + 0xFFF) >> 13
 *     pass 2:  blk[x + y*8] = clamp to int16 of (sum over z of tmp[y + z*8] * (scale[x + z*8] / 8) + 0xFFF) >> 13
 *
 * In both passes row y of the result is the sum, over z, of one number (column y of row z of the input) times
 * row z of the scale table: eight lanes at once. Why 16-bit lanes are enough for pass 1's result: the input is
 * within -1024..1023 (rl_decode clamps it) and scale / 8 within -4096..4095, so a sum is at most 8 * 1024 * 4096
 * and, shifted right by 13, within -4096..4096. A save state could hold a block outside that range only if it
 * were damaged; the function then saturates where the original would wrap, and nothing else changes.
 *
 * WindyCityJess, 2026-12-22. Developed with the assistance of AI. MIT, as AlienReRecomp. */
#ifndef MDEC_IDCT_NEON_H
#define MDEC_IDCT_NEON_H
#include <arm_neon.h>
#include <stdint.h>

/* one pass: out row y = (sum over z of in[z*8 + y] * sc[z]) + 0xFFF >> 13, narrowed with saturation */
static inline void mdec_idct_pass(const int16_t in[64], const int16x8_t sc[8], int16_t out[64]) {
    const int32x4_t round = vdupq_n_s32(0xFFF);
    for (int y = 0; y < 8; y++) {
        int32x4_t lo = round, hi = round;
        for (int z = 0; z < 8; z++) {
            const int16_t s = in[z * 8 + y];
            lo = vmlal_n_s16(lo, vget_low_s16(sc[z]), s);
            hi = vmlal_n_s16(hi, vget_high_s16(sc[z]), s);
        }
        vst1q_s16(out + y * 8, vcombine_s16(vqmovn_s32(vshrq_n_s32(lo, 13)), vqmovn_s32(vshrq_n_s32(hi, 13))));
    }
}

static inline void mdec_idct_neon(int16_t blk[64], const int16_t scale[64]) {
    int16x8_t sc[8];
    int16_t tmp[64];
    for (int z = 0; z < 8; z++) {
        /* scale / 8 as C divides: towards zero, so 7 is added to a negative value before the shift */
        const int16x8_t v = vld1q_s16(scale + z * 8);
        const int16x8_t bias = vreinterpretq_s16_u16(vshrq_n_u16(vreinterpretq_u16_s16(vshrq_n_s16(v, 15)), 13));
        sc[z] = vshrq_n_s16(vaddq_s16(v, bias), 3);
    }
    mdec_idct_pass(blk, sc, tmp);
    mdec_idct_pass(tmp, sc, blk);
}
#endif

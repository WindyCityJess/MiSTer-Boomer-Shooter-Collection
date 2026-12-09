#!/usr/bin/env python3
# Equivalence test of patch_transcols.py: the original and patched tspritevline / tvlineasm2, side by side on random
# inputs (both transmodes, column steps 0 and not, saturation off as built for the MiSTer: USE_SATURATE_VPLC_TRANS
# is not defined, logy 0 (non-power-of-2 tiles) and not).
import re, sys
old = open(sys.argv[1]).read(); new = open(sys.argv[2]).read()
def grab(s, start, end):
    i = s.index(start); j = s.index(end, i); return s[i:j]
def fns(s, tag):
    a = grab(s, 'void tvlineasm2(', '//Floor sprite')
    b = grab(s, 'void tspritevline(', 'void setupdrawslab')
    return (a + b).replace('tvlineasm2(', 'tvlineasm2_' + tag + '(').replace('tspritevline(', 'tspritevline_' + tag + '(')
hdr = r'''
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef intptr_t bssize_t;
#define A_C_RESTRICT __restrict
#define saturate_vplc_trans(vplc, vinc)
static int32_t bpl, transmode;
static char *gbuf; static int32_t glogy; static int32_t gbxinc, gbyinc; static char *gpal, *gtrans, *gpal2;
intptr_t asm1, asm2; int32_t globaltilesizy;
static inline uint32_t ourmulscale32(uint32_t a, uint32_t b) { return ((uint64_t)a*b)>>32; }
static inline int32_t getpix(int32_t logy, const char *buf, uint32_t vplc) { return logy ? buf[vplc>>logy] : buf[ourmulscale32(vplc,globaltilesizy)]; }
static inline int32_t tabledivide32(int32_t n, int32_t d) { return n / d; }
'''
main = r'''
static uint32_t rs = 12345; static uint32_t rnd(void) { rs = rs * 1103515245u + 12345u; return rs >> 8; }
int main(void)
{
    static unsigned char tex[65536 * 4], pal[256], pal2[256], trans[65536], scr1[640 * 260], scr2[640 * 260];
    long bad = 0, runs = 0;
    for (int i = 0; i < (int)sizeof tex; i++) tex[i] = (rnd() % 5 == 0) ? 255 : rnd();
    for (int i = 0; i < 256; i++) { pal[i] = rnd(); pal2[i] = rnd(); }
    for (int i = 0; i < 65536; i++) trans[i] = rnd();
    gpal = (char *)pal; gpal2 = (char *)pal2; gtrans = (char *)trans; bpl = 640;
    for (int it = 0; it < 200000; it++)
    {
        for (int i = 0; i < (int)sizeof scr1; i++) scr1[i] = scr2[i] = (unsigned char)(i * 7 + it);
        transmode = rnd() & 1;
        int cnt = 1 + rnd() % 200, x = rnd() % 600;
        if (it & 1)
        {   // tspritevline: a tile of ysiz rows, columns bx>>16
            int ysiz = 1 + rnd() % 256; glogy = ysiz;
            gbxinc = (rnd() % 3 == 0) ? 0 : (int32_t)(rnd() % 4096) - 2048;
            gbyinc = rnd() % 0x30000;
            int32_t bx = (rnd() % 64) << 16 | (rnd() & 0xffff), by = rnd() & 0xffff;
            // keep the reads inside tex: at most 200 steps of both
            if ((int64_t)(bx>>16) + 200LL * gbxinc / 65536 + 2 > 250 || (bx>>16) + 200 * (gbxinc >> 16) < 0) gbxinc = 0;
            unsigned char *buf = tex + 4096;
            tspritevline_old(bx, by, cnt, (intptr_t)buf, (intptr_t)(scr1 + 640 * 10 + x));
            tspritevline_new(bx, by, cnt, (intptr_t)buf, (intptr_t)(scr2 + 640 * 10 + x));
        }
        else
        {   // tvlineasm2: two columns, pend asm2
            int logy = (rnd() % 4 == 0) ? 0 : 24 + rnd() % 8; glogy = logy; globaltilesizy = 1 + rnd() % 256;
            uint32_t vplc1 = rnd() << 8, vplc2 = rnd() << 8; int32_t vinc1 = rnd() << 4, vinc2 = rnd() << 4;
            if (x > 637) x = 637;
            unsigned char *p = scr1 + 640 * 10 + x, *q = scr2 + 640 * 10 + x;
            asm1 = vinc2; asm2 = (intptr_t)(p + 640 * cnt);
            tvlineasm2_old(vplc2, vinc1, (intptr_t)(tex + 1000), (intptr_t)(tex + 70000), vplc1, (intptr_t)p);
            intptr_t r1 = asm1, r2 = asm2;
            asm1 = vinc2; asm2 = (intptr_t)(q + 640 * cnt);
            tvlineasm2_new(vplc2, vinc1, (intptr_t)(tex + 1000), (intptr_t)(tex + 70000), vplc1, (intptr_t)q);
            if (r1 != asm1 || r2 != asm2) bad++;
        }
        runs++;
        if (memcmp(scr1, scr2, sizeof scr1)) bad++;
    }
    printf("%ld runs, %ld differ\n", runs, bad);
    return bad != 0;
}
'''
open('tc.cpp', 'w').write(hdr + fns(old, 'old') + fns(new, 'new') + main)

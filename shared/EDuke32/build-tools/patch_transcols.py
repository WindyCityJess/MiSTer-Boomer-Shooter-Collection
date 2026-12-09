"""EDuke32 classic renderer, the MiSTer perf goal (WindyCityJess, written with AI assistance, 2026-12-08): the
translucent column loops with their globals in registers.

Electric Highways' main menu (150-185 of 300 frames late on the SS1) is SCREEN.CON's menu box over tile 3280 drawn
translucent (orientation 1, pal 4) over the whole screen, through which the city is seen darkened: every frame the
3D view (render thread) and then a full-screen translucent rotatesprite on the game thread, 128000 pixels at
640x200 through tspritevline(). Sampled on the SS1 before (2026-12-04, the level start, whose intro pages draw the
same tile): tspritevline/tsetupspritevline 235 of ~1800 samples, tvlineasm2 240.

Both loops read the globals gtrans, gpal (gpal2), gbuf, gbxinc, gbyinc, glogy and bpl inside the loop: a char store
may alias any of them, so the compiler loads them again for every pixel. Now they are locals for the loop, and
tspritevline, when the column does not step in x (gbxinc == 0, every rotatesprite that is not rotated: the menu's
3280, the HUD), reads its column from one pointer instead of (bx>>16)*glogy+(by>>16) a pixel. tvlineasm1 already
kept its pointers in locals. The arithmetic is unchanged: the same pixels.
usage: patch_transcols.py <eduke32 tree>  (idempotent)"""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'source/build/src/a-c.cpp')
s = open(p, encoding='utf-8', newline='').read()
if 'patch_transcols' in s:
    print('a-c.cpp already'); sys.exit(0)
nl = '\r\n' if '\r\n' in s else '\n'

def one(old, new):
    global s
    old = old.replace('\n', nl); new = new.replace('\n', nl)
    assert s.count(old) == 1, (old[:80], s.count(old))
    s = s.replace(old, new)

# tvlineasm2: the globals of the loop in locals
one('''    const char *const A_C_RESTRICT buf1 = (char *)bufplc1;
    const char *const A_C_RESTRICT buf2 = (char *)bufplc2;
    const int32_t logy = glogy, ourbpl = bpl, transm = transmode;

    char *pp = (char *)p;

    cnt++;

    uint8_t const shift = transm<<3;

    do
    {
        ch = getpix(logy, buf1, vplc1);
        if (ch != 255) pp[0] = gtrans[(pp[0]<<(8-shift))|(gpal[ch]<<shift)];
        vplc1 += vinc1;
        saturate_vplc_trans(vplc1, vinc1);

        ch = getpix(logy, buf2, vplc2);
        if (ch != 255) pp[1] = gtrans[(pp[1]<<(8-shift))|(gpal2[ch]<<shift)];
''', '''    const char *const A_C_RESTRICT buf1 = (char *)bufplc1;
    const char *const A_C_RESTRICT buf2 = (char *)bufplc2;
    const int32_t logy = glogy, ourbpl = bpl, transm = transmode;
    // MiSTer (patch_transcols.py): the tables in locals, not loaded again for every pixel
    const char *const A_C_RESTRICT trans = gtrans;
    const char *const A_C_RESTRICT pal1 = gpal;
    const char *const A_C_RESTRICT pal2 = gpal2;

    char *pp = (char *)p;

    cnt++;

    uint8_t const shift = transm<<3;

    do
    {
        ch = getpix(logy, buf1, vplc1);
        if (ch != 255) pp[0] = trans[(pp[0]<<(8-shift))|(pal1[ch]<<shift)];
        vplc1 += vinc1;
        saturate_vplc_trans(vplc1, vinc1);

        ch = getpix(logy, buf2, vplc2);
        if (ch != 255) pp[1] = trans[(pp[1]<<(8-shift))|(pal2[ch]<<shift)];
''')

# tspritevline: locals, and a column pointer when x does not step
one('''void tspritevline(int32_t bx, int32_t by, bssize_t cnt, intptr_t bufplc, intptr_t p)
{
    char ch;

    gbuf = (char *)bufplc;

    uint8_t const shift = transmode<<3;

    for (; cnt>1; cnt--)
    {
        ch = gbuf[(bx>>16)*glogy+(by>>16)];
        if (ch != 255) *((char *)p) =  gtrans[((*((char *)p))<<(8-shift))+(gpal[ch]<<shift)];
        bx += gbxinc;
        by += gbyinc;
        p += bpl;
    }
}''', '''void tspritevline(int32_t bx, int32_t by, bssize_t cnt, intptr_t bufplc, intptr_t p)
{
    char ch;

    gbuf = (char *)bufplc;

    uint8_t const shift = transmode<<3;

    // MiSTer (patch_transcols.py): the globals of the loop in locals; a column that does not step in x
    // (gbxinc 0: every rotatesprite that is not rotated, Electric Highways' full-screen menu overlay) from one pointer
    const char *const A_C_RESTRICT buf = (char *)bufplc;
    const char *const A_C_RESTRICT pal = gpal;
    const char *const A_C_RESTRICT trans = gtrans;
    int32_t const xinc = gbxinc, yinc = gbyinc, ysiz = glogy, ourbpl = bpl;
    char *pp = (char *)p;

    if (xinc == 0)
    {
        const char *const A_C_RESTRICT col = buf + (bx>>16)*ysiz;
        for (; cnt>1; cnt--)
        {
            ch = col[by>>16];
            if (ch != 255) *pp = trans[((*pp)<<(8-shift))+(pal[ch]<<shift)];
            by += yinc;
            pp += ourbpl;
        }
        return;
    }

    for (; cnt>1; cnt--)
    {
        ch = buf[(bx>>16)*ysiz+(by>>16)];
        if (ch != 255) *pp = trans[((*pp)<<(8-shift))+(pal[ch]<<shift)];
        bx += xinc;
        by += yinc;
        pp += ourbpl;
    }
}''')
open(p, 'w', encoding='utf-8', newline='').write(s)
print('a-c.cpp patched: translucent columns with their globals in locals')

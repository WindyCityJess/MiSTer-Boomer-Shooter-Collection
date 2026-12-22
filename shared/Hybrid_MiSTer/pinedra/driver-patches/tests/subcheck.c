/* subcheck.c - local patch b1221's check: texseq's random texture changes on the emulated device, without the
 * canonical log (so sub-images may be written in place), and after every swap each kept image compared with its
 * block in the core's memory. Prints the mismatches, the number of checks and the heap line. Exit 1 on any
 * mismatch. Run with PND_TEX_CHECK=1 too: a block bound in a frame and changed before the frame ended is reported. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../include/pinedra_gl.h"
#include "../src/dev.h"

static unsigned seed = 12345;
static unsigned rnd(unsigned n) { seed = seed * 1103515245u + 12345u; return (seed >> 8) % n; }
static unsigned char pix[512 * 512 * 4 + 8192];
static pnd_dev *dev;
static unsigned long checks, bad;

static void tri(void)
{
    glBegin(GL_TRIANGLES);
    glTexCoord2f(0, 0); glVertex3f(-0.5f, -0.5f, 0);
    glTexCoord2f(1, 0); glVertex3f(0.5f, -0.5f, 0);
    glTexCoord2f(0, 1); glVertex3f(0, 0.5f, 0);
    glEnd();
}

void subcheck_verify(pnd_dev *dev, const GLuint *id, int n, unsigned long *checks, unsigned long *bad);
void tex_heap_line(char *buf, size_t n);
static void verify(const GLuint *id, int n) { subcheck_verify(dev, id, n, &checks, &bad); }

int main(int argc, char **argv)
{
    int iters = argc > 1 ? atoi(argv[1]) : 20000;
    for (size_t i = 0; i < sizeof pix; i++)
        pix[i] = (unsigned char)rnd(256);
    dev = dev_open(1, 0);
    pnd_gl_config cfg = { 320, 240, 1, 1, 2, { 1.0, 1.0 }, NULL, NULL, 0, 1, 0, 0, 0, 0, 0 };
    pnd_gl_create(dev, &cfg);
    glEnable(GL_TEXTURE_2D);
    GLuint id[8];
    glGenTextures(8, id);
    int sz[8] = { 64, 32, 128, 16, 48, 64, 256, 512 }, mips[8] = { 0, 1, 0, 1, 0, 1, 0, 0 };
    GLint ifmt[8] = { GL_RGBA, GL_RGBA, GL_RGBA4, GL_RGBA, GL_RGBA, GL_RGB5, GL_RGBA, GL_LUMINANCE };
    for (int k = 0; k < 8; k++) {
        glBindTexture(GL_TEXTURE_2D, id[k]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mips[k] ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
        for (int l = 0, s = sz[k];; l++, s /= 2) {
            glTexImage2D(GL_TEXTURE_2D, l, ifmt[k], s, s, 0, GL_RGBA, GL_UNSIGNED_BYTE, pix + l * 7);
            if (!mips[k] || s == 1)
                break;
        }
        tri();
    }
    pnd_gl_swap();
    for (int it = 0; it < iters; it++) {
        int k = rnd(8);
        glBindTexture(GL_TEXTURE_2D, id[k]);
        int nl = 0;
        for (int s = sz[k]; mips[k] && s > 1; s /= 2)
            nl++;
        int l = mips[k] ? rnd(nl + 1) : 0, s = sz[k] >> l;
        if (s < 1)
            s = 1;
        int x = rnd(s), y = rnd(s), w = 1 + rnd(s - x), h = 1 + rnd(s - y);
        if (s > 32 && rnd(2))               /* small changes, as lightmaps get */
            w = 1 + rnd(16 < s - x ? 16 : s - x), h = 1 + rnd(16 < s - y ? 16 : s - y);
        switch (rnd(12)) {
        case 0: case 1: case 2: case 3: case 10: case 11:
            glTexSubImage2D(GL_TEXTURE_2D, l, x, y, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pix + rnd(1000));
            break;
        case 4:
            glTexSubImage2D(GL_TEXTURE_2D, l, 0, 0, s, s, GL_RGBA, GL_UNSIGNED_BYTE, pix + rnd(1000));
            break;
        case 5:
            glTexSubImage2D(GL_TEXTURE_2D, l, x, y, w, h, GL_RGB, GL_UNSIGNED_BYTE, pix + rnd(1000));
            break;
        case 6:
            glTexSubImage2D(GL_TEXTURE_2D, l, x - 2, y, w + 4, h, GL_RGBA, GL_UNSIGNED_BYTE, pix + rnd(1000));
            break;
        case 7:
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, rnd(2) ? GL_CLAMP_TO_EDGE : GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, rnd(2) ? GL_LINEAR : (mips[k] ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST));
            break;
        case 8:
            if (rnd(4) == 0)
                glTexImage2D(GL_TEXTURE_2D, l, ifmt[k], s, s, 0, GL_RGBA, GL_UNSIGNED_BYTE, pix + rnd(1000));
            break;
        case 9:
            glPixelStorei(GL_UNPACK_ROW_LENGTH, s + 3);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 8);
            glTexSubImage2D(GL_TEXTURE_2D, l, x, y, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pix + rnd(1000));
            glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
            break;
        }
        if (rnd(3) == 0)
            tri();
        if (rnd(20) == 0) {
            pnd_gl_swap();
            verify(id, 8);
        }
    }
    pnd_gl_swap();
    verify(id, 8);
    char line[512];
    tex_heap_line(line, sizeof line);
    printf("%lu checks, %lu mismatches%s\n", checks, bad, line);
    return bad != 0;
}

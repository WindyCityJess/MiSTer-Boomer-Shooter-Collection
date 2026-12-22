/* lumrepro.c - the overread in restore: a GL_LUMINANCE texture stored straight into the core's memory
 * (tex_image_direct), then a sub-image, which reads the level back (restore). Under ASan. */
#include <stdio.h>
#include <stdlib.h>
#include "../include/pinedra_gl.h"
#include "../src/dev.h"

static unsigned char pix[512 * 512 * 4];

int main(int argc, char **argv)
{
    int s = argc > 1 ? atoi(argv[1]) : 512;
    GLint ifmt = argc > 2 ? (GLint)strtol(argv[2], NULL, 0) : GL_LUMINANCE;
    for (size_t i = 0; i < sizeof pix; i++)
        pix[i] = (unsigned char)(i * 7);
    pnd_dev *dev = dev_open(1, 0);
    pnd_gl_config cfg = { 320, 240, 1, 1, 2, { 1.0, 1.0 }, NULL, NULL, 0, 1, 0, 0, 0, 0, 0 };
    pnd_gl_create(dev, &cfg);
    glEnable(GL_TEXTURE_2D);
    GLuint id;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, ifmt, s, s, 0, GL_RGBA, GL_UNSIGNED_BYTE, pix);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 3, 5, 7, 9, GL_RGB, GL_UNSIGNED_BYTE, pix + 100);
    pnd_gl_swap();
    printf("done %d 0x%x\n", s, ifmt);
    return 0;
}

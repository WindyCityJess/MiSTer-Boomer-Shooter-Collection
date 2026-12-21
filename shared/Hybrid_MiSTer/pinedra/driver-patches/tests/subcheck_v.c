/* subcheck_v.c - subcheck's look at the driver's texture objects (gl_int.h renames the GL calls, so apart) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/dev.h"
#include "../src/gl_int.h"

void subcheck_verify(pnd_dev *dev, const GLuint *id, int n, unsigned long *checks, unsigned long *bad)
{
    for (int k = 0; k < n; k++) {
        gltex *t = tex_get(id[k], 0);
        if (!t || !t->img || !t->sub_only || t->dirty || !t->mem_size || t->img_pad_w)
            continue;
        uint8_t *m = malloc(t->img_bytes);
        dev_read(dev, t->mem_base, m, t->img_bytes);
        (*checks)++;
        if (memcmp(m, t->img, t->img_bytes)) {
            (*bad)++;
            if (*bad < 20)
                printf("texture %u: block at %08x differs from its image (%u bytes)\n", id[k], t->mem_base, t->img_bytes);
        }
        free(m);
    }
}

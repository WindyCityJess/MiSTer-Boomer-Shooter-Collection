/* Rise of the Triad on Pinedra: the 320x200 picture fills the 4:3 screen, as it did on a VGA monitor, instead of
 * SDL's logical size, which keeps 16:10 and leaves bars above and below at 640x480. Included before every file
 * (build.sh: -include). WindyCityJess, 2026-12-14; written with the assistance of AI. */
#ifndef PND_STRETCH_H
#define PND_STRETCH_H
#include <SDL2/SDL.h>
static inline int PndStretch(SDL_Renderer *r, int w, int h)
{
    int ow = 0, oh = 0;

    if (w <= 0 || h <= 0 || SDL_GetRendererOutputSize(r, &ow, &oh) != 0 || ow <= 0 || oh <= 0)
        return -1;
    return SDL_RenderSetScale(r, (float)ow / (float)w, (float)oh / (float)h);
}
#define SDL_RenderSetLogicalSize(r, w, h) PndStretch(r, w, h)
#endif

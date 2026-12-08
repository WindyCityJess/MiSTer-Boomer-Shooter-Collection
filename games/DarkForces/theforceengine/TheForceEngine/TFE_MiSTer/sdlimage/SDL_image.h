#pragma once
//////////////////////////////////////////////////////////////////////
// MiSTer hybrid core: the few SDL_image functions TFE uses, without
// SDL_image (loading with stb_image, PNG writing with miniz), so the
// port needs no libpng, libjpeg or zlib (sdlImageShim.cpp).
//////////////////////////////////////////////////////////////////////
#include <SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

#define IMG_INIT_JPG 0x00000001
#define IMG_INIT_PNG 0x00000002

int IMG_Init(int flags);
void IMG_Quit(void);
SDL_Surface* IMG_Load(const char* file);
SDL_Surface* IMG_Load_RW(SDL_RWops* src, int freesrc);
int IMG_SavePNG(SDL_Surface* surface, const char* file);
int IMG_SavePNG_RW(SDL_Surface* surface, SDL_RWops* dst, int freedst);

#ifdef __cplusplus
}
#endif

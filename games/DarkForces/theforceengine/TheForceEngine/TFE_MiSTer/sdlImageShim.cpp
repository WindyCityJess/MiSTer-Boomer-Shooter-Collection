// MiSTer hybrid core: SDL_image's functions as TFE uses them, see sdlimage/SDL_image.h
#include <SDL_image.h>
#include <cstdlib>
#include <cstring>

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#include "sdlimage/stb_image.h"

extern "C" void* tdefl_write_image_to_png_file_in_memory(const void* pImage, int w, int h, int num_chans, size_t* pLen_out);
extern "C" void mz_free(void* p);

// RGBA, byte order R, G, B, A, as SDL_PIXELFORMAT_RGBA32
static SDL_Surface* surfaceFromPixels(stbi_uc* pixels, int w, int h)
{
	if (!pixels) { return nullptr; }
	SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_RGBA32);
	if (surface)
	{
		for (int y = 0; y < h; y++)
		{
			memcpy((Uint8*)surface->pixels + y * surface->pitch, pixels + y * w * 4, w * 4);
		}
	}
	stbi_image_free(pixels);
	return surface;
}

int IMG_Init(int flags) { return flags; }
void IMG_Quit(void) {}

SDL_Surface* IMG_Load(const char* file)
{
	int w, h, n;
	stbi_uc* pixels = stbi_load(file, &w, &h, &n, 4);
	if (!pixels) { SDL_SetError("%s", stbi_failure_reason()); }
	return surfaceFromPixels(pixels, w, h);
}

SDL_Surface* IMG_Load_RW(SDL_RWops* src, int freesrc)
{
	if (!src) { return nullptr; }
	Sint64 size = SDL_RWsize(src);
	SDL_Surface* surface = nullptr;
	if (size > 0)
	{
		stbi_uc* data = (stbi_uc*)malloc((size_t)size);
		if (data && SDL_RWread(src, data, 1, (size_t)size) == (size_t)size)
		{
			int w, h, n;
			surface = surfaceFromPixels(stbi_load_from_memory(data, (int)size, &w, &h, &n, 4), w, h);
		}
		free(data);
	}
	if (freesrc) { SDL_RWclose(src); }
	return surface;
}

int IMG_SavePNG_RW(SDL_Surface* surface, SDL_RWops* dst, int freedst)
{
	int ret = -1;
	SDL_Surface* rgba = surface ? SDL_ConvertSurfaceFormat(surface, SDL_PIXELFORMAT_RGBA32, 0) : nullptr;
	if (rgba && dst)
	{
		// tightly packed rows
		Uint8* packed = (Uint8*)malloc(rgba->w * rgba->h * 4);
		if (packed)
		{
			for (int y = 0; y < rgba->h; y++)
			{
				memcpy(packed + y * rgba->w * 4, (Uint8*)rgba->pixels + y * rgba->pitch, rgba->w * 4);
			}
			size_t len = 0;
			void* png = tdefl_write_image_to_png_file_in_memory(packed, rgba->w, rgba->h, 4, &len);
			if (png && SDL_RWwrite(dst, png, 1, len) == len) { ret = 0; }
			if (png) { mz_free(png); }
			free(packed);
		}
	}
	if (rgba) { SDL_FreeSurface(rgba); }
	if (freedst && dst) { SDL_RWclose(dst); }
	return ret;
}

int IMG_SavePNG(SDL_Surface* surface, const char* file)
{
	SDL_RWops* dst = SDL_RWFromFile(file, "wb");
	if (!dst) { return -1; }
	return IMG_SavePNG_RW(surface, dst, 1);
}

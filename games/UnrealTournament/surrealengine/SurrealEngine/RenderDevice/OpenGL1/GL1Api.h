#pragma once

// OpenGL 1.x for the GL1 render device: the 1.1 functions linked from libGL
// (Pinedra's driver on the MiSTer, Mesa or any desktop GL with a compatibility
// context on a PC), the few later ones (multitexture, blend color) looked up at
// run time, and the enums of GL 1.2 to 1.4 that an old GL/gl.h may lack.

#include <SDL2/SDL.h>
#include <GL/gl.h>

#ifndef APIENTRY
#define APIENTRY
#endif

#ifndef GL_BGRA
#define GL_BGRA 0x80E1
#endif
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif
#ifndef GL_TEXTURE_MAX_LEVEL
#define GL_TEXTURE_MAX_LEVEL 0x813D
#endif
#ifndef GL_TEXTURE0
#define GL_TEXTURE0 0x84C0
#define GL_TEXTURE1 0x84C1
#endif
#ifndef GL_COMBINE
#define GL_COMBINE 0x8570
#define GL_COMBINE_RGB 0x8571
#define GL_COMBINE_ALPHA 0x8572
#define GL_RGB_SCALE 0x8573
#define GL_PRIMARY_COLOR 0x8577
#define GL_PREVIOUS 0x8578
#define GL_SOURCE0_RGB 0x8580
#define GL_SOURCE1_RGB 0x8581
#define GL_SOURCE0_ALPHA 0x8588
#define GL_SOURCE1_ALPHA 0x8589
#define GL_OPERAND0_RGB 0x8590
#define GL_OPERAND1_RGB 0x8591
#define GL_OPERAND0_ALPHA 0x8598
#define GL_OPERAND1_ALPHA 0x8599
#endif
#ifndef GL_CONSTANT_COLOR
#define GL_CONSTANT_COLOR 0x8001
#define GL_ONE_MINUS_CONSTANT_COLOR 0x8002
#endif

struct GL1Procs
{
	void (APIENTRY* ActiveTexture)(GLenum) = nullptr;
	void (APIENTRY* ClientActiveTexture)(GLenum) = nullptr;
	void (APIENTRY* BlendColor)(GLfloat, GLfloat, GLfloat, GLfloat) = nullptr;

	// after the context is current; false without multitexture
	bool Load()
	{
		ActiveTexture = (void (APIENTRY*)(GLenum))Proc("glActiveTexture", "glActiveTextureARB");
		ClientActiveTexture = (void (APIENTRY*)(GLenum))Proc("glClientActiveTexture", "glClientActiveTextureARB");
		BlendColor = (void (APIENTRY*)(GLfloat, GLfloat, GLfloat, GLfloat))Proc("glBlendColor", "glBlendColorEXT");
		return ActiveTexture && ClientActiveTexture;
	}

private:
	static void* Proc(const char* name, const char* alt)
	{
		void* p = SDL_GL_GetProcAddress(name);
		return p ? p : SDL_GL_GetProcAddress(alt);
	}
};

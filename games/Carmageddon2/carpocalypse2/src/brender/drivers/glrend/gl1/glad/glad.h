/*
 * OpenGL 1.x for glrend's fixed-function build (BRENDER_GL1, ../gl1rend.c): the
 * Pinedra GPU core's driver on the MiSTer (OpenGL 1.4, no shaders), or Mesa with
 * a compatibility context on a PC to test it. This folder comes before
 * ../include on the include path, so this file takes the place of glad's
 * loader header: the GL 1.x functions come from libGL, glGenerateMipmap is
 * looked up at run time. After games/Carmageddon/dethrace's gl1.h.
 * WindyCityJess, 2026-12-29.
 */
#ifndef GL1_GLAD_H_
#define GL1_GLAD_H_

#ifndef GL_GLEXT_PROTOTYPES
#define GL_GLEXT_PROTOTYPES 1
#endif
#include <GL/gl.h>
#include <GL/glext.h>

#ifndef GL_INVALID_FRAMEBUFFER_OPERATION
#define GL_INVALID_FRAMEBUFFER_OPERATION 0x0506
#endif

/* what glad gives the rest of the driver */
struct gladGLversionStruct {
    int major;
    int minor;
};
extern struct gladGLversionStruct GLVersion;
#define GLAD_GL_EXT_texture_filter_anisotropic 0
#ifndef GL_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_TEXTURE_MAX_ANISOTROPY_EXT 0x84FE
#endif
typedef void* (*GLADloadproc)(const char* name);
int gladLoadGLLoader(GLADloadproc load);

/* GL 3.0 / ARB_framebuffer_object, or GL_GENERATE_MIPMAP (1.4) without it */
void GL1_GenerateMipmap(GLenum target);
#undef glGenerateMipmap
#define glGenerateMipmap GL1_GenerateMipmap

/* no separate alpha factors: the GPU has one pair, and nothing here reads the destination's alpha */
#undef glBlendFuncSeparate
#define glBlendFuncSeparate(s, d, sa, da) glBlendFunc((s), (d))

#endif /* GL1_GLAD_H_ */

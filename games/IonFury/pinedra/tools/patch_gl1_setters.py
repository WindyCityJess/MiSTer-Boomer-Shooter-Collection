#!/usr/bin/env python3
"""POLYMOST_GL1 (polymost.cpp): uniforms as no-ops, palette textures not made, and each polymost1 setter
doing its part in fixed function. Idempotent: every edit checks its own marker first."""
import sys, pathlib

p = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else '.') / 'source/build/src/polymost.cpp'
t = p.read_text()
bad = 0

def edit(marker, old, new, count=1):
    global t, bad
    if marker in t:
        return
    if t.count(old) != count:
        print(f'MISSING ({t.count(old)}x): {old[:80]!r}'); bad += 1; return
    t = t.replace(old, new)
    print(f'ok: {marker}')

# 1. uniforms: nothing on fixed function
edit('GL1: uniforms', '#include "hash.h"\n',
'''#include "hash.h"

#ifdef POLYMOST_GL1
// GL1: uniforms are polymost1's shader's, which fixed function has not: no-ops here, each setter
// does its part itself (polymost_gl1*)
# undef glUniform1i
# undef glUniform1f
# undef glUniform2f
# undef glUniform2fv
# undef glUniform4f
# undef glUniform4fv
# undef glUniformMatrix4fv
# undef glGetUniformLocation
# define glUniform1i(...) ((void)0)
# define glUniform1f(...) ((void)0)
# define glUniform2f(...) ((void)0)
# define glUniform2fv(...) ((void)0)
# define glUniform4f(...) ((void)0)
# define glUniform4fv(...) ((void)0)
# define glUniformMatrix4fv(...) ((void)0)
# define glGetUniformLocation(...) (-1)
#endif
''')

# 2. no palette textures (true-colour textures only)
for fn in ('uploadbasepalette', 'uploadpalswap'):
    edit(f'GL1: no {fn}', f'void {fn}(int32_t ' , f'void {fn}(int32_t ', 1)  # presence check
    edit(f'GL1: no {fn} body',
         f'void {fn}(int32_t {"basepalnum" if fn == "uploadbasepalette" else "palookupnum"})\n{{\n    if (!polymost1BasicShaderProgramID)',
         f'void {fn}(int32_t {"basepalnum" if fn == "uploadbasepalette" else "palookupnum"})\n{{\n    // GL1: no {fn} body (true-colour textures, the palette applied when a texture is made)\n#ifdef POLYMOST_GL1\n    UNREFERENCED_PARAMETER({"basepalnum" if fn == "uploadbasepalette" else "palookupnum"});\n    return;\n#endif\n    if (!polymost1BasicShaderProgramID)')

# 3. setters
edit('GL1: clamp',
'''    polymost1Clamp = clampy;
    glUniform2f(polymost1ClampLoc, polymost1Clamp.x, polymost1Clamp.y);
}''',
'''    polymost1Clamp = clampy;
    glUniform2f(polymost1ClampLoc, polymost1Clamp.x, polymost1Clamp.y);
#ifdef POLYMOST_GL1
    // GL1: clamp: the bound texture's wrap modes (polymost_gl1Wrap)
    polymost_gl1Wrap();
#endif
}''')

edit('GL1: fog',
'''    polymost1FogEnabled = fogEnabled;
    glUniform1f(polymost1FogEnabledLoc, polymost1FogEnabled);''',
'''    polymost1FogEnabled = fogEnabled;
    glUniform1f(polymost1FogEnabledLoc, polymost1FogEnabled);
#ifdef POLYMOST_GL1
    // GL1: fog: polymost1's fog factor applied only with u_fogEnabled, by glFog's start and end
    if (fogEnabled && !nofog)
        buildgl_setEnabled(GL_FOG);
    else
        buildgl_setDisabled(GL_FOG);
#endif''')

edit('GL1: color only',
'''    polymost1UseColorOnly = useColorOnly;
    glUniform1f(polymost1UseColorOnlyLoc, polymost1UseColorOnly);''',
'''    polymost1UseColorOnly = useColorOnly;
    glUniform1f(polymost1UseColorOnlyLoc, polymost1UseColorOnly);
#ifdef POLYMOST_GL1
    // GL1: color only: the vertex colour without the texture
    if (useColorOnly)
        buildgl_setDisabled(GL_TEXTURE_2D);
    else
        buildgl_setEnabled(GL_TEXTURE_2D);
#endif''')

# the wrap modes after every texture bind, and the helper itself (before polymost_setClamp)
edit('GL1: wrap helper',
'''char polymost_getClamp()
{''',
'''#ifdef POLYMOST_GL1
// GL1: wrap helper. polymost1's shader repeated a texture by fract() unless u_clamp said clamp, whatever
// the texture's own wrap mode: here the bound texture's wrap modes say it. A texture made clamped (sprites,
// PTH_CLAMPED) stays clamped, so that its edge does not wrap to the other side.
static int polymost_gl1BoundClamped;
static void polymost_gl1Wrap(void)
{
    int const cs = polymost_gl1BoundClamped || polymost1Clamp.x != 0.f;
    int const ct = polymost_gl1BoundClamped || polymost1Clamp.y != 0.f;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, cs ? GL_CLAMP_TO_EDGE : GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, ct ? GL_CLAMP_TO_EDGE : GL_REPEAT);
}
#endif

char polymost_getClamp()
{''')

edit('GL1: bind wrap',
'''    polymost_setTexturePosSize(texturePosSize);
    polymost_setHalfTexelSize(halfTexelSize);
    buildgl_bindTexture(GL_TEXTURE_2D, pPth->glpic);
}''',
'''    polymost_setTexturePosSize(texturePosSize);
    polymost_setHalfTexelSize(halfTexelSize);
    buildgl_bindTexture(GL_TEXTURE_2D, pPth->glpic);
#ifdef POLYMOST_GL1
    // GL1: bind wrap
    polymost_gl1BoundClamped = (pPth->flags & PTH_CLAMPED) != 0;
    polymost_gl1Wrap();
#endif
}''')

# the rotation: the modelview matrix's (glbuild.cpp buildgl_gl1SetRotation)
edit('GL1: rotation',
'''        Bmemcpy(polymost1RotMatrix, matrix, sizeof(matrix));
        glUniformMatrix4fv(polymost1RotMatrixLoc, 1, false, polymost1RotMatrix);
    }
}

static void polymost_identityrotmat(void)''',
'''        Bmemcpy(polymost1RotMatrix, matrix, sizeof(matrix));
        glUniformMatrix4fv(polymost1RotMatrixLoc, 1, false, polymost1RotMatrix);
#ifdef POLYMOST_GL1
        // GL1: rotation, multiplied into the modelview matrix
        buildgl_gl1SetRotation(polymost1RotMatrix);
#endif
    }
}

static void polymost_identityrotmat(void)''')

edit('GL1: identity rotation',
'''        Bmemcpy(polymost1RotMatrix, matrix, sizeof(matrix));
        glUniformMatrix4fv(polymost1RotMatrixLoc, 1, false, polymost1RotMatrix);
    }
}

static void polymost_polyeditorfunc''',
'''        Bmemcpy(polymost1RotMatrix, matrix, sizeof(matrix));
        glUniformMatrix4fv(polymost1RotMatrixLoc, 1, false, polymost1RotMatrix);
#ifdef POLYMOST_GL1
        // GL1: identity rotation
        buildgl_gl1SetRotation(NULL);
#endif
    }
}

static void polymost_polyeditorfunc''')

p.write_text(t)
sys.exit(1 if bad else 0)

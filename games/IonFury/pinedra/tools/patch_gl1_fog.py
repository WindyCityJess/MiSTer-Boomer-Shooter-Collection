#!/usr/bin/env python3
"""POLYMOST_GL1: fog by texture unit 1 (glbuild.cpp buildgl_gl1Fog*), not GL fog: Pinedra's driver builds a table
for each new fog start and end, and Polymost has a new pair for nearly every wall. Idempotent."""
import sys, pathlib

p = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else '.') / 'source/build/src/polymost.cpp'
t = p.read_text()
bad = 0

def rep(marker, old, new):
    global t, bad
    if marker in t:
        return
    if t.count(old) != 1:
        print(f'MISSING ({t.count(old)}x): {old[:70]!r}'); bad += 1; return
    t = t.replace(old, new); print('ok', marker)

rep('buildgl_gl1SetFog(fogEnabled',
'''    if (fogEnabled && !nofog)
        buildgl_setEnabled(GL_FOG);
    else
        buildgl_setDisabled(GL_FOG);''',
'''    buildgl_gl1SetFog(fogEnabled && !nofog);''')

rep('buildgl_gl1FogInit();',
'''    buildgl_setDisabled(GL_FOG);
    buildgl_gl1SetRotation(NULL);''',
'''    buildgl_gl1FogInit();
    buildgl_gl1SetRotation(NULL);''')

rep('buildgl_gl1FogFactors(drawpolyVerts',
'''    buildgl_bindBuffer(GL_ARRAY_BUFFER, 0);
    glDrawArrays(mode, 0, drawpolyVertsCnt);
    drawpolyVertsCnt = 0;
    return;''',
'''    buildgl_bindBuffer(GL_ARRAY_BUFFER, 0);
    if (buildgl_gl1FogOn())
    {
        // each vertex's fog factor as texture unit 1's coordinate into the ramp (glbuild.cpp)
        static float fogTC[MAX_DRAWPOLY_VERTS * 2];
        int const n = min<int>(drawpolyVertsCnt, MAX_DRAWPOLY_VERTS);
        buildgl_gl1FogFactors(drawpolyVerts, 5, n, fogTC);
        for (int i = n - 1; i >= 0; i--)
        {
            float const f = fogTC[i];
            fogTC[i * 2] = f * (255.f / 256.f) + (0.5f / 256.f);
            fogTC[i * 2 + 1] = 0.5f;
        }
        glClientActiveTexture(GL_TEXTURE1);
        glTexCoordPointer(2, GL_FLOAT, 0, fogTC);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        glDrawArrays(mode, 0, n);
        glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        glClientActiveTexture(GL_TEXTURE0);
    }
    else
        glDrawArrays(mode, 0, drawpolyVertsCnt);
    drawpolyVertsCnt = 0;
    return;''')

p.write_text(t)
sys.exit(1 if bad else 0)

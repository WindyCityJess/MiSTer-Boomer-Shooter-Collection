#!/usr/bin/env python3
"""POLYMOST_GL1: voxel meshes made when a voxel is first drawn (voxmodel_get()), not all 260 of Ion Fury's at the
first video mode (22 s on the SS1, and memory for models a level never shows). Idempotent."""
import sys, pathlib

root = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else '.') / 'source/build'
bad = 0

def edit(path, marker, old, new, count=1):
    global bad
    p = root / path
    t = p.read_text()
    if marker in t:
        return
    if t.count(old) != count:
        print(f'{path}: MISSING ({t.count(old)}x) {old[:70]!r}'); bad += 1; return
    p.write_text(t.replace(old, new))
    print(f'{path}: ok {marker}')

edit('include/mdsprite.h', 'voxmodel_get',
     'voxmodel_t *voxload(const char *filnam);',
     'voxmodel_t *voxload(const char *filnam);\n'
     '// the voxel model of a voxel number, its mesh made at its first use in GL1 builds (engine.cpp); NULL: none\n'
     'voxmodel_t *voxmodel_get(int voxindex);')

edit('src/engine.cpp', 'GL1: lazy voxels',
'''    g_haveVoxels = 2;

    LOG_F(INFO, "Generating 3D meshes from voxel model data. This may take a while...");''',
'''    g_haveVoxels = 2;

#ifdef POLYMOST_GL1
    // GL1: lazy voxels: each mesh is made when its voxel is first drawn (voxmodel_get())
    LOG_F(INFO, "Voxel meshes are made when first drawn (POLYMOST_GL1).");
    return;
#endif
    LOG_F(INFO, "Generating 3D meshes from voxel model data. This may take a while...");''')

edit('src/engine.cpp', 'voxmodel_t *voxmodel_get(int voxindex)\n{',
'''static void PolymostFreeVBOs(void)''',
'''voxmodel_t *voxmodel_get(int voxindex)
{
    if ((unsigned)voxindex >= MAXVOXELS)
        return NULL;
#ifdef POLYMOST_GL1
    if (!voxmodels[voxindex] && voxfilenames[voxindex] && g_haveVoxels == 2)
    {
        voxmodels[voxindex] = voxload(voxfilenames[voxindex]);
        if (voxmodels[voxindex])
        {
            voxmodels[voxindex]->scale = voxscale[voxindex]*(1.f/65536.f);
# ifdef USE_GLEXT
            voxvboalloc(voxmodels[voxindex]);
# endif
        }
        DO_FREE_AND_NULL(voxfilenames[voxindex]);
    }
#endif
    return voxmodels[voxindex];
}

static void PolymostFreeVBOs(void)''')

P = 'src/polymost.cpp'
edit(P, '(unsigned)picnum < MAXVOXELS && voxmodel_get(picnum)',
     '(unsigned)picnum < MAXVOXELS && voxmodels[picnum];', '(unsigned)picnum < MAXVOXELS && voxmodel_get(picnum);')
edit(P, '(unsigned)tiletovox[picnum] < MAXVOXELS && voxmodel_get(tiletovox[picnum])',
     '(unsigned)tiletovox[picnum] < MAXVOXELS && voxmodels[tiletovox[picnum]];',
     '(unsigned)tiletovox[picnum] < MAXVOXELS && voxmodel_get(tiletovox[picnum]);')
edit(P, 'tiletovox[spr->picnum] >= 0 && voxmodel_get(tiletovox[spr->picnum])',
     'tiletovox[spr->picnum] >= 0 && voxmodels[tiletovox[spr->picnum]])',
     'tiletovox[spr->picnum] >= 0 && voxmodel_get(tiletovox[spr->picnum]))')
edit(P, 'polymost_voxdraw(voxmodel_get(tiletovox[tspr->picnum])',
     'polymost_voxdraw(voxmodels[tiletovox[tspr->picnum]], tspr)',
     'polymost_voxdraw(voxmodel_get(tiletovox[tspr->picnum]), tspr)', 2)
sys.exit(1 if bad else 0)

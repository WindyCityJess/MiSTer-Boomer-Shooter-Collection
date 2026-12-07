"""MiSTer: do not load the voxel models when voxels are off in settings.cfg.

Ion Fury's DEF defines 260 voxels. qloadkvx reads each one and maps every
voxel byte to the closest palette color: ~16 s of the MiSTer's startup, and
the models stay allocated. With r_voxels "0" in settings.cfg (the menu's
Voxels: Off, the MiSTer default) nothing draws them, so they are skipped;
turning voxels on in the menu loads them again at the next start.
usage: patch_voxels.py <path to build/src/defs.cpp>
"""
import sys

path = sys.argv[1]
src = open(path, encoding='utf-8').read()
if 'misterVoxelsOff' in src:
    print('already patched'); sys.exit(0)

anchor = 'static int32_t defsparser(scriptfile *script);\n'
helper = anchor + '''
#ifdef MISTER_HYBRID
// Voxels off in settings.cfg (r_voxels "0", the menu's Voxels: Off): the voxel
// models are not loaded. Ion Fury defines 260; reading them and matching
// their colors takes ~16 s on the MiSTer, for models nothing draws.
static int misterVoxelsOff(void)
{
    static int off = -1;
    if (off >= 0)
        return off;
    off = 0;
    buildvfs_FILE fp = buildvfs_fopen_read("settings.cfg");
    if (fp)
    {
        char line[256];
        while (buildvfs_fgets(line, sizeof(line), fp))
        {
            if (Bstrncmp(line, "r_voxels", 8))
                continue;
            char const *p = line + 8;
            while (*p == ' ' || *p == '\\t' || *p == '"')
                p++;
            off = (*p == '0');
        }
        buildvfs_fclose(fp);
    }
    if (off)
        LOG_F(INFO, "mister: voxels are off in settings.cfg: the voxel models are not loaded");
    return off;
}
#endif
'''
assert src.count(anchor) == 1
src = src.replace(anchor, helper)

old = '''            if (EDUKE32_PREDICT_FALSE(qloadkvx(nextvoxid, fn)))
            {
                LOG_F(ERROR, "voxel: failed loading %s",fn);
                script->textptr = voxelend + 1;
                break;
            }
'''
new = '''#ifdef MISTER_HYBRID
            if (misterVoxelsOff())
            {
                script->textptr = voxelend + 1;
                break;
            }
#endif
''' + old
assert src.count(old) == 1
src = src.replace(old, new)
open(path, 'w', encoding='utf-8').write(src)
print('patched')

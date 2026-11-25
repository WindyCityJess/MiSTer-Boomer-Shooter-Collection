"""MiSTer, development aids: MISTER_HYBRID_RESOLUTION=640x200 (or 320x200,
320x240, 640x240) in the environment overrides the OSD's Resolution, so a
mode can be tested from a script; the screen the scripts see is logged when
it changes; MISTER_HYBRID_RUMBLELOG=1 logs every rumble request.
usage: patch_debugres.py <eduke32/source>
"""
import os, sys

root = sys.argv[1]

def load(rel):
    p = os.path.join(root, rel)
    return p, open(p, encoding='utf-8').read()

def save(p, s):
    open(p, 'w', encoding='utf-8', newline='\n').write(s)

def replace_once(s, old, new, what):
    if new in s:
        return s
    assert s.count(old) == 1, f'{what}: expected 1 occurrence, got {s.count(old)}'
    return s.replace(old, new)

p, s = load('duke3d/src/mister_port.cpp')
s = replace_once(s, '''    if (!MH_IsOpen())
        return MH_MODE_320x200;
    mode = option[OSDOption(OPT_RESOLUTION, 2)];
''', '''    if (!MH_IsOpen())
        return MH_MODE_320x200;
    // development: MISTER_HYBRID_RESOLUTION=640x200 etc. instead of the OSD
    if (char const *env = getenv("MISTER_HYBRID_RESOLUTION"))
    {
        int w = 0, h = 0;
        if (sscanf(env, "%dx%d", &w, &h) == 2)
            mode = h == 240 ? (w == 640 ? MH_MODE_640x240 : MH_MODE_320x240) : (w == 640 ? MH_MODE_640x200 : MH_MODE_320x200);
        else
            mode = option[OSDOption(OPT_RESOLUTION, 2)];
    }
    else
    mode = option[OSDOption(OPT_RESOLUTION, 2)];
''', 'resolution override')
s = replace_once(s, '''    misterConXScale   = (MH_IsOpen() && xdim >= 640 && ydim <= 240) ? xdim / 320 : 1;
    misterConXdim     = xdim / misterConXScale;
    misterConWindowX1 = windowxy1.x / misterConXScale;
    misterConWindowX2 = (windowxy2.x + 1) / misterConXScale - 1;
''', '''    misterConXScale   = (MH_IsOpen() && xdim >= 640 && ydim <= 240) ? xdim / 320 : 1;
    misterConXdim     = xdim / misterConXScale;
    misterConWindowX1 = windowxy1.x / misterConXScale;
    misterConWindowX2 = (windowxy2.x + 1) / misterConXScale - 1;

    static int32_t said[4];
    if (said[0] != xdim || said[1] != ydim || said[2] != misterConWindowX1 || said[3] != misterConWindowX2)
    {
        said[0] = xdim, said[1] = ydim, said[2] = misterConWindowX1, said[3] = misterConWindowX2;
        LOG_F(INFO, "mister: the screen is %dx%d, the scripts see %dx%d with the view at x %d..%d (y %d..%d)", xdim, ydim,
              misterConXdim, ydim, misterConWindowX1, misterConWindowX2, windowxy1.y, windowxy2.y);
    }
''', 'con screen log')
save(p, s)

p, s = load('duke3d/src/input.h')
s = replace_once(s, '''    lo *= strength, hi *= strength, time = time * (strength + 1) / 2;
#else
''', '''    lo *= strength, hi *= strength, time = time * (strength + 1) / 2;
    {
        static int logged = -1;
        if (logged < 0)
            logged = getenv("MISTER_HYBRID_RUMBLELOG") != NULL;
        if (logged)
            LOG_F(INFO, "mister: rumble lo %d hi %d for %d ms (strength %d)", lo, hi, time, strength);
    }
#else
''', 'rumble log')
save(p, s)
print('patched')

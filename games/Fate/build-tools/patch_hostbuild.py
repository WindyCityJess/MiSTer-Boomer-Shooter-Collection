"""Fate on the MiSTer: the x86 host build of the port's jfbuild copy. The MiSTer branch's
sdlayer2.c (with the pad and OSD-resolution patches of the jfbuild ports) refers to the hybrid
library outside its MISTER_HYBRID guards in a few places; this guards them so the same tree
builds for the PC with SDL2's dummy drivers (frame captures for checks).
usage: patch_hostbuild.py <jfbuild dir>   (idempotent)"""
import os, sys

root = sys.argv[1]
p = os.path.join(root, 'src/sdlayer2.c')
s = open(p, encoding='utf-8', errors='replace').read()
pairs = [
    ('\tvideomodereset = 0;\n\tmisterfollowmodes = 1;\n',
     '\tvideomodereset = 0;\n#ifdef MISTER_HYBRID\n\tmisterfollowmodes = 1;\n#endif\n'),
    ('static void misterfollowresolution(void)\n{\n\tstatic const int modes[4]',
     '#ifdef MISTER_HYBRID\nstatic void misterfollowresolution(void)\n{\n\tstatic const int modes[4]'),
    ('\t\tsetgamemode(fullscreen, MH_ModeWidth(mode), MH_ModeHeight(mode), 8);\n}\n\nint handleevents(void)\n{\n\tmisterfollowresolution();\n',
     '\t\tsetgamemode(fullscreen, MH_ModeWidth(mode), MH_ModeHeight(mode), 8);\n}\n#endif\n\nint handleevents(void)\n{\n#ifdef MISTER_HYBRID\n\tmisterfollowresolution();\n#endif\n'),
    # the OSD Cheats reader: nothing to read without the core
    ('int mistercheatbits(int *god, int *clip)\n{\n\tstatic int lastgod = -1, lastclip = -1, lastopen = -1;\n\tstatic uint64_t laststatus, lasthigh;\n\tuint64_t status = MH_IsOpen() ? MH_OSDStatus() : 0;',
     'int mistercheatbits(int *god, int *clip)\n{\n#ifndef MISTER_HYBRID\n\t*god = *clip = 0;\n\treturn 0;\n#else\n\tstatic int lastgod = -1, lastclip = -1, lastopen = -1;\n\tstatic uint64_t laststatus, lasthigh;\n\tuint64_t status = MH_IsOpen() ? MH_OSDStatus() : 0;'),
    ('\t\tlastclip = *clip;\n\t}\n\treturn triggers;\n}\n',
     '\t\tlastclip = *clip;\n\t}\n\treturn triggers;\n#endif\n}\n'),
    # the window icon: none on the host (the resource is not built)
    ('\trwops = SDL_RWFromConstMem(appicon_bmp, appicon_bmp_size);\n\tif (!rwops) {',
     '#ifndef MISTER_HYBRID\n\treturn;\n#endif\n\trwops = SDL_RWFromConstMem(appicon_bmp, appicon_bmp_size);\n\tif (!rwops) {'),
]
n = 0
for old, new in pairs:
    if new in s:
        continue
    assert s.count(old) == 1, (old[:60], s.count(old))
    s = s.replace(old, new)
    n += 1
open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('patch_hostbuild: %d change(s)' % n)

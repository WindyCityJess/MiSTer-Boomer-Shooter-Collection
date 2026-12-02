"""Rock'n Shaolin on the MiSTer (2026-12-02): the engine layer's MiSTer additions (the OSD's cheat
bits, following the OSD's resolution) compile without MISTER_HYBRID too, for the x86 test build:
they become no-ops there. usage: patch_lsphost.py <jfbuild>   (idempotent)"""
import os, sys

root = sys.argv[1]
p = os.path.join(root, 'src/sdlayer2.c')
s = open(p, encoding='utf-8', errors='replace', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'

def edit(old, new):
    global s
    old, new = old.replace('\n', nl), new.replace('\n', nl)
    if new in s:
        return
    assert s.count(old) == 1, (old[:60], s.count(old))
    s = s.replace(old, new)

edit('''	videomodereset = 0;
	misterfollowmodes = 1;
''', '''	videomodereset = 0;
#ifdef MISTER_HYBRID
	misterfollowmodes = 1;
#endif
''')
edit('''// The OSD's Cheats page (jfSW.sv): God Mode (status bit 33) and No Clipping
''', '''#ifdef MISTER_HYBRID
// The OSD's Cheats page (jfSW.sv): God Mode (status bit 33) and No Clipping
''')
edit('''	if (MH_ModeWidth(mode) != xdim || MH_ModeHeight(mode) != ydim)
		setgamemode(fullscreen, MH_ModeWidth(mode), MH_ModeHeight(mode), 8);
}
''', '''	if (MH_ModeWidth(mode) != xdim || MH_ModeHeight(mode) != ydim)
		setgamemode(fullscreen, MH_ModeWidth(mode), MH_ModeHeight(mode), 8);
}
#else
int mistercheatbits(int *god, int *clip) { *god = 0; *clip = 0; return 0; }
static void misterfollowresolution(void) {}
#endif
''')
open(p, 'w', encoding='utf-8', newline='').write(s)
print('sdlayer2.c patched for the host build')

"""The jfbuild ports on the MiSTer: Shadow Warrior, TekWar, Witchaven, Witchaven II, Corridor 8, Fate, Rock'n Shaolin,
Skilander (WindyCityJess, written with AI assistance, 2026-12-04; Jess: "Give all games an aim down the barrel
option like AWOL"): a click of R3 aims down the barrel, another click lets go. While aiming, drawrooms narrows the
view to ADS_PERCENT of the game's viewing range (setaspect, put back when aiming ends or the game sets its own
range), and the right stick (axes 2 and 3) turns and looks at half speed. R3 with Start held stays the quick load
where a game has it. The weapons stay where the games draw them. Idempotent.
usage: patch_padads.py <tree with jfbuild/ and src/>   (the engine is <tree>/jfbuild)"""
import os, sys
root = sys.argv[1]
ADS_PERCENT = 60

def edit(rel, pairs):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
    nl = '\r\n' if '\r\n' in s else '\n'
    for old, new in pairs:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        marker = next((l for l in new.splitlines() if l.strip() and l not in old and not l.strip().startswith('#')
                       and l.strip().strip('{}();') != ''), None)
        if new in s or (marker and marker in s):
            continue
        assert s.count(old) == 1, (rel, old[:60], s.count(old))
        s = s.replace(old, new); n += 1
    if n:
        open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched' if n else 'already')

edit('jfbuild/src/sdlayer2.c', [
    # the host build (no MISTER_HYBRID) compiles the axis lines below too: misterads is 0 there (2026-12-04)
    ('''#include "sdlayer.h"
''', '''#include "sdlayer.h"
#ifndef MISTER_HYBRID
#define misterads 0   /* the host build has no aim down the barrel (patch_padads.py) */
#endif
'''),
    # above the pad's variables: patch_padquicksave.py's own block follows that line and must stay whole
    ('static int misterjoybuttons = 0, misterjoyhat = 0, misterjoystickdpad = 1;\n',
     'int misterads = 0;   // R3 alone: aim down the barrel on / off (patch_padads.py, 2026-12-04; engine.c zooms, the games may read it)\n'
     'static int misterjoybuttons = 0, misterjoyhat = 0, misterjoystickdpad = 1;\n'),
    ('\t\t\t\t\tjoyaxis[ ev.jaxis.axis ] = ev.jaxis.value;\n',
     '\t\t\t\t\t// aiming down the barrel: the right stick (axes 2, 3) at half speed (patch_padads.py)\n'
     '\t\t\t\t\tjoyaxis[ ev.jaxis.axis ] = (misterads && (ev.jaxis.axis == 2 || ev.jaxis.axis == 3)) ? ev.jaxis.value / 2 : ev.jaxis.value;\n'),
    ('\t\t\t\t\tjoyaxis[ ev.caxis.axis ] = ev.caxis.value;\n',
     '\t\t\t\t\tjoyaxis[ ev.caxis.axis ] = (misterads && (ev.caxis.axis == 2 || ev.caxis.axis == 3)) ? ev.caxis.value / 2 : ev.caxis.value;\n'),
    ('\tjoyb = b;\n', '''\t// R3 alone (not with Start, the quick load) aims down the barrel: a toggle (WindyCityJess, 2026-12-04)
\t{
\t\tstatic int adsR3Was = 0;
\t\tint adsR3 = (misterjoybuttons >> 31) & 1, adsStart = (misterjoybuttons >> 7) & 1;
\t\tif (adsR3 && !adsR3Was && !adsStart) misterads ^= 1;
\t\tadsR3Was = adsR3;
\t}
\tjoyb = b;
'''),
])
edit('jfbuild/src/engine.c', [
    ('''		 short daang, int dahoriz, short dacursectnum)
{
	int i, j, z, cz, fz, closest;
	short *shortptr1, *shortptr2;
''', '''		 short daang, int dahoriz, short dacursectnum)
{
	int i, j, z, cz, fz, closest;
	short *shortptr1, *shortptr2;

	// Aim down the barrel (misterads, sdlayer2.c): the view zoomed to %d percent of the game's viewing range while
	// aiming; the range put back when aiming ends. A range the game sets meanwhile becomes the new base.
	// (WindyCityJess, written with AI assistance, 2026-12-04)
	{
#ifdef MISTER_HYBRID
		extern int misterads;
#else
		enum { misterads = 0 };   /* the host build has no aim down the barrel */
#endif
		static int adsBase = 0, adsZoom = 0;
		if (misterads) {
			if (viewingrange != adsZoom) {
				adsBase = viewingrange;
				adsZoom = scale(adsBase, %d, 100);
				setaspect(adsZoom, yxaspect);
			}
		} else if (adsZoom) {
			if (viewingrange == adsZoom) setaspect(adsBase, yxaspect);
			adsZoom = 0;
		}
	}
''' % (ADS_PERCENT, ADS_PERCENT)),
    # a tree patched before 2026-12-04 evening: the plain extern made the host build fail to link
    ('''		extern int misterads;
		static int adsBase = 0, adsZoom = 0;
''', '''#ifdef MISTER_HYBRID
		extern int misterads;
#else
		enum { misterads = 0 };   /* the host build has no aim down the barrel */
#endif
		static int adsBase = 0, adsZoom = 0;
'''),
])

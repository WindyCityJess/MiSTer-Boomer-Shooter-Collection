"""AWOL on the MiSTer (2026-12-05, Jess: "The compass directions at the top of the screen in AWOL are unreadable"):
the compass (awol_ui.con, EVENT_DISPLAYREST) draws its letters N/NE/E... and the 32 tick dots at TEXT_COMPASS_SCALE,
0.15 of the font, scaled down further by the core's 200-line squeeze: about 3 rows of pixels a letter, too few for
"SW" or "NE". This writes <set>/data/awol_ui.con, a copy of the GRP's with the compass's text (the letters, the
dots, the enemy "!" markers and the << >> ends) at 2.5 times the size, the dots and the icons moved down by half
the added height so they stay centered on the letters. The icons (compass points, keycards) keep their size.
A loose data/ file overrides the GRP entry.
usage: patch_compass.py <awol.grp> <set folder>  (idempotent)"""
import os, sys, zipfile
grp, setdir = sys.argv[1], sys.argv[2]
z = zipfile.ZipFile(grp)
name = [n for n in z.namelist() if n.lower() == 'data/awol_ui.con'][0]
s = z.read(name).decode('latin1')
nl = '\r\n' if '\r\n' in s else '\n'
def rep(old, new, count=1):
    global s
    old = old.replace('\n', nl); new = new.replace('\n', nl)
    assert s.count(old) == count, (s.count(old), old[:70]); s = s.replace(old, new)

# the text's own zoom, 2.5 times the compass's
rep('''var COMPASS_ICON
var COMPASS_ICONZOOM
''', '''var COMPASS_ICON
var COMPASS_ICONZOOM
var COMPASS_TEXTZOOM // MiSTer: the letters 2.5 times the size (build-tools/patch_compass.py)
''')
rep('''	set UI_SCALE TEXT_COMPASS_SCALE
	state ui_calcscale
	set UI_ZOOM UI_SCALE
''', '''	set UI_SCALE TEXT_COMPASS_SCALE
	state ui_calcscale
	set UI_ZOOM UI_SCALE
	scalevar COMPASS_TEXTZOOM UI_ZOOM 5 2 // MiSTer: readable at 200 lines
''')
# every screentext of the compass: in compass_drawtext and the two of compass_drawborder
rep('''	state compass_drawelement
	screentext STARTALPHANUM XPOS YPOS UI_ZOOM 0 0 254 0 UI_PAL UI_ORIENTATION UI_ALPHA''',
    '''	state compass_drawelement
	screentext STARTALPHANUM XPOS YPOS COMPASS_TEXTZOOM 0 0 254 0 UI_PAL UI_ORIENTATION UI_ALPHA''')
rep('''	screentext STARTALPHANUM XPOS YPOS UI_ZOOM 0 0 254 0 UI_PAL UI_ORIENTATION ALPHANUM_XSPACE ALPHANUM_YLINE ALPHANUM_XBETWEEN 0 0 UI_FLAGS 0 0 xdim ydim''',
    '''	screentext STARTALPHANUM XPOS YPOS COMPASS_TEXTZOOM 0 0 254 0 UI_PAL UI_ORIENTATION ALPHANUM_XSPACE ALPHANUM_YLINE ALPHANUM_XBETWEEN 0 0 UI_FLAGS 0 0 xdim ydim''', 2)
# the dots were raised 2 to sit at the letters' middle: 5 at 2.5 times
rep('''			sub YPOS 2
			state compass_drawtext
			add YPOS 2''', '''			sub YPOS 5 // MiSTer: 2 at the original size
			state compass_drawtext
			add YPOS 5''')
# the icons were placed against the letters' middle: it is lower now by half the added height (about 3)
rep('''				sub YPOS 7
				state compass_drawicon
				add YPOS 7''', '''				sub YPOS 4 // MiSTer: 7 with the original letters
				state compass_drawicon
				add YPOS 4''')
rep('''			sub YPOS 8
			state compass_drawicon
			add YPOS 8''', '''			sub YPOS 5 // MiSTer: 8 with the original letters
			state compass_drawicon
			add YPOS 5''')
os.makedirs(os.path.join(setdir, 'data'), exist_ok=True)
out = os.path.join(setdir, 'data', 'awol_ui.con')
open(out, 'w', encoding='latin1', newline='').write(s)
print('wrote', out)

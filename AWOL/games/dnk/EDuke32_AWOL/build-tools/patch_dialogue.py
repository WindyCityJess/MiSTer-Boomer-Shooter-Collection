"""AWOL on the MiSTer (2026-11-19 02:30, Jess: "popup help box unreadable and character picture
should be aligned to the left of that box"): the dialogue box (awol_choreo.con, EVENT_DISPLAYREST)
draws its background centered at 160,170 and puts the portrait and the text by fixed offsets.
On the core the 2D sizes are scaled by the game's aspect and the 240-line squeeze (0.69 at
200 lines) while positions are not, so the portrait sat a third of the way into the box and the
text was 5 pixels tall. This writes <set>/data/awol_choreo.con, a copy of the GRP's with the
portrait at the box's left edge (x 26 instead of 83), the text after it (x 76) at 1.4 times the
size with the line spacing to match. A loose data/ file overrides the GRP entry.
usage: patch_dialogue.py <awol.grp> <set folder>  (idempotent)"""
import os, sys, zipfile
grp, setdir = sys.argv[1], sys.argv[2]
z = zipfile.ZipFile(grp)
name = [n for n in z.namelist() if n.lower() == 'data/awol_choreo.con'][0]
s = z.read(name).decode('latin1')
nl = '\r\n' if '\r\n' in s else '\n'
def rep(old, new):
    global s
    old = old.replace('\n', nl); new = new.replace('\n', nl)
    assert s.count(old) == 1, old[:60]; s = s.replace(old, new)
rep('''		// Render icon
		set UI_ORIENTATION 18
		sub MX 77
		sub MY 23
''', '''		// Render icon (MiSTer: at the box's left edge, build-tools/patch_dialogue.py)
		set UI_ORIENTATION 18
		sub MX 134
		sub MY 23
''')
rep('''		// Render text lines
		add MX 44

		set UI_SCALE DIALOGUE_TEXT_SCALE
		scalevar UI_SCALE UI_SCALE 15 10
''', '''		// Render text lines (MiSTer: after the portrait, 1.4 times the size)
		add MX 50

		set UI_SCALE DIALOGUE_TEXT_SCALE
		scalevar UI_SCALE UI_SCALE 21 10
''')
rep('''		set UI_ZOOM DIALOGUE_TEXT_SCALE

		add MY 12
''', '''		set UI_ZOOM DIALOGUE_TEXT_SCALE
		scalevar UI_ZOOM UI_ZOOM 7 5

		add MY 17
''')
assert s.count('\t\tadd MY 7' + nl) == 3
s = s.replace('\t\tadd MY 7' + nl, '\t\tadd MY 10' + nl)
head = ('// MiSTer: a copy of the GRP\'s data/awol_choreo.con with the dialogue box\'s portrait at the box\'s' + nl +
        '// left edge and its text larger (build-tools/patch_dialogue.py, 2026-11-19). A loose data/ file' + nl +
        '// overrides the GRP entry; everything else is unchanged.' + nl)
out = os.path.join(setdir, 'data'); os.makedirs(out, exist_ok=True)
open(os.path.join(out, 'awol_choreo.con'), 'w', encoding='latin1', newline='').write(head + s)
print('wrote', os.path.join(out, 'awol_choreo.con'))

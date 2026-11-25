"""AWOL cutscenes on the 4:3 screen (2026-11-18): the comic pages are laid
out for the 16:9 window of the original (a 426x240 space: 240 lines of the
game's draw_yxaspect 54613 and the width that gives at 16:9), so on 4:3 the
right 25% of a page is off the screen ("captions partially offscreen").
This writes <set>/data/awol_cutscenes.con, a copy of the GRP's with
scaleXYTo16 scaling the page to 3/4 and centering it (x + 40, y + 30 in the
320x240 space): the page is letterboxed like a 16:9 picture on a 4:3 set.
A loose data/ file overrides the GRP's entry. CMX_ZOOM_DEFAULT goes with it
in awol_customize.con (32768 * 3/4 = 24576).
v2 (12:30, Jess: "caption text back to unreadable"): the caption tiles (the
speech bubbles and boxes: white-background ART tiles, told apart here by the
share of white in their mister/tiles PNGs, listed in a gamearray) keep their
full size (zoom * 4/3) and are clamped onto the screen instead; only the
artwork panels are scaled to 3/4.
v3 (15:40, captions still small: the engine's 2D trace showed the caption's
zoom without the 4/3): the gamearray was filled in EVENT_INIT, but a new game
resets every gamevar and gamearray (Gv_ResetVars) after that, so the flags
were all 0 again when the intro comic drew. The array is now filled lazily
from panelDraw, guarded by a var that the same reset clears (so it refills).
v4 (16:15, with the flags working the captions drew at the game's own
proportion, 42% of the width at 640x200, lettering five lines tall; Jess:
"unreadable"): captions at twice the letterboxed zoom (49152 = 1.5 x the
game's 32768: 62% of the width at 200 lines, 75% at 240), still clamped.
v5 (21:40, the v4 captions ran off the right edge: the pages that come with pre-scaled
coordinates (CMX_SCALED_XY) never pass scaleXYTo16, where the clamp was): the clamp
runs in panelDraw at the draw, from the final zoom and the screen height (ydim).
v6 (22:10, still off the right: text panels the white test missed (12011...) came with
the TEXT zoom anyway, and the swipe branch skipped the clamp): a panel the scripts give a
CMX_ZOOM_TEXT* zoom is a caption; the clamp runs right after the zoom, before the swipe
block, and shrinks a caption wider than the screen.
v7 (23:55): the clamp moved to the engine (MISTER_HYBRID_2DCLAMP=12000-12199 in the set's
eduke32_env.sh, patch_2dclamp.py): the CON could not know the engine's x scale (ourxyaspect,
2.4 px a texel-unit at 640 wide with the game's aspect), and the swipe states recompute the
position every frame from scratch, so a CON clamp was undone. cmxClampCaption stays unused.
usage: patch_cutscene_letterbox.py <awol.grp> <set folder>  (idempotent;
run after render_models.py, which writes the PNGs it classifies)"""
import os, re, sys, zipfile
import numpy as np
from PIL import Image

grp, setdir = sys.argv[1], sys.argv[2]
z = zipfile.ZipFile(grp)
name = [n for n in z.namelist() if n.lower() == 'data/awol_cutscenes.con'][0]
s = z.read(name).decode('latin1')
nl = '\r\n' if '\r\n' in s else '\n'

# ------------------------------------------------- which tiles are captions
tex = set(int(t) for t in re.findall(r'^\s*texture\s+(\d+)', z.read('cutscenes.def').decode('latin1'), re.M))
tiles = set()
for n in z.namelist():
    if re.match(r'(?i)data/awol_cutscene_script\d+\.con$', n):
        tiles.update(int(x) for x in re.findall(r'set\s+CMX_PANEL\s+(\d+)', z.read(n).decode('latin1')))
# v6: a panel the scripts draw with a TEXT zoom (CMX_ZOOM_TEXT*) is a caption whatever its colors
textzoom = set()
for n in z.namelist():
    if re.match(r'(?i)data/awol_cutscene_script\d+\.con$', n):
        cur = None
        for l in z.read(n).decode('latin1').splitlines():
            m = re.search(r'set\s+CMX_PANEL\s+(\d+)', l)
            if m: cur = int(m.group(1))
            if cur is not None and re.search(r'set\s+CMX_ZOOM\s+CMX_ZOOM_TEXT', l): textzoom.add(cur)
captions = []
for t in sorted(tiles):
    if t in textzoom: captions.append(t); continue
    if t in tex: continue                       # a picture panel
    p = os.path.join(setdir, 'mister', 'tiles', '%d.png' % t)
    if not os.path.exists(p): continue
    a = np.asarray(Image.open(p).convert('RGBA')); op = a[:, :, 3] > 0
    if op.sum() == 0: continue
    white = ((a[:, :, :3].min(2) > 200) & op).sum() / op.sum()
    if white > 0.4: captions.append(t)
print('caption tiles:', len(captions))

# ------------------------------------------------------------ the CON edits
old = nl.join(['defstate scaleXYTo16',
               '    set CMX_X_16 CMX_X',
               '    ife CMX_X_16 0',
               '        set CMX_X_16 1',
               '    shiftl CMX_X_16 16',
               '',
               '    set CMX_Y_16 CMX_Y',
               '    ife CMX_Y_16 0',
               '        set CMX_Y_16 1',
               '    shiftl CMX_Y_16 16'])
new = nl.join(['// MiSTer (2026-11-18): the page is laid out for the 16:9 window (426x240 of the',
               '// 240-line space); on the 4:3 screen it is scaled to 3/4 and centered (letterboxed),',
               '// with CMX_ZOOM_DEFAULT at 3/4 in awol_customize.con. The captions (CMX_ISTEXT, set',
               '// by cmxInitIsText from build-tools/patch_cutscene_letterbox.py) keep their full',
               '// size (zoom * 4/3 in panelDraw) and are moved onto the screen when they would run off.',
               '// The array is filled from panelDraw when CMX_ISTEXT_READY is 0: a new game resets',
               '// every var and array (so an EVENT_INIT fill was gone by the intro comic), and the',
               '// same reset clears the flag, so the array is filled again.',
               'gamearray CMX_ISTEXT %d' % (max(tiles) + 1),
               'var CMX_ISTEXT_READY 0 0',
               'var CMX_W 0 0',
               'var CMX_H 0 0',
               'var CMX_T 0 0',
               '',
               'defstate cmxInitIsText',
               '    set CMX_ISTEXT_READY 1',
               '%s',
               'ends',
               '',
               '// v5: a caption kept on the screen, measured at draw time from its final zoom (16.16):',
               '// width in 320-units = tilesizx * zoom/65536 * 54613/65536 * min(ydim,240)/240 (the engine',
               '// scales 2D sizes by the game aspect and the 240-line squeeze, positions by neither).',
               '// Run from panelDraw just before the draw: the pages that come with pre-scaled coordinates',
               '// (CMX_SCALED_XY) never pass scaleXYTo16, so a clamp there missed them (v4 ran off the right).',
               'defstate cmxClampCaption',
               '    set CMX_W tilesizx[CMX_PANEL]',
               '    mul CMX_W CMX_ZOOM',
               '    shiftr CMX_W 16',
               '    mul CMX_W 54613',
               '    shiftr CMX_W 16',
               '    set CMX_H tilesizy[CMX_PANEL]',
               '    mul CMX_H CMX_ZOOM',
               '    shiftr CMX_H 16',
               '    mul CMX_H 54613',
               '    shiftr CMX_H 16',
               '    ifl ydim 240',
               '    {',
               '        mul CMX_W ydim',
               '        div CMX_W 240',
               '        mul CMX_H ydim',
               '        div CMX_H 240',
               '    }',
               '    ifg CMX_W 318 // wider than the screen: shrunk to fit',
               '    {',
               '        set CMX_T CMX_W',
               '        scalevar CMX_ZOOM CMX_ZOOM 318 CMX_T',
               '        scalevar CMX_H CMX_H 318 CMX_T',
               '        set CMX_W 318',
               '    }',
               '%DEBUG%',
               '    set CMX_T CMX_X_16',
               '    shiftr CMX_T 16',
               '    add CMX_T CMX_W',
               '    ifg CMX_T 320',
               '    {',
               '        set CMX_X_16 320',
               '        sub CMX_X_16 CMX_W',
               '        ifl CMX_X_16 1',
               '            set CMX_X_16 1',
               '        shiftl CMX_X_16 16',
               '    }',
               '    set CMX_T CMX_Y_16',
               '    shiftr CMX_T 16',
               '    add CMX_T CMX_H',
               '    ifg CMX_T 240',
               '    {',
               '        set CMX_Y_16 240',
               '        sub CMX_Y_16 CMX_H',
               '        ifl CMX_Y_16 1',
               '            set CMX_Y_16 1',
               '        shiftl CMX_Y_16 16',
               '    }',
               'ends',
               '',
               'defstate scaleXYTo16',
               '    ife CMX_ISTEXT_READY 0',
               '        state cmxInitIsText',
               '    set CMX_X_16 CMX_X',
               '    mul CMX_X_16 3',
               '    div CMX_X_16 4',
               '    add CMX_X_16 40',
               '    set CMX_Y_16 CMX_Y',
               '    mul CMX_Y_16 3',
               '    div CMX_Y_16 4',
               '    add CMX_Y_16 30',
               '    ife CMX_X_16 0',
               '        set CMX_X_16 1',
               '    shiftl CMX_X_16 16',
               '',
               '    ife CMX_Y_16 0',
               '        set CMX_Y_16 1',
               '    shiftl CMX_Y_16 16'])
fill = []
for i in range(0, len(captions), 8):
    fill.append('    ' + '  '.join('setarray CMX_ISTEXT[%d] 1' % t for t in captions[i:i + 8]))
new = new.replace('%s', nl.join(fill))   # not % formatting: the comments hold "CMX_ZOOM%"
# --debug: the clamp's numbers to the log at every caption draw (addlogvar), for a test run
dbg = nl.join(['    qsprintf 9000 9001 CMX_PANEL CMX_X_16 CMX_Y_16 CMX_ZOOM CMX_W CMX_H ydim CMX_SWIPED_XY CMX_SCALED_XY',
               '    echo 9000', '    userquote 9000']) if '--debug' in sys.argv else '    // (--debug logs the numbers here: qsprintf + echo)'
if '--debug' in sys.argv:
    new = ('definequote 9000 CMXDBG' + nl + 'definequote 9001 CMXDBG panel %d x16 %d y16 %d zoom %d w %d h %d ydim %d swiped %d scaled %d' + nl) + new
new = new.replace('%DEBUG%', dbg)
assert s.count(old) == 1, 'scaleXYTo16 not found as expected'
s = s.replace(old, new)

old2 = '    scalevar CMX_ZOOM CMX_ZOOM_DEFAULT CMX_ZOOM 100 // calculate size' + nl
new2 = old2 + nl.join(['    ife CMX_ISTEXT[CMX_PANEL] 1 // MiSTer: a caption at twice the 3/4 of the page (v4)',
                       '        scalevar CMX_ZOOM CMX_ZOOM 2 1',
                       '    // v7: the engine keeps the caption on the screen (MISTER_HYBRID_2DCLAMP in eduke32_env.sh)', ''])
assert s.count(old2) == 1, 'panelDraw zoom line not found'
s = s.replace(old2, new2)

head = ('// MiSTer: a copy of the GRP\'s data/awol_cutscenes.con with the pages letterboxed on the' + nl +
        '// 4:3 screen and the captions kept full size (build-tools/patch_cutscene_letterbox.py,' + nl +
        '// 2026-11-18 v7). A loose data/ file overrides the GRP entry; everything else is unchanged.' + nl)
out = os.path.join(setdir, 'data'); os.makedirs(out, exist_ok=True)
open(os.path.join(out, 'awol_cutscenes.con'), 'w', encoding='latin1', newline='').write(head + s)
print('wrote', os.path.join(out, 'awol_cutscenes.con'))

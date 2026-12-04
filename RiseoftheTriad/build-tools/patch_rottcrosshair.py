"""Rise of the Triad on the MiSTer, rottexpr and Taradino (WindyCityJess, written with AI assistance, 2026-12-04;
Jess: "Give all games a projected crosshair"): the aim cross is on by default and drawn at every screen width.
ROTT's shots go along the view's center column and the aim cross already sits on the horizon of the tilt
(DrawCenterAim, modexlib.c), which is where a shot lands on the screen: a projected crosshair here is the cross
itself, which the port only drew at widths above 320 (the SS1 plays at 320x200 as well). CrossHair in the
config still turns it off. Idempotent. usage: patch_rottcrosshair.py <tree> <src dir: src|rott>"""
import os, re, sys
root, sub = sys.argv[1], sys.argv[2]

def edit(rel, old, new):
    p = os.path.join(root, rel)
    s = open(p, encoding='latin1', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    old, new = old.replace('\n', nl), new.replace('\n', nl)
    if new in s:
        print(rel, 'already'); return
    assert s.count(old) == 1, (rel, old[:60], s.count(old))
    open(p, 'w', encoding='latin1', newline='').write(s.replace(old, new)); print(rel, 'patched')

edit(os.path.join(sub, 'modexlib.c'),
     '    if (iG_aimCross && !GamePaused && playstate != ex_died) {\n        if (( ingame == true )&&(iGLOBAL_SCREENWIDTH>320)) {\n',
     '    if (iG_aimCross && !GamePaused && playstate != ex_died) {\n        if ( ingame == true ) {   /* MiSTer: at 320 wide as well (the projected crosshair, WindyCityJess, 2026-12-04) */\n')
# the default: on. The definition is "boolean iG_aimCross = 0;" in one of the sources (winrott.c in rottexpr)
done = False
for dp, dn, fn in os.walk(os.path.join(root, sub)):
    for f in fn:
        if not f.endswith('.c'): continue
        p = os.path.join(dp, f)
        s = open(p, encoding='latin1', newline='').read()
        m = re.search(r'^boolean\s+iG_aimCross\s*=\s*0\s*;', s, re.M)
        if m:
            s = s[:m.start()] + 'boolean iG_aimCross = 1;   /* MiSTer: the aim cross on by default (2026-12-04) */' + s[m.end():]
            open(p, 'w', encoding='latin1', newline='').write(s); print(os.path.relpath(p, root), 'patched'); done = True
        elif re.search(r'^boolean\s+iG_aimCross\s*=\s*1;', s, re.M):
            print(os.path.relpath(p, root), 'already'); done = True
assert done, 'iG_aimCross definition not found'

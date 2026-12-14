"""EDuke32 and NBlood on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-14): R3 centers the view, the
collection's house layout (QOL.txt "View centering: a one-button snap back to level horizon"). Aiming down the barrel
(patch_ads.py) moves from R3 to L3 + R3 clicked together (Jess, 2026-12-14).

L3 alone (the run toggle; A.W.O.L.'s bandage) and R3 alone reach the game when the stick is let go, as a short press,
unless the other stick was clicked meanwhile: then the pair toggles misterAds and neither reaches the game. So a click
of both never also toggles the run. Start + L3 / Start + R3 stay the quick save / load (patch_quicksave_pad.py).

R3's function per game: Duke Nukem 3D and its sets (Ion Fury, NAM, WWII GI, the add-ons): Center_View (Quick Kick
keeps L2). Redneck Rampage: Center_View (its Quick Kick keeps L2). Blood: Aim_Center (Turn Around had R3 before
2026-12-04 and has no pad button since). PowerSlave: Look_Straight (also on L2 since 2026-12-04).

Run after patch_ads.py. Idempotent. usage: patch_r3center.py <eduke32 or nblood tree>"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs, must=True):
    p = os.path.join(root, rel)
    if not os.path.exists(p):
        if must:
            raise SystemExit('missing ' + p)
        return
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
    nl = '\r\n' if '\r\n' in s else '\n'
    for old, new in pairs:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        if new in s:
            continue
        if not must and old not in s:   # a game this tree builds differently (NBlood's tree has no Duke binding)
            continue
        assert s.count(old) == 1, (rel, old[:70], s.count(old))
        s = s.replace(old, new); n += 1
    if n:
        open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched' if n else 'already')

edit('source/build/src/sdlayer.cpp', [
    ('''            if (l3) bits |= 1 << MISTER_CB_L3;
            // R3 alone aims down the barrel (misterAds, a toggle); it no longer reaches the game as a button
            // (WindyCityJess, 2026-12-04)
            if (r3 && !r3Was && !getenv("MISTER_NO_ADS")) misterAds ^= 1;
''', '''            // L3 + R3 clicked together aim down the barrel (misterAds, a toggle). L3 alone (the run toggle) and
            // R3 alone (the game's center view) reach the game when let go, as a short press, unless the other
            // stick was clicked meanwhile (patch_r3center.py; Jess, 2026-12-14: R3 centers the view)
            {
                static int both, tapL, tapR;
                if (l3 && r3 && !both) { both = 1; if (!getenv("MISTER_NO_ADS")) misterAds ^= 1; }
                if (!l3 && l3Was && !both) tapL = 2;
                if (!r3 && r3Was && !both) tapR = 2;
                if (!l3 && !r3) both = 0;
                if (tapL) { bits |= 1 << MISTER_CB_L3; tapL--; }
                if (tapR) { bits |= 1 << MISTER_CB_R3; tapR--; }
            }
'''),
])
edit('source/duke3d/src/config.cpp', [
    ('        { (GameControllerButton)MISTER_CB_R3, gamefunc_Quick_Kick },\n',
     '        { (GameControllerButton)MISTER_CB_R3, gamefunc_Center_View },   // R3 centers the view (2026-12-14)\n'),
], must=False)
edit('source/rr/src/config.cpp', [
    ('        { (GameControllerButton)MISTER_CB_R3, gamefunc_Quick_Kick },\n',
     '        { (GameControllerButton)MISTER_CB_R3, gamefunc_Center_View },   // R3 centers the view (2026-12-14)\n'),
], must=False)
edit('source/blood/src/config.cpp', [
    ('        { MISTER_CB_R3, "Turn_Around" },\n',
     '        { MISTER_CB_R3, "Aim_Center" },   // R3 centers the view (2026-12-14)\n'),
], must=False)

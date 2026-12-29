"""patch_nblood_crosshair_zeroaim.py NBLOOD_TREE: no crash when a level restarts after the player died.

The projected crosshair (patch_crosshair_projected.py) asks HitScan where the player's aim vector lands. In the
first frame of a restarted level the vector is still zero (no game tic has made it yet), and HitScan asserts that
it is not: "Assertion failed: dx != 0 || dy != 0 in file source/blood/src/gameutil.cpp at line 392", seen on the
SS1 on 2026-12-29 after "You killed yourself!". The crosshair stays at the screen's middle until the vector is
there. For a tree that has the crosshair patch already (the patch script itself has the check now). Idempotent.
WindyCityJess, 2026-12-29."""
import sys

path = sys.argv[1] + "/source/blood/src/view.cpp"
text = open(path, encoding="utf-8", errors="surrogateescape").read()
old = "                if (gView->pSprite && gView->pSprite->sectnum >= 0)\n"
new = ("                // not before a level's first tic has made the aim vector (zero aim: HitScan asserts)\n"
       "                if (gView->pSprite && gView->pSprite->sectnum >= 0 && (gView->aim.dx != 0 || gView->aim.dy != 0))\n")
if "gView->aim.dx != 0 || gView->aim.dy != 0" in text:
    print("view.cpp: already patched")
elif old not in text:
    sys.exit("view.cpp: the projected crosshair's line was not found")
else:
    open(path, "w", encoding="utf-8", errors="surrogateescape", newline="\n").write(text.replace(old, new, 1))
    print("view.cpp: patched")

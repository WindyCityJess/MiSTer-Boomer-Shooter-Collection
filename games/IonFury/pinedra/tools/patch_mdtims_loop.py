"""EDuke32 on the Pinedra GPU core: videoNextPage()'s walk over every sprite slot only when a model is loaded.

Each frame videoNextPage() goes through all MAXSPRITES + MAXUNIQHUDID entries of spriteext[] (16,640 of them) to
move the model animation clocks on while the game is paused or a sprite's model animation is off. Profiled on
the MiSTer (NAM, level 1, 2026-12-14): 6.5 % of the game thread, about 1.3 ms of a 20 ms frame, in a game without a
single MD2 / MD3 model. The clocks are read by the model renderer alone, so the walk is skipped while no model
is defined (nextmodelid == 0).
Idempotent. WindyCityJess, 2026-12-14; written with the assistance of AI.

usage: patch_mdtims_loop.py <eduke32 tree>"""
import os, sys

p = os.path.join(sys.argv[1], "source/build/src/engine.cpp")
s = open(p, encoding="utf-8", newline="").read()
nl = "\r\n" if "\r\n" in s else "\n"
old = """    for (native_t i = 0; i < MAXSPRITES + MAXUNIQHUDID; ++i)
        if ((mdpause && spriteext[i].mdanimtims) || (spriteext[i].flags & SPREXT_NOMDANIM))
            spriteext[i].mdanimtims += mdtims - omdtims;
""".replace("\n", nl)
new = """    // only with a model defined: the clocks are the model renderer's (patch_mdtims_loop.py; the walk over all
    // 16,640 slots was 6.5 % of the game thread on the MiSTer)
    if (nextmodelid > 0)
    for (native_t i = 0; i < MAXSPRITES + MAXUNIQHUDID; ++i)
        if ((mdpause && spriteext[i].mdanimtims) || (spriteext[i].flags & SPREXT_NOMDANIM))
            spriteext[i].mdanimtims += mdtims - omdtims;
""".replace("\n", nl)
if "patch_mdtims_loop.py" in s:
    print("engine.cpp already (model clock walk)")
else:
    assert s.count(old) == 1, s.count(old)
    open(p, "w", encoding="utf-8", newline="").write(s.replace(old, new))
    print("patched engine.cpp (model clock walk)")

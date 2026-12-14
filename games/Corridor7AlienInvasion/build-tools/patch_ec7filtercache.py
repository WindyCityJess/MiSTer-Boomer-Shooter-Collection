"""EC7Wolf (Corridor 7 on ECWolf): the check for the Corridor 7 game without a name lookup at every call.

IWad::CheckGameFilter("Corridor7") is written with the string literal all over the engine, also per texel in the
sprite and weapon shading (r_sprites.cpp C7ShadePlayerSpriteColor / C7ShadeWorldSpriteColor, c7_shade.cpp
C7Shade::Active): each call made an FName from the literal, which is a hash, a lower-casing and a string compare in
the name table. Profiled on the MiSTer (Pinedra build, 2026-12-14): FName::NameManager::FindName + tolower +
strcasecmp + crc32 were 52 % of the game thread in level 1, and a frame took 64 to 158 ms with the weapon and a few
sprites on the screen.

IWad::IsCorridor7() looks the name up once; every IWad::CheckGameFilter("Corridor7") in the sources becomes it.
Idempotent. WindyCityJess, 2026-12-14; written with the assistance of AI.

usage: patch_ec7filtercache.py <EC7Wolf tree>"""
import pathlib, sys

root = pathlib.Path(sys.argv[1]) / "src"


def rep(name, old, new):
    p = root / name
    t = p.read_bytes().decode("latin-1")
    nl = "\r\n" if "\r\n" in t else "\n"
    old, new = old.replace("\n", nl), new.replace("\n", nl)
    if new in t:
        print(name, "already")
        return
    assert t.count(old) == 1, (name, t.count(old), old[:60])
    p.write_bytes(t.replace(old, new).encode("latin-1"))
    print(name, "patched")


rep("wl_iwad.h", "\tbool CheckGameFilter(FName filter);\n",
    "\tbool CheckGameFilter(FName filter);\n"
    "\t// CheckGameFilter(\"Corridor7\") with the name looked up once (patch_ec7filtercache.py)\n"
    "\tbool IsCorridor7();\n")
rep("wl_iwad.cpp", "bool CheckGameFilter(FName filter)\n{\n\treturn selectedGame->Game == filter;\n}\n",
    "bool CheckGameFilter(FName filter)\n{\n\treturn selectedGame->Game == filter;\n}\n"
    "\n"
    "// The check is made per texel in Corridor 7's shading, and a name lookup each time was half of the game's CPU\n"
    "// time (patch_ec7filtercache.py, 2026-12-14)\n"
    "bool IsCorridor7()\n"
    "{\n"
    "\tstatic int name = -1;\n"
    "\n"
    "\tif(name < 0)\n"
    "\t\tname = int(FName(\"Corridor7\"));\n"
    "\treturn int(selectedGame->Game) == name;\n"
    "}\n")

old = 'IWad::CheckGameFilter("Corridor7")'
n = 0
for p in sorted(root.rglob("*.cpp")) + sorted(root.rglob("*.h")):
    t = p.read_bytes().decode("latin-1")
    if old in t:
        n += t.count(old)
        p.write_bytes(t.replace(old, "IWad::IsCorridor7()").encode("latin-1"))
print("IWad::IsCorridor7() at %d places" % n if n else "the call sites: already")

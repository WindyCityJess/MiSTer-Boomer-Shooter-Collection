import os
p = os.path.expanduser("~/ionfury/EDuke32_MiSTer/eduke32/source/duke3d/src/menus.cpp")
s = open(p).read()
old = """        M_GAMESETUP.entrylist = MEL_GAMESETUP_AWOL;
        M_GAMESETUP.numEntries = ARRAY_SIZE(MEL_GAMESETUP_AWOL);
"""
new = """#ifndef EDUKE32_RETAIL_MENU
        M_GAMESETUP.entrylist = MEL_GAMESETUP_AWOL;
        M_GAMESETUP.numEntries = ARRAY_SIZE(MEL_GAMESETUP_AWOL);
#endif
"""
if new not in s:
    assert s.count(old) == 1
    s = s.replace(old, new); open(p, "w").write(s)
print("tree fixed")

"""AWOL / DukePlus (2026-11-17): their GRP is a zip whose ART entry is deflated.
The MiSTer build reads ART tiles inside a GRP on demand (tiles.cpp,
MISTER_HYBRID_ARTPRELOAD=0), which is right for a stored entry (Ion Fury) but
not for a deflated one: kzseek() inflates from the start of the entry at every
seek, and the engine re-opens the entry whenever another file of the zip was
read in between (vfs.cpp, kzcurhand). The first shot of a weapon then stalls
for the tiles it brings in, and a tile read that is interrupted shows black.
A deflated ART entry is now preloaded (LZ4 in memory, as upstream does).
usage: patch_artdeflate.py <eduke32 tree>   (idempotent)"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel); s = open(p, encoding='utf-8', newline='').read(); crlf = '\r\n' in s
    for old, new in pairs:
        if crlf: old, new = old.replace('\n', '\r\n'), new.replace('\n', '\r\n')
        if new in s: continue
        assert s.count(old) == 1, f'{rel}: {old[:70]!r} x{s.count(old)}'
        s = s.replace(old, new)
    open(p, 'w', encoding='utf-8', newline='').write(s); print('patched', rel)

edit('source/build/include/vfs.h', [
    ('''int32_t cache1d_file_fromzip(buildvfs_kfd fil);
''', '''int32_t cache1d_file_fromzip(buildvfs_kfd fil);
#ifdef MISTER_HYBRID
// the handle is a deflated zip entry: seeking it inflates from its start
int32_t cache1d_file_deflated(buildvfs_kfd fil);
#endif
'''),
])

edit('source/build/src/vfs.cpp', [
    ('''int32_t cache1d_file_fromzip(buildvfs_kfd fil)
{
    return (filegrp[fil] == GRP_ZIP);
}
''', '''int32_t cache1d_file_fromzip(buildvfs_kfd fil)
{
    return (filegrp[fil] == GRP_ZIP);
}

#ifdef MISTER_HYBRID
int32_t cache1d_file_deflated(buildvfs_kfd fil)
{
    if (filegrp[fil] != GRP_ZIP)
        return 0;
    // make the handle the one kplib has open, then ask kplib
    klseek(fil, 0, BSEEK_CUR);
    return kzfs.comptyp != 0;
}
#endif
'''),
])

edit('source/build/src/tiles.cpp', [
    ('''    return preload;
}
#endif
''', '''    return preload;
}

// A deflated ART entry cannot be seeked cheaply (kzseek() inflates from the
// start of the entry, and every read of another file in the zip loses the
// place): it is preloaded whatever MISTER_HYBRID_ARTPRELOAD says. AWOL's and
// DukePlus' GRPs are zips with a deflated ART.
static int misterArtDeflated(buildvfs_kfd fil, char const *fn)
{
    if (!cache1d_file_deflated(fil))
        return 0;
    LOG_F(INFO, "mister: %s is a deflated zip entry: preloaded into memory", fn);
    return 1;
}
#endif
'''),
    ('''            && (permap || misterArtPreload())
''', '''            && (permap || misterArtPreload() || misterArtDeflated(fil, fn))
'''),
])
print('deflated ART preload OK')

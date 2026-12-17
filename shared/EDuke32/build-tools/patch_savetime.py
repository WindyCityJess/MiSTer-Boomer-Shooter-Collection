"""EDuke32 on the MiSTer: the Load Game screen shows when each save was made (QOL.txt "Multiple save slots with metadata",
2026-12-16): the save file's time ("Saved: 12-16 13:05", the SS1's local clock) on the details box's last line, after
the health. The slots already had a picture of the view, the episode, level, difficulty and health; only the time
was missing. The save screen of a new save shows none (it is being made now). Every game of the EDuke32 core.
WindyCityJess, written with AI assistance, 2026-12-16. Idempotent. usage: patch_savetime.py <eduke32 tree>"""
import os, sys
TAG = 'patch_savetime.py'
p = os.path.join(sys.argv[1], 'source', 'duke3d', 'src', 'menus.cpp')
s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
if TAG in s:
    print('menus.cpp already'); sys.exit(0)

def rep(old, new):
    global s
    old, new = old.replace('\n', nl), new.replace('\n', nl)
    assert s.count(old) == 1, (old[:60], s.count(old))
    s = s.replace(old, new)

rep('static void msaveloadtext(const vec2_t& origin, int level, int volume, int skill, const char *boardfn, int16_t health)\n{\n',
    '#include <sys/stat.h>\n#include <time.h>\n'
    '// MiSTer: the save file\'s time for the details box (' + TAG + '); path "" or null: none\n'
    'static void msaveloadtext(const vec2_t& origin, int level, int volume, int skill, const char *boardfn, int16_t health, const char *path = nullptr)\n{\n')
rep('        Bsprintf(tempbuf, "%dhp", health);\n'
    '        mminitext(origin.x + (xoffset2 << 16), origin.y + (yoffset << 16), tempbuf, MF_Minifont.pal_selected_right);\n'
    '    }\n',
    '        Bsprintf(tempbuf, "%dhp", health);\n'
    '        mminitext(origin.x + (xoffset2 << 16), origin.y + (yoffset << 16), tempbuf, MF_Minifont.pal_selected_right);\n'
    '    }\n'
    '    struct stat st;\n'
    '    char savefull[BMAX_PATH];   // (SS1 2026-12-16: the bare save name never stat-ed)\n'
    '    if (path && path[0] && !G_ModDirSnprintf(savefull, sizeof(savefull), "%s", path) && stat(savefull, &st) == 0)   // when the save was made, under g_modDir as the game opens it (' + TAG + ')\n'
    '    {\n'
    '        struct tm *t = localtime(&st.st_mtime);\n'
    '        if (t)\n'
    '        {\n'
    '            strftime(tempbuf, sizeof(tempbuf), "Saved: %m-%d %H:%M", t);\n'
    '            mminitext(origin.x + ((xoffset2 + 44) << 16), origin.y + (yoffset << 16), tempbuf, MF_Minifont.pal_deselected_right);\n'
    '        }\n'
    '    }\n')
rep('            msaveloadtext(origin, savehead.levnum, savehead.volnum, savehead.skill, savehead.boardfn, savehead.health);\n',
    '            msaveloadtext(origin, savehead.levnum, savehead.volnum, savehead.skill, savehead.boardfn, savehead.health, msv.brief.path);\n')
open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
print('menus.cpp patched')

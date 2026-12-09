"""Shadow Warrior on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-04; Jess: "Update Shadow Warrior
menu item Help with information from RTCM"): the main menu's "Cool Stuff" screens (and F1, the same screens) page on
through help/rtcm_NN.pg of the game's folder after the game's own, before JonoF's port credits: the RTCM Knowledge
Base's Shadow Warrior page (rtcmsite.neocities.org) in our own words with its screenshots and sprites, credited on
every page (MiSTer_Tools/tools/rtcm_help/make_help_pages.py sw). Each file is "MHPG", u16 width, u16 height and the
picture's palette indices column by column, loaded into spare tiles (below the 11 of anim.c's ANIM_TILE) the first
time the screens open; the game's own keys page through them (they wrap round). When the data folder is on a USB
drive the pages are read from the SD card's games/dnk/jfSW/help. Under MISTER_HYBRID. Idempotent.
usage: patch_swhelp.py <jfsw tree>"""
import os
import sys

root = sys.argv[1]


def edit(rel, pairs):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
    nl = '\r\n' if '\r\n' in s else '\n'
    for old, new in pairs:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        marker = next((l for l in new.splitlines() if l.strip() and l not in old and not l.strip().startswith('#')
                       and l.strip().strip('{}();') != ''), None)
        if new in s or (marker and marker in s):
            continue
        assert s.count(old) == 1, (rel, old[:60], s.count(old))
        s = s.replace(old, new); n += 1
    if n:
        open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched' if n else 'already')


edit('src/menus.c', [
    ('BOOL\nMNU_OrderCustom(UserCall call, MenuItem * item)\n',
     '#ifdef MISTER_HYBRID\n'
     '// MiSTer: help pages from the RTCM Knowledge Base (rtcmsite.neocities.org) among the "Cool Stuff" screens\n'
     '// (WindyCityJess, written with AI assistance, 2026-12-04; MiSTer_Tools/tools/rtcm_help, patch_swhelp.py):\n'
     '// help/rtcm_NN.pg of the game\'s folder, each "MHPG", u16 width, u16 height, then the palette indices column\n'
     '// by column, loaded into spare tiles the first time the screens open.\n'
     '#include <stdio.h>\n'
     '#include <string.h>\n'
     '#include <unistd.h>\n'
     '#define MISTER_HELPTILE (MAXTILES - 11 - 64)   // below anim.c\'s ANIM_TILE\n'
     'static int misterHelpCount = -1;\n'
     '\n'
     'static FILE *MiSTer_HelpOpen(int i)\n'
     '{\n'
     '    char path[256], cwd[256];\n'
     '    const char *set;\n'
     '    FILE *f;\n'
     '\n'
     '    snprintf(path, sizeof(path), "help/rtcm_%02d.pg", i);\n'
     '    f = fopen(path, "rb");\n'
     '    // the data folder on a USB drive: the pages stay with the program on the SD card\n'
     '    set = (!f && getcwd(cwd, sizeof(cwd))) ? strrchr(cwd, \'/\') : NULL;\n'
     '    if (set && !strcmp(set, "/jfSW")) {\n'
     '        snprintf(path, sizeof(path), "/media/fat/games/dnk/jfSW/help/rtcm_%02d.pg", i);\n'
     '        f = fopen(path, "rb");\n'
     '    }\n'
     '    return f;\n'
     '}\n'
     '\n'
     'static int MiSTer_HelpPages(void)\n'
     '{\n'
     '    int i;\n'
     '\n'
     '    if (misterHelpCount >= 0) return misterHelpCount;\n'
     '    misterHelpCount = 0;\n'
     '    for (i = 0; i < 64; i++) {\n'
     '        unsigned char h[8] = { 0 };\n'
     '        FILE *f = MiSTer_HelpOpen(i);\n'
     '        int ok, w, ht;\n'
     '        intptr_t p = 0;\n'
     '\n'
     '        if (!f) break;\n'
     '        ok = fread(h, 1, 8, f) == 8 && !memcmp(h, "MHPG", 4);\n'
     '        w = h[4] | (h[5] << 8); ht = h[6] | (h[7] << 8);\n'
     '        ok = ok && w > 0 && w <= 640 && ht > 0 && ht <= 480;\n'
     '        if (ok) p = allocatepermanenttile(MISTER_HELPTILE + i, w, ht);\n'
     '        ok = p && fread((void *)p, 1, w * ht, f) == (size_t)(w * ht);\n'
     '        fclose(f);\n'
     '        if (!ok) break;\n'
     '        misterHelpCount = i + 1;\n'
     '    }\n'
     '    return misterHelpCount;\n'
     '}\n'
     '\n'
     '// screen i of the cycle: the game\'s own, then ours, then the last of the game\'s (the port credits)\n'
     'static short MiSTer_OrderTile(short *scr, int base, int i)\n'
     '{\n'
     '    int const n = MiSTer_HelpPages();\n'
     '    if (i >= base - 1 && i < base - 1 + n) return MISTER_HELPTILE + (i - (base - 1));\n'
     '    return scr[i >= base - 1 + n ? i - n : i];\n'
     '}\n'
     '#endif\n'
     '\n'
     'BOOL\nMNU_OrderCustom(UserCall call, MenuItem * item)\n'),
    ('    } else {\n'
     '        OrderScreen = RegOrderScreen;\n'
     '        OrderScreenSiz = SIZ(RegOrderScreen);\n'
     '    }\n',
     '    } else {\n'
     '        OrderScreen = RegOrderScreen;\n'
     '        OrderScreenSiz = SIZ(RegOrderScreen);\n'
     '    }\n'
     '#ifdef MISTER_HYBRID\n'
     '    int const misterBaseSiz = OrderScreenSiz;   // the RTCM pages go before the last screen (patch_swhelp.py)\n'
     '    OrderScreenSiz += MiSTer_HelpPages();\n'
     '#endif\n'),
    ('    rotatesprite(0,0,RS_SCALE,0,OrderScreen[on_screen],0,0,\n',
     '#ifdef MISTER_HYBRID\n'
     '    rotatesprite(0,0,RS_SCALE,0,MiSTer_OrderTile(OrderScreen, misterBaseSiz, on_screen),0,0,\n'
     '#else\n'
     '    rotatesprite(0,0,RS_SCALE,0,OrderScreen[on_screen],0,0,\n'
     '#endif\n'),
])

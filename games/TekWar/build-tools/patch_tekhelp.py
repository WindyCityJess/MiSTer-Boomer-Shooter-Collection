"""TekWar on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-04; Jess: "Update TekWar menu item help
with information from https://rtcmsite.neocities.org/knowledge-base/build-games/tekwar, give attribution credit",
"Include image files from the supplied URLs in the help", "In-game Help pages"): the game's Help screen (F1) is now
also on the pad: Options > HELP (the Esc / Start menu). After the game's own page come the pages of help/rtcm_NN.pg
in the game's folder: the RTCM Knowledge Base's facts in our own words with its screenshots and sprites, credited on
every page (made by MiSTer_Tools/tools/rtcm_help/make_help_pages.py tekwar). Each file is "MHPG", u16 width,
u16 height and the picture's palette indices column by column, loaded into spare tiles (below the Smacker tiles)
the first time Help is opened. Right / Down / Enter go to the next page, Left / Up back, both wrapping round
through the game's own page; Esc (Start) closes Help, back to the Options menu when it came from there. When the
data folder is on a USB drive the pages are read from the SD card's games/dnk/jfSW_TEKWAR/help. Under MISTER_HYBRID.
Idempotent. usage: patch_tekhelp.py <jftekwar tree>"""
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


edit('src/tekmsc.c', [
    # Options > HELP
    ('     {-1,6,1,0,2,&headbobstr[0],NULL,0,1},\n'
     '     {-1,3,1,0,2,NULL,NULL,0,1},\n',
     '#ifdef MISTER_HYBRID\n'
     '     {-1,6,1,0,2,&headbobstr[0],&menu[3][4],0,1},\n'
     '     {-1,7,1,0,2,"HELP",NULL,0,1},    // MiSTer: the Help screen on the pad (patch_tekhelp.py)\n'
     '#else\n'
     '     {-1,6,1,0,2,&headbobstr[0],NULL,0,1},\n'
     '     {-1,3,1,0,2,NULL,NULL,0,1},\n'
     '#endif\n'),
    # the pages: loading and drawing
    ('void\n'
     'showhelpscreen(void)\n'
     '{\n',
     '#ifdef MISTER_HYBRID\n'
     '// MiSTer: help pages from the RTCM Knowledge Base (rtcmsite.neocities.org) after the game\'s own Help screen\n'
     '// (WindyCityJess, written with AI assistance, 2026-12-04; MiSTer_Tools/tools/rtcm_help, patch_tekhelp.py):\n'
     '// help/rtcm_NN.pg of the game\'s folder, each "MHPG", u16 width, u16 height, then the palette indices column\n'
     '// by column, loaded into spare tiles the first time Help is opened. tekhelppage -1 is the game\'s own page.\n'
     '#include <stdio.h>\n'
     '#include <unistd.h>\n'
     '#define TEKHELPTILE (MAXTILES - 3 - 64)    // below the Smacker tiles (teksmk.c)\n'
     'static int tekhelpcount = -1, tekhelppage = -1;\n'
     '\n'
     'static FILE *\n'
     'tekhelpopen(int i)\n'
     '{\n'
     '     char path[256], cwd[256];\n'
     '     FILE *f;\n'
     '     size_t l;\n'
     '\n'
     '     snprintf(path, sizeof(path), "help/rtcm_%02d.pg", i);\n'
     '     f = fopen(path, "rb");\n'
     '     // the data folder on a USB drive: the pages stay with the program on the SD card\n'
     '     if (!f && getcwd(cwd, sizeof(cwd)) && (l = strlen(cwd)) >= 12 && !strcmp(cwd + l - 12, "/jfSW_TEKWAR")) {\n'
     '          snprintf(path, sizeof(path), "/media/fat/games/dnk/jfSW_TEKWAR/help/rtcm_%02d.pg", i);\n'
     '          f = fopen(path, "rb");\n'
     '     }\n'
     '     return f;\n'
     '}\n'
     '\n'
     'static int\n'
     'tekhelppages(void)\n'
     '{\n'
     '     int i;\n'
     '\n'
     '     if (tekhelpcount >= 0) {\n'
     '          return tekhelpcount;\n'
     '     }\n'
     '     tekhelpcount = 0;\n'
     '     for (i = 0; i < 64; i++) {\n'
     '          unsigned char h[8] = { 0 };\n'
     '          FILE *f = tekhelpopen(i);\n'
     '          int ok, w, ht;\n'
     '          intptr_t p = 0;\n'
     '\n'
     '          if (!f) {\n'
     '               break;\n'
     '          }\n'
     '          ok = fread(h, 1, 8, f) == 8 && !memcmp(h, "MHPG", 4);\n'
     '          w = h[4] | (h[5] << 8); ht = h[6] | (h[7] << 8);\n'
     '          ok = ok && w > 0 && w <= 640 && ht > 0 && ht <= 480;\n'
     '          if (ok) {\n'
     '               p = allocatepermanenttile(TEKHELPTILE + i, w, ht);\n'
     '          }\n'
     '          ok = p && fread((void *)p, 1, w * ht, f) == (size_t)(w * ht);\n'
     '          fclose(f);\n'
     '          if (!ok) {\n'
     '               break;\n'
     '          }\n'
     '          tekhelpcount = i + 1;\n'
     '     }\n'
     '     return tekhelpcount;\n'
     '}\n'
     '\n'
     '// the page keys while Help is up: 1 when one was taken\n'
     'static int\n'
     'tekhelpkeys(void)\n'
     '{\n'
     '     int n = tekhelppages(), dir = 0;\n'
     '\n'
     '     if (n <= 0) {\n'
     '          return 0;\n'
     '     }\n'
     '     if (keystatus[0xcd] || keystatus[0x4d] || keystatus[0xd0] || keystatus[0x50] || keystatus[0x1c] || keystatus[0x9c]) {\n'
     '          keystatus[0xcd] = keystatus[0x4d] = keystatus[0xd0] = keystatus[0x50] = keystatus[0x1c] = keystatus[0x9c] = 0;\n'
     '          dir = 1;\n'
     '     }\n'
     '     else if (keystatus[0xcb] || keystatus[0x4b] || keystatus[0xc8] || keystatus[0x48]) {\n'
     '          keystatus[0xcb] = keystatus[0x4b] = keystatus[0xc8] = keystatus[0x48] = 0;\n'
     '          dir = -1;\n'
     '     }\n'
     '     if (!dir) {\n'
     '          return 0;\n'
     '     }\n'
     '     tekhelppage += dir;\n'
     '     if (tekhelppage >= n) {\n'
     '          tekhelppage = -1;\n'
     '     }\n'
     '     else if (tekhelppage < -1) {\n'
     '          tekhelppage = n - 1;\n'
     '     }\n'
     '     playsound( S_BOOP ,0,0,0,ST_IMMEDIATE);\n'
     '     return 1;\n'
     '}\n'
     '#endif\n'
     '\n'
     'void\n'
     'showhelpscreen(void)\n'
     '{\n'
     '#ifdef MISTER_HYBRID\n'
     '    if (tekhelppage >= 0 && tekhelppage < tekhelppages()) {   // an RTCM page (patch_tekhelp.py)\n'
     '        clearview(0);\n'
     '        rotatesprite(160<<16,100<<16, 65536, 0, TEKHELPTILE + tekhelppage, 0, 0, 2+8+64, 0, 0, xdim-1, ydim-1);\n'
     '        return;\n'
     '    }\n'
     '#endif\n'),
    # Options > HELP opens it
    ('               case 3:\n'
     '                    if (selopt == 3) {\n',
     '               case 3:\n'
     '#ifdef MISTER_HYBRID\n'
     '                    if (selopt == 4) {                 // HELP (patch_tekhelp.py)\n'
     '                         tekhelppage = -1;\n'
     '                         activemenu = HELPSCREEN;\n'
     '                         menudirect = 0;\n'
     '                         break;\n'
     '                    }\n'
     '#endif\n'
     '                    if (selopt == 3) {\n'),
    # the keys while it is up
    ('     if (activemenu == HELPSCREEN) {\n'
     '          if (keystatus[1]) {\n'
     '               keystatus[1]=0;\n'
     '               playsound( S_BEEP ,0,0,0,ST_IMMEDIATE);\n'
     '               if (menudirect) {\n'
     '                    activemenu=255;\n'
     '                    menudirect=0;\n'
     '               }\n'
     '          }\n'
     '          return;\n'
     '     }\n',
     '     if (activemenu == HELPSCREEN) {\n'
     '#ifdef MISTER_HYBRID\n'
     '          if (tekhelpkeys()) {                    // the RTCM pages (patch_tekhelp.py)\n'
     '               return;\n'
     '          }\n'
     '#endif\n'
     '          if (keystatus[1]) {\n'
     '               keystatus[1]=0;\n'
     '               playsound( S_BEEP ,0,0,0,ST_IMMEDIATE);\n'
     '               if (menudirect) {\n'
     '                    activemenu=255;\n'
     '                    menudirect=0;\n'
     '               }\n'
     '#ifdef MISTER_HYBRID\n'
     '               else {                             // opened from Options > HELP: back there\n'
     '                    activemenu=3;\n'
     '                    selopt=4;\n'
     '               }\n'
     '               tekhelppage = -1;\n'
     '#endif\n'
     '          }\n'
     '          return;\n'
     '     }\n'),
])

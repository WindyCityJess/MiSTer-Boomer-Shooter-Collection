"""Witchaven and Witchaven II on the MiSTer (WindyCityJess, written with AI assistance, 2026-12-04; Jess: "Update
Witchaven menu item help with information from https://rtcmsite.neocities.org/knowledge-base/build-games/witchaven,
and Witchaven2 from .../witchaven2, give attribution credit"): the main menu's Help shows the game's ten screens as
before, then the pages of help/rtcm_NN.pg in the game's folder: the RTCM Knowledge Base's facts in our own words
with its screenshots and sprites, credited on every page (MiSTer_Tools/tools/rtcm_help/make_help_pages.py
witchaven | witchaven2). Each file is "MHPG", u16 width, u16 height and the picture's palette indices column by
column, loaded into spare tiles (below the Smacker tiles) the first time Help pages past its tenth screen. The
game's own keys page through them (down / right next, up / left back; Esc or Enter close). When the data folder
is on a USB drive the pages are read from the SD card's set folder. Under MISTER_HYBRID. Idempotent.
usage: patch_whhelp.py <jfwhaven or jfwhaven2 tree> <wh | wh2>"""
import os
import sys

root, game = sys.argv[1], sys.argv[2]
SET = {'wh': 'jfSW_WHAVEN', 'wh2': 'jfSW_WHAVEN2'}[game]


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


HELPERS = r'''#define  MAXHELPSCREENS   10
#ifdef MISTER_HYBRID
// MiSTer: help pages from the RTCM Knowledge Base (rtcmsite.neocities.org) after the game's ten Help screens
// (WindyCityJess, written with AI assistance, 2026-12-04; MiSTer_Tools/tools/rtcm_help, patch_whhelp.py):
// help/rtcm_NN.pg of the game's folder, each "MHPG", u16 width, u16 height, then the palette indices column by
// column, loaded into spare tiles the first time they are wanted.
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#define WHHELPTILE (MAXTILES - 3 - 64)    // below the Smacker tiles (whsmk.c)
static int whhelpcount = -1;

static FILE *whhelpopen(int i)
{
     char path[256], cwd[256];
     FILE *f;
     size_t l;
     const char *set = "/@SET@";

     snprintf(path, sizeof(path), "help/rtcm_%02d.pg", i);
     f = fopen(path, "rb");
     // the data folder on a USB drive: the pages stay with the program on the SD card
     if (!f && getcwd(cwd, sizeof(cwd)) && (l = strlen(cwd)) >= strlen(set) && !strcmp(cwd + l - strlen(set), set)) {
          snprintf(path, sizeof(path), "/media/fat/games/dnk%s/help/rtcm_%02d.pg", set, i);
          f = fopen(path, "rb");
     }
     return f;
}

static int whhelppages(void)
{
     int i;

     if (whhelpcount >= 0) {
          return whhelpcount;
     }
     whhelpcount = 0;
     for (i = 0; i < 64; i++) {
          unsigned char h[8] = { 0 };
          FILE *f = whhelpopen(i);
          int ok, w, ht;
          intptr_t p = 0;

          if (!f) {
               break;
          }
          ok = fread(h, 1, 8, f) == 8 && !memcmp(h, "MHPG", 4);
          w = h[4] | (h[5] << 8); ht = h[6] | (h[7] << 8);
          ok = ok && w > 0 && w <= 640 && ht > 0 && ht <= 480;
          if (ok) {
               p = allocatepermanenttile(WHHELPTILE + i, w, ht);
          }
          ok = p && fread((void *)p, 1, w * ht, f) == (size_t)(w * ht);
          fclose(f);
          if (!ok) {
               break;
          }
          whhelpcount = i + 1;
     }
     return whhelpcount;
}

static void whhelpdraw(int page)
{
     clearview(0);
     if (page >= 0 && page < whhelppages()) {
          rotatesprite(160L << 16, 100L << 16, 65536L, 0, WHHELPTILE + page, 0, 0, 2 + 8 + 64, 0L, 0L,
                       xdim - 1L, ydim - 1L);
     }
}
#endif
'''.replace('@SET@', SET)

if game == 'wh':
    edit('src/whmenu.c', [
        ('#define  MAXHELPSCREENS   10\n', HELPERS),
        ('        menuwritesprite(0,0,thenames[select].helpnames,0,0,0);\n',
         '#ifdef MISTER_HYBRID\n'
         '        if (select >= MAXHELPSCREENS) whhelpdraw(select - MAXHELPSCREENS); else   // patch_whhelp.py\n'
         '#endif\n'
         '        menuwritesprite(0,0,thenames[select].helpnames,0,0,0);\n'),
        ('                    if ( select > 9 )\n'
         '                        select=9;\n',
         '#ifdef MISTER_HYBRID\n'
         '                    if ( select > 9 + whhelppages() )   // the RTCM pages after the ten (patch_whhelp.py)\n'
         '                        select=9 + whhelppages();\n'
         '#else\n'
         '                    if ( select > 9 )\n'
         '                        select=9;\n'
         '#endif\n'),
    ])
else:
    edit('src/whmenu.c', [
        ('#define  MAXHELPSCREENS   10\n', HELPERS),
        ('               if (svga == 0) {\n'
         '                    menutoscreenblank();\n'
         '                    itemtoscreen(0L, 0L, thenames[select], 0, 0);\n'
         '               }\n',
         '#ifdef MISTER_HYBRID\n'
         '               if (select >= MAXHELPSCREENS) {         // an RTCM page (patch_whhelp.py)\n'
         '                    whhelpdraw(select - MAXHELPSCREENS);\n'
         '               }\n'
         '               else\n'
         '#endif\n'
         '               if (svga == 0) {\n'
         '                    menutoscreenblank();\n'
         '                    itemtoscreen(0L, 0L, thenames[select], 0, 0);\n'
         '               }\n'),
        ('                    if (select > 9)\n'
         '                         select = 9;\n',
         '#ifdef MISTER_HYBRID\n'
         '                    if (select > 9 + whhelppages())   // the RTCM pages after the ten (patch_whhelp.py)\n'
         '                         select = 9 + whhelppages();\n'
         '#else\n'
         '                    if (select > 9)\n'
         '                         select = 9;\n'
         '#endif\n'),
    ])

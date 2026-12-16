"""Witchaven on the MiSTer: L4 = quick save, R4 = quick load (QOL.txt "Quick save / load (L4 / R4)", one of Jess's
priority items, 2026-12-16; MH_ReadPaddles as in every other port, Witchaven II's F10 / F9 among them). Witchaven
has no quick save of its own, only the menu's five named slots: L4 writes the fifth slot as "QUICK" with the menu's
own code (saveboard + savedgamename) and says "Quick saved"; R4 loads it as the menu's Load does (loadedgame,
startnewgame), or says "No quick save yet". On the press only; alone, alive, in a game. From processinput (whinp.c),
the game loop's input pass. WindyCityJess, written with AI assistance, 2026-12-16.
Idempotent. usage: patch_whquicksave.py <jfwhaven tree>"""
import os, sys
TAG = 'patch_whquicksave.py'
SLOT = '4'

def patch(rel, old, new, done):
    p = os.path.join(sys.argv[1], 'src', rel)
    s = open(p, encoding='latin1', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    if done in s:
        print(rel, 'already'); return
    old, new = old.replace('\n', nl), new.replace('\n', nl)
    if old is None or old == '':
        s = s.rstrip() + nl + nl + new
    else:
        assert s.count(old) == 1, (rel, old[:50], s.count(old))
        s = s.replace(old, new)
    open(p, 'w', encoding='latin1', newline='').write(s)
    print(rel, 'patched')

FNS = '''#ifdef MISTER_HYBRID
#include <unistd.h>
// L4 / R4: the quick save in the fifth slot, with the menu's own save and load (''' + TAG + ''')

// saveboard and savedgamename write a few bytes at a time, unbuffered: on the SD card that took longer than 20 s
// and held the game (SS1, 2026-12-16). They write in /tmp (memory), and each file goes to the game's folder in one
// buffered copy.
static int misterCopyFile(const char *from, const char *to)
{
    char buf[16384];
    size_t n;
    int ok = 1;
    FILE *in = fopen(from, "rb"), *out;
    if (!in)
        return 0;
    out = fopen(to, "wb");
    if (!out) { fclose(in); return 0; }
    while ((n = fread(buf, 1, sizeof buf, in)) > 0)
        if (fwrite(buf, 1, n, out) != n) { ok = 0; break; }
    fclose(in);
    if (fclose(out) != 0)
        ok = 0;
    unlink(from);
    return ok;
}

void misterQuickSave(struct player *plr)
{
    extern char displaybuf[];
    extern int displaytime;
    char cwd[512];
    int i;
    if (!getcwd(cwd, sizeof cwd) || chdir("/tmp") != 0)
        return;
    strcpy(savedgamenames[''' + SLOT + '''].name, "QUICK");
    sprintf(tempbuf, "svgm''' + SLOT + '''.map");
    i = saveboard(tempbuf, &plr->x, &plr->y, &plr->z, &plr->ang, &plr->sector) == 0;
    i = savedgamename(''' + SLOT + ''') && i;
    if (chdir(cwd) != 0)
        i = 0;
    i = i && misterCopyFile("/tmp/svgm''' + SLOT + '''.map", "svgm''' + SLOT + '''.map")
          && misterCopyFile("/tmp/svgn''' + SLOT + '''.dat", "svgn''' + SLOT + '''.dat");
    printf("mister: quick save %s\\n", i ? "written" : "failed");   // the launcher's log
    fflush(stdout);
    strcpy(displaybuf, i ? "Quick saved" : "Quick save failed");
    displaytime = 360;
}

void misterQuickLoad(struct player *plr)
{
    extern char displaybuf[];
    extern int displaytime;
    if (!savedgamedat(''' + SLOT + ''')) {
        strcpy(displaybuf, "No quick save yet");
        displaytime = 360;
        return;
    }
    sprintf(boardname, "svgm''' + SLOT + '''.map");
    sprintf(loadgamename, "svgn''' + SLOT + '''.dat");
    loadedgame = 1;
    gameactivated = 1;
    startnewgame(plr);
    printf("mister: quick load\\n");
    fflush(stdout);
    strcpy(displaybuf, "Quick loaded");
    displaytime = 360;
}
#endif
'''
# an earlier version of the block (saves straight to the SD card): taken out first
p = os.path.join(sys.argv[1], 'src', 'whmenu.c')
s = open(p, encoding='latin1', newline='').read()
if 'misterQuickSave(struct player *plr)' in s and 'misterCopyFile' not in s:
    i = s.index('#ifdef MISTER_HYBRID', s.rindex('#ifdef MISTER_HYBRID', 0, s.index('misterQuickSave(struct player *plr)')))
    open(p, 'w', encoding='latin1', newline='').write(s[:i].rstrip() + '\n')
    print('whmenu.c: the earlier quick save taken out')
patch('whmenu.c', '', FNS, 'misterCopyFile')

HOOK_OLD = 'void processinput(struct player *plr) {\n'
HOOK_NEW = (HOOK_OLD +
    '#ifdef MISTER_HYBRID\n'
    '\t{   // L4 = quick save, R4 = quick load, on the press; alone, alive, in a game (' + TAG + ')\n'
    '\t    extern int MH_ReadPaddles(int *left, int *right);\n'
    '\t    extern void misterQuickSave(struct player *plr), misterQuickLoad(struct player *plr);\n'
    '\t    extern int gameactivated;\n'
    '\t    static int l4was, r4was;\n'
    '\t    int l4 = 0, r4 = 0;\n'
    '\t    MH_ReadPaddles(&l4, &r4);\n'
    '\t    if (l4 && !l4was && netgame == 0 && gameactivated == 1 && plr->health > 0)\n'
    '\t        misterQuickSave(plr);\n'
    '\t    if (r4 && !r4was && netgame == 0 && gameactivated == 1)\n'
    '\t        misterQuickLoad(plr);\n'
    '\t    l4was = l4;\n'
    '\t    r4was = r4;\n'
    '\t}\n'
    '#endif\n')
patch('whinp.c', HOOK_OLD, HOOK_NEW, TAG)

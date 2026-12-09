"""EDuke32 MiSTer (2026-11-18): the 2D aspect of the game's draws.
v1: MISTER_HYBRID_2DASPECT=0 (the set's eduke32_env.sh) makes the 2D drawing
ignore the game's draw_yxaspect (then the 2D space is the plain 320x200).
v2 (same day, 12:00): AWOL lays out its HUD and cutscenes for the 240-line
space of its draw_yxaspect 54613 but its weapon hands (EVENT_DISPLAYWEAPON,
y up to 205) for 200 lines: with the game's aspect honored the hands floated
a sixth of the screen up, with it ignored the HUD fell off the bottom (Jess,
both). Now the game's aspect is honored and the draws made inside AWOL's
weapon event keep the plain aspect (mister2DForcePlain, set by player.cpp
around the event when AWOL). The env switch stays for experiments.
usage: patch_2daspect.py <eduke32 tree>  (idempotent, v1 hunk included)"""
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

edit('source/build/src/engine.cpp', [
    # v1
    ('''static void dorotspr_mister(int32_t *sxptr, int32_t *syptr, int32_t *z, int32_t dastat,
                            int32_t cx1_plus_cx2, int32_t cy1_plus_cy2,
                            int32_t *ret_yxaspect, int32_t *ret_xyaspect)
{
    int32_t const yx2d = divscale16(320, xdim), xy2d = divscale16(xdim, 320);
''', '''// MISTER_HYBRID_2DASPECT=0: the game's draw_yxaspect is ignored and the 2D
// space is the plain 320x200 (AWOL lays its HUD out for 200 lines but sets
// the aspect of a 240-line space, which the squeeze below then lifts off the
// bottom and shrinks)
static int32_t mister2DAspect(void)
{
    static int honor = -1;
    if (honor < 0)
    {
        char const *env = getenv("MISTER_HYBRID_2DASPECT");
        honor = env ? atoi(env) != 0 : 1;
        if (!honor)
            LOG_F(INFO, "mister: the game's 2D aspect is ignored, the 2D space is 320x200 (MISTER_HYBRID_2DASPECT=0)");
    }
    return honor ? rotatesprite_yxaspect : 65536;
}

static void dorotspr_mister(int32_t *sxptr, int32_t *syptr, int32_t *z, int32_t dastat,
                            int32_t cx1_plus_cx2, int32_t cy1_plus_cy2,
                            int32_t *ret_yxaspect, int32_t *ret_xyaspect)
{
    int32_t const yx2d = divscale16(320, xdim), xy2d = divscale16(xdim, 320);
    int32_t const rotatesprite_yxaspect = mister2DAspect();
'''),
    # v2: a draw the game marks as laid out for 200 lines (AWOL's weapon event)
    ('''int32_t rotatesprite_mister_yofs;
''', '''int32_t rotatesprite_mister_yofs;
// set by the game around draws laid out for 200 lines while its draw_yxaspect
// says 240 (AWOL's weapon hands, EVENT_DISPLAYWEAPON): those keep the plain aspect
int32_t mister2DForcePlain;
'''),
    ('''    int32_t const rotatesprite_yxaspect = mister2DAspect();
''', '''    int32_t const rotatesprite_yxaspect = mister2DForcePlain ? 65536 : mister2DAspect();
'''),
])

edit('source/duke3d/src/player.cpp', [
    ('''    if (VM_OnEvent(EVENT_DISPLAYWEAPON, pPlayer->i, screenpeek) == 0)
    {
#ifndef EDUKE32_STANDALONE
        int const quickKickFrame = 14 - pPlayer->quick_kick;
''', '''#ifdef MISTER_HYBRID
    // AWOL draws its weapon hands for a 200-line screen (y up to 205) but its HUD and
    // cutscenes for the 240-line space of its draw_yxaspect 54613: the draws of its weapon
    // event keep the plain aspect (engine.cpp dorotspr_mister), or the hands float a sixth up
    extern int32_t mister2DForcePlain;
    mister2DForcePlain = AWOL ? 1 : 0;
    int misterWeaponEvent;   // no initializer: a goto enddisplayweapon above jumps past this
    misterWeaponEvent = VM_OnEvent(EVENT_DISPLAYWEAPON, pPlayer->i, screenpeek);
    mister2DForcePlain = 0;
    if (misterWeaponEvent == 0)
#else
    if (VM_OnEvent(EVENT_DISPLAYWEAPON, pPlayer->i, screenpeek) == 0)
#endif
    {
#ifndef EDUKE32_STANDALONE
        int const quickKickFrame = 14 - pPlayer->quick_kick;
'''),
])
print('2D aspect v2 OK')

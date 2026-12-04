"""rottexpr on the MiSTer: the jfSW core's OSD Cheats page (2026-11-25, Jess: "wire them into the core's own OSD
cheat entries"). Runs after patch_rottmister.py; idempotent.

The jfSW core's page (core/jfSW.sv): God Mode (status bit 33), No Clipping (bit 34), T56 "Give All", T57 "Next
Level". For Rise of the Triad: God Mode -> the game's god mode (CHOJIN; DoGodMode toggles it to match the OSD),
Give All -> HUNTPACK (keys, armor, health, the heatseeker/split missile) plus Items Aplenty (points, health,
keys, bullet-proof armor), Next Level -> GOARCH (the level ends). No Clipping has no equivalent in the game and
does nothing. Once a frame from CheckDebug() (rt_main.c's game loop), not during a demo.
usage: patch_rottcheats.py <rottexpr tree>"""
import os, sys
root = sys.argv[1]
src = os.path.join(root, 'src')

def edit(rel, pairs):
    p = os.path.join(src, rel); s = open(p, encoding='latin1', newline='').read(); n = 0
    for old, new in pairs:
        # done already: the whole text, or its first line of its own (a later patch may have changed the rest)
        # the mark of an applied edit: the first line of the new text that is not in the old one and is not a bare
        # directive or brace ("#ifdef MISTER_HYBRID" or "{" are everywhere: such a mark skipped the edit, 2026-12-04)
        marker = next((l for l in new.splitlines() if l.strip() and l not in old and not l.strip().startswith('#')
                       and l.strip().strip('{}();') != ''), None)
        if new in s or (marker and marker in s): continue
        assert s.count(old) == 1, (rel, old[:60], s.count(old))
        s = s.replace(old, new); n += 1
    if n: open(p, 'w', encoding='latin1', newline='').write(s)
    print(rel, 'patched' if n else 'already')

CHEATS = r'''
/* MiSTer (patch_rottcheats.py): the jfSW core's OSD Cheats page. God Mode (bit 33) is followed when it changes
   (the game's own CHOJIN still toggles it between); the triggers do their thing once each time. No Clipping
   (bit 34): the game has no such cheat. */
#include <mister_hybrid.h>
extern boolean godmode;
static void MiSTerCheats (void)
{
    static int lastgod = -1;
    int god = (int)((MH_OSDStatus() >> 33) & 1);
    int clip = (int)((MH_OSDStatus() >> 34) & 1);
    int triggers = MH_OSDTriggers();

    if (demoplayback || demorecord)
        return;
    if (god != lastgod)
    {
        if ((lastgod >= 0 || god) && ((godmode != 0) != (god != 0)))
            DoGodMode();
        lastgod = god;
    }
    /* "No Clipping" (the core's label; the game has no such cheat): the fly powerup, mercury mode (FLYBOY), kept up
       while the entry is on (Jess, 2026-11-25) */
    if (clip && !(PLAYER[0]->flags & FL_FLEET))
        DoMercuryModePowerup();
    if (triggers & 1)
    {
        OutfitPlayer();
        DoItemCheat();
    }
    if (triggers & 2)
        EndLevel();
}

void CheckDebug (void)
{
    int which;
    MiSTerCheats();
'''
edit('rt_debug.c', [
    ('void CheckDebug (void)\n{\n    int which;\n', CHEATS),
])

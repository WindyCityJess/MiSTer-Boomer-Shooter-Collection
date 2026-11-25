"""EDuke32 MiSTer (2026-11-19): the game refuses every cheat at its top skill (Damn I'm Good;
"YOU'RE TOO GOOD TO BE CHEATING!"), typed, from the console and from the OSD's Cheats page and
triggers alike (Jess: "Liquidator blocks the use of cheats": its top skill is SUPERMAN). With
MISTER_HYBRID_CHEATS_ANYSKILL=1 in the set's eduke32_env.sh the cheats work at every skill;
without it the game keeps its rule. One check, G_CheatsRefused(), in place of the five tests.
usage: patch_anyskill.py <eduke32 tree>  (idempotent)"""
import os, sys
root = sys.argv[1]
def rw(rel, fn):
    p = os.path.join(root, rel); s = open(p, encoding='utf-8', newline='').read()
    n = fn(s)
    if n != s:
        open(p, 'w', encoding='utf-8', newline='').write(n); print('patched', rel)
    else:
        print('already', rel)

def hdr(s):
    if 'G_CheatsRefused' in s: return s
    old = 'void G_DoCheats(void);\n'
    assert s.count(old) == 1
    return s.replace(old, old + 'int G_CheatsRefused(void); // MiSTer: the top skill\'s refusal, unless MISTER_HYBRID_CHEATS_ANYSKILL=1\n')

def cpp(s):
    if 'int G_CheatsRefused(void)' in s: return s
    assert s.count('!FURY && ud.player_skill == 4') == 2, s.count('!FURY && ud.player_skill == 4')
    s = s.replace('!FURY && ud.player_skill == 4', 'G_CheatsRefused()')
    old = 'void G_DoCheats(void)\n{\n'
    assert s.count(old) == 1
    fn = '''// MiSTer: the game refuses the cheats at Damn I'm Good ("too good to be cheating");
// MISTER_HYBRID_CHEATS_ANYSKILL=1 in the set's eduke32_env.sh lifts that (patch_anyskill.py)
int G_CheatsRefused(void)
{
    static int anyskill = -1;
    if (anyskill < 0)
    {
        char const *env = getenv("MISTER_HYBRID_CHEATS_ANYSKILL");
        anyskill = (env && *env == '1');
    }
    return !FURY && ud.player_skill == 4 && !anyskill;
}

'''
    return s.replace(old, fn + old)

def port(s):
    if 'G_CheatsRefused()' in s: return s
    assert s.count('!FURY && ud.player_skill == 4') == 2, s.count('!FURY && ud.player_skill == 4')
    return s.replace('!FURY && ud.player_skill == 4', 'G_CheatsRefused()')

rw('source/duke3d/src/cheats.h', hdr)
rw('source/duke3d/src/cheats.cpp', cpp)
rw('source/duke3d/src/mister_port.cpp', port)
print('cheats at any skill OK')

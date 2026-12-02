"""Rise of the Triad on the MiSTer: gamepad rumble, for rottexpr and Taradino alike (WindyCityJess, written with AI
assistance, 2026-12-02). A light burst when the player's gun goes off, a longer one for a missile, a heavy one
when the player is hurt, harder for a bigger hit. The hybrid library's MH_Rumble() (the OSD's Rumble line
scales it, Off stops it) is fed once a frame from the cheats hook in rt_debug.c while a burst lasts and told 0
when it is over. Runs after patch_rottcheats.py / patch_taradino_mister.py; idempotent; the two trees differ
in indentation (spaces / tabs), so the anchors are regular expressions.
usage: patch_rottrumble.py <tree> <source dir: src | rott>"""
import os, re, sys
root, sub = sys.argv[1], sys.argv[2]
src = os.path.join(root, sub)

def edit(rel, subs):
    p = os.path.join(src, rel); s = open(p, encoding='latin1', newline='').read(); n = 0
    nl = '\r\n' if '\r\n' in s else '\n'
    for pat, repl, mark in subs:
        if mark in s:
            continue
        m = list(re.finditer(pat, s))
        assert len(m) == 1, (rel, pat[:50], len(m))
        s = s[:m[0].start()] + repl(m[0], nl) + s[m[0].end():]; n += 1
    if n:
        open(p, 'w', encoding='latin1', newline='').write(s)
    print(rel, 'patched' if n else 'already')

def block(indent, nl, lines):
    return ''.join(indent + l + nl for l in lines)

# rt_debug.c: the service, next to the cheats (the one place that already includes mister_hybrid.h and runs
# once a frame, MiSTerCheats from CheckDebug in the game loop)
edit('rt_debug.c', [
    (r'#include <mister_hybrid.h>\r?\n',
     lambda m, nl: m.group(0) + nl.join([
         '/* MiSTer (patch_rottrumble.py): the pad\'s motors. A burst is asked for (MiSTerRumble: strong and weak 0..255, for',
         '   ms); the library\'s MH_Rumble() is fed once a frame while it lasts (the library stops the motors by itself two',
         '   seconds after the last call) and told 0 when it is over. The OSD\'s Rumble line (the library) scales it. */',
         'static int rumblestrong, rumbleweak, rumbleuntil; /* GetTicCount() tics, 35 a second */',
         'void MiSTerRumble (int strong, int weak, int ms)',
         '{',
         '    int until = GetTicCount() + (ms * 35 + 999) / 1000;',
         '    if (strong > rumblestrong) rumblestrong = strong;',
         '    if (weak > rumbleweak) rumbleweak = weak;',
         '    if (!rumbleuntil || until > rumbleuntil) rumbleuntil = until;',
         '    MH_Rumble (rumblestrong, rumbleweak);',
         '}',
         'static void MiSTerRumbleTick (void)',
         '{',
         '    if (!rumbleuntil)',
         '        return;',
         '    if (GetTicCount() >= rumbleuntil)',
         '    {',
         '        rumblestrong = rumbleweak = rumbleuntil = 0;',
         '        MH_Rumble (0, 0);',
         '    }',
         '    else',
         '        MH_Rumble (rumblestrong, rumbleweak);',
         '}', '']),
     'void MiSTerRumble (int strong'),
    (r'(\n([ \t]+)int triggers = MH_OSDTriggers\(\);\r?\n)',
     lambda m, nl: m.group(1) + nl + m.group(2) + 'MiSTerRumbleTick(); /* the motors, every frame */' + nl,
     'MiSTerRumbleTick();'),
])

# rt_playr.c: T_Attack, once per shot of every weapon (Cmd_Fire only starts the attack state)
edit('rt_playr.c', [
    (r'(case at_pulltrigger:\r?\n([ \t]+)ob->flags \|= FL_FULLLIGHT;\r?\n)',
     lambda m, nl: m.group(1) + block(m.group(2), nl, [
         'if (ob == player) /* MiSTer: the gun (patch_rottrumble.py) */',
         '{',
         '    void MiSTerRumble (int strong, int weak, int ms);',
         '    MiSTerRumble (0, 150, 110);',
         '}']),
     'MiSTer: the gun (patch_rottrumble.py)'),
    (r'(\n([ \t]+)if \(ob\s*==\s*player\)\r?\n[ \t]+SetIllumination\s*\(2\);\r?\n)([ \t]+PlayerMissileAttack\s*\(ob\);)',
     lambda m, nl: m.group(1) + block(m.group(2), nl, [
         'if (ob == player) /* MiSTer: the missile (patch_rottrumble.py) */',
         '{',
         '    void MiSTerRumble (int strong, int weak, int ms);',
         '    MiSTerRumble (60, 200, 170);',
         '}']) + m.group(3),
     'MiSTer: the missile (patch_rottrumble.py)'),
])

# rt_actor.c: DamagePlayerActor, the damage already scaled by the difficulty (god mode never gets here)
edit('rt_actor.c', [
    (r'(\n([ \t]+)damagecount \+= damage;\r?\n)',
     lambda m, nl: m.group(1) + block(m.group(2), nl, [
         '{ /* MiSTer: hit, harder for a bigger one (patch_rottrumble.py) */',
         '    void MiSTerRumble (int strong, int weak, int ms);',
         '    int strong = 90 + damage * 3;',
         '    MiSTerRumble (strong > 255 ? 255 : strong, 60, 220);',
         '}']),
     'MiSTer: hit, harder for a bigger one (patch_rottrumble.py)'),
])

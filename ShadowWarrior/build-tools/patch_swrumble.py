"""Shadow Warrior on the MiSTer: gamepad rumble (WindyCityJess, written with AI assistance, 2026-12-02).
After TekWar's patch_rumble.py on the same tree (misterrumble(strong, weak, ms) in jfbuild's sdlayer2.c, fed
to the hybrid library's MH_Rumble() every frame; the OSD's Rumble line scales it, Off stops it), this hooks
the game: a burst at the start of every weapon's Init* in weapon.c (the panel sprites call them once per shot
or swing, for every connected player, so only the local player's), heavier for the heavier weapons, and a
heavy one in PlayerUpdateHealth (panel.c) when the local player loses health, harder for a bigger hit (1..200
a hit, after the armor took its share). Idempotent.
usage: patch_swrumble.py <jfsw tree (with src/ and jfbuild/)>"""
import os, re, sys
root = sys.argv[1]

def read(rel):
    p = os.path.join(root, rel); return p, open(p, encoding='latin1', newline='').read()

# weapon.c: (strong, weak, ms) per Init* function; the function starts "InitName(PLAYERp pp)\n    {\n"
WEAPONS = {
    'InitSwordAttack': (0, 110, 90), 'InitFistAttack': (0, 110, 90),
    'InitUzi': (0, 120, 70), 'InitShotgun': (0, 190, 130), 'InitStar': (0, 90, 70),
    'InitRail': (40, 200, 150), 'InitEMP': (40, 200, 150),
    'InitRocket': (80, 220, 180), 'InitBunnyRocket': (80, 220, 180), 'InitMicro': (60, 200, 160),
    'InitNuke': (255, 255, 400), 'InitGrenade': (0, 150, 110), 'InitMine': (0, 150, 110),
    'InitHeartAttack': (60, 160, 150), 'InitFireball': (0, 150, 120), 'InitSpellRing': (0, 150, 120),
    'InitSpellNapalm': (0, 150, 120), 'InitSobjGun': (0, 150, 90),
}
p, s = read('src/weapon.c')
nl = '\r\n' if '\r\n' in s else '\n'
n = 0
for name, (strong, weak, ms) in WEAPONS.items():
    mark = 'misterrumble(%d, %d, %d); // MiSTer: %s' % (strong, weak, ms, name)
    if mark in s:
        continue
    pat = re.compile(r'^' + name + r'\(PLAYERp pp\)' + re.escape(nl) + r'    \{' + re.escape(nl), re.M)
    ms_ = list(pat.finditer(s))
    assert ms_, name
    # InitHeartAttack is defined twice (an #if); hook both
    for m in reversed(ms_):
        hook = ('#ifdef MISTER_HYBRID' + nl + '    if (pp == Player + myconnectindex)' + nl +
                '        ' + mark + nl + '#endif' + nl)
        s = s[:m.end()] + hook + s[m.end():]
        n += 1
if n:
    open(p, 'w', encoding='latin1', newline='').write(s)
print('src/weapon.c', '%d hooks' % n if n else 'already')

p, s = read('src/panel.c')
nl = '\r\n' if '\r\n' in s else '\n'
old = '        u->Health += value;' + nl
new = ('#ifdef MISTER_HYBRID' + nl +
       '        if (pp == Player + myconnectindex && value < 0) // MiSTer: hit, harder for a bigger one' + nl +
       '            {' + nl +
       '            int strong = 90 - value * 2;' + nl +
       '            misterrumble(strong > 255 ? 255 : strong, 60, 220);' + nl +
       '            }' + nl +
       '#endif' + nl + old)
if new in s:
    print('src/panel.c already')
else:
    assert s.count(old) == 1, s.count(old)
    s = s.replace(old, new); open(p, 'w', encoding='latin1', newline='').write(s); print('src/panel.c patched')

"""Rise of the Triad (rottexpr and Taradino) on the MiSTer: the Apogee logo at start is skipped, the game's title stays
(QOL.txt "Auto skip all game Manufacturer, Developer or Publisher startup animations, keep all game story start up
animations", Jess, 2026-12-16). In main(): ApogeeTitle() (and the shareware's vendor screen before it) only with
ROTT_LOGO=1 in the game's environment. rottexpr's registered branch already went straight to the title since
2026-11-24 (Jess); this covers Taradino and both shareware branches. The intro cinematic of a new game stays.
WindyCityJess, written with AI assistance, 2026-12-16. Idempotent.
usage: patch_rottskiplogo.py <rt_main.c>"""
import re, sys
TAG = 'patch_rottskiplogo.py'
p = sys.argv[1]
s = open(p, encoding='latin1', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
if TAG in s:
    print('rt_main.c already'); sys.exit(0)
# every "if (NoWait == false)" / "else if ( NoWait == false )" that leads to the Apogee title or the vendor screen
helper = ('/* MiSTer: the Apogee logo skipped unless ROTT_LOGO=1 (' + TAG + ') */' + nl +
          'static int MiSTerRottLogo(void) { const char *e = getenv("ROTT_LOGO"); return e && atoi(e); }' + nl + nl)
n = 0
def fix(m):
    global n
    block = s[m.end():m.end() + 400]
    if 'ApogeeTitle' in block or 'svendor' in block:
        n += 1
        return m.group(0).replace('NoWait == false', 'NoWait == false && MiSTerRottLogo()')
    return m.group(0)
s = re.sub(r'(else )?if \s*\(\s*NoWait == false\s*\)', fix, s)
assert n >= 1, 'no Apogee branch found'
i = s.index(nl + 'int main')  if (nl + 'int main') in s else s.index('int main')
s = s[:i] + nl + helper + s[i:].lstrip('\r\n')
open(p, 'w', encoding='latin1', newline='').write(s)
print('rt_main.c patched (%d branches)' % n)
